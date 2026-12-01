// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Thalles Campagnani
/**
 * Hardware sequences of the BXM-4-64 (``36.56.104.183``, SpacemiT K3), from
 * ``docsClean/BXM-4-64`` only: the functions of ``bvnc_seq.h``, plus
 * :c:func:`dust_power`. Nothing here has run on a K3 yet.
 */
/**/
#include "kick.h"
#include "pm.h"
#include "bvnc_seq.h"

/** Per-core compute and fragment core-index registers (boot-gpu-init.md section 5.1). */
#define CR_CORE_INDEX_COMPUTE   0xF338
#define CR_CORE_INDEX_FRAGMENT  0xF318
/** Stride between the register banks of two cores. */
#define CR_CORE_BANK_STRIDE     0x80000
/**
 * Core banks reachable in the wired register window: the broadcast bank
 * starts at 4 strides (0xCFA00000).
 */
#define CR_MAX_CORE_BANKS       4
/** Multicore compute control (``MULTICORE_COMPUTE_CTRL_COMMON``). */
#define CR_MULTICORE_COMPUTE_CTRL 0xF330
/** ``ISP_RENDER`` (public). */
#define CR_ISP_RENDER           0x0F08
/** ``ISP_START_RENDER`` trigger (no public name). */
#define CR_PIXEL_LAUNCH         0x0F00
/** ``ISP_ZLSCTL``. */
#define CR_ISP_ZLSCTL           0x0F48
/** ``ISP_ZLSCTL`` bit 2: a Z/S store is enabled. */
#define ZLSCTL_STORE_EN         0x4u
/** ``ROGUE_COMPUTE_FLAG_SINGLE_CORE`` (pvr_rogue_fwif_client.h). */
#define COMPUTE_FLAG_SINGLE_CORE (1u << 5)
/** ``CR_EVENT_STATUS`` bit 14: end of the Z/S store (``ISP_ZLS_END``). */
#define EV_ISP_ZLS_END          (1u << 14)

/**
 * ``CR_SOFT_RESET`` first stage of the HWR reset: the "standard" assert
 * value ``0xFFEFFFF8F3FFFC1D`` (power-management.md section 2.2,
 * hardware-recovery.md step 9; see open point 7 of ``bvnc.h``).
 */
#define SOFT_RESET_HWR_LO       0xF3FFFC1Du
/** High word of the first stage. */
#define SOFT_RESET_HWR_HI       0xFFEFFFF8u
/** Low-word bits ORed in: FB_TLCACHE, FBDC, FBC, BIF. */
#define SOFT_RESET_HWR_LO2      0x10610000u
/** High-word bits ORed in: PBE, TPU. */
#define SOFT_RESET_HWR_HI2      0x00080004u

/* Clock gating (boot-gpu-init.md section 2.1). */
/** ``ROGUE_CR_CLK_CTRL`` (64-bit). */
#define CR_CLK_CTRL             0x0000
/** Auxiliary clock control (no public name). */
#define CR_CLK_CTRL_AUX         0xD200
/** ``ROGUE_FWIF_INICFG_DISABLE_CLKGATING_EN`` (pvr_rogue_fwif.h). */
#define INICFG_DISABLE_CLKGATING_EN (1u << 8)

/* Power request (power-management.md sections 2.1-2.3). */
/** ``CR_POWER_REQ`` bit 0: power on. */
#define POWER_REQ_ON            0x1u
/** ``CR_POWER_REQ`` bit 1: trigger. */
#define POWER_REQ_TRIGGER       0x2u
/** ``CR_POWER_REQ`` bit 9: present in every observed request. */
#define POWER_REQ_ALL           0x200u
/** ``CR_POWER_REQ`` bits [24 + d]: dust mask. */
#define POWER_REQ_DUST_SHIFT    24
/** Completion bits of a power request in ``CR_EVENT_STATUS``. */
#define EV_POWER_DONE           (EV_POWER_COMPLETE | EV_POWER_ABORT)
/** Attempts of a power request that ends in ``POWER_ABORT`` (a finite limit; the value is ours). */
#define POWER_REQ_TRIES         3
/** Attempts of the reset of one core in a recovery (hardware-recovery.md section 2.2: "e.g., 3"). */
#define HWR_RESET_TRIES         3

