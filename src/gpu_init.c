// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Thalles Campagnani
/**
 * GPU bring-up at every power-on of the GPU domain (cold and warm boot),
 * before the first kick: ``docsClean`` ``boot-gpu-init.md``.
 *
 * - :c:func:`gpu_power_on`: section C (XPU broadcast, ``SYS_BUS_SECURE``,
 *   BIF fault page, MTS task-context association) and section B (event
 *   routing).
 * - :c:func:`gpu_units_init`: section A: powers the dusts, then runs the
 *   GPU's own sequence (``bvnc_units_init`` in ``src/bvnc/<bvnc>/seq.c``).
 * - ``dust_power`` (section D, power-island request) is per GPU, in ``seq.c``.
 */
/**/
#include "fw.h"
#include "mips.h"
#include "bvnc_seq.h"


/* Public (pvr_rogue_cr_defs.h). */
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
uint32_t gpu_num_dusts(void)
{
	uint32_t n = g.runtime_cfg ? g.runtime_cfg->default_dusts_num_init : 0;

	if (!n || n > 8)
		n = 1;
	return n;
}

/**
 * Initialise the GPU units (``boot-gpu-init.md`` section A).
 *
 * Powers the dusts up, then runs the BVNC's sequence. BXE-2-32: configures
 * the SLC bypass, pulses the unit reset, sets the PDS and USC execution
 * bases, writes the unit defaults before and after the init-done
 * handshakes, and sets the TPU filter mode and the TPU, PBE, ISP and TE
 * defaults. BXM-4-64: :c:func:`units_init_xe_tpu2`. Clock gating is left in
 * AUTO, as the host configures it.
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

	/* 3-10. the BVNC's own sequence (src/bvnc/<bvnc>/seq.c) */
	if (!bvnc_units_init(si))
		ok = false;


	/* the host's register overrides, when the GPU's specification has them */
	bvnc_reg_cfg_apply();
	perf_config();          /* the reset cleared the counters' settings */

	/* read-backs for the host-side sampler */
	cr_write32(CR_DBG_UNITS_PDS, cr_read32(CR_PDS_EXEC_BASE + 4));
	cr_write32(CR_DBG_UNITS_USC, cr_read32(CR_USC_EXEC_BASE0 + 4));

	units_ready = ok;
	TRACE(SFID_MAIN_69, ok ? (1u << gpu_num_dusts()) - 1 : 0);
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
