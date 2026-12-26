// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Thalles Campagnani
/**
 * GPU utilisation statistics, time correlation, the HWR log and context
 * reset notifications (``docsClean`` ``host-interface.md`` "Time
 * correlation", ``data-structures.md``, ``hardware-recovery.md`` "HWR log";
 * layouts from the public ``pvr_rogue_fwif.h``).
 *
 * **Time base.** The mainline host does not write time-correlation entries,
 * so the firmware keeps its own time for the statistics: nanoseconds derived from
 * ``ROGUE_CR_TIMER`` (core clock / 256). A host that wants timestamps writes an
 * entry with its own time right after each boot of the firmware, and
 * :c:func:`stats_os_ns` counts from the newest entry. The conversion factor is published
 * in ``time_corr[]`` the way the public header defines it:
 * ``delta_ns = (delta_cr * K) >> 20``. ``ROGUE_CR_TIMER`` restarts when the
 * GPU domain is powered off; the utilisation accounting never subtracts
 * across such a jump (the ``GPU_UTIL_GET_PERIOD`` rule).
 *
 * ``last_word`` has the host's time of the last change of state. A host that
 * reads the busy time adds the time since then when the state is ACTIVE.
 */
/**/
#include "kick.h"

/** The host's utilisation control block, or ``NULL``. */
static struct gpu_util_fwcb *util;
/** The host's HWR information buffer, or ``NULL``. */
static struct hwrinfobuf *hwrbuf;
/** The GPU timer at the last change of the utilisation counters. */
static uint64_t util_cr;
/** Timer-to-nanoseconds factor: ``(256 * 1e9 << 20) / core clock``. */
static uint64_t cr_to_ns_k;             /* (256 * 1e9 << 20) / core clock */

/** Compute the timer-to-nanoseconds factor of the current clock (not 0). */
static uint64_t timer_factor(void)
{
	return (256ull * 1000000000ull << CRDELTA_ACCURACY_SHIFT) / g.core_clock_hz;
}

/**
 * Convert GPU timer ticks to nanoseconds with a given factor.
 *
 * The product is split so that it stays inside 64 bits for any 48-bit timer
 * value.
 *
 * Args:
 *     cr: Timer ticks.
 *     k: The factor, as in ``cr_delta_to_os_delta_kns``.
 *
 * Returns:
 *     Nanoseconds.
 */
static uint64_t cr_delta_to_ns(uint64_t cr, uint64_t k)
{
	uint64_t hi = cr >> 20, lo = cr & ((1u << 20) - 1);

	return hi * k + ((lo * k) >> CRDELTA_ACCURACY_SHIFT);
}

/**
 * Convert GPU timer ticks to nanoseconds at the current clock.
 *
 * Args:
 *     cr: Timer ticks.
 *
 * Returns:
 *     Nanoseconds.
 */
static uint64_t cr_to_ns(uint64_t cr)
{
	return cr_delta_to_ns(cr, cr_to_ns_k);
}

/**
 * Convert a value of the GPU timer to the host's time.
 *
 * Counts from the newest entry of ``time_corr[]``, which the host may have
 * written. Without one from the host, the time starts at 0 at each boot.
 *
 * Args:
 *     cr: The GPU timer.
 *
 * Returns:
 *     The time in nanoseconds.
 */
static uint64_t os_ns_at(uint64_t cr)
{
	if (!util)
		return cr_to_ns(cr);

	const struct time_corr *tc =
		&util->time_corr[util->time_corr_seq_count % TIME_CORR_ARRAY_SIZE];

	if (cr < tc->cr_timestamp)
		return tc->os_mono_timestamp -
		       cr_delta_to_ns(tc->cr_timestamp - cr, tc->cr_delta_to_os_delta_kns);
	return tc->os_mono_timestamp +
	       cr_delta_to_ns(cr - tc->cr_timestamp, tc->cr_delta_to_os_delta_kns);
}

/**
 * Get the host's time (:c:func:`os_ns_at` now).
 *
 * Returns:
 *     The time in nanoseconds.
 */
uint64_t stats_os_ns(void)
{
	return os_ns_at(gpu_timer());
}

/**
 * Publish a time-correlation entry that starts at a given time.
 *
 * Args:
 *     cr: The GPU timer.
 *     ns: The time at that moment.
 */
