// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Thalles Campagnani
/**
 * GPU MMU cache maintenance, and firmware access to client GPU memory.
 *
 * Client memory is reached by walking the render context's GPU page tables
 * to a bus address and mapping that page through a scratch entry of the
 * firmware's MIPS page table.
 */
/**/
#include "fw.h"
#include "bvnc_seq.h"
#include "kick.h"
#include "mips.h"
#include "pm.h"

/** ``MMUCACHE`` flag: invalidate the page-table cache. */
#define MMUCACHE_PT        0x1u
/** ``MMUCACHE`` flag: invalidate the page-directory cache. */
#define MMUCACHE_PD        0x2u
/** ``MMUCACHE`` flag: invalidate the page-catalogue cache. */
#define MMUCACHE_PC        0x4u
/** ``MMUCACHE`` flag: invalidate the MMU TLB. */
#define MMUCACHE_TLB       0x8u
/** ``MMUCACHE`` flag: invalidate the parameter manager's TLB. */
#define MMUCACHE_PMTLB     0x10u
/** ``MMUCACHE`` flag: the host wants an interrupt (the sync word is always written). */
#define MMUCACHE_INTERRUPT 0x4000000u

/** PM TLB invalidate register (no public name; from the specification). */

/**
 * Invalidate GPU MMU caches and wait until it is done.
 *
 * ``CR_BIF_CTRL_INVAL`` is asynchronous: the requested bits read back as 1
 * until the invalidation completes (``kick-geometry-ta.md``,
 * ``partial-render-spm.md``: write it broadcast, then poll the bits to 0).
 * A kick that follows before then may still use stale translations: with
 * several memory contexts mapping the same virtual addresses, a write then
 * lands in another context's page (E063).
 *
 * Args:
 *     bits: ``CR_BIF_CTRL_INVAL`` bits (PT 0x1, PD 0x2, PC 0x4, TLB 0x8).
 */
void bif_inval(uint32_t bits)
{
	bits &= 0xFu;
	if (!bits)
		return;
	bcast_write32(CR_BIF_CTRL_INVAL, bits);
	if (!cr_poll32(CR_BIF_CTRL_INVAL, bits, 0, 10000))
		TRACE(SFID_DBG_2, 0xE0630001u);
}

/**
 * Invalidate the MMU caches of the GPU, in the order of the specification
 * (``data-masters.md`` Q51, ``kernel-ccb.md`` Q48): the MMU's lines of the
 * SLC, the BIF caches, then the PM TLB. Every write is a broadcast and every
 * step is polled. The running tasks are not waited for.
 *
 * Args:
 *     bits: ``CR_BIF_CTRL_INVAL`` bits (PT 0x1, PD 0x2, PC 0x4, TLB 0x8).
 *     pm_tlb: Also invalidate the PM TLB.
 *
 * Returns:
 *     ``false`` when a poll timed out (traced as ``0xE074xxxx``).
 */
bool mmu_inval_seq(uint32_t bits, bool pm_tlb)
{
	uint32_t failed = 0;

	bits &= 0xFu;
	bcast_write32(CR_SLC_CTRL_FLUSH_INVAL, 0x10);
	if (!cr_poll32(CR_SLC_STATUS0, SLC_STATUS_FLUSH_PENDING, 0, 10000))
		failed |= 1;
	if (bits) {
		bcast_write32(CR_BIF_CTRL_INVAL, bits);
		if (!cr_poll32(CR_BIF_CTRL_INVAL, bits, 0, 10000))
			failed |= 2;
	}
	if (pm_tlb) {
		bcast_write32(CR_PM_TLB_INVAL, 1);
		if (!cr_poll32(CR_PM_TLB_INVAL, 1, 0, 10000))
			failed |= 4;
	}
	if (failed)
		TRACE(SFID_DBG_2, 0xE0740000u | failed);
	return !failed;
}

#if BVNC_MMU_INVAL_WAIT_US > 0
/** How often the wait looks for completed tasks, in microseconds. */
#define DRAIN_STEP_US      20u