/* Recovery quiesce (hardware-recovery.md section 2.2), per core bank. */
#define CR_BIF_STALL            0x1340
#define CR_BIFPM_STATUS_MMU     0x1350
#define CR_BIFPM_READS_EXT      0x1338
#define CR_SIDEKICK_IDLE        0x03C8
#define CR_SLC_IDLE             0x3898
#define CR_TPU_FLUSH            0x1608

/* struct rogue_fwif_reg_cfg (pvr_rogue_fwif.h). */
/** ``ROGUE_FWIF_REG_CFG_TYPE_PWR_ON``: index of its count in ``num_regs_type``. */
#define REG_CFG_TYPE_PWR_ON     0
/** Offset of ``reg_configs[]`` (``num_regs_type[8]``, 8-byte aligned). */
#define REG_CFG_RECORDS         8
/** Size of a ``rogue_fwif_reg_cfg_rec`` (``sddr``, ``mask``, ``value``). */
#define REG_CFG_RECORD_SIZE     24
/** ``ROGUE_FWIF_REG_CFG_MAX_SIZE``. */
#define REG_CFG_MAX_SIZE        512

/** Operation of a ``BVNC_INIT_POST_POLL`` entry: write the value. */
#define INIT_SET 0
/** Operation of a ``BVNC_INIT_POST_POLL`` entry: OR the value into the register. */
#define INIT_OR  1

/*
 * Per-job cache flush on completion, before the command is retired
 * (data-masters.md section 4.1).
 * None of these registers has a public name except MCU_FENCE and the SLC.
 */
#define CR_FLUSH_FE     0x4000
#define CR_FLUSH_1470   0x1470  /* 3D-only internal caches */
#define CR_FLUSH_1478   0x1478
#define CR_FLUSH_USC    0x0688
#define CR_FLUSH_PDS    0x0668
#define CR_FLUSH_TPU    0x1608
#define CR_FLUSH_1480   0x1480
#define CR_FLUSH_1488   0x1488
#define CR_MCU_FENCE    0x1740
#define CR_FLUSH_1720   0x1720
#define CR_FLUSH_1728   0x1728

/**
 * Number of cores (``ROGUE_CR_MULTICORE_SYSTEM``), as the per-core loops of
 * the specification use it.
 *
 * Returns:
 *     The core count, or 1 when it reads 0 or more than the register window
 *     holds.
 */
static uint32_t num_cores(void)
{
	uint32_t n = cr_read32(CR_MULTICORE_SYSTEM);

	return (!n || n > CR_MAX_CORE_BANKS) ? 1 : n;
}

/** Wait for ``ROGUE_CR_TIMER`` to advance by one tick (at most 1 ms). */
static void timer_tick(void)
{
	uint32_t t = cr_read32(CR_TIMER);

	for (uint32_t us = 0; cr_read32(CR_TIMER) == t && us < 1000; us++)
		udelay(1);
}

/**
 * Force the clocks on when the host asks for it (``boot-gpu-init.md``
 * section 2.1, ``DISABLE_CLKGATING_EN``).
 */
static void clock_gating(void)
{
	if (!(g.config_flags & INICFG_DISABLE_CLKGATING_EN))
		return;
	bcast_write32(CR_CLK_CTRL, 0x15155555);
	bcast_write32(CR_CLK_CTRL + 4, 0x55555500);
	bcast_write32(CR_CLK_CTRL_AUX, 0x00000511);
}

/**
 * One power request (``power-management.md`` section 2.3, steps 1-10).
 *
 * Holds the GPU blocks in reset except those the request needs, writes the
 * mask, then the trigger one timer tick later, waits for ``POWER_COMPLETE``
 * or ``POWER_ABORT``, releases the reset, clears the request and the events.
 *
 * Args:
 *     req: The request without the trigger bit.
 *
 * Returns:
 *     The ``EV_POWER_COMPLETE`` / ``EV_POWER_ABORT`` bits seen (0: timeout).
 */