static void time_corr_publish(uint64_t cr, uint64_t ns)
{
	uint32_t seq = util->time_corr_seq_count + 1;
	struct time_corr *tc = &util->time_corr[seq % TIME_CORR_ARRAY_SIZE];

	tc->cr_timestamp = cr;
	tc->os_timestamp = ns;
	tc->os_mono_timestamp = ns;
	tc->cr_delta_to_os_delta_kns = cr_to_ns_k;
	tc->core_clock_speed = g.core_clock_hz;
	write_barrier();
	util->time_corr_seq_count = seq;
}

/**
 * Add the time since the last call to the counter of the current state.
 *
 * Must run before the clock factor changes. ``last_word`` gets the host's time
 * of this moment, so that the host can add the time since then by itself.
 *
 * Args:
 *     state: The state from now on.
 */
static void util_account(uint32_t state)
{
	uint64_t cr = gpu_timer();
	uint32_t old = (uint32_t)(util->last_word & GPU_UTIL_STATE_MASK);

	if (cr > util_cr && old < 3)
		util->stats_counters[old] += cr_to_ns(cr - util_cr);
	util_cr = cr;
	util->last_word = (os_ns_at(cr) & ~GPU_UTIL_STATE_MASK) | state;
	write_barrier();
}

/**
 * Get the total time in which the GPU had work, up to now.
 *
 * Returns:
 *     Nanoseconds; only differences mean something.
 */
uint64_t stats_busy_ns(void)
{
	if (!util)
		return 0;
	util_account((uint32_t)(util->last_word & GPU_UTIL_STATE_MASK));
	return util->stats_counters[GPU_UTIL_STATE_ACTIVE];
}

/**
 * Recompute the timer factor and publish a time-correlation entry for the
 * current clock. The time goes on from the previous entry.
 *
 * The entry is written to the next slot of ``time_corr[]`` before the
 * sequence count is advanced, so that the host never reads a partial entry.
 * A host that changes the clock may already have written its own entry for the
 * new clock: that one is kept, because its time is exact.
 */
void stats_time_corr(void)
{
	const struct time_corr *tc;
	uint64_t cr, ns;

	if (!g.core_clock_hz)
		return;
	if (util)
		util_account((uint32_t)(util->last_word & GPU_UTIL_STATE_MASK));
	cr = gpu_timer();
	ns = os_ns_at(cr);              /* with the old factor */
	cr_to_ns_k = timer_factor();
	if (!util)
		return;
	tc = &util->time_corr[util->time_corr_seq_count % TIME_CORR_ARRAY_SIZE];
	if (tc->core_clock_speed != g.core_clock_hz)
		time_corr_publish(cr, ns);
}

/**
 * Find the utilisation and HWR buffers and start the time base.
 *
 * The utilisation state word restarts as IDLE at the new time base; the
 * counters are kept.
 */
void stats_init(void)
{
	util = fwptr(g.sysinit->gpu_util_fw_cb_ctl_fw_addr);
	hwrbuf = fwptr(g.osinit->hwr_info_buf_ctl_fw_addr);
	if (g.core_clock_hz)
		cr_to_ns_k = timer_factor();
	if (util) {
		uint64_t cr = gpu_timer();

		/* the timer restarted: entries of before the boot are useless */
		time_corr_publish(cr, cr_to_ns(cr));
		/* new time base after (re)boot: restart the state word, keep the counters */
		util_cr = cr;
		util->last_word = (os_ns_at(cr) & ~GPU_UTIL_STATE_MASK) | GPU_UTIL_STATE_IDLE;
	}
}

/**
 * Account the time spent in the previous utilisation state and switch to a
 * new one.
 *
 * Entering IDLE also records ``start_idle_time`` in ``sysdata`` and traces
 * the idle, active and blocked totals.
 *
 * Args:
 *     state: ``GPU_UTIL_STATE_IDLE``, ``ACTIVE`` or ``BLOCKED``.
 */
void stats_set_state(uint32_t state)
{
	if (!util)
		return;

	uint32_t old = (uint32_t)(util->last_word & GPU_UTIL_STATE_MASK);

	if (old == state)
		return;
	util_account(state);

	if (state == GPU_UTIL_STATE_IDLE) {
		if (g.sysdata)
			g.sysdata->start_idle_time = util->last_word & ~GPU_UTIL_STATE_MASK;
		TRACE(SFID_POW_2, g.pow_state, g.pow_state, state);
		/* debug group: idle / active / blocked totals in microseconds */
		TRACE(SFID_DBG_20, (uint32_t)(util->stats_counters[0] / 1000),
		      (uint32_t)(util->stats_counters[1] / 1000),
		      (uint32_t)(util->stats_counters[2] / 1000));
	} else if (old == GPU_UTIL_STATE_IDLE) {
		TRACE(SFID_POW_22, g.pow_state, g.pow_state, state);
	}
}