/**
 * Let the running tasks finish before the MMU caches are invalidated.
 *
 * On the BXM-4-64 an invalidation beside a running task is the likely cause
 * of a page fault at address 0 (E004 of that GPU). The specification does not
 * say what to do with the running tasks (Q48), so this waits for them:
 *
 * - no new task starts meanwhile (``g.hold_kicks``); completed ones are
 *   retired here, because interrupts are masked while the KCCB is processed;
 * - a geometry in out-of-memory handling is not waited for: it may need an
 *   answer of the host, which comes after this command in the KCCB;
 * - the wait ends after ``BVNC_MMU_INVAL_WAIT_US``, far below the 1 s the
 *   host gives the command. Tasks that outlast it are not waited for again,
 *   so a long one delays the host only once.
 */
static void drain_tasks(void)
{
	/* the latest kick that a wait has already given up on */
	static uint64_t gave_up;
	uint64_t last = 0;

	g.hold_kicks = true;
	for (uint32_t us = 0;; us += DRAIN_STEP_US) {
		last = 0;
		for (uint32_t d = 0; d < DM_MAX; d++)
			if (dms[d].busy && dms[d].kick_time > last)
				last = dms[d].kick_time;
		if (!last || last == gave_up || (dms[DM_GEOM].busy && spm_active()))
			break;
		if (us >= BVNC_MMU_INVAL_WAIT_US) {
			gave_up = last;
			TRACE(SFID_DBG_2, 0xE1004001u);
			break;
		}
		sched_poll();
		udelay(DRAIN_STEP_US);
	}
	g.hold_kicks = false;
}
#endif

/**
 * Handle a KCCB ``MMUCACHE`` command.
 *
 * The host has rewritten page tables in DRAM, so the SLC is flushed and
 * invalidated first (otherwise the MMU walks stale lines, E015). Then the
 * requested MMU caches (``CR_BIF_CTRL_INVAL``) and the PM TLB are
 * invalidated, the dynamic MIPS TLB entries are flushed in case firmware
 * mappings changed too, and the sync value is written to the host's sync
 * word. A GPU with ``BVNC_MMU_INVAL_WAIT_US`` lets the running tasks finish
 * first.
 *
 * Args:
 *     cmd: The command; ``cmd->data.mmucache`` holds the flags and the sync
 *         word.
 */
uint32_t mmu_cache_op(const struct kccb_cmd *cmd)
{
	uint32_t f = cmd->data.mmucache.cache_flags;
	uint32_t inval = 0;
	volatile uint32_t *sync;
	bool ok;

	if (f & MMUCACHE_PT)
		inval |= 0x1;
	if (f & MMUCACHE_PD)
		inval |= 0x2;
	if (f & MMUCACHE_PC)
		inval |= 0x4;
	if (f & MMUCACHE_TLB)
		inval |= 0x8;
#if BVNC_MMU_INVAL_WAIT_US > 0
	drain_tasks();
#endif
	/*
	 * The host rewrote page tables in DRAM: flush/invalidate the SLC first so
	 * that the MMU does not walk stale lines (E015), then the MMU caches.
	 */
	ok = bvnc_mmu_cache_inval(inval, f & MMUCACHE_PMTLB);   /* per BVNC (seq.c) */

	/* The host may have changed firmware mappings too. */
	tlb_flush_dynamic();

	sync = fwptr(cmd->data.mmucache.sync_fw_addr);
	if (sync) {
		write_barrier();
		*sync = cmd->data.mmucache.sync_value;
	}
#if BVNC_MMU_INVAL_WAIT_US > 0
	sched_run();                    /* the held tasks may run now */
#endif
	return ok ? 0 : KCCB_RTN_POLL_FAILURE;
}

/*
 * Access to client GPU memory (kick-compute-and-3d.md "Render-target
 * arrays", answer to Q35): walk the render context's GPU MMU (PC -> PD -> PT,
 * public entry formats in pvr_rogue_mmu_defs.h) to a bus address, then map
 * that page through a scratch entry of the MIPS page table. The scratch page
 * sits in the host's reserved 1 MiB of the heap window, past the firmware
 * data object, where the host allocates nothing.
 */

/**
 * Firmware virtual address of the scratch page used to reach client memory.
 *
 * It sits in the host's reserved 1 MiB of the heap window, past the firmware
 * data object, where the host allocates nothing. It is the even page of a
 * TLB pair; the odd one stays empty.
 */
