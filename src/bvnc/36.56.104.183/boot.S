/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Reset entry of the BXM-4-64 (``0xBFC00000``, KSEG1, microMIPS).
 *
 * ``docsClean/BXM-4-64`` ``execution-environment.md`` sections 2.2-2.4:
 *
 * - CP0 setup with the spec's values (``Status = 0x1C00``, ``Compare``
 *   never, cacheable KSEG0 ``K0 = 3``, exception base, vectored interrupts
 *   256 bytes apart);
 * - index initialisation of the 2 KiB I-cache and D-cache;
 * - every remap entry and TLB entry cleared, then the wired entries: the
 *   register and broadcast banks (one 4 MiB page pair), the four host
 *   page-table pages and the stack, with their wrapper remap entries;
 * - D-cache invalidated, stack pointer set, jump to :c:func:`fw_entry`.
 *
 * This is also the warm-boot path: every boot re-initialises everything.
 * An NMI enters at the same vector with ``Status.NMI`` set: it writes the
 * state dump for the host (:c:func:`mips_state_dump`) and returns to the
 * interrupted code (section 2.1).
 *
 * Caches: only KSEG0 is cacheable (the exception code at ``0x9FC02000``).
 * The firmware reaches the boot-data page through its KSEG1 alias and maps
 * the heap uncached (``vectors.S``), so the C code needs no D-cache
 * maintenance; ``write_barrier()`` already drains the wrapper through
 * ``0xBFC01800`` (section 5).
 */
#include "layout.h"
#include "regs.h"
#include BVNC_HEADER

	.set	micromips
	.set	noreorder
	.set	noat

/** Boot-data offset of ``pt_log2_page_size`` (memory-model.md section 2.3). */
#define BD_PT_LOG2_PAGE_SIZE	0x30
/** Boot-data offset of ``pt_num_pages``. */
#define BD_PT_NUM_PAGES		0x34

/** I-cache and D-cache size (execution-environment.md section 1). */
#define CACHE_SIZE		0x800
/** Cache line size. */
#define CACHE_LINE		16

/** ``cache`` operation: Index Store Tag, I-cache. */
#define CACHE_INDEX_STORE_TAG_I	8
/** ``cache`` operation: Index Store Tag, D-cache. */
#define CACHE_INDEX_STORE_TAG_D	9
/** ``cache`` operation: Index Writeback Invalidate, D-cache. */
#define CACHE_INDEX_WB_INV_D	1

/** ``EntryLo`` flags of the register banks: ``XI``, uncached, D, V, G (section 2.3). */
#define ENTRYLO_REGS_FLAGS	0x40000017
/** ``EntryLo`` flags of the other wired pages: uncached, D, V, G. */
#define ENTRYLO_WIRED_FLAGS	((2 << 3) | 7)
/** ``PageMask`` of a 4 MiB page (mask field [28:13] = 0x3FF). */
#define PAGEMASK_4M		0x007FE000

/**
 * Program a MIPS wrapper address-remap entry.
 *
 * Low word (entry, input address, enable), high word (output address
 * ``phys >> 8``), then a read-back of the high word that flushes the posted
 * writes (memory-model.md section 4.5).
 *
 * Args:
 *     entry: Register holding the remap entry index.
 *     va: Register holding the input virtual address.
 *     hi: Register holding the high (output) word.
 *     tmp: Scratch register.
 *     regs: Register holding the register-bank address.
 */
	.macro	REMAP entry, va, hi, tmp, regs
	sll	\tmp, \entry, REMAP_ENTRY_SHIFT
	or	\tmp, \tmp, \va
	ori	\tmp, \tmp, REMAP_ENABLE
	sw	\tmp, CR_MIPS_ADDR_REMAP_RANGE_CONFIG(\regs)
	sw	\hi, (CR_MIPS_ADDR_REMAP_RANGE_CONFIG + 4)(\regs)
	lw	\tmp, (CR_MIPS_ADDR_REMAP_RANGE_CONFIG + 4)(\regs)	/* flush posted writes */
	.endm

