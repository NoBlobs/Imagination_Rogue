/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Per-BVNC configuration: PowerVR BXM-4-64 MC1 on the SpacemiT K3 (BVNC
 * ``36.56.104.183``).
 *
 * Every value comes from this GPU's own specification,
 * ``docsClean/BXM-4-64/`` (commit ``171f800``); none is taken from the
 * BXE-2-32 header ("never guess constants from another Rogue GPU",
 * ``clean-room-process.md``). The file and section are named with each
 * group.
 *
 * Status: the device information and the kick constants are complete. The
 * unit-initialisation sequence is recorded as the specification gives it,
 * but ``gpu_init.c`` only implements the BXE-2-32 sequence, so a build for
 * this BVNC stops with an error naming what is missing (``BVNC_NEEDS_*``).
 * The points the specification leaves open are listed at the end.
 */
#ifndef BVNC_36_56_104_183_H
#define BVNC_36_56_104_183_H

/* ------------------------------------------------------------ identity */
/* overview.md section 1: ROGUE_CR_CORE_ID__PBVNC 0x00240038006800B7 */
#define BVNC_B          36
#define BVNC_V          56
#define BVNC_N          104
#define BVNC_C          183

/* ------------------------------------------- container device information */
/*
 * memory-model.md section 7 "device_info Block", overview.md section 1.
 * Read by tools/mkfw.py: every BVNC_FEAT_<NAME> is one feature of
 * pvr_rogue_fwif_dev_info.h with its value (1 for a boolean feature); a
 * feature not listed is absent.
 */
/** Hardware quirks (BRNs) declared to the host (memory-model.md section 7). */
#define BVNC_QUIRKS     "44079 63553"
/** Enhancements (ERNs) declared to the host. */
#define BVNC_ERNS       "35421 38748 42290 42606 47025 57596"

/* value features (memory-model.md section 7, "29 parameters") */
#define BVNC_FEAT_CDM_CONTROL_STREAM_FORMAT          1
#define BVNC_FEAT_COMMON_STORE_SIZE_IN_DWORDS        19456
#define BVNC_FEAT_FBCDC                              50
#define BVNC_FEAT_FBCDC_ALGORITHM                    50
#define BVNC_FEAT_FBCDC_ARCHITECTURE                 7
#define BVNC_FEAT_FBC_MAX_DEFAULT_DESCRIPTORS        0
#define BVNC_FEAT_FBC_MAX_LARGE_DESCRIPTORS          0
/** Also the firmware's cap on ``ISP_TILES_IN_FLIGHT`` (0x0FD8): 6 (README "cap in 0x0FD8 = 6"). */
#define BVNC_FEAT_ISP_MAX_TILES_IN_FLIGHT            6
#define BVNC_FEAT_ISP_SAMPLES_PER_PIXEL              1
#define BVNC_FEAT_LAYOUT_MARS                        1
#define BVNC_FEAT_MAX_PARTITIONS                     12
#define BVNC_FEAT_NUM_CLUSTERS                       1
#define BVNC_FEAT_NUM_ISP_IPP_PIPES                  6
#define BVNC_FEAT_NUM_OSIDS                          8
#define BVNC_FEAT_NUM_RASTER_PIPES                   1
#define BVNC_FEAT_PHYS_BUS_WIDTH                     36
#define BVNC_FEAT_SIMPLE_PARAMETER_FORMAT_VERSION    2
#define BVNC_FEAT_SLC_BANKS                          1
#define BVNC_FEAT_SLC_CACHE_LINE_SIZE_BITS           512
/* 16 with SLC_SIZE_CONFIGURABLE: the real size (128 KiB) is read from 0x3970 */
#define BVNC_FEAT_SLC_SIZE_IN_KILOBYTES              16
#define BVNC_FEAT_TILE_SIZE_X                        16
#define BVNC_FEAT_TILE_SIZE_Y                        16
#define BVNC_FEAT_USC_MIN_OUTPUT_REGISTERS_PER_PIX   2
#define BVNC_FEAT_VIRTUAL_ADDRESS_SPACE_BITS         40
#define BVNC_FEAT_XE_ARCHITECTURE                    1
#define BVNC_FEAT_XPU_MAX_REGBANKS_ADDR_WIDTH        19
#define BVNC_FEAT_XPU_MAX_SLAVES                     3
#define BVNC_FEAT_XPU_REGISTER_BROADCAST             1
/* boolean features (overview.md section 1: identity table, present features, ERNs) */
#define BVNC_FEAT_AXI_ACELITE                        1
#define BVNC_FEAT_COMPUTE                            1
#define BVNC_FEAT_COMPUTE_OVERLAP                    1
#define BVNC_FEAT_COREID_PER_OS                      1
#define BVNC_FEAT_GPU_MULTICORE_SUPPORT              1
#define BVNC_FEAT_GS_RTA_SUPPORT                     1
#define BVNC_FEAT_IRQ_PER_OS                         1
#define BVNC_FEAT_MIPS                               1
#define BVNC_FEAT_PBE2_IN_XE                         1
#define BVNC_FEAT_PBVNC_COREID_REG                   1
#define BVNC_FEAT_PERFBUS                            1
#define BVNC_FEAT_ROGUEXE                            1   /* "BXM-4-64 MC1 (Rogue XE)" */
#define BVNC_FEAT_SLC_SIZE_CONFIGURABLE              1
#define BVNC_FEAT_SOC_TIMER                          1
#define BVNC_FEAT_SYS_BUS_SECURE_RESET               1
#define BVNC_FEAT_TPU_CEM_DATAMASTER_GLOBAL_REGISTERS 1
#define BVNC_FEAT_TPU_DM_GLOBAL_REGISTERS            1
#define BVNC_FEAT_XE_MEMORY_HIERARCHY                1
#define BVNC_FEAT_XE_TPU2                            1
/* absent (overview.md): TLA, FASTRENDER_DM (no DM1), RAY, CDM_USER_MODE_QUEUE */