#define SCRATCH_VA      0xC0FC0000u     /* even page of a TLB pair; the odd one stays empty */
/** MIPS PTE flags for a read-only mapping: uncached, valid, global. */
#define PTE_UNCACHED_VG ((2u << 3) | 2u | 1u)   /* C = uncached, V, G; D clear: read */
/** MIPS PTE flags for a writable mapping: uncached, dirty, valid, global. */
#define PTE_UNCACHED_DVG ((2u << 3) | 4u | 2u | 1u)

/**
 * Find the scratch page's entry in the firmware's MIPS page table.
 *
 * Returns:
 *     Pointer to the PTE that maps :c:macro:`SCRATCH_VA`.
 */
static volatile uint32_t *scratch_pte(void)
{
	return (volatile uint32_t *)(FW_PT_VA + ((SCRATCH_VA & 0x00FFF000u) >> 10));
}

/**
 * Map a bus page at the scratch address.
 *
 * The entry is only taken when it is empty, so a host mapping is never
 * overwritten. The dynamic TLB is flushed so that the new entry is used.
 *
 * Args:
 *     pa: Any bus address inside the 4 KiB page to map.
 *     write: Map writable (dirty bit set) instead of read-only.
 *
 * Returns:
 *     The firmware address of ``pa``, or ``NULL`` when the scratch entry is
 *     in use.
 */
static volatile uint8_t *phys_map(uint64_t pa, bool write)
{
	volatile uint32_t *pte = scratch_pte();

	if (*pte)
		return NULL;    /* not ours: never overwrite a host mapping */
	*pte = (uint32_t)((pa >> 12) << 6) | (write ? PTE_UNCACHED_DVG : PTE_UNCACHED_VG);
	write_barrier();
	tlb_flush_dynamic();
	return (volatile uint8_t *)SCRATCH_VA + (pa & 0xFFFu);
}

/** Remove the scratch mapping made by :c:func:`phys_map`. */
static void phys_unmap(void)
{
	write_barrier();
	*scratch_pte() = 0;
	write_barrier();
	tlb_flush_dynamic();
}

/**
 * Read a GPU page-table entry at a bus address.
 *
 * The entry is naturally aligned, so it never crosses the mapped page.
 *
 * Args:
 *     pa: Bus address of the entry.
 *     v: Where to store the entry.
 *     wide: Read 64 bits (page directory and page table) instead of 32
 *         (page catalogue).
 *
 * Returns:
 *     ``true`` when read, ``false`` when the scratch entry was busy.
 */
static bool phys_rd(uint64_t pa, uint64_t *v, bool wide)
{
	volatile uint8_t *p = phys_map(pa, false);

	if (!p)
		return false;
	*v = *(volatile uint32_t *)p;
	if (wide)
		*v |= (uint64_t)*(volatile uint32_t *)(p + 4) << 32;
	phys_unmap();
	return true;
}

/**
 * Bits of a GPU page-table entry (``ROGUE_MMUCTRL_PT_DATA_*``) of pages that a
 * client can map but its GPU jobs cannot write: read-only (bit 1) and protected
 * for the parameter manager (bit 62).
 */
#define PTE_NO_CLIENT_WRITE     (1ull << 62 | 1ull << 1)

/**
 * Translate a GPU virtual address through a memory context's page tables.
 *
 * Walks the page catalogue (1 GiB per entry), the page directory (2 MiB per
 * entry, which also gives the page size, 4 KiB to 2 MiB) and the page table,
 * using the public entry formats of ``pvr_rogue_mmu_defs.h``.
 *
 * Args:
 *     memctx: Firmware address of the context's ``fwmemcontext``.
 *     va: GPU virtual address.
 *     deny: Page-table entry bits that make the address invalid, for example
 *         ``PTE_NO_CLIENT_WRITE``.
 *
 * Returns:
 *     The bus address, or 0 when any level is not valid.
 */