/**
 * Build a remap entry's high word from a 64-bit physical address.
 *
 * Args:
 *     out: Destination register.
 *     lo32: Register holding the address's low 32 bits.
 *     hi32: Register holding the address's high 32 bits.
 *     tmp: Scratch register.
 */
	.macro	PHYS_TO_HI out, lo32, hi32, tmp
	srl	\out, \lo32, 12
	sll	\tmp, \hi32, 20
	or	\out, \out, \tmp
	sll	\out, \out, 4
	.endm

/**
 * Build a remap entry's high word from a host MIPS page-table entry.
 *
 * Args:
 *     out: Destination register.
 *     pte: Register holding the PTE.
 *     tmp: Scratch register.
 */
	.macro	PTE_TO_HI out, pte, tmp
	srl	\out, \pte, 6
	li	\tmp, 0x00FFFFFF
	and	\out, \out, \tmp
	sll	\out, \out, 4
	.endm

/**
 * Write a progress marker to the boot-stage word of the boot-data page.
 *
 * The page is reached through KSEG1, so this works before the TLB is set up.
 * Expects ``$25`` to hold the boot-data address; clobbers ``$26``.
 *
 * Args:
 *     v: The marker (``0xA0nn`` during CP0 setup, ``0xB007n`` afterwards).
 */
	.macro	MARK v
	li	$26, \v
	sw	$26, BD_BOOT_STAGE($25)
	.endm

/**
 * Apply a ``cache`` index operation to every line of a 2 KiB cache.
 *
 * Uses the KSEG0 index addresses ``0x80000000``-``0x800007F0``
 * (memory-model.md section 2.1). Clobbers ``$8`` and ``$9``.
 *
 * Args:
 *     op: The ``cache`` operation.
 */
	.macro	CACHE_ALL op
	lui	$8, 0x8000
	addiu	$9, $8, CACHE_SIZE
91:	cache	\op, 0($8)
	addiu	$8, $8, CACHE_LINE
	bne	$8, $9, 91b
	nop
	.endm

	.section .boot, "ax"
/**
 * Reset entry point, at ``0xBFC00000``.
 *
 * - CP0 in the order of execution-environment.md section 2.2: ``Status =
 *   0x1C00`` (IE, EXL, ERL and BEV clear, IM2-IM4 set), ``Cause = 0``,
 *   ``Count = 0``, ``Compare = 0xFFFFFFFF``, ``Config.K0 = 3``, ``EBase``,
 *   ``Cause.IV``, ``IntCtl.VS = 8``, ``TagLo = 0``; ``Config3.ISAOnExc``
 *   makes the exception handlers microMIPS.
 * - Index Store Tag over the I-cache and the D-cache (``TagLo = 0``: every
 *   line invalid).
 * - Checks the host's page-table geometry (4 KiB pages, four of them; the
 *   only one this file maps) and halts otherwise.
 * - Clears the 32 remap entries and the 16 TLB entries, then wires the
 *   banks, the page table (TLB entries 1 and 2, remap entries 1, 17, 2, 18)
 *   and the two stack pages (TLB entry 3, remap entries 3 and 19).
 * - Sets ``Wired`` and the next dynamic TLB slot, invalidates the D-cache,
 *   sets the stack pointer and jumps to :c:func:`fw_entry`.
 *
 * Progress is written to the boot-stage word and ``CR_DBG_STAGE``.
 */
	.globl	_reset
	.ent	_reset
