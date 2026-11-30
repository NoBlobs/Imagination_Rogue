// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Thalles Campagnani
/**
 * GPU bring-up at every power-on of the GPU domain (cold and warm boot),
 * before the first kick: ``docsClean`` ``boot-gpu-init.md``.
 *
 * - :c:func:`gpu_power_on`: section C (XPU broadcast, ``SYS_BUS_SECURE``,
 *   BIF fault page, MTS task-context association) and section B (event
 *   routing).
 * - :c:func:`gpu_units_init`: section A (dusts, SLC bypass, reset pulse,
 *   PDS/USC execution bases, unit defaults, init-done handshakes).
 * - :c:func:`dust_power`: section D (power-island request).
 */
/**/
#include "fw.h"
#include "mips.h"

/*
 * Unit-initialisation steps a BVNC header may need that this file does not
 * implement yet (src/bvnc/<bvnc>/bvnc.h): fail the build rather than run the
 * BXE-2-32 sequence on another GPU.
 */
#if defined(BVNC_NEEDS_INIT_MMU_INVAL) || defined(BVNC_NEEDS_SLC_SIZE_DETECT) || \
    defined(BVNC_NEEDS_UNIT_SET_BITS) || defined(BVNC_NEEDS_MULTICORE_INDICES) || \
    defined(BVNC_NEEDS_STARTED_BARRIER)
#error "this BVNC needs unit-init steps gpu_init.c does not implement yet (BVNC_NEEDS_* in its src/bvnc header)"
#endif

/* Registers without a public name (boot-gpu-init.md). */
#define CR_POWER_REQ            0x0038
#define CR_ACTIVE_DUSTS         0x0050
#define CR_UNIT_RESET_PULSE     0x6000
#define CR_PDS_EXEC_BASE        0x0610
#define CR_USC_EXEC_BASE0       0x4008
#define CR_USC_EXEC_BASE1       0x4010
#define CR_USC_EXEC_BASE2       0x4028
#define CR_INIT_DONE_A          0x4068
#define CR_INIT_DONE_B          0x0660
#define CR_INIT_DONE_C          0x0670
#define CR_INIT_DONE_D          0x0CD8
#define CR_TPU_FILTER_MODE      0x17B8

/* Public (pvr_rogue_cr_defs.h). */
#define CR_SLC_CTRL_BYPASS      0x3828
#define CR_BIF_FAULT_READ       0x13E0
#define CR_SYS_BUS_SECURE       0xA100

#define INICFG_POW_RASCALDUST   (1u << 4)

/** Events routed to the interrupt task for DM0: page faults, GPIO, USC trigger, bit 19. */
#define MTS_INT_DM0  (EV_MMU_PAGE_FAULT | EV_GPIO_REQ | EV_USC_TRIGGER | (1u << 19))
/** Events routed for DM2 (geometry): TA finished, PM out of memory. */
#define MTS_INT_DM2  (EV_TA_FINISHED | EV_PM_OUT_OF_MEMORY)
/** Events routed for DM3 (fragment): end of render. */
#define MTS_INT_DM3  (EV_PIXELBE_END_RENDER)
/** Events routed for DM4 (compute): compute finished. */
#define MTS_INT_DM4  (EV_COMPUTE_FINISHED)

/** The last :c:func:`gpu_units_init` succeeded. */
static bool units_ready;

/**
 * Open the GPU to the firmware and route its events.
 *
 * Broadcasts register writes to every core (one on the K1), opens the
 * secure bus, points faulting reads at the host's dummy page instead of
 * stalling the bus, routes the completion events of each data master to the
 * MTS interrupt task (the host interrupt path ``CR_EVENT_ENABLE`` must stay
 * 0, E011), and associates the interrupt task with every data master and
 * the background task with DM0 (KCCB kicks).
 */