/* ------------------------------------------------- unit initialisation */
/*
 * boot-gpu-init.md. Kept in the specification's own structure: the
 * sequence differs from the BXE-2-32 one in order and in kind (RMW writes,
 * a size-dependent SLC setup, extra steps), not only in values.
 */

/** Steps gpu_init.c must implement for this GPU before it can build (see the #error there). */
#define BVNC_NEEDS_INIT_MMU_INVAL       1   /* section 2.2: BCAST[0x12A0] = 0x1C, poll 0 */
#define BVNC_NEEDS_SLC_SIZE_DETECT      1   /* section 2.3: CR[0x3970] -> SLC bypass */
#define BVNC_NEEDS_UNIT_SET_BITS        1   /* section 4.3: |= writes */
#define BVNC_NEEDS_MULTICORE_INDICES    1   /* section 5.1: 0xF338 / 0xF318 / 0x0890 */
#define BVNC_NEEDS_STARTED_BARRIER      1   /* section 6: 0xBFC01800 = 1, ehb, sync */

/** Section 2.2: MMU invalidation mask before the unit setup. */
#define BVNC_INIT_MMU_INVAL_MASK        0x1C

/**
 * Section 2.3: SLC bypass from the size in KiB read from CR[0x3970]:
 * <= 0x20 (or 0): set both bits; 0x21..0x7F: set the low one, clear the
 * high one; >= 0x80 (the K3, 128 KiB): clear both.
 */
#define BVNC_SLC_SIZE_REG               0x3970
#define BVNC_SLC_BYPASS_LO_BIT          0x01000000u   /* in SLC_CTRL_BYPASS (0x3828) */
#define BVNC_SLC_BYPASS_HI_BIT          0x00002000u   /* in its upper word (0x382C) */
#define BVNC_SLC_SMALL_MAX_KIB          0x20
#define BVNC_SLC_LARGE_MIN_KIB          0x80

/**
 * Section 3.2: PDS controls and initial TPU tags, before the init-done
 * polls ({ register, value }, broadcast writes).
 */
#define BVNC_INIT_PRE_POLL \
	{ 0x0600, 0x94939300 }, { 0x0604, 0x00800000 }, { 0x0608, 0x01 }, \
	{ 0x0630, 0x01 }, { 0x0640, 0x07 }, { 0x0648, 0x01 }, { 0x0658, 0x1B }, \
	{ 0x0698, 0x09 }, { 0x06C0, 0x1D }, { 0x0720, 0x15 }, \
	{ 0x18C0, 0x007FC000 }, { 0x18C8, 0x007FC000 }, \
	{ 0x18D0, 0x007FC000 }, { 0x18E0, 0x007FC000 }