_reset:
	/* section 2.1: Status.NMI (bit 19) tells an NMI from a cold reset */
	mtc0	$8, $31, 0		/* DESAVE: free one register */
	mfc0	$8, $12, 0
	srl	$8, $8, 19
	andi	$8, $8, 1
	bnez	$8, nmi_entry
	nop
	li	$25, FW_BOOT_DATA_VA
	MARK	0xA001
	/* 1. Status: IM2 | IM3 | IM4; IE, EXL, ERL, BEV clear */
	li	$26, 0x00001C00
	mtc0	$26, $12, 0
	ehb
	/* 2-4. Cause, Count, Compare */
	mtc0	$0, $13, 0
	mtc0	$0, $9, 0
	li	$26, 0xFFFFFFFF
	mtc0	$26, $11, 0

	MARK	0xA002
	/* 5. Config.K0 = 3: KSEG0 cacheable (write-back); KSEG1 stays uncached */
	mfc0	$26, $16, 0
	li	$27, ~7
	and	$26, $26, $27
	ori	$26, $26, 3
	mtc0	$26, $16, 0

	MARK	0xA003
	/* Config3.ISAOnExc = 1: exception handlers are microMIPS */
	mfc0	$26, $16, 3
	lui	$27, 0x0001
	or	$26, $26, $27
	mtc0	$26, $16, 3

	MARK	0xA004
	/* 6. EBase */
	li	$26, FW_EXC_VA
	mtc0	$26, $15, 1
	/* 7. Cause.IV = 1 (dedicated interrupt vectors) */
	lui	$26, 0x0080
	mtc0	$26, $13, 0

	MARK	0xA005
	/* 8. IntCtl.VS = 8 (256 bytes per vector) */
	mfc0	$26, $12, 1
	li	$27, ~(0x1F << 5)
	and	$26, $26, $27
	ori	$26, $26, (0x08 << 5)
	mtc0	$26, $12, 1
	/* 9. TagLo */
	mtc0	$0, $28, 0
	ehb

	MARK	0xA006
	/* 10. caches: every I$ and D$ line invalid */
	CACHE_ALL CACHE_INDEX_STORE_TAG_I
	CACHE_ALL CACHE_INDEX_STORE_TAG_D
	sync
	ehb

	MARK	0xA007
	/* page-table geometry: 4 KiB pages, four of them (mainline) */
	lw	$8, BD_PT_LOG2_PAGE_SIZE($25)
	li	$9, 12
	bne	$8, $9, 9f
	nop
	lw	$8, BD_PT_NUM_PAGES($25)
	li	$9, 4
	bne	$8, $9, 9f
	nop

	MARK	0xA008
	li	$1, FW_REGS_VA		/* not mapped yet: only used after entry 0 below */
	mtc0	$0, $5, 0		/* PageMask = 4 KiB */
	mtc0	$0, $6, 0		/* Wired = 0 */
	mtc0	$0, $2, 0
	mtc0	$0, $3, 0
	ehb
	/* Invalidate all TLB entries: unique KSEG0 VPNs, never matched */
	li	$8, 0
	li	$9, TLB_NUM_ENTRIES
	lui	$10, 0x8000
1:	mtc0	$8, $0, 0
	sll	$11, $8, 13
	or	$11, $11, $10
	mtc0	$11, $10, 0
	ehb
	tlbwi
	ehb
	addiu	$8, $8, 1
	bne	$8, $9, 1b
	nop

	MARK	0xA009
	/*
	 * Wired entry 0: register bank (0xCF800000) and broadcast bank
	 * (0xCFA00000) in the even 4 MiB page, 0xCFC00000 in the odd one;
	 * identity, uncached, XI. No remap: the wrapper decodes the register
	 * bank address itself.
	 */
	li	$26, PAGEMASK_4M
	mtc0	$26, $5, 0
	li	$8, TLB_WIRED_REGS
	mtc0	$8, $0, 0
	li	$26, FW_REGS_VA
	mtc0	$26, $10, 0
	li	$26, ((FW_REGS_VA >> 12) << 6) | ENTRYLO_REGS_FLAGS
	mtc0	$26, $2, 0
	li	$26, (((FW_REGS_VA + 0x400000) >> 12) << 6) | ENTRYLO_REGS_FLAGS
	mtc0	$26, $3, 0
	ehb
	tlbwi
	ehb
	mtc0	$0, $5, 0		/* back to 4 KiB pages */
	ehb

	/* Clear the 32 remap entries (section 2.3 step 6) */
	li	$8, 0
	li	$9, 32
2:	sll	$10, $8, REMAP_ENTRY_SHIFT
	sw	$10, CR_MIPS_ADDR_REMAP_RANGE_CONFIG($1)
	sw	$0, (CR_MIPS_ADDR_REMAP_RANGE_CONFIG + 4)($1)
	addiu	$8, $8, 1
	bne	$8, $9, 2b
	nop
	lw	$0, CR_CORE_REVISION($1)

	li	$26, 0xB0071
	sw	$26, BD_BOOT_STAGE($25)
	sw	$26, CR_DBG_STAGE($1)

	/*
	 * Page table: 4 pages at 0xCF000000, TLB entries PT0/PT1, remap entry
	 * = TLB entry for the even page, + 16 for the odd one.
	 */
	li	$8, 0			/* page index */