static uint32_t power_request(uint32_t req)
{
	uint32_t ev = 0;

	bcast_write32(CR_SOFT_RESET, SOFT_RESET_HWR_LO);
	bcast_write32(CR_SOFT_RESET + 4, SOFT_RESET_HWR_HI);
	(void)cr_read32(CR_SOFT_RESET);
	cr_write32(CR_XPU_BROADCAST, 1);
	cr_write32(CR_POWER_REQ, req);
	timer_tick();
	cr_write32(CR_POWER_REQ, req | POWER_REQ_TRIGGER);
	for (uint32_t us = 0; us < 10000; us += 10) {
		if ((ev = cr_read32(CR_EVENT_STATUS) & EV_POWER_DONE))
			break;
		udelay(10);
	}
	cr_write32(CR_XPU_BROADCAST, 1);
	bcast_write32(CR_SOFT_RESET, 0);
	bcast_write32(CR_SOFT_RESET + 4, 0);
	(void)cr_read32(CR_SOFT_RESET);
	cr_write32(CR_POWER_REQ, 0);
	if (!cr_poll32(CR_EVENT_STATUS, EV_POWER_DONE, 0, 10000))
		TRACE(SFID_DBG_2, 0xE0650038u);
	bcast_write32(CR_EVENT_CLEAR, EV_POWER_DONE);
	return ev;
}

/**
 * Request a dust power-island transition (``power-management.md`` section
 * 2.3).
 *
 * Powering up first forces the clocks on when asked (section 2.1) and marks
 * the dusts active. The request is ``DIR | ALL | units | dusts << 24``; a
 * ``POWER_ABORT`` is retried. The unit mask is ``BVNC_POWER_UNITS_MASK``:
 * the specification does not give the number of units (open point 6 of
 * ``bvnc.h``).
 *
 * Args:
 *     on: Power the dusts up (``true``) or down.
 *
 * Returns:
 *     ``true`` when the transition completed without ``POWER_ABORT``.
 */
bool dust_power(bool on)
{
	uint32_t dusts = (1u << num_cores()) - 1;
	uint32_t req = (on ? POWER_REQ_ON : 0) | POWER_REQ_ALL | BVNC_POWER_UNITS_MASK |
		       (dusts << POWER_REQ_DUST_SHIFT);
	uint32_t ev = 0;
	bool ok = false;

	if (on) {
		clock_gating();
		bcast_write32(CR_ACTIVE_DUSTS, dusts & 0xFF);
	}
	for (uint32_t i = 0; i < POWER_REQ_TRIES; i++) {
		ev = power_request(req);
		if (!(ev & EV_POWER_ABORT))
			break;                  /* completed, or timed out: no retry */
	}
	ok = (ev & EV_POWER_COMPLETE) && !(ev & EV_POWER_ABORT);
	cr_write32(CR_XPU_BROADCAST, (1u << num_cores()) - 1);
	TRACE(SFID_POW_7, req, ok ? dusts : 0);
	return ok;
}

/**
 * Set the SLC bypass from the SLC size the hardware reports.
 *
 * ``boot-gpu-init.md`` section 2.3: with ``SLC_SIZE_CONFIGURABLE``
 * the size in KiB is read from ``BVNC_SLC_SIZE_REG``. A small SLC (32 KiB or
 * less, or 0) sets both bypass bits, a medium one sets only the low bit, and
 * 128 KiB or more (the K3) clears both.
 */
static void slc_bypass_from_size(void)
{
	uint32_t kib = cr_read32(BVNC_SLC_SIZE_REG);
	uint32_t lo = cr_read32(CR_SLC_CTRL_BYPASS);
	uint32_t hi = cr_read32(CR_SLC_CTRL_BYPASS + 4);

	if (kib <= BVNC_SLC_SMALL_MAX_KIB) {
		lo |= BVNC_SLC_BYPASS_LO_BIT;
		hi |= BVNC_SLC_BYPASS_HI_BIT;
	} else if (kib < BVNC_SLC_LARGE_MIN_KIB) {
		lo |= BVNC_SLC_BYPASS_LO_BIT;
		hi &= ~BVNC_SLC_BYPASS_HI_BIT;
	} else {
		lo &= ~BVNC_SLC_BYPASS_LO_BIT;
		hi &= ~BVNC_SLC_BYPASS_HI_BIT;
	}
	bcast_write32(CR_SLC_CTRL_BYPASS, lo);
	bcast_write32(CR_SLC_CTRL_BYPASS + 4, hi);
}