void gpu_power_on(void)
{
	struct sysinit *si = g.sysinit;

	/* XPU broadcast to every core (one core on the K1) and secure-bus open. */
	cr_write32(CR_XPU_BROADCAST, 1);
	cr_write32(CR_SYS_BUS_SECURE, 0);
	(void)cr_read32(CR_SYS_BUS_SECURE);

	/* Faulting units read the host's dummy page instead of stalling the bus. */
	cr_write64(CR_BIF_FAULT_READ, si->fault_phys_addr & 0xFFFFFFFFF0ull);

	/* GPU events reach the IRQ task through the per-DM MTS enables. */
	cr_write32(CR_EVENT_CLEAR, 0x41FC);
	cr_write32(CR_EVENT_ENABLE, 0);         /* host IRQ path: must stay 0 (E011) */
	cr_write32(CR_MTS_DM0_INTERRUPT_ENABLE + 0x00, MTS_INT_DM0);
	cr_write32(CR_MTS_DM0_INTERRUPT_ENABLE + 0x10, MTS_INT_DM2);
	cr_write32(CR_MTS_DM0_INTERRUPT_ENABLE + 0x18, MTS_INT_DM3);
	cr_write32(CR_MTS_DM0_INTERRUPT_ENABLE + 0x20, MTS_INT_DM4);

	/* IRQ context serves every DM, BG context serves DM0 (KCCB kicks). */
	cr_write32(CR_MTS_INTCTX_THREAD0_DM_ASSOC, 0xFFFF);
	cr_write32(CR_MTS_BGCTX_THREAD0_DM_ASSOC, 1);
}

/**
 * Get the number of dusts to power.
 *
 * Returns:
 *     ``default_dusts_num_init`` from the runtime configuration, or 1 when
 *     it is 0 or more than 8.
 */
static uint32_t num_dusts(void)
{
	uint32_t n = g.runtime_cfg ? g.runtime_cfg->default_dusts_num_init : 0;

	if (!n || n > 8)
		n = 1;
	return n;
}

/**
 * Request a dust power-island transition.
 *
 * Powering up first marks the dusts active. The request is written, then
 * the firmware waits (10 ms at most) for ``POWER_COMPLETE``.
 *
 * Args:
 *     on: Power the dusts up (``true``) or down.
 *
 * Returns:
 *     ``true`` when the transition completed without ``POWER_ABORT``.
 */
bool dust_power(bool on)
{
	uint32_t req = on ? 1u : 0u;
	uint32_t n = num_dusts();
	bool ok;

	if (on)
		bcast_write32(CR_ACTIVE_DUSTS, (1u << n) - 1);
	cr_write32(CR_XPU_BROADCAST, 1);
	cr_write32(CR_EVENT_CLEAR, EV_POWER_COMPLETE | EV_POWER_ABORT);
	cr_write32(CR_POWER_REQ, req);
	cr_write32(CR_POWER_REQ, req | 2);
	ok = cr_poll32(CR_EVENT_STATUS, EV_POWER_COMPLETE, EV_POWER_COMPLETE, 10000);
	if (cr_read32(CR_EVENT_STATUS) & EV_POWER_ABORT)
		ok = false;
	cr_write32(CR_EVENT_CLEAR, EV_POWER_COMPLETE | EV_POWER_ABORT);
	cr_write32(CR_XPU_BROADCAST, 1);
	TRACE(SFID_POW_7, req, ok ? (1u << n) - 1 : 0);
	return ok;
}

/**
 * Initialise the GPU units (``boot-gpu-init.md`` section A).
 *
 * Powers the dusts up, configures the SLC bypass, pulses the unit reset, sets
 * the PDS and USC execution bases, writes the unit defaults before and after
 * the init-done handshakes, and sets the TPU filter mode and the TPU, PBE,
 * ISP and TE defaults. Clock gating is left in AUTO, as the host configures
 * it.
 */