3:	sll	$9, $8, 3
	addu	$9, $9, $25
	lw	$10, 16($9)		/* pt_phys_addr[i] low */
	lw	$11, 20($9)		/* pt_phys_addr[i] high */
	PHYS_TO_HI $12, $10, $11, $13
	srl	$14, $8, 1
	addiu	$14, $14, TLB_WIRED_PT0	/* TLB entry = PT0 + i / 2 */
	andi	$15, $8, 1
	sll	$15, $15, 4
	addu	$14, $14, $15		/* remap entry = TLB entry + 16 * odd */
	sll	$15, $8, 12
	li	$24, FW_PT_VA
	addu	$15, $15, $24		/* VA of page i */
	REMAP	$14, $15, $12, $13, $1
	addiu	$8, $8, 1
	li	$9, 4
	bne	$8, $9, 3b
	nop
	lw	$0, CR_CORE_REVISION($1)

	li	$8, 0			/* pair 0: pages 0/1, pair 1: pages 2/3 */
4:	addiu	$12, $8, TLB_WIRED_PT0
	mtc0	$12, $0, 0
	sll	$9, $8, 13
	li	$24, FW_PT_VA
	addu	$9, $9, $24
	mtc0	$9, $10, 0
	srl	$10, $9, 12
	sll	$10, $10, 6
	ori	$10, $10, ENTRYLO_WIRED_FLAGS
	mtc0	$10, $2, 0
	addiu	$10, $10, (1 << 6)
	mtc0	$10, $3, 0
	ehb
	tlbwi
	ehb
	addiu	$8, $8, 1
	li	$9, 2
	bne	$8, $9, 4b
	nop

	li	$26, 0xB0072
	sw	$26, BD_BOOT_STAGE($25)
	sw	$26, CR_DBG_STAGE($1)

	/* Stack: 2 pages at 0xCF600000 backed by the stack pages of the data object */
	li	$9, FW_PT_VA + (((FW_STACK_HEAP_VA - FW_HEAP_BASE) >> 12) << 2)
	lw	$10, 0($9)		/* PTE of stack page 0 */
	lw	$11, 4($9)		/* PTE of stack page 1 */
	li	$14, TLB_WIRED_STACK
	li	$15, FW_STACK_VA
	PTE_TO_HI $12, $10, $13
	REMAP	$14, $15, $12, $13, $1
	addiu	$14, $14, 16
	addiu	$15, $15, 0x1000
	PTE_TO_HI $12, $11, $13
	REMAP	$14, $15, $12, $13, $1
	lw	$0, CR_CORE_REVISION($1)

	li	$8, TLB_WIRED_STACK
	mtc0	$8, $0, 0
	li	$9, FW_STACK_VA
	mtc0	$9, $10, 0
	li	$10, ((FW_STACK_VA >> 12) << 6) | ENTRYLO_WIRED_FLAGS
	mtc0	$10, $2, 0
	li	$10, (((FW_STACK_VA + 0x1000) >> 12) << 6) | ENTRYLO_WIRED_FLAGS
	mtc0	$10, $3, 0
	ehb
	tlbwi
	ehb

	/* 12. Wired */
	li	$8, TLB_NUM_WIRED
	mtc0	$8, $6, 0
	sw	$8, BD_TLB_NEXT($25)
	sw	$0, BD_IN_EXCEPTION($25)
	ehb

	/* 14. invalidate the D-cache */
	CACHE_ALL CACHE_INDEX_WB_INV_D
	sync

	li	$26, 0xB0073
	sw	$26, BD_BOOT_STAGE($25)
	sw	$26, CR_DBG_STAGE($1)

	/* Section 2.4: $a0-$a3 = 0, sync, jump to the code entry */
	li	$sp, FW_STACK_VA + FWL_STACK_SIZE - 16
	move	$4, $0
	move	$5, $0
	move	$6, $0
	move	$7, $0
	sync
	la	$26, fw_entry
	ori	$26, $26, 1		/* microMIPS ISA bit */
	jr	$26
	nop

	/*
	 * NMI (section 2.1): save the registers the dump uses, write the dump,
	 * clear BEV (set by the NMI) and return with ERET. ERL stays set, so
	 * ERET returns to ErrorEPC, the interrupted instruction, and clears it.
	 */