/**
 * Number the cores and open the broadcast to all of them.
 *
 * ``boot-gpu-init.md`` section 5.1: core ``i`` gets index ``i`` in
 * its compute and fragment core-index registers, then ``XPU_BROADCAST``
 * selects every core. A core count of 0, or one beyond the register window,
 * is treated as one core.
 */
static void core_indices(void)
{
	uint32_t n = cr_read32(CR_MULTICORE_SYSTEM);

	if (!n || n > CR_MAX_CORE_BANKS)
		n = 1;
	for (uint32_t i = 0; i < n; i++) {
		cr_write32(i * CR_CORE_BANK_STRIDE + CR_CORE_INDEX_COMPUTE, i);
		cr_write32(i * CR_CORE_BANK_STRIDE + CR_CORE_INDEX_FRAGMENT, i);
	}
	cr_write32(CR_XPU_BROADCAST, (1u << n) - 1);
}

/**
 * Initialise the GPU units.
 *
 * ``boot-gpu-init.md`` sections 2.2 to 5.1, after the dusts are
 * powered: MMU cache invalidation, SLC bypass from the SLC size, PDS and USC
 * execution bases, ``0x6000 = 0``, PDS and TPU defaults, the init-done
 * handshakes, the per-unit defaults (plain and ORed writes) with the PBE
 * state table cleared, and the core indices.
 *
 * Not written: the USC and PDS overalloc controls (``0x4050``, ``0x06D8``),
 * whose values the specification does not give (open point 3 of the BVNC
 * header); they keep their reset values, as on the BXE-2-32.
 *
 * Args:
 *     si: The host's ``sysinit``.
 *
 * Returns:
 *     ``true`` when every poll completed.
 */
bool bvnc_units_init(struct sysinit *si)
{
	static const struct { uint16_t off; uint32_t val; } pre[] = { BVNC_INIT_PRE_POLL };
	static const struct { uint16_t off; uint8_t op; uint32_t val; } post[] = { BVNC_INIT_POST_POLL };
	bool ok = true;

	/* 2.2 MMU cache invalidation */
	bcast_write32(CR_BIF_CTRL_INVAL, BVNC_INIT_MMU_INVAL_MASK);
	if (!cr_poll32(CR_BIF_CTRL_INVAL, ~0u, 0, 10000))
		ok = false;

	/* 2.3 SLC bypass */
	slc_bypass_from_size();

	/* 3.1 PDS / USC execution bases */
	bcast_write64(CR_PDS_EXEC_BASE, si->pds_exec_base);
	bcast_write64(CR_USC_EXEC_BASE0, si->usc_exec_base);
	bcast_write64(CR_USC_EXEC_BASE1, si->usc_exec_base);
	bcast_write64(CR_USC_EXEC_BASE2, si->usc_exec_base);
	bcast_write32(CR_UNIT_RESET_PULSE, 0);

	/* 3.2 PDS controls and TPU tags, then the init-done handshakes */
	for (uint32_t i = 0; i < sizeof(pre) / sizeof(pre[0]); i++)
		bcast_write32(pre[i].off, pre[i].val);
	bcast_write32(CR_INIT_DONE_A, 1);
	if (!cr_poll32(CR_INIT_DONE_A, 1, 0, 10000))
		ok = false;
	bcast_write32(CR_INIT_DONE_B, 1);
	bcast_write32(CR_INIT_DONE_C, 1);
	bcast_write32(CR_INIT_DONE_D, 1);
	if (!cr_poll32(CR_INIT_DONE_D, 1, 0, 10000))
		ok = false;

	/* 4.1-4.3 per-unit defaults, in the specification's order */
	for (uint32_t i = 0; i < sizeof(post) / sizeof(post[0]); i++) {
		uint32_t v = post[i].val;

		if (post[i].op == INIT_OR)
			v |= cr_read32(post[i].off);
		bcast_write32(post[i].off, v);
	}

	/* 5.1 core indices and broadcast mask */
	core_indices();
	return ok;
}
/**
 * Reset part of a recovery (``hardware-recovery.md`` section 2.2, then
 * section 2.3 step 1 and the ``0x0338`` part of step 3).
 *
 * For each core, up to :c:macro:`HWR_RESET_TRIES` times while a poll fails:
 * select the core, stall the BIF and wait for the PM MMU and external reads
 * to drain, invalidate the MMU caches, drain the wrapper, wait for the
 * sidekick and the SLC to go idle, soft reset (standard value, then the
 * extra bits ORed in), release, run the whole unit initialisation, unstall
 * the BIF, post-HWR TPU/USC block reset, SLC flush. Then the broadcast mask
 * is restored and partial renders are disabled.
 *
 * Returns:
 *     ``false`` on a fatal failure (MMU invalidation or SLC idle) or when
 *     the polls still fail after the last attempt.
 */
