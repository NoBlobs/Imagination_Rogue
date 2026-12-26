// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Thalles Campagnani
/**
 * Hardware recovery (``docsClean`` ``hardware-recovery.md``, "Reset
 * sequence").
 *
 * Triggered by an MMU page fault (interrupt task or poll) or by the watchdog
 * when a data master has been busy for longer than its deadline. The GPU
 * units are reset with a ``SOFT_RESET`` pulse that leaves the MIPS core and
 * the MTS wrapper alone, then re-initialised, and every running command is
 * discarded (its updates still run, so the host is never left waiting).
 */
/**/
#include "kick.h"
#include "pm.h"
#include "bvnc_seq.h"


/* no public names (hardware-recovery.md) */
/** ``ROGUE_FWIF_CONTEXT_FLAGS_NEED_RESUME`` (3D, core 0). */
#define CTX_FLAGS_NEED_RESUME_BIT   0x1u

/** ``CR_TIMER`` deadline of the pending store per data master (0: none). */
static uint64_t hcs_deadline[DM_MAX];
#define CR_PM_PAGE_MANAGEOP         0x02A0

/**
 * Watchdog deadline when the context gives none, in milliseconds.
 *
 * Normally the context's ``max_deadline_ms`` applies (the mainline host sets
 * 30 s; its own job timeout is 60 s). 2 s was too short for large dispatches
 * (E020).
 */
#define HWR_TIMEOUT_DEFAULT_MS      30000

/** Number of recoveries since boot. */
static uint32_t hwr_counter;

/**
 * Get the job reference of the command a data master runs.
 *
 * Args:
 *     s: The data master's state.
 *
 * Returns:
 *     The command's ``ext_job_ref`` (reported to the host), or 0.
 */
static uint32_t running_job_ref(const struct dm_state *s)
{
	struct fwcommoncontext *ctx = fwptr(s->ctx);
	uint8_t *ccb = ctx ? fwptr(ctx->ccb_fw_addr) : NULL;

	if (!ccb)
		return 0;
	return ((struct ccb_cmd_header *)(ccb + s->cmd_off))->ext_job_ref;
}

static void hwr_request_restart(void);

/**
 * Recover the GPU.
 *
 * 1. Hold scheduling: report the reset in progress to the host.
 * 2. Quiesce the BIF, MMU and SLC ("Detailed bus quiesce", answer to Q29b
 *    item 4).
 * 3. Disable partial renders.
 * 4. Two-stage soft reset of the GPU units.
 * 5. Re-initialise the units, unstall the BIF, clean the TPU and SLC,
 *    re-program the BIF catalogue, unpause the PM; forget the PM state and
 *    ask the host to rebuild the free lists of the HWRTData in use.
 * 6. Discard the running commands (their updates still run).
 * 7. Write the HWR log entry and send a context-reset notification per lost
 *    job, then resume scheduling, or ask the host for a restart if the reset
 *    failed (:c:func:`hwr_request_restart`).
 *
 * Args:
 *     reason: ``HWR_REASON_MMU_FAULT``, ``HWR_REASON_LOCKUP``,
 *         ``HWR_REASON_OVERRUN``, ``HWR_REASON_POLL`` or ``HWR_REASON_HCS``.
 *     mmu_status: ``BIF_FAULT_BANK0_MMU_STATUS`` of a page fault, else 0.
 *     req_status: ``BIF_FAULT_BANK0_REQ_STATUS`` of a page fault, else 0;
 *         its address field is reported as the fault address.
 *     guilty: Bit mask of the data masters that caused the reset. The others
 *         that are running lose their command too, but are reported as
 *         innocent and without the fault address.
 */