/**
 * Append one entry to the host-visible HWR log.
 *
 * The first 8 entries are kept forever, the last 8 form a ring
 * (``hardware-recovery.md``). The per-DM overrun, lockup and recovery
 * counters are updated too.
 *
 * Args:
 *     dm: The data master.
 *     hwr_type: ``HWRTYPE_*`` value.
 *     req: BIF request status of a page fault.
 *     mmu: BIF MMU status of a page fault.
 *     pc: Page catalogue of the lost job.
 *     event_status: ``CR_EVENT_STATUS`` at the recovery.
 *     kick_time: GPU timer at the kick.
 *     reset_start: GPU timer when the recovery started.
 *     reset_finish: GPU timer when the reset finished.
 *     pid: Process ID of the lost job's context.
 */
void stats_hwr_log(uint32_t dm, uint32_t hwr_type, uint64_t req, uint64_t mmu,
		   uint64_t pc, uint32_t event_status, uint64_t kick_time,
		   uint64_t reset_start, uint64_t reset_finish, uint32_t pid)
{
	if (!hwrbuf)
		return;

	uint32_t idx = hwrbuf->write_index;
	struct hwrinfo *h = &hwrbuf->hwr_info[idx];

	memset(h, 0, sizeof(*h));
	h->bif_req_status = req;
	h->bif_mmu_status = mmu;
	h->pc_address = pc;
	h->cr_timer = reset_start;
	h->os_timer = os_ns_at(reset_start);
	h->pid = pid;
	h->hwr_number = hwrbuf->hwr_counter;
	h->event_status = event_status;
	h->hwr_recovery_flags = g.sysdata ? g.sysdata->hwr_state_flags : 0;
	h->hwr_type = hwr_type;
	h->dm = dm;
	h->core_id = 0;
	h->cr_time_of_kick = kick_time;
	h->cr_time_hw_reset_start = reset_start;
	h->cr_time_hw_reset_finish = reset_finish;

	if (++idx >= HWINFO_MAX)
		idx = HWINFO_MAX_FIRST;
	hwrbuf->write_index = idx;
	hwrbuf->hwr_counter++;
	if (dm < FW_DM_MAX) {
		if (hwr_type == HWRTYPE_OVERRUN)
			hwrbuf->hwr_dm_overran_count[dm]++;
		else
			hwrbuf->hwr_dm_locked_up_count[dm]++;
		hwrbuf->hwr_dm_recovered_count[dm]++;
	}
	write_barrier();
}

/**
 * Tell the host which context lost a job
 * (``FWCCB_CMD_CONTEXT_RESET_NOTIFICATION``).
 *
 * Args:
 *     ctxaddr: Firmware address of the context.
 *     dm: The data master.
 *     reason: ``CONTEXT_RESET_REASON_*`` value.
 *     job_ref: The lost command's job reference.
 *     pc: Page catalogue of the context.
 *     page_fault: The job hit a page fault.
 *     fault_addr: The faulting address, when it did.
 */
void stats_notify_context_reset(fwaddr_t ctxaddr, uint32_t dm, uint32_t reason,
				uint32_t job_ref, uint64_t pc, bool page_fault,
				uint64_t fault_addr)
{
	struct fwcommoncontext *ctx = fwptr(ctxaddr);
	struct fwccb_cmd cmd;
	struct fwccb_context_reset r;

	memset(&cmd, 0, sizeof(cmd));
	memset(&r, 0, sizeof(r));
	r.server_common_context_id = ctx ? ctx->server_common_context_id : 0;
	r.reset_reason = reason;
	r.dm = dm;
	r.reset_job_ref = job_ref;
	r.flags = page_fault ? CONTEXT_RESET_FLAG_PF : 0;
	r.pc_address = pc;
	r.fault_address = fault_addr;
	cmd.cmd_type = ROGUE_CMD_MAGIC(FWCCB_CMD_CONTEXT_RESET_NOTIFICATION);
	memcpy(cmd.data, &r, sizeof(r));
	fwccb_send(&cmd);
}