bool bvnc_hwr_reset(void)
{
	uint32_t n = num_cores();
	bool ok = true;

	for (uint32_t c = 0; c < n; c++) {
		uint32_t base = c * CR_CORE_BANK_STRIDE;
		bool core_ok = false;

		for (uint32_t t = 0; t < HWR_RESET_TRIES && !core_ok; t++) {
			core_ok = true;
			cr_write32(CR_XPU_BROADCAST, 1u << c);
			cr_write32(base + CR_BIF_STALL, cr_read32(base + CR_BIF_STALL) | 1);
			core_ok &= cr_poll32(base + CR_BIFPM_STATUS_MMU, 0xFF, 0, 10000);
			core_ok &= cr_poll32(base + CR_BIFPM_READS_EXT, 0xFFFF, 0, 10000);
			bcast_write32(CR_BIF_CTRL_INVAL, 0x1C);
			if (!cr_poll32(CR_BIF_CTRL_INVAL, ~0u, 0, 10000))
				return false;                   /* fatal (step 5) */
			if (c == 0)
				write_barrier();                /* step 6: no D-cache to flush */
			core_ok &= cr_poll32(base + CR_SIDEKICK_IDLE, 0x20, 0x20, 10000);
			if (!cr_poll32(base + CR_SLC_IDLE, 0xFF, 0xFF, 10000))
				return false;                   /* fatal (step 8) */
			bcast_write32(CR_SOFT_RESET, SOFT_RESET_HWR_LO);
			bcast_write32(CR_SOFT_RESET + 4, SOFT_RESET_HWR_HI);
			bcast_write32(CR_SOFT_RESET, SOFT_RESET_HWR_LO | SOFT_RESET_HWR_LO2);
			bcast_write32(CR_SOFT_RESET + 4, SOFT_RESET_HWR_HI | SOFT_RESET_HWR_HI2);
			(void)cr_read32(CR_SOFT_RESET);
			write_barrier();                        /* step 10 */
			bcast_write32(CR_SOFT_RESET, 0);
			bcast_write32(CR_SOFT_RESET + 4, 0);
			(void)cr_read32(CR_SOFT_RESET);
			TRACE(SFID_MAIN_27);
			gpu_power_on();                         /* step 12 */
			gpu_units_init();
			cr_write32(base + CR_BIF_STALL, cr_read32(base + CR_BIF_STALL) & ~1u);
			bcast_write32(CR_TPU_FLUSH, 0x00078001);
			core_ok &= cr_poll32(CR_TPU_FLUSH, 1, 0, 10000);
			bcast_write32(CR_SLC_CTRL_FLUSH_INVAL, SLC_FLUSH_INVAL_ALL);
			if (!cr_poll32(CR_SLC_STATUS0, SLC_STATUS_FLUSH_PENDING, 0, 10000))
				return false;                   /* fatal (step 15) */
			if (!core_ok)
				TRACE(SFID_DBG_2, 0xE0651340u);
		}
		ok &= core_ok;
	}
	cr_write32(CR_XPU_BROADCAST, (1u << n) - 1);
	cr_write32(CR_PM_PARTIAL_RENDER_ENABLE, 0);
	return ok;
}

/**
 * Apply the PWR_ON group of the host's register overrides
 * (``boot-gpu-init.md`` section 6 step 1, ``sysinit.reg_cfg_fw_addr``).
 *
 * The list is ``struct rogue_fwif_reg_cfg`` (pvr_rogue_fwif.h): a count per
 * type, then the records grouped by type, ``PWR_ON`` first. Each record
 * writes ``value`` under ``mask`` (read-modify-write, a 32-bit word at a
 * time, skipping a word whose mask is 0) to the register at offset
 * ``sddr``. The mainline host never sets the address.
 */