static uint64_t gpu_va_to_pa(fwaddr_t memctx, uint64_t va, uint64_t deny)
{
	static const uint8_t page_shift[6] = { 12, 14, 16, 18, 20, 21 };
	static const uint8_t pt_base_shift[6] = { 12, 10, 8, 6, 5, 5 };
	const struct fwmemcontext *mc = fwptr(memctx);
	uint64_t pc, pd, pt, pte, e;
	uint32_t size;

	if (!mc)
		return 0;
	pc = mc->pc_dev_paddr & 0xFFFFFFF000ull;
	if (!pc || !phys_rd(pc + 4 * ((va >> 30) & 0x3FF), &e, false) || !(e & 1))
		return 0;
	pd = (e >> 4) << 12;
	if (!phys_rd(pd + 8 * ((va >> 21) & 0x1FF), &e, true) || !(e & 1))
		return 0;
	size = (uint32_t)(e >> 1) & 7;
	if (size > 5)
		return 0;
	pt = e & 0xFFFFFFFFFFull & ~((1ull << pt_base_shift[size]) - 1);
	if (!phys_rd(pt + 8 * ((va & 0x1FFFFFull) >> page_shift[size]), &pte, true) ||
	    !(pte & 1) || (pte & deny))
		return 0;
	return (pte & 0xFFFFFFFFFFull & ~((1ull << page_shift[size]) - 1)) |
	       (va & ((1ull << page_shift[size]) - 1));
}

/**
 * Read or zero client GPU memory, one page at a time.
 *
 * Args:
 *     memctx: Firmware address of the memory context.
 *     va: GPU virtual address of the first byte.
 *     buf: Destination of a read; ``NULL`` when zeroing.
 *     len: Number of bytes.
 *     write: Zero the memory instead of reading it.
 *
 * Returns:
 *     ``true`` when every byte was accessed, ``false`` when a page is not
 *     mapped or the scratch entry is busy.
 */
static bool gpu_access(fwaddr_t memctx, uint64_t va, uint8_t *buf, uint32_t len, bool write)
{
	while (len) {
		uint32_t n = 0x1000u - (uint32_t)(va & 0xFFFu);
		uint64_t pa = gpu_va_to_pa(memctx, va, 0);
		volatile uint8_t *p;

		if (n > len)
			n = len;
		if (!pa || !(p = phys_map(pa, write)))
			return false;
		for (uint32_t i = 0; i < n; i++) {
			if (write)
				p[i] = 0;
			else
				buf[i] = p[i];
		}
		phys_unmap();
		va += n;
		len -= n;
		if (buf)
			buf += n;
	}
	return true;
}

/**
 * Copy client GPU memory into the firmware.
 *
 * Args:
 *     memctx: Firmware address of the memory context.
 *     va: GPU virtual address.
 *     buf: Destination.
 *     len: Number of bytes.
 *
 * Returns:
 *     ``true`` on success, ``false`` when part of the range is not mapped.
 */
bool gpu_read(fwaddr_t memctx, uint64_t va, void *buf, uint32_t len)
{
	return gpu_access(memctx, va, buf, len, false);
}

/**
 * Zero client GPU memory.
 *
 * Args:
 *     memctx: Firmware address of the memory context.
 *     va: GPU virtual address.
 *     len: Number of bytes.
 *
 * Returns:
 *     ``true`` on success, ``false`` when part of the range is not mapped.
 */
bool gpu_zero(fwaddr_t memctx, uint64_t va, uint32_t len)
{
	return gpu_access(memctx, va, nullptr, len, true);
}

/**
 * Write a :c:struct:`timestamp_result` for a client.
 *
 * The address comes from the client, so a page that its GPU jobs could not
 * write is refused. The result never crosses a page because it is aligned to its
 * size. The SLC is flushed and invalidated after the write, because it may hold
 * an old copy of the line.
 *
 * Args:
 *     memctx: Firmware address of the memory context.
 *     va: GPU virtual address of the result.
 *     ns: The time.
 *
 * Returns:
 *     ``true`` when written, ``false`` when the address is not aligned, not
 *     mapped or not writable.
 */
bool gpu_write_timestamp(fwaddr_t memctx, uint64_t va, uint64_t ns)
{
	uint64_t pa = gpu_va_to_pa(memctx, va, PTE_NO_CLIENT_WRITE);
	volatile struct timestamp_result *t;

	if ((va & (sizeof(*t) - 1)) || !pa)
		return false;
	t = (volatile struct timestamp_result *)phys_map(pa, true);
	if (!t)
		return false;
	t->ns = ns;
	t->reserved = 0;
	write_barrier();
	t->available = 1;
	phys_unmap();
	slc_flush_inval();
	return true;
}
