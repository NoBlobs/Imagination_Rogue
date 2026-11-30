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
 * Soft-reset the GPU units during a hardware recovery (assert, then
 * release), keeping the MIPS core and its wrapper alive.
 */
void bvnc_hwr_soft_reset(void);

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
 */
void bvnc_frag_end_sync(void);

/** PM steps of the first geometry kick of an HWRTData. */
void bvnc_geom_first_kick_pm(void);