void hwr_recover(uint32_t reason, uint64_t mmu_status, uint64_t req_status, uint32_t guilty)
{
	uint32_t busy = 0;
	uint32_t ev = cr_read32(CR_EVENT_STATUS);
	uint64_t reset_start = gpu_timer();
	struct pm_poll_error poll = pm_error;
	struct {
		fwaddr_t ctx;
		uint64_t kick_time, pc;
		uint32_t job_ref, pid;
	} lost[DM_MAX];

	for (uint32_t d = 0; d < DM_MAX; d++) {
		if (!dms[d].busy)
			continue;
		struct fwcommoncontext *ctx = fwptr(dms[d].ctx);

		busy |= 1u << d;
		lost[d].ctx = dms[d].ctx;
		lost[d].kick_time = dms[d].kick_time;
		lost[d].pc = kick_bif_pc(dms[d].bif_slot);
		lost[d].job_ref = running_job_ref(&dms[d]);
		lost[d].pid = ctx ? ctx->pid : 0;
	}

	/* PM state at the time of the recovery (debug, E041) */
	TRACE(SFID_DBG_9, 0xE0410F00u, ev, cr_read32(0x20C8), cr_read32(0x0348),
	      cr_read32(0x02A0) | (cr_read32(0x02A8) << 8), cr_read32(0x0D00),
	      cr_read32(0x20D8), cr_read32(0x0410));
	/* 1. hold scheduling */
	if (g.sysdata) {
		g.sysdata->hwr_state_flags &= ~HWR_HARDWARE_OK;
		g.sysdata->hwr_state_flags |= HWR_RESET_IN_PROGRESS |
			(reason != HWR_REASON_MMU_FAULT ? HWR_GENERAL_LOCKUP : 0);
	}
	for (uint32_t d = 0; d < DM_MAX; d++) {
		if (busy & (1u << d)) {
			TRACE(SFID_HWR_32, d);
			TRACE(SFID_HWR_28, d, dms[d].ctx);
		}
	}
	TRACE(SFID_HWR_61, hwr_counter);

	/* 2-5. quiesce, soft reset and re-initialise the GPU (per BVNC, seq.c) */
	if (!bvnc_hwr_reset())
		g.fault = true;         /* the host is asked for a restart at the end (Q55) */
	bif_rebuild();
	pm_error.failed = false;        /* the reset cured it */

	/* PM allocation and deallocation unpaused */
	bcast_write32(CR_PM_PAGE_MANAGEOP, cr_read32(CR_PM_PAGE_MANAGEOP) & ~3u);

	/*
	 * PM: the reset lost the PM state. Forget which HWRTData the PM contexts
	 * held, mark the render targets in use HWR (caches to zero at the next
	 * kick) and ask the host to rebuild their free lists
	 * (partial-render-spm.md "Freelist reconstruction after HWR").
	 */
	{
		fwaddr_t hwrts[2];
		uint32_t n = 0;

		if ((busy & (1u << DM_GEOM)) && dms[DM_GEOM].hwrt) {
			void *h = fwptr(dms[DM_GEOM].hwrt);

			hwrts[n++] = dms[DM_GEOM].hwrt;
			/* mid-TA context-store resume flag */
			if (h)
				hw_wr32(h, HWRT_FLAGS, hw_rd32(h, HWRT_FLAGS) & ~0x400u);
		}
		if ((busy & (1u << DM_FRAG)) && dms[DM_FRAG].hwrt)
			hwrts[n++] = dms[DM_FRAG].hwrt;
		frag_hwr_reset();
		cdm_hwr_reset();
		memset(hcs_deadline, 0, sizeof(hcs_deadline));
		geom_hwr_reset();
		pm_hwr_reconstruct(hwrts, n);
		dms[DM_GEOM].hwrt = 0;
		dms[DM_FRAG].hwrt = 0;
	}

	/* 6. per-DM recovery: discard the guilty commands */
	cr_write32(CR_EVENT_CLEAR, 0xFFFFFFFFu);
	for (uint32_t d = 0; d < DM_MAX; d++) {
		if (!(busy & (1u << d)))
			continue;
		TRACE(SFID_HWR_14, d, dms[d].ctx);
		if (d == DM_FRAG || d == DM_CDM) {
			/* the retired 3D (Q42 item 2) or compute will not be resumed */
			struct fwcommoncontext *c = fwptr(dms[d].ctx);

			if (c)
				c->fw_com_ctx_flags &= ~CTX_FLAGS_NEED_RESUME_BIT;
		}
		cr_write32(CR_SCRATCH15, cr_read32(CR_SCRATCH15) & ~(1u << d));
		sched_dm_done(d);
		TRACE(SFID_HWR_25, d);
	}

	/*
	 * Host-visible record (HWR log) and robustness notification per lost job
	 * (hardware-recovery.md "HWR log", "Context robustness").
	 */
	uint64_t reset_finish = gpu_timer();
	bool pf = reason == HWR_REASON_MMU_FAULT;
	uint64_t fault_addr = req_status & 0xFFFFFFFFF0ull;      /* REQ_STATUS.ADDRESS */

	for (uint32_t d = 0; d < DM_MAX; d++) {
		if (!(busy & (1u << d)))
			continue;
		bool g_dm = guilty & (1u << d);
		uint32_t why = reason == HWR_REASON_HCS && g_dm ?
			CONTEXT_RESET_REASON_HARD_CONTEXT_SWITCH :
			reason != HWR_REASON_OVERRUN && reason != HWR_REASON_HCS ?
			(g_dm ? CONTEXT_RESET_REASON_GUILTY_LOCKUP :
				CONTEXT_RESET_REASON_INNOCENT_LOCKUP) :
			(g_dm ? CONTEXT_RESET_REASON_GUILTY_OVERRUNING :
				CONTEXT_RESET_REASON_INNOCENT_OVERRUNING);

		if (reason == HWR_REASON_POLL)
			/* rogue_pollinfo: thread, register, mask, last value */
			stats_hwr_log(d, HWRTYPE_POLLFAILURE, (uint64_t)poll.reg << 32,
				      (uint64_t)poll.last << 32 | poll.mask, 0, ev,
				      lost[d].kick_time, reset_start, reset_finish, lost[d].pid);
		else
			stats_hwr_log(d, pf ? HWRTYPE_BIF0FAULT :
			      reason == HWR_REASON_OVERRUN || reason == HWR_REASON_HCS ?
			      HWRTYPE_OVERRUN : HWRTYPE_UNKNOWNFAILURE,
			      pf ? req_status : 0, pf ? mmu_status : 0, lost[d].pc, ev,
			      lost[d].kick_time, reset_start, reset_finish, lost[d].pid);
		stats_notify_context_reset(lost[d].ctx, d, why, lost[d].job_ref, lost[d].pc,
					   pf && g_dm, pf && g_dm ? fault_addr : 0);
	}

	TRACE(SFID_HWR_62, hwr_counter);
	hwr_counter++;
	cr_write32(CR_DBG_HWR_COUNT, hwr_counter);

	/* 7. resume */
	if (g.sysdata)
		g.sysdata->hwr_state_flags = HWR_HARDWARE_OK | HWR_DM_RUNNING_OK |
			(g.fault ? HWR_FW_FAULT : 0) |
			(g.restart_requested ? HWR_RESTART_REQUESTED : 0);
	sched_run();
	hwr_request_restart();
}

