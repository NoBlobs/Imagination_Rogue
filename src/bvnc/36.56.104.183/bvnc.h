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
 * Status: the device information and the kick constants are complete; the
 * sequences that differ from other GPUs are in ``seq.c`` (this directory).
 * It builds; nothing has run on a K3 yet. The points the
 * specification leaves open are listed at the end.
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
 *
 * The order matters: 0x0630 = 1 must come after 0x0720 (E002). In the
 * specification's order (by address) most renders and transfers lose tiles
 * and lock up (docs/logRefs/36.56.104.183/E001).
 */
#define BVNC_INIT_PRE_POLL \
	{ 0x0600, 0x94939300 }, { 0x0604, 0x00800000 }, { 0x0608, 0x01 }, \
	{ 0x0640, 0x07 }, { 0x0648, 0x01 }, { 0x0658, 0x1B }, \
	{ 0x0698, 0x09 }, { 0x06C0, 0x1D }, { 0x0720, 0x15 }, \
	{ 0x18C0, 0x007FC000 }, { 0x18C8, 0x007FC000 }, \
	{ 0x18D0, 0x007FC000 }, { 0x18E0, 0x007FC000 }, \
	{ 0x0630, 0x01 }

/**
 * Sections 4.1 to 4.3, after the init-done polls, in the specification's
 * order ({ register, operation, value }, broadcast writes): INIT_SET writes
 * the value, INIT_OR ORs it into the current value (0x17B8 TPU enable,
 * 0x1850 per-DM TPU control, 0x1858 CDM TPU control). The operation names
 * are defined in seq.c.
 */
#define BVNC_INIT_POST_POLL \
	/* 4.1 BIF, PM, sidekick */ \
	{ 0x13F8, INIT_SET, 0x7 }, { 0x0358, INIT_SET, 0x5 }, { 0x0244, INIT_SET, 0x80 }, \
	{ 0x0240, INIT_SET, 0x0 }, { 0x20F8, INIT_SET, 0x1 }, { 0x2010, INIT_SET, 0x0 }, \
	{ 0x2100, INIT_SET, 0x0 }, \
	/* 4.2 PDS, VDM/CDM, TE/PPP, ISP, PBE */ \
	{ 0x0700, INIT_SET, 0x1 }, { 0x0708, INIT_SET, 0x1 }, { 0x06B0, INIT_SET, 0x0 }, \
	{ 0x0470, INIT_SET, 0x0 }, { 0x1498, INIT_SET, 0x1 }, { 0x0C78, INIT_SET, 0x88 }, \
	{ 0x0C90, INIT_SET, 0x3089705F }, { 0x0C94, INIT_SET, 0x3089705F }, { 0x0FA0, INIT_SET, 0x88 }, \
	{ 0x1500, INIT_SET, 0x80 }, \
	/* 4.2 PBE / MRT state table 0x15A0..0x15DC cleared */ \
	{ 0x15A0, INIT_SET, 0x0 }, { 0x15A4, INIT_SET, 0x0 }, { 0x15A8, INIT_SET, 0x0 }, \
	{ 0x15AC, INIT_SET, 0x0 }, { 0x15B0, INIT_SET, 0x0 }, { 0x15B4, INIT_SET, 0x0 }, \
	{ 0x15B8, INIT_SET, 0x0 }, { 0x15BC, INIT_SET, 0x0 }, { 0x15C0, INIT_SET, 0x0 }, \
	{ 0x15C4, INIT_SET, 0x0 }, { 0x15C8, INIT_SET, 0x0 }, { 0x15CC, INIT_SET, 0x0 }, \
	{ 0x15D0, INIT_SET, 0x0 }, { 0x15D4, INIT_SET, 0x0 }, { 0x15D8, INIT_SET, 0x0 }, \
	{ 0x15DC, INIT_SET, 0x0 }, \
	/* 4.3 TPU / MCU (XE_TPU2, TPU_DM_GLOBAL_REGISTERS) */ \
	{ 0x1710, INIT_SET, 0x90000000 }, { 0x1714, INIT_SET, 0x0 }, { 0x1780, INIT_SET, 0x21 }, \
	{ 0x1788, INIT_SET, 0x20 }, { 0x178C, INIT_SET, 0x20 }, { 0x17B8, INIT_OR, 0x2 }, \
	{ 0x17C8, INIT_SET, 0x4 }, { 0x17D0, INIT_SET, 0x4 }, { 0x1800, INIT_SET, 0x20 }, \
	{ 0x1810, INIT_SET, 0x20 }, { 0x1850, INIT_OR, 0x2 }, { 0x1858, INIT_OR, 0x2 }, \
	{ 0x1870, INIT_SET, 0x20 }, { 0x1874, INIT_SET, 0x20 }, { 0x1878, INIT_SET, 0x20 }, \
	{ 0x187C, INIT_SET, 0x20 }, { 0x18E8, INIT_SET, 0xF }, { 0x18F0, INIT_SET, 0xF }, \
	{ 0x18F8, INIT_SET, 0xF }, { 0x1900, INIT_SET, 0xF }

/**
 * power-management.md section 2.1: unit bits [10 + i] of the power request
 * (0x0038), ((1 << n_units) - 1) << 10. The specification does not give
 * n_units (open point 6), so no unit bit is set: the request carries only
 * DIR, ALL (0x200) and the dust bits. To be replaced by the real mask.
 */
#define BVNC_POWER_UNITS_MASK           0u

/**
 * Detect a lockup from the lack of progress (off: the registers
 * and the budget are those of the BXE-2-32 (Q45), not tried on this GPU).
 * ``EXP="-DBVNC_PROGRESS_CHECK=<0 or 1>"`` overrides it.
 */
#ifndef BVNC_PROGRESS_CHECK
#define BVNC_PROGRESS_CHECK             0
#endif

/**
 * After a warm boot, run the commands that the contexts still have, without
 * a new kick from the host. Off: Q55 was answered for the BXE-2-32, and this
 * was not tried on this GPU.
 * ``EXP="-DBVNC_KEEP_CTX=<0 or 1>"`` overrides it.
 */
#ifndef BVNC_KEEP_CTX
#define BVNC_KEEP_CTX                   0
#endif

/**
 * How long a KCCB ``MMUCACHE`` waits for the running tasks before it
 * invalidates the MMU caches, in microseconds (0: does not wait).
 * A workaround until Q48 is answered (E004): not in the specification.
 * ``EXP="-DBVNC_MMU_INVAL_WAIT_US=<n>"`` overrides it.
 */
#ifndef BVNC_MMU_INVAL_WAIT_US
#define BVNC_MMU_INVAL_WAIT_US          100000
#endif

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
 * Open points (3 to 8 are asked in docs/questions.md, Q46; nothing is assumed):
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
 * 6. power-management.md section 2.1/2.3: the power request (0x0038) is
 *    DIR | 0x200 | units << 10 | dusts << 24; the number of units (n_units)
 *    is not given. dust_power() in seq.c implements the whole section 2.3
 *    sequence with BVNC_POWER_UNITS_MASK = 0 (no unit bit) until it is.
 * 7. HWR soft reset: hardware-recovery.md step 9 asserts the standard value
 *    and ORs the extra bits; power-management.md section 2.2 says the HWR
 *    path only ORs the extra bits into the current value. The first is
 *    implemented (bvnc_hwr_soft_reset in seq.c).
 * 8. kick-compute-and-3d.md section 2.1.1 c) names 0x0F48 "isp_zload_base",
 *    where section 2.1 step 20 and partial-render-spm.md give ISP_ZLSCTL;
 *    the code follows the latter.
 */

#endif
