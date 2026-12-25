// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Thalles Campagnani
/**
 * Hardware sequences of the BXE-2-32 (``36.29.52.182``, SpacemiT K1), from
 * ``docsClean/BXE-2-32`` only: the functions of ``bvnc_seq.h``, plus
 * :c:func:`dust_power`.
 */
/**/
#include "kick.h"
#include "pm.h"
#include "bvnc_seq.h"

/* Recovery quiesce (hardware-recovery.md). */
#define CR_BIF_STALL            0x1340
#define CR_BIF_PENDING_A        0x1350
#define CR_BIF_PENDING_B        0x1338
#define CR_SLC_IDLE_A           0x03C8
#define CR_SLC_IDLE_B           0x3898
#define CR_TPU_FLUSH            0x1608

/** TPU filter/truncation mode (boot-gpu-init.md step 9). */
#define CR_TPU_FILTER_MODE      0x17B8
/** Multicore compute control (``MULTICORE_COMPUTE_CTRL_COMMON``). */
#define CR_MULTICORE_COMPUTE_CTRL 0xF330
/** ``ISP_RENDER`` (public). */
#define CR_ISP_RENDER           0x0F08
/** Pixel-pipe launch (no public name). */
#define CR_PIXEL_LAUNCH         0x0F00
/** PM trigger of the first geometry kick (no public name, E043). */
#define CR_TA_CACHE_INIT_FIRST  0x0258

/** ``CR_SOFT_RESET`` low word, asserted: every GPU unit except the MIPS and MTS wrapper. */
#define SOFT_RESET_HWR_LO       0xF3FFFC1Du
/** ``CR_SOFT_RESET`` high word, asserted. */
#define SOFT_RESET_HWR_HI       0xFFEFFFF8u
/** High-word bit added in the second stage (bit 34). */
#define SOFT_RESET_HWR_HI2      0x00000004u
/** First write of the release, low word; then 0. */
#define SOFT_RESET_RELEASE_LO   0x13FFFC1Du
/** First write of the release, high word; then 0. */
#define SOFT_RESET_RELEASE_HI   0xFFEFFE00u

/*
 * Per-job cache flush on completion, before the command is retired
 * (kick-compute-and-3d.md, "Completion: per-job cache flush", answer to Q14).
 * None of these registers has a public name except MCU_FENCE and the SLC.
 */
#define CR_FLUSH_FE     0x4000
#define CR_FLUSH_USC    0x0688
#define CR_FLUSH_PDS    0x0668
#define CR_FLUSH_TPU    0x1608
#define CR_FLUSH_1480   0x1480
#define CR_FLUSH_1488   0x1488
#define CR_MCU_FENCE    0x1740
#define CR_FLUSH_1720   0x1720
#define CR_FLUSH_1728   0x1728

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
	uint32_t n = gpu_num_dusts();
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
 * Initialise the GPU units (``boot-gpu-init.md`` section A, steps 3-10).
 *
 * Configures the SLC bypass, pulses the unit reset, sets the PDS and USC
 * execution bases, writes the unit defaults before and after the init-done
 * handshakes, and sets the TPU filter mode and the TPU, PBE, ISP and TE
 * defaults.
 *
 * Args:
 *     si: The host's ``sysinit``.
 *
 * Returns:
 *     ``true`` when both init-done polls completed.
 */
bool bvnc_units_init(struct sysinit *si)
{
	bool ok = true;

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

	return ok;
}

/** Resets in a row before a recovery fails (``hardware-recovery.md``, Q55). */
#define HWR_RESET_TRIES         3u

/**
 * One reset of a recovery (``hardware-recovery.md``, answer to Q29b item
 * 4): stall the BIF and wait for it and the SLC to drain, invalidate the MMU
 * caches, disable partial renders, two-stage soft reset (every unit except
 * the MIPS and MTS wrapper, then the second-stage bits, 10 us, release),
 * re-initialise the units, unstall the BIF, TPU clean-up, SLC flush.
 *
 * Returns:
 *     ``false`` when a poll failed. The sequence always runs to its end.
 */