/**
 * Ask the host to restart the GPU after a recovery that failed
 * (``hardware-recovery.md`` "When the recovery fails", Q55).
 *
 * Sent once, when no data master is busy. Nothing starts meanwhile
 * (``g.fault``); the commands that wait stay in their queues and run after the
 * warm boot, which clears both flags.
 */
static void hwr_request_restart(void)
{
	struct fwccb_cmd c;

	if (!g.fault || g.restart_requested)
		return;
	for (uint32_t d = 0; d < DM_MAX; d++)
		if (dms[d].busy)
			return;
	memset(&c, 0, sizeof(c));
	c.cmd_type = ROGUE_CMD_MAGIC(FWCCB_REQUEST_GPU_RESTART);
	if (!fwccb_send(&c))
		return;
	g.restart_requested = true;
	if (g.sysdata)
		g.sysdata->hwr_state_flags |= HWR_RESTART_REQUESTED;
}

/* ----------------------------------------- hard context switch (HCS) */
/*
 * The reference never forces a store and ignores runtime_cfg.hcs_deadline_ms
 * (scheduler.md "Hard context switch"): a healthy geometry store can take more
 * than a second, and the forced job is lost. The mainline host leaves the
 * deadline at 0, which is the same. Here a host that sets it gets what it asks
 * for: a store that takes longer is forced, by a recovery that discards the
 * interrupted command. The deadlines are declared at the top of the file.
 */

/**
 * Arm the HCS watchdog for a context-store request, when the host has set
 * ``runtime_cfg.hcs_deadline_ms``.
 *
 * Args:
 *     dm: The data master asked to store its context.
 */
void hcs_arm(uint32_t dm)
{
	uint32_t ms = g.runtime_cfg ? g.runtime_cfg->hcs_deadline_ms : 0;

	if (dm < DM_MAX && ms)
		hcs_deadline[dm] = gpu_timer() + (uint64_t)g.timer_ticks_per_ms * ms;
}

/**
 * Disarm the HCS watchdog: the store completed (or the task finished).
 *
 * Args:
 *     dm: The data master.
 */
void hcs_disarm(uint32_t dm)
{
	if (dm < DM_MAX)
		hcs_deadline[dm] = 0;
}

/**
 * Force the context switch of a data master whose store missed its HCS
 * deadline (``HWR_60``, ``MAIN_132``): the data master is recovered.
 *
 * Args:
 *     now: The current ``CR_TIMER``.
 *
 * Returns:
 *     ``true`` when a recovery was started.
 */