/**
 * Sections 4.1 to 4.3: plain writes after the init-done polls (BIF, PM,
 * PDS, VDM/CDM, TE/PPP, ISP, PBE, TPU), in the specification's order.
 */
#define BVNC_INIT_POST_POLL \
	{ 0x13F8, 0x07 }, { 0x0358, 0x05 }, { 0x0244, 0x80 }, { 0x0240, 0x00 }, \
	{ 0x20F8, 0x01 }, { 0x2010, 0x00 }, { 0x2100, 0x00 }, \
	{ 0x0700, 0x01 }, { 0x0708, 0x01 }, { 0x06B0, 0x00 }, { 0x0470, 0x00 }, \
	{ 0x1498, 0x01 }, { 0x0C78, 0x88 }, { 0x0C90, 0x3089705F }, \
	{ 0x0C94, 0x3089705F }, { 0x0FA0, 0x88 }, { 0x1500, 0x80 }, \
	{ 0x1710, 0x90000000 }, { 0x1714, 0x00 }, { 0x1780, 0x21 }, \
	{ 0x1788, 0x20 }, { 0x178C, 0x20 }, \
	{ 0x17C8, 0x04 }, { 0x17D0, 0x04 }, { 0x1800, 0x20 }, { 0x1810, 0x20 }, \
	{ 0x1870, 0x20 }, { 0x1874, 0x20 }, { 0x1878, 0x20 }, { 0x187C, 0x20 }, \
	{ 0x18E8, 0x0F }, { 0x18F0, 0x0F }, { 0x18F8, 0x0F }, { 0x1900, 0x0F }

/**
 * Section 4.3: bits ORed into the current value ({ register, bits }):
 * TPU enable (XE_TPU2), per-DM TPU control, CDM TPU control
 * (tpu_tag_cdm_ctrl).
 */
#define BVNC_INIT_POST_POLL_SET_BITS \
	{ 0x17B8, 0x02 }, { 0x1850, 0x02 }, { 0x1858, 0x02 }

/** Section 4.2: the PBE / MRT state table cleared to 0 (16 dwords, stride 4). */
#define BVNC_UNIT_ZERO_BASE      0x15A0
/** Number of registers in that block. */
#define BVNC_UNIT_ZERO_COUNT     16

/*
 * MIPS TLB layout, used by boot.S and vectors.S (this directory):
 * execution-environment.md section 2.3 and memory-model.md section 2.2 with
 * the mainline pt_num_pages = 4. Entry 0 is one 4 MiB page pair covering
 * both the register bank and the XPU broadcast bank. The firmware private
 * data is not wired (it is demand-paged like the rest of the heap), so
 * Wired = TLB_NUM_WIRED = 4 instead of the vendor's 5.
 */
/** Wired TLB entry: register bank and broadcast bank (4 MiB pages). */
#define TLB_WIRED_REGS      0
/** Wired TLB entry: page-table pages 0 and 1. */
#define TLB_WIRED_PT0       1
/** Wired TLB entry: page-table pages 2 and 3. */
#define TLB_WIRED_PT1       2
/** Wired TLB entry: stack. */
#define TLB_WIRED_STACK     3
/** Number of wired entries (the value written to ``Wired``). */
#define TLB_NUM_WIRED       4
/** TLB size (ROGUE_MIPSFW_NUMBER_OF_TLB_ENTRIES). */
#define TLB_NUM_ENTRIES     16

/*
 * Open points (to ask the specification team; nothing is assumed):
 *
 * 1. memory-model.md lists 29 device-info parameters, including
 *    tfbc_version = 10, but the mainline feature enumeration
 *    (pvr_rogue_fwif_dev_info.h) has no TFBC entry: 28 are encoded here.
 * 2. GPU_VIRTUALISATION, SIMPLE_INTERNAL_PARAMETER_FORMAT and
 *    SIMPLE_INTERNAL_PARAMETER_FORMAT_V2 are not mentioned: present or absent?
 * 3. Section 3.1: BCAST[0x4050] = temp_overalloc | 0x2000 and BCAST[0x06D8] =
 *    shared_overalloc: where do temp_overalloc and shared_overalloc come from?
 * 4. Section 4.3 writes only BCAST[0x17B8] |= 2: is the TPU filter mode
 *    (a value written from sysinit.filter_flags) not programmed on this GPU?
 * 5. Section 3.1: BCAST[0x6000] = 0 only: no 1 -> 0 unit reset pulse?
 */

#endif