static bool hwr_reset_once(void)
{
	bool ok = true;

	/*
	 * 2. quiesce BIF/MMU/SLC (hardware-recovery.md "Detailed bus quiesce",
	 * answer to Q29b item 4): stall requests, wait for the BIF and the SLC
	 * to drain, invalidate the MMU caches.
	 */
	cr_write32(CR_BIF_STALL, cr_read32(CR_BIF_STALL) | 1);
	if (!cr_poll32(CR_BIF_PENDING_A, 0xFF, 0, 10000) ||
	    !cr_poll32(CR_BIF_PENDING_B, 0xFFFF, 0, 10000)) {
		TRACE(SFID_DBG_2, 0xE0431340u);
		ok = false;
	}
	if (!mmu_inval_seq(0xC, true)) {
		TRACE(SFID_DBG_2, 0xE0431348u);
		ok = false;
	}
	write_barrier();
	if (!cr_poll32(CR_SLC_IDLE_A, 0x20, 0x20, 10000) ||
	    !cr_poll32(CR_SLC_IDLE_B, 0xFF, 0xFF, 10000)) {
		TRACE(SFID_DBG_2, 0xE04303C8u);
		ok = false;
	}

	/* 3. disable partial renders */
	cr_write32(CR_PM_PARTIAL_RENDER_ENABLE, 0);

	/* 4. two-stage soft reset of the GPU units (not the MIPS / MTS wrapper) */
	bcast_write32(CR_SOFT_RESET, SOFT_RESET_HWR_LO);
	bcast_write32(CR_SOFT_RESET + 4, SOFT_RESET_HWR_HI);
	(void)cr_read32(CR_SOFT_RESET);
	(void)cr_read32(CR_SOFT_RESET + 4);
	write_barrier();
	bcast_write32(CR_SOFT_RESET, SOFT_RESET_HWR_LO);
	bcast_write32(CR_SOFT_RESET + 4, SOFT_RESET_HWR_HI | SOFT_RESET_HWR_HI2);
	(void)cr_read32(CR_SOFT_RESET);
	bcast_write32(CR_SOFT_RESET, SOFT_RESET_RELEASE_LO);
	bcast_write32(CR_SOFT_RESET + 4, SOFT_RESET_RELEASE_HI);
	(void)cr_read32(CR_SOFT_RESET);
	bcast_write32(CR_SOFT_RESET, 0);
	bcast_write32(CR_SOFT_RESET + 4, 0);
	(void)cr_read32(CR_SOFT_RESET);
	TRACE(SFID_MAIN_27);

	/* 5. re-initialise the units, unstall the BIF, TPU and SLC clean-up, BIF catalogue */
	gpu_power_on();
	gpu_units_init();
	ok &= gpu_units_ready();
	cr_write32(CR_BIF_STALL, cr_read32(CR_BIF_STALL) & ~1u);
	bcast_write32(CR_TPU_FLUSH, 0x78001);
	ok &= cr_poll32(CR_TPU_FLUSH, 1, 0, 10000);
	slc_flush_inval();
	ok &= cr_poll32(CR_SLC_STATUS0, SLC_STATUS_FLUSH_PENDING, 0, 10000);
	return ok;
}

/**
 * Reset part of a recovery: :c:func:`hwr_reset_once`, up to
 * :c:macro:`HWR_RESET_TRIES` times while it fails.
 *
 * Returns:
 *     ``false`` when every reset failed.
 */
bool bvnc_hwr_reset(void)
{
	for (uint32_t t = 0; t < HWR_RESET_TRIES; t++) {
		if (hwr_reset_once())
			return true;
		TRACE(SFID_DBG_2, 0xE0860000u | t);
	}
	return false;
}

/** No register-override list in the BXE-2-32 specification (``REGCONFIG`` is "not sent by mainline"). */
void bvnc_reg_cfg_apply(void)
{
}

/**
 * ``MMUCACHE`` (``kernel-ccb.md`` Q48): :c:func:`mmu_inval_seq` and a write
 * barrier. The running jobs are not waited for.
 *
 * Args:
 *     bif_bits: ``CR_BIF_CTRL_INVAL`` bits.
 *     pm_tlb: Also invalidate the PM TLB.
 *
 * Returns:
 *     ``false`` when a poll timed out.
 */
bool bvnc_mmu_cache_inval(uint32_t bif_bits, bool pm_tlb)
{
	bool ok = mmu_inval_seq(bif_bits, pm_tlb);

	write_barrier();
	return ok;
}

/**
 * Every task is admitted when its data master is idle and the overlap rules
 * of ``sched.c`` allow it: the specification has no other rule for this GPU.
 *
 * Returns:
 *     ``true``.
 */
bool bvnc_kick_admit(uint32_t dm, const struct fwcommoncontext *ctx)
{
	return true;
}

/**
 * Nothing: the BXE-2-32 specification gives no handling for ``GPIO_REQ`` or
 * ``USC_TRIGGER`` (routed to DM0, never seen on the K1).
 *
 * Args:
 *     ev: The ``CR_EVENT_STATUS`` bits that were set.
 */
void bvnc_gp_events(uint32_t ev)
{
}

/**
 * Write the SLC back to memory before the power is cut
 * (``power-management.md`` "Teardown", final cache operations).
 */