nmi_entry:
	lui	$8, 0xBFC0
	ori	$8, $8, 0x1000
	sw	$1, (BD_NMI_SAVE + 0x00)($8)
	sw	$9, (BD_NMI_SAVE + 0x04)($8)
	sw	$10, (BD_NMI_SAVE + 0x08)($8)
	sw	$11, (BD_NMI_SAVE + 0x0C)($8)
	sw	$12, (BD_NMI_SAVE + 0x10)($8)
	sw	$13, (BD_NMI_SAVE + 0x14)($8)
	sw	$14, (BD_NMI_SAVE + 0x18)($8)
	sw	$15, (BD_NMI_SAVE + 0x1C)($8)
	sw	$24, (BD_NMI_SAVE + 0x20)($8)
	sw	$31, (BD_NMI_SAVE + 0x24)($8)
	bal	mips_state_dump
	nop
	lui	$8, 0xBFC0
	ori	$8, $8, 0x1000
	mfc0	$9, $12, 0
	lui	$10, 0xFFBF		/* ~(1 << 22): BEV */
	ori	$10, $10, 0xFFFF
	and	$9, $9, $10
	mtc0	$9, $12, 0
	ehb
	lw	$1, (BD_NMI_SAVE + 0x00)($8)
	lw	$9, (BD_NMI_SAVE + 0x04)($8)
	lw	$10, (BD_NMI_SAVE + 0x08)($8)
	lw	$11, (BD_NMI_SAVE + 0x0C)($8)
	lw	$12, (BD_NMI_SAVE + 0x10)($8)
	lw	$13, (BD_NMI_SAVE + 0x14)($8)
	lw	$14, (BD_NMI_SAVE + 0x18)($8)
	lw	$15, (BD_NMI_SAVE + 0x1C)($8)
	lw	$24, (BD_NMI_SAVE + 0x20)($8)
	lw	$31, (BD_NMI_SAVE + 0x24)($8)
	mfc0	$8, $31, 0		/* DESAVE */
	ehb
	eret
	nop

	/* Unsupported page-table geometry: stop with the marker set */
9:	MARK	0xA0EE
8:	wait
	b	8b
	nop
	.end	_reset

/**
 * ``void mips_state_dump(void)``: write ``struct rogue_mips_state`` for the
 * host (execution-environment.md section 4.4, pvr_rogue_mips.h).
 *
 * In the NMI shared area of the boot-data page (``BD_NMI_STATE``, through
 * KSEG1): ``error_state = ROGUE_MIPSFW_NMI_ERROR_STATE_SET``, ``ErrorEPC``,
 * ``Status``, ``Cause``, ``BadVAddr``, ``EPC``, ``$sp``; ``debug``,
 * ``depc``, ``bad_instr`` and ``unmapped_address`` are written 0 (the EJTAG
 * and ``BadInstr`` registers are not guaranteed outside debug mode). Then
 * the 16 TLB entries (``tlbr``: ``PageMask``, ``EntryHi``, ``EntryLo0/1``)
 * and the 32 remap entries (``REMAP_RANGE_READ`` / ``_DATA``: input page,
 * output page (low 32 bits), region-size encoding). The TLB registers it
 * uses are restored. Ends with the wrapper drain and a ``CR[0x0020]`` read.
 *
 * Clobbers ``$1``, ``$8``-``$15``, ``$24``; returns with ``jr $31``.
 * Needs wired TLB entry 0 (the register bank).
 */
	.globl	mips_state_dump
	.ent	mips_state_dump