static bool hcs_check(uint64_t now)
{
	for (uint32_t d = 0; d < DM_MAX; d++) {
		uint64_t dl = hcs_deadline[d];

		if (!dl || !dms[d].busy || now < dl)
			continue;
		TRACE(SFID_HWR_60, d, (uint32_t)(now >> 32), (uint32_t)now,
		      (uint32_t)(dl >> 32), (uint32_t)dl);
		TRACE(SFID_MAIN_132, d);
		memset(hcs_deadline, 0, sizeof(hcs_deadline));
		hwr_recover(HWR_REASON_HCS, 0, 0, 1u << d);
		return true;
	}
	return false;
}

/* --------------------------------------------- progress check (Q45) */
#if BVNC_PROGRESS_CHECK
/** Time between two checks of a data master, in ``CR_TIMER`` ticks. */
#define PROGRESS_PERIOD         31250u
/** USC slots, one nibble each in ``CR_USC_SLOT_DM`` (two 64-bit words). */
#define USC_SLOTS               32u
#define CR_USC_SLOT_DM          0x4178
/** State register of USC slot 0; slot n at ``+8n``. */
#define CR_USC_SLOT_STATE       0x41D8
/**
 * Most times that the state of the slots is read in one check; a difference
 * is progress. A shader that waits for memory changes its state in few of
 * the reads (E084), so a check only gives up after many of them.
 */
#define USC_STATE_READS         32u
/** Most registers sampled for a data master. */
#define PROGRESS_REGS           8u

/** A sampled register, with the selector to write 0 to first (0: none). */
struct progress_reg { uint16_t reg, sel; };

/**
 * What each kind of data master is sampled from (``hardware-recovery.md``
 * "What is sampled"); a 0 ends the list.
 */
static const struct progress_reg progress_regs[3][PROGRESS_REGS] = {
	/* geometry */
	{ { 0x40E0, 0 }, { 0x4600, 0x8000 }, { 0x5000, 0 }, { 0x5020, 0 },
	  { 0x5028, 0 }, { 0x5030, 0 }, { 0x5060, 0 } },
	/* fragment and transfer */
	{ { 0x40D8, 0 }, { 0x4600, 0x8000 }, { 0x5038, 0 }, { 0x5040, 0 },
	  { 0x5048, 0 }, { 0x5050, 0 }, { 0x5058, 0x83E0 }, { 0x5068, 0x8238 } },
	/* compute */
	{ { 0x40F8, 0 }, { 0x4600, 0x8000 } },
};

/** The progress check of each data master. */
static struct {
	/** ``CR_TIMER`` of the next check. */
	uint64_t next;
	/** The last sample: registers, slots in use, state of each slot. */
	uint64_t reg[PROGRESS_REGS], state[USC_SLOTS];
	uint32_t slots;
	/** Checks without progress left before it is a lockup. */
	uint32_t budget;
	/** The last check saw progress. */
	bool moving;
} prog[DM_MAX];

/**
 * Get the row of :c:data:`progress_regs` of a data master, which is also its
 * number in the USC slot nibbles.
 *
 * Args:
 *     dm: The data master.
 *
 * Returns:
 *     0 geometry, 1 fragment, 2 compute, or -1 when it is not checked.
 */
static int progress_kind(uint32_t dm)
{
	return dm == DM_GEOM ? 0 : dm == DM_FRAG ? 1 : dm == DM_CDM ? 2 : -1;
}

/**
 * Sample a data master and compare with its previous sample.
 *
 * Args:
 *     dm: The data master.
 *     kind: Its row, from :c:func:`progress_kind`.
 *
 * Returns:
 *     ``true`` when anything moved.
 */
static bool progress_sample(uint32_t dm, uint32_t kind)
{
	uint32_t slots = 0;
	bool moved = false;

	for (uint32_t i = 0; i < PROGRESS_REGS && progress_regs[kind][i].reg; i++) {
		uint64_t v;

		if (progress_regs[kind][i].sel)
			bcast_write32(progress_regs[kind][i].sel, 0);
		v = cr_read64(progress_regs[kind][i].reg);
		moved |= v != prog[dm].reg[i];
		prog[dm].reg[i] = v;
	}
	for (uint32_t w = 0; w < 2; w++) {
		uint64_t dmap = cr_read64(CR_USC_SLOT_DM + 8 * w);

		for (uint32_t i = 0; i < 16; i++)
			if (((uint32_t)(dmap >> (4 * i)) & 0xF) == kind)
				slots |= 1u << (16 * w + i);
	}
	moved |= slots != prog[dm].slots;
	prog[dm].slots = slots;
	/* The first round is always whole: it is the sample of the next check. */
	for (uint32_t n = 0; slots && n < USC_STATE_READS && (!n || !moved); n++) {
		for (uint32_t i = 0; i < USC_SLOTS; i++) {
			if (!(slots & (1u << i)))
				continue;
			uint64_t v = cr_read64(CR_USC_SLOT_STATE + 8 * i);

			moved |= v != prog[dm].state[i];
			prog[dm].state[i] = v;
		}
	}
	return moved;
}