void bvnc_pow_off(void)
{
	slc_flush_inval();
	bif_inval(4);
}

/**
 * Per-job cache flush on completion, before the command is retired.
 *
 * Follows ``kick-compute-and-3d.md`` "Completion: per-job cache flush"
 * (answer to Q14; geometry values from Q19b): front end, USC, PDS and TPU
 * flushes, the MCU fence for the data master, then an SLC flush. Data
 * masters other than geometry, fragment and compute only flush the SLC.
 *
 * Args:
 *     dm: The data master that finished.
 */
void bvnc_dm_cache_flush(uint32_t dm)
{
	bool frag = dm == DM_FRAG;

	if (dm != DM_FRAG && dm != DM_CDM && dm != DM_GEOM) {
		slc_flush_inval();
		return;
	}
	static const struct {
		uint32_t usc, pds, tpu, mcu_dm, f1720, slc;
	} v[3] = {
		/* geometry (answer to Q19b), fragment/transfer, compute */
		{ 1, 5, 0x10001, 0x080, 0x27, 2 },
		{ 2, 3, 0x38001, 0x180, 0x2B, 6 },
		{ 4, 9, 0x10001, 0x280, 0x33, 8 },
	};
	uint32_t i = dm == DM_GEOM ? 0 : frag ? 1 : 2;

	bcast_write32(CR_FLUSH_FE, 1);
	bcast_write32(CR_FLUSH_USC, v[i].usc);
	cr_poll32(CR_FLUSH_USC, v[i].usc, 0, 10000);
	bcast_write32(CR_FLUSH_PDS, v[i].pds);
	cr_poll32(CR_FLUSH_PDS, 1, 0, 10000);
	bcast_write32(CR_FLUSH_TPU, v[i].tpu);
	cr_poll32(CR_FLUSH_TPU, 1, 0, 10000);
	if (frag)
		bcast_write32(CR_FLUSH_1480, 1);
	bcast_write32(CR_FLUSH_1488, 1);
	bcast_write64(CR_MCU_FENCE, (uint64_t)v[i].mcu_dm << 32);
	bcast_write32(CR_FLUSH_1720, v[i].f1720);
	cr_poll32(CR_FLUSH_1728, 1, 0, 10000);
	if (dm != DM_CDM)
		write_barrier();
	bcast_write32(CR_SLC_CTRL_FLUSH_INVAL, v[i].slc);
	cr_poll32(CR_SLC_STATUS0, SLC_STATUS_FLUSH_PENDING, 0, 10000);
}

/**
 * Start a TQ_3D: ``ISP_RENDER``, then ``0x0F00 = 1`` as the last write
 * (answer to Q14).
 *
 * Args:
 *     isp_render: The ``ISP_RENDER`` value (without the resume bit).
 */
void bvnc_tq_launch(uint32_t isp_render)
{
	bcast_write32(CR_ISP_RENDER, isp_render);
	bcast_write32(CR_PIXEL_LAUNCH, 1);      /* last write */
}

/**
 * ``MULTICORE_COMPUTE_CTRL_COMMON = (execute_count << 8) | 1`` (one core).
 *
 * Args:
 *     cmd: The compute command.
 */
void bvnc_cdm_multicore_ctrl(const struct cmd_compute *cmd)
{
	(void)cr_read32(CR_MULTICORE_SYSTEM);
	bcast_write32(CR_MULTICORE_COMPUTE_CTRL, (cmd->execute_count << 8) | 1);
}

/**
 * Nothing to wait for: the BXE-2-32 specification has no end-of-render sync.
 *
 * Args:
 *     ev: The events seen (unused).
 */
void bvnc_frag_end_sync(uint32_t ev)
{
}

/** First geometry kick: PM trigger ``0x0258`` and its poll (E043). */
void bvnc_geom_first_kick_pm(void)
{
	cr_write32(CR_TA_CACHE_INIT_FIRST, 1);
	if (!cr_poll32(CR_TA_CACHE_INIT_FIRST, 1, 0, 10000))
		TRACE(SFID_DBG_2, 0xE0430258u);
}

/* Single core: the unicast bank is the only one. */
void bvnc_bif_cat_base(uint32_t slot, uint64_t pc)
{
	cr_write64(CR_BIF_CAT_BASE0 + 8 * slot, pc);
}

void bvnc_bif_cat_index(uint32_t dm, uint32_t shift, uint32_t slot)
{
	uint32_t lo = cr_read32(CR_BIF_CAT_BASE_INDEX);

	(void)dm;
	cr_write32(CR_BIF_CAT_BASE_INDEX, (lo & ~(7u << shift)) | (slot << shift));
}
