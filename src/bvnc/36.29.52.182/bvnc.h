/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Per-BVNC configuration: PowerVR BXE-2-32 on the SpacemiT K1 (BVNC
 * ``36.29.52.182``).
 *
 * Everything that depends on the GPU core lives here, and nowhere else:
 *
 * - the BVNC and the ``.fw`` file name;
 * - the container's device information (``BVNC_FEAT_*``, ``BVNC_QUIRKS``,
 *   ``BVNC_ERNS``), which ``tools/mkfw.py`` reads from this file;
 * - the hardware values the firmware code uses.
 *
 * Source of every value: this GPU's ``docsClean`` (the experiment or question
 * is named where one settled it). There are no defaults: a value missing from
 * another BVNC's header is a build error, never a value inherited from this
 * GPU ("never guess constants from another Rogue GPU").
 *
 * Selected by ``make BVNC=36.29.52.182`` (the default), which passes
 * ``BVNC_HEADER``; ``fw.h`` includes it.
 */
#ifndef BVNC_36_29_52_182_H
#define BVNC_36_29_52_182_H

/* ------------------------------------------------------------ identity */
#define BVNC_B          36
#define BVNC_V          29
#define BVNC_N          52
#define BVNC_C          182

/* ------------------------------------------- container device information */
/*
 * memory-model.md "Device information block" (answer to Q2). Read by
 * tools/mkfw.py: every BVNC_FEAT_<NAME> is one feature of
 * pvr_rogue_fwif_dev_info.h, with its value (1 for a boolean feature); a
 * feature not listed is absent.
 */
/** Hardware quirks (BRNs) declared to the host, space-separated. */
#define BVNC_QUIRKS     "63553"
/** Enhancements (ERNs) declared to the host. */
#define BVNC_ERNS       "35421 38748 42290 42606 47025 57596"

/* value features */
#define BVNC_FEAT_CDM_CONTROL_STREAM_FORMAT          1
#define BVNC_FEAT_COMMON_STORE_SIZE_IN_DWORDS        13312
#define BVNC_FEAT_FBCDC                              50
#define BVNC_FEAT_FBCDC_ALGORITHM                    50
#define BVNC_FEAT_FBCDC_ARCHITECTURE                 7
/** Also the firmware's cap on ``ISP_TILES_IN_FLIGHT`` (0x0FD8) in 3D and transfer kicks. */
#define BVNC_FEAT_ISP_MAX_TILES_IN_FLIGHT            2
#define BVNC_FEAT_ISP_SAMPLES_PER_PIXEL              1
#define BVNC_FEAT_LAYOUT_MARS                        1
#define BVNC_FEAT_MAX_PARTITIONS                     8
#define BVNC_FEAT_NUM_CLUSTERS                       1
#define BVNC_FEAT_NUM_ISP_IPP_PIPES                  2
#define BVNC_FEAT_NUM_OSIDS                          8
#define BVNC_FEAT_NUM_RASTER_PIPES                   1
#define BVNC_FEAT_PHYS_BUS_WIDTH                     36
#define BVNC_FEAT_SIMPLE_PARAMETER_FORMAT_VERSION    2
#define BVNC_FEAT_SLC_BANKS                          1
#define BVNC_FEAT_SLC_CACHE_LINE_SIZE_BITS           512
#define BVNC_FEAT_SLC_SIZE_IN_KILOBYTES              16
#define BVNC_FEAT_TILE_SIZE_X                        16
#define BVNC_FEAT_TILE_SIZE_Y                        16
#define BVNC_FEAT_USC_MIN_OUTPUT_REGISTERS_PER_PIX   2
#define BVNC_FEAT_VIRTUAL_ADDRESS_SPACE_BITS         40
#define BVNC_FEAT_XE_ARCHITECTURE                    1
#define BVNC_FEAT_XPU_MAX_REGBANKS_ADDR_WIDTH        19
#define BVNC_FEAT_XPU_MAX_SLAVES                     3
#define BVNC_FEAT_XPU_REGISTER_BROADCAST             1
/* boolean features */
#define BVNC_FEAT_AXI_ACELITE                        1
#define BVNC_FEAT_COMPUTE                            1
#define BVNC_FEAT_COMPUTE_OVERLAP                    1
#define BVNC_FEAT_COREID_PER_OS                      1
#define BVNC_FEAT_GPU_MULTICORE_SUPPORT              1
#define BVNC_FEAT_GPU_VIRTUALISATION                 1
#define BVNC_FEAT_GS_RTA_SUPPORT                     1
#define BVNC_FEAT_IRQ_PER_OS                         1
#define BVNC_FEAT_MIPS                               1
#define BVNC_FEAT_PBE2_IN_XE                         1
#define BVNC_FEAT_PBVNC_COREID_REG                   1
#define BVNC_FEAT_PERFBUS                            1
#define BVNC_FEAT_ROGUEXE                            1
#define BVNC_FEAT_SIMPLE_INTERNAL_PARAMETER_FORMAT   1
#define BVNC_FEAT_SIMPLE_INTERNAL_PARAMETER_FORMAT_V2 1
#define BVNC_FEAT_SLC_SIZE_CONFIGURABLE              1
#define BVNC_FEAT_SOC_TIMER                          1
#define BVNC_FEAT_SYS_BUS_SECURE_RESET               1   /* required: E001 */
#define BVNC_FEAT_XE_MEMORY_HIERARCHY                1
#define BVNC_FEAT_XE_TPU2                            1

