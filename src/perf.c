// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Thalles Campagnani
/**
 * Performance counters: one record per job, for the host's tools.
 *
 * The public headers have the commands and the counter registers, but not the
 * format of the packets, so the format here is **local** to this firmware and
 * to the kernel patches of this repository (:c:struct:`perf_ctl`).
 *
 * The host allocates the buffer, chooses what each counter counts, writes its
 * address to ``runtime_cfg.hwperf_buf_fw_addr`` and sends
 * ``HWPERF_UPDATE_CONFIG``. Everything is off without a buffer. The settings
 * stay in the buffer, so they are applied again after each boot and each
 * hardware recovery, which clear the registers.
 *
 * The counters run freely. A record has the difference between the start and
 * the end of the job: what other data masters did meanwhile is counted too,
 * and the record says which ones ran.
 */
/**/
#include "fw.h"
#include "kick.h"

/** The registers of a counter block (public names ``ROGUE_CR_*_PERF``). */
static const struct {
	/** Control: bit 0 enables, bits 1 to 4 clear. */
	uint16_t ctrl;
	/** Selection of counter 0; the next ones 8 bytes apart. */
	uint16_t select;
	/** Counter 0; the next ones 8 bytes apart. */
	uint16_t counter;
} blocks[PERF_BLOCKS] = {
	[PERF_BLOCK_TA] = { 0x7600, 0x7608, 0x7650 },
	[PERF_BLOCK_RASTER] = { 0x7700, 0x7708, 0x7750 },
	[PERF_BLOCK_HUB] = { 0x7800, 0x7808, 0x7850 },
	[PERF_BLOCK_TPU] = { 0x7900, 0x7908, 0x7950 },
	[PERF_BLOCK_USC] = { 0x8100, 0x8108, 0x8150 },
};

/** The host's buffer, or ``NULL`` while the counters are off. */
static struct perf_ctl *perf;

/** The state at the start of the job of each data master. */
static struct {
	bool valid;
	/** Data masters that ran at some time during the job. */
	uint8_t with;
	uint32_t cycles;
	uint64_t ns;
	uint32_t counter[PERF_BLOCKS][PERF_COUNTERS];
} job[DM_MAX];

/**
 * Get the cycle counter of a data master (``ROGUE_CR_PERF_*_CYCLE``).
 *
 * Args:
 *     dm: The data master.
 *
 * Returns:
 *     The counter, or 0 when it has none.
 */
static uint32_t dm_cycles(uint32_t dm)
{
	return dm == DM_GEOM ? cr_read32(0x6020) : dm == DM_FRAG ? cr_read32(0x6028) :
	       dm == DM_CDM ? cr_read32(0x6030) : 0;
}

/**
 * Reserve the next record of the ring.
 *
 * Returns:
 *     The record, zeroed, or ``NULL`` when the ring is full: the record is
 *     then counted as dropped.
 */
static struct perf_record *record_new(void)
{
	struct perf_record *r;

	if (perf->write - perf->read >= perf->records) {
		perf->dropped++;
		return NULL;
	}
	r = &perf->record[perf->write & (perf->records - 1)];
	memset(r, 0, sizeof(*r));
	r->core_clock_hz = g.core_clock_hz;
	return r;
}

/** Publish the record that :c:func:`record_new` returned. */
static void record_send(void)
{
	write_barrier();
	perf->write++;
}

/**
 * Program the counters from the host's settings.
 *
 * Called at the ``HWPERF_UPDATE_CONFIG`` command, and after each
 * initialisation of the GPU units. Turns everything off when the host has no
 * buffer, or its mask of records is 0.
 */
void perf_config(void)
{
	struct perf_ctl *p = g.runtime_cfg ? fwptr(g.runtime_cfg->hwperf_buf_fw_addr) : NULL;

	memset(job, 0, sizeof(job));
	if (p && (!p->mask || !p->records || (p->records & (p->records - 1))))
		p = NULL;
	if (!p && !perf)
		return;         /* never on: the registers have their reset values */
	perf = p;
	for (uint32_t b = 0; b < PERF_BLOCKS; b++) {
		bool on = false;

		for (uint32_t i = 0; i < PERF_COUNTERS; i++) {
			uint32_t v = p ? p->select[b][i] : 0;

			bcast_write64(blocks[b].select + 8 * i, v);
			on |= v != 0;
		}
		bcast_write32(blocks[b].ctrl, on ? 0x1E : 0);   /* clear */
		bcast_write32(blocks[b].ctrl, on ? 1 : 0);
	}
	TRACE(SFID_DBG_4, 0xE0960000u | !!p, p ? p->mask : 0, p ? p->records : 0);
}

/**
 * Take the counters at the start of a job.
 *
 * Args:
 *     dm: The data master that starts it.
 */
void perf_job_start(uint32_t dm)
{
	if (!perf || !(perf->mask & PERF_MASK_JOB))
		return;
	for (uint32_t b = 0; b < PERF_BLOCKS; b++)
		for (uint32_t i = 0; i < PERF_COUNTERS; i++)
			job[dm].counter[b][i] = perf->select[b][i] ?
						cr_read32(blocks[b].counter + 8 * i) : 0;
	job[dm].with = 0;
	for (uint32_t d = 0; d < DM_MAX; d++) {
		if (d == dm || !dms[d].busy)
			continue;
		job[dm].with |= 1u << d;
		job[d].with |= 1u << dm;
	}
	job[dm].cycles = dm_cycles(dm);
	job[dm].ns = stats_os_ns();
	job[dm].valid = true;
}

/**
 * Write the record of a job that ends.
 *
 * Args:
 *     s: The state of its data master.
 *     dm: The data master.
 */
void perf_job_end(const struct dm_state *s, uint32_t dm)
{
	const struct fwcommoncontext *ctx = fwptr(s->ctx);
	const uint8_t *ccb = ctx ? fwptr(ctx->ccb_fw_addr) : NULL;
	struct perf_record *r;

	if (!perf || !job[dm].valid)
		return;
	job[dm].valid = false;
	r = record_new();
	if (!r)
		return;
	r->type = PERF_RECORD_JOB;
	r->dm = dm;
	r->flags = (uint32_t)job[dm].with << PERF_FLAG_WITH_SHIFT |
		   (s->keep ? PERF_FLAG_NOT_FINISHED : 0);
	r->start_ns = job[dm].ns;
	r->end_ns = stats_os_ns();
	r->cycles = dm_cycles(dm) - job[dm].cycles;
	for (uint32_t b = 0; b < PERF_BLOCKS; b++)
		for (uint32_t i = 0; i < PERF_COUNTERS; i++)
			if (perf->select[b][i])
				r->counter[b][i] = cr_read32(blocks[b].counter + 8 * i) -
						   job[dm].counter[b][i];
	if (ccb) {
		const struct ccb_cmd_header *hdr =
			(const struct ccb_cmd_header *)(ccb + s->cmd_off);

		r->pid = ctx->pid;
		r->ext_job_ref = hdr->ext_job_ref;
		r->int_job_ref = hdr->int_job_ref;
	}
	record_send();
}

/** Write a record of a clock change; ``core_clock_hz`` is the new clock. */
void perf_clock_change(void)
{
	struct perf_record *r;

	if (!perf || !(perf->mask & PERF_MASK_CLOCK))
		return;
	r = record_new();
	if (!r)
		return;
	r->type = PERF_RECORD_CLOCK;
	r->start_ns = stats_os_ns();
	r->end_ns = r->start_ns;
	record_send();
}