void bvnc_reg_cfg_apply(void)
{
	const uint8_t *rc = g.sysinit ? fwptr(g.sysinit->reg_cfg_fw_addr) : NULL;
	uint32_t n;

	if (!rc)
		return;
	n = rc[REG_CFG_TYPE_PWR_ON];
	for (uint32_t i = 0; i < n && i < REG_CFG_MAX_SIZE; i++) {
		const uint8_t *r = rc + REG_CFG_RECORDS + i * REG_CFG_RECORD_SIZE;
		uint64_t addr = hw_rd64(r, 0), mask = hw_rd64(r, 8), value = hw_rd64(r, 16);

		if (addr >= CR_CORE_BANK_STRIDE)
			continue;
		for (uint32_t w = 0; w < 2; w++) {
			uint32_t m = (uint32_t)(mask >> (32 * w));
			uint32_t off = (uint32_t)addr + 4 * w;

			if (m)
				cr_write32(off, (cr_read32(off) & ~m) | ((uint32_t)(value >> (32 * w)) & m));
		}
	}
}

/**
 * ``MMUCACHE`` (``kernel-ccb.md`` section 3): SLC flush and invalidate
 * (``0x10``), the MMU caches, the PM/BIF memory when asked (``0x1348``), each
 * polled, then the wrapper drain.
 *
 * Args:
 *     bif_bits: ``CR_BIF_CTRL_INVAL`` bits (``flags & 0xF``).
 *     pm_tlb: ``flags & 0x10``: also invalidate the PM/BIF memory.
 *
 * Returns:
 *     ``false`` when a poll timed out (the host then sees ``POLL_FAILURE``).
 */
bool bvnc_mmu_cache_inval(uint32_t bif_bits, bool pm_tlb)
{
	bool ok = true;

	bcast_write32(CR_SLC_CTRL_FLUSH_INVAL, 0x10);
	ok &= cr_poll32(CR_SLC_STATUS0, SLC_STATUS_FLUSH_PENDING, 0, 10000);
	if (bif_bits) {
		bcast_write32(CR_BIF_CTRL_INVAL, bif_bits & 0xF);
		ok &= cr_poll32(CR_BIF_CTRL_INVAL, ~0u, 0, 10000);
	}
	if (pm_tlb) {
		bcast_write32(CR_PM_TLB_INVAL, 1);
		ok &= cr_poll32(CR_PM_TLB_INVAL, 1, 0, 10000);
	}
	write_barrier();
	return ok;
}

/** ``ROGUE_FWIF_INICFG_DISABLE_DM_OVERLAP`` (sysdata.config_flags bit 19). */
#define INICFG_DISABLE_DM_OVERLAP_BIT (1u << 19)
/** ``ROGUE_FRAG_FLAGS_PREVENT_CDM_OVERLAP`` (pvr_rogue_fwif_client.h). */
#define FRAG_FLAG_PREVENT_CDM_OVERLAP (1u << 26)
/**
 * ``ROGUE_COMPUTE_FLAG_PREVENT_ALL_OVERLAP`` (pvr_rogue_fwif_client.h): the
 * public flag mapped to the compute exclusivity bits of scheduler.md 5.3.
 */
#define COMPUTE_FLAG_PREVENT_ALL_OVERLAP (1u << 2)
/** Offset of ``flags`` in ``rogue_fwif_cmd_frag``. */
#define CMD_FRAG_FLAGS          0x1D0

/** The running 3D task asked to keep compute out (``PREVENT_CDM_OVERLAP``). */
static bool frag_prevents_cdm;

/**
 * Kick admission test (``scheduler.md`` section 5).
 *
 * - Serialised mode (``DISABLE_DM_OVERLAP``): no other data master may run,
 *   except a geometry held by an out-of-memory (SPM).
 * - Overlapped mode: on one core every data master shares the core, so a
 *   task waits while another data master runs a context of strictly higher
 *   priority; a 3D task with ``PREVENT_CDM_OVERLAP`` keeps compute out, and
 *   a compute task with ``PREVENT_ALL_OVERLAP`` runs alone.
 *
 * Not implemented: the core partitioning of several cores and the global
 * parameter-buffer check of geometry (one core, one buffer on the K3).
 *
 * Args:
 *     dm: The data master the task needs (its own is idle).
 *     ctx: The task's context.
 *     cmd_id: The command type.
 *     payload: The command.
 *
 * Returns:
 *     ``false`` to keep the task queued for now.
 */