/**
 * Look for a data master in which nothing moves any more.
 *
 * Each running data master is checked every :c:macro:`PROGRESS_PERIOD`. A
 * check without progress uses up its budget; at 0 it is a lockup, unless
 * another data master was moving at its last check. A geometry stopped by
 * the out-of-memory handling is not checked.
 *
 * With several data masters running none can be blamed, so all are reported
 * as innocent.
 *
 * Args:
 *     now: The current ``CR_TIMER``.
 */
static void progress_check(uint64_t now)
{
	for (uint32_t d = 0; d < DM_MAX; d++) {
		int kind = progress_kind(d);
		uint32_t busy = 0;
		bool other = false;

		if (kind < 0 || !dms[d].busy || now < prog[d].next)
			continue;
		prog[d].next = now + PROGRESS_PERIOD;
		if (d == DM_GEOM && spm_active())
			continue;
		prog[d].moving = progress_sample(d, (uint32_t)kind);
		if (prog[d].moving) {
			prog[d].budget = d == DM_CDM ? 15 : 3;
			continue;
		}
		if (prog[d].budget && --prog[d].budget)
			continue;
		for (uint32_t o = 0; o < DM_MAX; o++) {
			if (!dms[o].busy)
				continue;
			busy |= 1u << o;
			other |= o != d && prog[o].moving;
		}
		if (other) {
			prog[d].budget = 1;
			continue;
		}
		TRACE(SFID_DBG_4, 0xE0740300u | d, dms[d].ctx, (uint32_t)(now - dms[d].kick_time));
		hwr_recover(HWR_REASON_LOCKUP, 0, 0, busy == 1u << d ? busy : 0);
		return;
	}
}
#endif

/**
 * Move the deadlines to a new core clock.
 *
 * They are in ``CR_TIMER`` ticks, which follow the core clock: a job that has
 * run for a time keeps that time.
 *
 * Args:
 *     old_hz: The clock until now.
 *     new_hz: The clock from now on.
 */
void hwr_clock_change(uint32_t old_hz, uint32_t new_hz)
{
	uint32_t old = old_hz / 100000, new = new_hz / 100000;
	uint64_t now = gpu_timer();

	if (!old)
		return;
	for (uint32_t d = 0; d < DM_MAX; d++) {
		if (dms[d].busy)
			dms[d].kick_time = now - (now - dms[d].kick_time) * new / old;
		if (hcs_deadline[d] > now)
			hcs_deadline[d] = now + (hcs_deadline[d] - now) * new / old;
	}
}

void hwr_progress_arm(uint32_t dm)
{
#if BVNC_PROGRESS_CHECK
	prog[dm].next = dms[dm].kick_time + PROGRESS_PERIOD;
	prog[dm].budget = dm == DM_CDM ? 16 : 4;
	prog[dm].moving = true;
#else
	(void)dm;
#endif
}

/**
 * Detect a data master that runs for too long; called from the timer tick.
 *
 * Compares each busy data master's run time with its context's
 * ``max_deadline_ms`` (or :c:macro:`HWR_TIMEOUT_DEFAULT_MS`) and starts a
 * recovery for the first one over it. A context store that missed its HCS
 * deadline is recovered first. The deadlines come before the progress check
 * (:c:func:`progress_check`).
 */
void hwr_watchdog(void)
{
	uint64_t now = gpu_timer();

	if (hcs_check(now))
		return;

	for (uint32_t d = 0; d < DM_MAX; d++) {
		if (!dms[d].busy)
			continue;
		struct fwcommoncontext *ctx = fwptr(dms[d].ctx);
		uint32_t ms = ctx && ctx->max_deadline_ms ? ctx->max_deadline_ms :
			      HWR_TIMEOUT_DEFAULT_MS;
#ifdef EXP_WATCHDOG_MS
		ms = EXP_WATCHDOG_MS;   /* E025: force the overrun path */
#endif
		uint64_t limit = (uint64_t)g.timer_ticks_per_ms * ms;

		if (now - dms[d].kick_time > limit) {
			TRACE(SFID_HWR_1, d, dms[d].ctx);
			hwr_recover(HWR_REASON_OVERRUN, 0, 0, 1u << d);
			return;
		}
	}
#if BVNC_PROGRESS_CHECK
	progress_check(now);
#endif
}
