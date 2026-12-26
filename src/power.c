// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Thalles Campagnani
/**
 * Power management: KCCB ``POW`` requests and the host power-sync handshake.
 *
 * The host writes 0 to the power-sync word, sends ``POW`` and polls the word;
 * the firmware writes 1 only once the requested transition is complete.
 */
/**/
#include "fw.h"
#include "mips.h"
#include "kick.h"
#include "pm.h"
#include "bvnc_seq.h"

/** Internal "pow flag": a power-off is in progress (only printed in the trace). */
#define PF_OFF_PENDING   0x10000u
/** Internal "pow flag": the GPU is held in forced idle. */
#define PF_FORCED_IDLE   0x40000u
/** Internal "pow flag": the power-off was a forced request. */
#define PF_FORCED_REQ    0x80000u

/** The ``PF_*`` flags; they only appear in the trace. */
static uint32_t pow_flags;

/**
 * Set the firmware power state.
 *
 * The state is kept in :c:var:`g` and mirrored into the host-visible
 * ``sysdata`` once that structure is known.
 *
 * Args:
 *     s: The new state, one of the ``POW_STATE_*`` values.
 */
void pow_set_state(uint32_t s)
{
	g.pow_state = s;
	if (g.sysdata)
		g.sysdata->pow_state = s;
}

/**
 * Complete the host power-sync handshake.
 *
 * Writes 1 to the power-sync word named in ``osdata`` (after a write
 * barrier, so that the state written before it is visible first) and raises
 * the host interrupt.
 */
static void power_sync_signal(void)
{
	volatile uint32_t *sync = g.osdata ? fwptr(g.osdata->power_sync_fw_addr) : NULL;

	write_barrier();
	if (sync)
		*sync = 1;
	notify_host();
}

/**
 * Forget every piece of GPU state that a power-off loses.
 *
 * Flushes the dynamic MIPS TLB mappings, clears the BIF catalogue slot table
 * (:c:func:`kick_init`), the parameter-manager context tracking
 * (:c:func:`pm_invalidate`) and the SPM state (:c:func:`spm_reset`).
 */
static void gpu_teardown(void)
{
	TRACE(SFID_MAIN_145);
	TRACE(SFID_MAIN_144);
	/* no dynamic MIPS mapping must survive into the next boot */
	tlb_flush_dynamic();
	/*
	 * The power-off loses the BIF catalogue and PM registers: forget which
	 * slot holds which page catalogue and what the PM contexts hold
	 * (data-masters.md: the slot table is walked at POW_OFF).
	 */
	kick_init();
	pm_invalidate();
	spm_reset();
}

#ifdef EXP_FORCED_IDLE_DRAIN
/** How long a forced-idle request waits for running tasks, in microseconds. */
#define FORCED_IDLE_WAIT_US     500000u

/**
 * Wait until no data master runs a task, handling their completion events
 * (:c:func:`sched_poll`), for at most :c:macro:`FORCED_IDLE_WAIT_US`. New
 * tasks are not started meanwhile (``g.forced_idle``).
 */
static void forced_idle_drain(void)
{
	for (uint32_t us = 0; us < FORCED_IDLE_WAIT_US; us += 50) {
		bool busy = false;

		for (uint32_t d = 0; d < DM_MAX; d++)
			busy |= dms[d].busy;
		if (!busy)
			return;
		sched_poll();
		udelay(50);
	}
	TRACE(SFID_DBG_2, 0xE0640002u);         /* still busy: the power-off cuts it */
}
#endif

/**
 * Handle a KCCB ``POW`` command.
 *
 * - ``POW_FORCED_IDLE_REQ`` with ``POWER_FORCE_IDLE`` or
 *   ``POWER_HOST_TIMEOUT`` stops accepting work and runs the scheduler;
 *   any other argument cancels the forced idle.
 * - ``POW_OFF_REQ`` tears the GPU state down, marks the firmware powered off
 *   and stops the polling timer interrupt until the next boot.
 * - ``POW_NUM_UNITS_CHANGE``, ``POW_APM_LATENCY_CHANGE`` and anything else
 *   are acknowledged without action.
 *
 * Every request ends with the power-sync handshake.
 *
 * Args:
 *     cmd: The KCCB command; ``cmd->data.pow`` holds the request.
 */
void pow_handle(const struct kccb_cmd *cmd)
{
	uint32_t type = cmd->data.pow.pow_type;
	uint32_t arg = cmd->data.pow.data;

	switch (type) {
	case POW_FORCED_IDLE_REQ:
		if (arg == POWER_FORCE_IDLE || arg == POWER_HOST_TIMEOUT) {
			TRACE(SFID_POW_19, pow_flags);
			/* Stop accepting work, wait until the DMs are idle. */
			g.forced_idle = true;
			pow_flags |= PF_FORCED_IDLE;
			sched_run();
			/*
			 * The mainline host suspends without checking idle again and
			 * then powers off (power-management.md): let the tasks that
			 * run finish first, so that none is cut in half (E064). At most
			 * FORCED_IDLE_WAIT_US, well under the host's 1 s sync timeout.
			 */
#ifdef EXP_FORCED_IDLE_DRAIN
			forced_idle_drain();
#endif
			pow_set_state(POW_STATE_FORCED_IDLE);
		} else {
			TRACE(SFID_POW_20, pow_flags);
			g.forced_idle = false;
			pow_flags &= ~PF_FORCED_IDLE;
			pow_set_state(POW_STATE_IDLE);
		}
		power_sync_signal();
		break;

	case POW_OFF_REQ:
		pow_flags |= PF_OFF_PENDING | (arg ? PF_FORCED_REQ : 0);
		TRACE(SFID_POW_59, arg, pow_flags);
		pm_power_off_save();    /* while the units still have power (Q47) */
		pm_error.failed = false;        /* nothing runs; the power-off cures it */
		bvnc_pow_off();         /* per BVNC: units down, SLC drained (seq.c) */
		gpu_teardown();
		stats_set_state(GPU_UTIL_STATE_IDLE);
		pow_set_state(POW_STATE_OFF);
		TRACE(SFID_POW_6, g.pow_state, POW_STATE_OFF, pow_flags);
		g.powered_off = true;
		/* stop the polling tick: nothing must run until the next boot */
		mtc0(C0_STATUS, 0, mfc0(C0_STATUS, 0) & ~0x0400u);
		power_sync_signal();
		pow_flags = 0;
		break;

	case POW_NUM_UNITS_CHANGE:
	case POW_APM_LATENCY_CHANGE:
	default:
		power_sync_signal();
		break;
	}
}