bool bvnc_kick_admit(uint32_t dm, const struct fwcommoncontext *ctx, uint32_t cmd_id,
		     const void *payload)
{
	bool others = false;

	for (uint32_t d = 0; d < DM_MAX; d++) {
		const struct fwcommoncontext *run;

		if (d == dm || !dms[d].busy)
			continue;
		if (d == DM_GEOM && spm_active())
			continue;               /* held by an out-of-memory: does not block */
		others = true;
		if (g.config_flags & INICFG_DISABLE_DM_OVERLAP_BIT)
			return false;
		run = fwptr(dms[d].ctx);
		if (run && (int32_t)ctx->priority < (int32_t)run->priority)
			return false;
	}
	if (dm == DM_CDM) {
		const struct cmd_compute *c = payload;

		if (frag_prevents_cdm && dms[DM_FRAG].busy)
			return false;
		if ((c->flags & COMPUTE_FLAG_PREVENT_ALL_OVERLAP) && others)
			return false;
	}
	if (dm == DM_FRAG)
		frag_prevents_cdm = (cmd_id == CCB_CMD_FRAG || cmd_id == CCB_CMD_FRAG_PR) &&
				    (hw_rd32(payload, CMD_FRAG_FLAGS) & FRAG_FLAG_PREVENT_CDM_OVERLAP);
	return true;
}

/**
 * ``USC_TRIGGER`` (event bit 15, ``observed-sequences.md`` section 4): clear
 * it and interrupt the host (:c:func:`notify_host` increments the
 * interrupt counter and writes ``CR[0x08A8] = 1``). ``GPIO_REQ`` (bit 12)
 * is left alone: its handler is not specified.
 *
 * Args:
 *     ev: The ``CR_EVENT_STATUS`` bits that were set.
 */
void bvnc_gp_events(uint32_t ev)
{
	if (!(ev & EV_USC_TRIGGER))
		return;
	bcast_write32(CR_EVENT_CLEAR, EV_USC_TRIGGER);
	notify_host();
}

/**
 * ``POW_OFF`` hardware steps (``power-management.md`` section 3, steps 2-3):
 * power the dusts down, flush the SLC and wait for it to go idle.
 */
void bvnc_pow_off(void)
{
	(void)dust_power(false);
	bcast_write32(CR_SLC_CTRL_FLUSH_INVAL, SLC_FLUSH_INVAL_ALL);
	cr_poll32(CR_SLC_STATUS0, SLC_STATUS_FLUSH_PENDING, 0, 10000);
	if (!cr_poll32(CR_SLC_IDLE, 0xFF, 0xFF, 10000))
		TRACE(SFID_DBG_2, 0xE0653898u);
}

/**
 * Per-job cache flush on completion, before the command is retired.
 *
 * Follows ``data-masters.md`` section 4.1: front end, USC, PDS and TPU
 * flushes, the 3D-only internal caches (``0x1470``/``0x1478``/``0x1480``),
 * the MCU fence for the data master, the wrapper barrier, then an SLC flush. Data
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
	for (uint32_t c = 0; c < num_cores(); c++) {         /* step 2: per core */
		cr_write32(c * CR_CORE_BANK_STRIDE + CR_FLUSH_USC, v[i].usc);
		cr_poll32(c * CR_CORE_BANK_STRIDE + CR_FLUSH_USC, v[i].usc, 0, 10000);
	}
	bcast_write32(CR_FLUSH_PDS, v[i].pds);
	cr_poll32(CR_FLUSH_PDS, 1, 0, 10000);
	bcast_write32(CR_FLUSH_TPU, v[i].tpu);
	cr_poll32(CR_FLUSH_TPU, 1, 0, 10000);
	if (frag) {
		bcast_write32(CR_FLUSH_1480, 1);
		bcast_write32(CR_FLUSH_1470, 1);
		bcast_write32(CR_FLUSH_1478, 1);
		cr_poll32(CR_FLUSH_1470, 1, 0, 10000);
		cr_poll32(CR_FLUSH_1478, 1, 0, 10000);
	}
	bcast_write32(CR_FLUSH_1488, 1);
	bcast_write64(CR_MCU_FENCE, (uint64_t)v[i].mcu_dm << 32);
	bcast_write32(CR_FLUSH_1720, v[i].f1720);
	cr_poll32(CR_FLUSH_1728, 1, 0, 10000);
	write_barrier();          /* every data master (data-masters.md 4.1 step 14) */
	bcast_write32(CR_SLC_CTRL_FLUSH_INVAL, v[i].slc);
	for (uint32_t c = 0; c < num_cores(); c++)           /* step 16: per core */
		cr_poll32(c * CR_CORE_BANK_STRIDE + CR_SLC_STATUS0, SLC_STATUS_FLUSH_PENDING, 0, 10000);
}