mips_state_dump:
	lui	$8, 0xBFC0
	ori	$8, $8, 0x1000
	li	$9, NMI_ERROR_STATE_SET
	sw	$9, (BD_NMI_STATE + 0x00)($8)
	mfc0	$9, $30, 0
	sw	$9, (BD_NMI_STATE + 0x04)($8)		/* error_epc */
	mfc0	$9, $12, 0
	sw	$9, (BD_NMI_STATE + 0x08)($8)		/* status_register */
	mfc0	$9, $13, 0
	sw	$9, (BD_NMI_STATE + 0x0C)($8)		/* cause_register */
	mfc0	$9, $8, 0
	sw	$9, (BD_NMI_STATE + 0x10)($8)		/* bad_register */
	mfc0	$9, $14, 0
	sw	$9, (BD_NMI_STATE + 0x14)($8)		/* epc */
	sw	$29, (BD_NMI_STATE + 0x18)($8)		/* sp */
	sw	$0, (BD_NMI_STATE + 0x1C)($8)		/* debug */
	sw	$0, (BD_NMI_STATE + 0x20)($8)		/* depc */
	sw	$0, (BD_NMI_STATE + 0x24)($8)		/* bad_instr */
	sw	$0, (BD_NMI_STATE + 0x28)($8)		/* unmapped_address */

	/* TLB: save Index, EntryHi, PageMask, EntryLo0/1, read the 16 entries */
	mfc0	$9, $0, 0
	sw	$9, (BD_NMI_SAVE + 0x28)($8)
	mfc0	$9, $10, 0
	sw	$9, (BD_NMI_SAVE + 0x2C)($8)
	mfc0	$9, $5, 0
	sw	$9, (BD_NMI_SAVE + 0x30)($8)
	mfc0	$9, $2, 0
	sw	$9, (BD_NMI_SAVE + 0x34)($8)
	mfc0	$9, $3, 0
	sw	$9, (BD_NMI_SAVE + 0x38)($8)
	li	$10, 0
	addiu	$11, $8, BD_NMI_TLB
	li	$12, TLB_NUM_ENTRIES
1:	mtc0	$10, $0, 0
	ehb
	tlbr
	ehb
	mfc0	$9, $5, 0
	sw	$9, 0($11)
	mfc0	$9, $10, 0
	sw	$9, 4($11)
	mfc0	$9, $2, 0
	sw	$9, 8($11)
	mfc0	$9, $3, 0
	sw	$9, 12($11)
	addiu	$10, $10, 1
	addiu	$11, $11, 16
	bne	$10, $12, 1b
	nop
	lw	$9, (BD_NMI_SAVE + 0x28)($8)
	mtc0	$9, $0, 0
	lw	$9, (BD_NMI_SAVE + 0x2C)($8)
	mtc0	$9, $10, 0
	lw	$9, (BD_NMI_SAVE + 0x30)($8)
	mtc0	$9, $5, 0
	lw	$9, (BD_NMI_SAVE + 0x34)($8)
	mtc0	$9, $2, 0
	lw	$9, (BD_NMI_SAVE + 0x38)($8)
	mtc0	$9, $3, 0
	ehb

	/* remap entries: REQUEST | ENTRY to READ, then the 64-bit DATA */
	li	$1, FW_REGS_VA
	li	$10, 0
	addiu	$11, $8, BD_NMI_REMAP
	li	$15, 32
2:	sll	$9, $10, REMAP_ENTRY_SHIFT
	ori	$9, $9, 1
	sw	$9, CR_MIPS_ADDR_REMAP_RANGE_READ($1)
	lw	$9, CR_MIPS_ADDR_REMAP_RANGE_DATA($1)
	lw	$12, (CR_MIPS_ADDR_REMAP_RANGE_DATA + 4)($1)
	li	$13, 0xFFFFF000
	and	$14, $9, $13
	sw	$14, 0($11)			/* remap_addr_in: BASE_ADDR_IN */
	li	$13, 0x0FFFFFF0
	and	$14, $12, $13
	sll	$14, $14, 8
	sw	$14, 4($11)			/* remap_addr_out: ADDR_OUT, low 32 bits */
	srl	$14, $9, 7
	andi	$14, $14, 7
	sw	$14, 8($11)			/* remap_region_size: REGION_SIZE encoding */
	addiu	$10, $10, 1
	addiu	$11, $11, 12
	bne	$10, $15, 2b
	nop

	/* section 4.4: drain the wrapper, confirming CR read */
	li	$9, 1
	sw	$9, BD_BARRIER($8)
	ehb
	sync
	lw	$9, BD_BARRIER($8)
	lw	$9, CR_CORE_REVISION($1)
	jr	$31
	nop
	.end	mips_state_dump