void gpu_units_init(void)
{
	struct sysinit *si = g.sysinit;
	bool ok = true;

	units_ready = false;

	/*
	 * 1. clock gating: forcing clocks on is only needed with
	 *    INICFG_DISABLE_CLKGATING_EN, which the mainline host never sets;
	 *    the host leaves every unit in AUTO (CLK_CTRL = 0x002AAA002A22AAAA).
	 */

	/* 2. power up the dusts */
	if (!dust_power(true))
		ok = false;

	/* 3. SLC bypass (per BVNC: the SLC size) */
	bcast_write32(CR_SLC_CTRL_BYPASS, cr_read32(CR_SLC_CTRL_BYPASS) | BVNC_SLC_BYPASS_LO_SET);
	bcast_write32(CR_SLC_CTRL_BYPASS + 4, cr_read32(CR_SLC_CTRL_BYPASS + 4) | BVNC_SLC_BYPASS_HI_SET);

	/* 4. reset pulse */
	bcast_write32(CR_UNIT_RESET_PULSE, 1);
	bcast_write32(CR_UNIT_RESET_PULSE, 0);

	/* 5. PDS / USC execution bases */
#ifdef EXP_NO_PDS_BASE
	bcast_write64(CR_PDS_EXEC_BASE, 0);     /* E025: reproduce the E006 page fault */
#else
	bcast_write64(CR_PDS_EXEC_BASE, si->pds_exec_base);
#endif
	bcast_write64(CR_USC_EXEC_BASE0, si->usc_exec_base);
	bcast_write64(CR_USC_EXEC_BASE1, si->usc_exec_base);
	bcast_write64(CR_USC_EXEC_BASE2, si->usc_exec_base);

	/* 6. unit defaults, part 1: before the init-done polls (per BVNC) */
	static const struct { uint16_t off; uint32_t val; } defaults1[] = { BVNC_UNIT_DEFAULTS_1 };
	for (uint32_t i = 0; i < sizeof(defaults1) / sizeof(defaults1[0]); i++)
		bcast_write32(defaults1[i].off, defaults1[i].val);

	/* 7. init-done handshakes */
	bcast_write32(CR_INIT_DONE_A, 1);
	if (!cr_poll32(CR_INIT_DONE_A, 1, 0, 10000))
		ok = false;
	bcast_write32(CR_INIT_DONE_B, 1);
	bcast_write32(CR_INIT_DONE_C, 1);
	bcast_write32(CR_INIT_DONE_D, 1);
	if (!cr_poll32(CR_INIT_DONE_D, 1, 0, 10000))
		ok = false;

	/* 8. unit defaults, part 2: after the init-done polls (per BVNC) */
	static const struct { uint16_t off; uint32_t val; } defaults2[] = { BVNC_UNIT_DEFAULTS_2 };
	for (uint32_t i = 0; i < sizeof(defaults2) / sizeof(defaults2[0]); i++)
		bcast_write32(defaults2[i].off, defaults2[i].val);

	/*
	 * 9. TPU filter/truncation mode and the TPU/PBE/ISP/TE unit defaults
	 * (boot-gpu-init.md step 9; texture rounding, the TQ_3D NPOT copies).
	 * Mode 8 unless only filter_flags bit 3 is set (mode 4); bit 1 forced.
	 */
	{
		uint32_t f = si->filter_flags;
		uint32_t mode = (!(f & 0x4) && (f & 0x8)) ? 4 : 8;

		bcast_write32(CR_TPU_FILTER_MODE, mode);
		bcast_write32(CR_TPU_FILTER_MODE, cr_read32(CR_TPU_FILTER_MODE) | 2);
	}
	static const struct { uint16_t off; uint32_t val; } defaults3[] = { BVNC_UNIT_DEFAULTS_3 };
	for (uint32_t i = 0; i < sizeof(defaults3) / sizeof(defaults3[0]); i++)
		bcast_write32(defaults3[i].off, defaults3[i].val);
	for (uint32_t i = 0; i < BVNC_UNIT_ZERO_COUNT; i++)
		bcast_write32(BVNC_UNIT_ZERO_BASE + 4 * i, 0);

	/* 10. per-core index registers: single core (core 0 -> 0), reset value */

	/* read-backs for the host-side sampler */
	cr_write32(CR_DBG_UNITS_PDS, cr_read32(CR_PDS_EXEC_BASE + 4));
	cr_write32(CR_DBG_UNITS_USC, cr_read32(CR_USC_EXEC_BASE0 + 4));

	units_ready = ok;
	TRACE(SFID_MAIN_69, ok ? (1u << num_dusts()) - 1 : 0);
}

/**
 * Check whether the last unit initialisation succeeded.
 *
 * Returns:
 *     ``true`` when the dusts powered up and every init-done handshake
 *     completed.
 */
bool gpu_units_ready(void)
{
	return units_ready;
}