/**
 * Start a TQ_3D: ``0x0F00 = 1``, then ``ISP_RENDER``
 * (``kick-compute-and-3d.md`` section 3.1 step 13).
 *
 * Args:
 *     isp_render: The ``ISP_RENDER`` value (without the resume bit).
 */
void bvnc_tq_launch(uint32_t isp_render)
{
	bcast_write32(CR_PIXEL_LAUNCH, 1);
	bcast_write32(CR_ISP_RENDER, isp_render);       /* last write */
}

/**
 * ``MULTICORE_COMPUTE_CTRL_COMMON`` (``kick-compute-and-3d.md`` section
 * 1.1.1): ``(execute_count << 8) | core_mask`` when the command may use
 * several cores and there are several, ``1`` otherwise.
 *
 * Args:
 *     cmd: The compute command.
 */
void bvnc_cdm_multicore_ctrl(const struct cmd_compute *cmd)
{
	uint32_t n = cr_read32(CR_MULTICORE_SYSTEM);

	if (!(cmd->flags & COMPUTE_FLAG_SINGLE_CORE) && n > 1 && n <= CR_MAX_CORE_BANKS)
		bcast_write32(CR_MULTICORE_COMPUTE_CTRL, (cmd->execute_count << 8) | ((1u << n) - 1));
	else
		bcast_write32(CR_MULTICORE_COMPUTE_CTRL, 1);
}

/**
 * With a Z/S store enabled (``ISP_ZLSCTL`` bit 2), wait for ``ISP_ZLS_END``
 * and clear it (``kick-compute-and-3d.md`` section 2.2 step 3). The
 * interrupt task clears every event it sees, so an ``ISP_ZLS_END`` that
 * came with the end of render is taken from ``ev``.
 *
 * Args:
 *     ev: The ``CR_EVENT_STATUS`` bits the interrupt task saw.
 */
void bvnc_frag_end_sync(uint32_t ev)
{
	if ((ev & EV_ISP_ZLS_END) || !(cr_read32(CR_ISP_ZLSCTL) & ZLSCTL_STORE_EN))
		return;
	if (!cr_poll32(CR_EVENT_STATUS, EV_ISP_ZLS_END, EV_ISP_ZLS_END, 10000))
		TRACE(SFID_DBG_2, 0xE0644000u);
	cr_write32(CR_EVENT_CLEAR, EV_ISP_ZLS_END);
}

/**
 * Nothing beyond the shared PM steps: ``0x0258`` is not used
 * (``kick-geometry-ta.md`` section 3.1, correction of 2026-11-28).
 */
void bvnc_geom_first_kick_pm(void)
{
}

/* data-masters.md §3 step 3: the bank is written through BCAST. */
void bvnc_bif_cat_base(uint32_t slot, uint64_t pc)
{
	bcast_write64(CR_BIF_CAT_BASE0 + 8 * slot, pc);
}

/*
 * data-masters.md §2: BIF_CAT_BASE_INDEX is replicated per core; GEOM is
 * written on the active core (core 0), FRAG and CDM on every core.
 */
void bvnc_bif_cat_index(uint32_t dm, uint32_t shift, uint32_t slot)
{
	uint32_t n = dm == DM_GEOM ? 1 : num_cores();

	for (uint32_t i = 0; i < n; i++) {
		uint32_t off = i * CR_CORE_BANK_STRIDE + CR_BIF_CAT_BASE_INDEX;
		uint32_t lo = cr_read32(off);

		cr_write32(off, (lo & ~(7u << shift)) | (slot << shift));
	}
}