/* ------------------------------------------------- unit initialisation */
/**
 * boot-gpu-init.md section A, step 3: the SLC bypass bits set for a 16 KiB
 * SLC (<= 32 KiB), ORed into SLC_CTRL_BYPASS (0x3828) and its upper word.
 */
#define BVNC_SLC_BYPASS_LO_SET   0x01000000u
/** Bit ORed into the upper word of SLC_CTRL_BYPASS (0x382C). */
#define BVNC_SLC_BYPASS_HI_SET   0x2000u

/**
 * boot-gpu-init.md section A, step 6: unit defaults before the init-done
 * polls, as { register, value } (broadcast writes, in this order).
 * 0x4050: USC over-allocation of temporaries (no breakpoint over-allocation),
 * 0x06D8: USC over-allocation of shared registers.
 */
#define BVNC_UNIT_DEFAULTS_1 \
	{ 0x18C0, 0x007FC000 }, { 0x18C8, 0x007FC000 }, \
	{ 0x18D0, 0x007FC000 }, { 0x18E0, 0x007FC000 }, \
	{ 0x0600, 0x403F3F00 }, { 0x0604, 0x00800000 }, \
	{ 0x4050, 0x2000 }, \
	{ 0x06D8, 0 }, \
	{ 0x0720, 0x0000000F }, \
	{ 0x0640, 0x9 }, { 0x0698, 0xB }, { 0x0630, 1 }, { 0x0658, 0xB }, \
	{ 0x06C0, 0xD }, { 0x0648, 1 }, { 0x0608, 1 }

/** boot-gpu-init.md step 8: unit defaults after the init-done polls. */
#define BVNC_UNIT_DEFAULTS_2 \
	{ 0x18E8, 0xF }, { 0x18F0, 0xF }, { 0x18F8, 0xF }, { 0x1900, 0xF }, \
	{ 0x1498, 1 }, { 0x0700, 1 }, \
	{ 0x0358, 5 }, \
	{ 0x20F8, 1 }, { 0x2010, 0 }, { 0x2100, 0 }, \
	{ 0x13F8, 7 }

/** boot-gpu-init.md step 9: TPU / PBE / ISP / TE defaults, after the TPU filter mode (Q25, E042). */
#define BVNC_UNIT_DEFAULTS_3 \
	{ 0x1780, 0x21 }, \
	{ 0x0C90, 0x3089705F }, { 0x0C94, 0x3089705F }, \
	{ 0x1500, 0x80 }, \
	{ 0x1710, 0x90000000 }, { 0x1714, 0 }, \
	{ 0x0C78, 0x88 }, \
	{ 0x0708, 1 }, \
	{ 0x0FA0, 0x88 }, \
	{ 0x06B0, 0 }, { 0x0470, 0 }, { 0x0240, 0 }, \
	{ 0x0244, 0x80 }, \
	{ 0x1788, 0x20 }, { 0x178C, 0x20 }

/** boot-gpu-init.md step 9: first of a block of 32-bit registers cleared to 0. */
#define BVNC_UNIT_ZERO_BASE      0x15A0
/** Number of registers in that block. */
#define BVNC_UNIT_ZERO_COUNT     16

/**
 * Detect a lockup from the lack of progress (hardware-recovery.md
 * "Progress check", Q45).
 * ``EXP="-DBVNC_PROGRESS_CHECK=<0 or 1>"`` overrides it.
 */
#ifndef BVNC_PROGRESS_CHECK
#define BVNC_PROGRESS_CHECK             1
#endif

/**
 * After a warm boot, run the commands that the contexts still have, without
 * a new kick from the host (power-management.md "Contexts with work left").
 * ``EXP="-DBVNC_KEEP_CTX=<0 or 1>"`` overrides it.
 */
#ifndef BVNC_KEEP_CTX
#define BVNC_KEEP_CTX                   1
#endif

/**
 * How long a KCCB ``MMUCACHE`` waits for the running tasks before it
 * invalidates the MMU caches, in microseconds (0: does not wait).
 * This GPU never showed the fault that needs it (E004 of the BXM-4-64).
 * ``EXP="-DBVNC_MMU_INVAL_WAIT_US=<n>"`` overrides it.
 */
#ifndef BVNC_MMU_INVAL_WAIT_US
#define BVNC_MMU_INVAL_WAIT_US          0
#endif

/*
 * MIPS TLB layout, used by boot.S and vectors.S (this directory). The four
 * fixed entries, then the XPU broadcast bank in entry TLB_NUM_WIRED, so
 * Wired = TLB_NUM_WIRED + 1.
 */
/** Wired TLB entry: page-table pages 0 and 1. */
#define TLB_WIRED_PT0       0
/** Wired TLB entry: page-table pages 2 and 3. */
#define TLB_WIRED_PT1       1
/** Wired TLB entry: register bank. */
#define TLB_WIRED_REGS      2
/** Wired TLB entry: stack. */
#define TLB_WIRED_STACK     3
/** Number of fixed wired entries; the broadcast bank takes the next one. */
#define TLB_NUM_WIRED       4
/** TLB size. */
#define TLB_NUM_ENTRIES     16

#endif
