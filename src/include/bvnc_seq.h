/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Per-BVNC hardware sequences.
 *
 * The steps whose order or structure differs between GPU cores. Each BVNC
 * implements every function in ``src/bvnc/<bvnc>/seq.c``, from its own
 * ``docsClean`` specification only; the shared code calls them. A BVNC
 * that lacks one does not link, so no GPU inherits another's sequence.
 *
 * Differences that are a plain hardware feature of the device information
 * (``BVNC_FEAT_*``) stay as ``#ifdef`` in the shared code; data that only
 * changes values stays in ``bvnc.h``.
 */
/**/
#pragma once
#include "fw.h"

/**
 * Initialise the GPU units after the dusts are powered (``boot-gpu-init.md``).
 *
 * Args:
 *     si: The host's ``sysinit``.
 *
 * Returns:
 *     ``true`` when every handshake completed.
 */
bool bvnc_units_init(struct sysinit *si);

/**
 * The reset part of a hardware recovery: quiesce the bus, soft-reset the GPU
 * units (keeping the MIPS core and its wrapper alive), re-initialise them,
 * and flush the SLC.
 *
 * Returns:
 *     ``false`` when the GPU could not be reset; the caller then asks the
 *     host for a full GPU restart.
 */
bool bvnc_hwr_reset(void);

/**
 * Apply the host's register-override list (``sysinit.reg_cfg_fw_addr``)
 * after the unit initialisation, when the GPU's specification has one.
 */
void bvnc_reg_cfg_apply(void);

/**
 * The cache operations of a KCCB ``MMUCACHE`` command.
 *
 * Args:
 *     bif_bits: ``CR_BIF_CTRL_INVAL`` bits to invalidate (PT, PD, PC, TLB).
 *     pm_tlb: Also invalidate the PM TLB.
 *
 * Returns:
 *     ``false`` when a poll timed out.
 */
bool bvnc_mmu_cache_inval(uint32_t bif_bits, bool pm_tlb);

/**
 * Kick admission test: may this task start now, beside the tasks the other
 * data masters run?
 *
 * Args:
 *     dm: The data master the task needs (its own is idle).
 *     ctx: The task's context.
 *     cmd_id: The command type (``CCB_CMD_*``, without the task bit).
 *     payload: The command.
 *
 * Returns:
 *     ``false`` to keep the task queued for now.
 */
bool bvnc_kick_admit(uint32_t dm, const struct fwcommoncontext *ctx, uint32_t cmd_id,
		     const void *payload);

/**
 * Handle the DM0 (general-purpose) events other than the MMU page fault.
 *
 * Args:
 *     ev: The ``CR_EVENT_STATUS`` bits that were set.
 */
void bvnc_gp_events(uint32_t ev);

/** The hardware steps of a ``POW_OFF`` request, before the state is published. */
void bvnc_pow_off(void);

/**
 * Per-job cache flush on completion, before the command is retired.
 *
 * Args:
 *     dm: The data master that finished.
 */
void bvnc_dm_cache_flush(uint32_t dm);

/**
 * Start a TQ_3D transfer: the last register writes of the kick.
 *
 * Args:
 *     isp_render: The ``ISP_RENDER`` value of the command.
 */
void bvnc_tq_launch(uint32_t isp_render);

/**
 * Set the multicore compute control of a compute kick.
 *
 * Args:
 *     cmd: The compute command.
 */
void bvnc_cdm_multicore_ctrl(const struct cmd_compute *cmd);

/**
 * Synchronise with the end of a render before it finishes (after
 * ``PIXELBE_END_RENDER``, before the render-target-array step and the
 * flush).
 *
 * Args:
 *     ev: The ``CR_EVENT_STATUS`` bits the interrupt task saw (and cleared).
 */
void bvnc_frag_end_sync(uint32_t ev);

/** PM steps of the first geometry kick of an HWRTData. */
void bvnc_geom_first_kick_pm(void);

/**
 * Write a BIF page-catalogue bank (``BIF_CAT_BASEn``) on every core that uses it.
 *
 * Args:
 *     slot: The bank, 1..7.
 *     pc: The page catalogue's physical address.
 */
void bvnc_bif_cat_base(uint32_t slot, uint64_t pc);

/**
 * Read-modify-write a field of ``BIF_CAT_BASE_INDEX`` (low word) on the cores
 * the data master runs on.
 *
 * Args:
 *     dm: The data master.
 *     shift: The field's first bit (3-bit field).
 *     slot: The bank, 1..7.
 */
void bvnc_bif_cat_index(uint32_t dm, uint32_t shift, uint32_t slot);
