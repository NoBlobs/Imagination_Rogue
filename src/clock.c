// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Thalles Campagnani
/**
 * The core clock: changes that the host reports, and the clock that the
 * firmware asks for by itself (PDVFS).
 *
 * The firmware can't set the clock: the host owns it. The host always tells
 * the new rate with ``CORECLKSPEEDCHANGE``.
 *
 * **PDVFS is off until the host sends** ``DVFS_CONTROL`` **with a minimum and a
 * maximum frequency.** The firmware then measures how busy the GPU is and asks
 * for another rate with ``FWCCB_CORE_CLK_RATE_CHANGE``, never outside the two
 * limits. The host rounds the rate to one that the hardware has, sets it, and
 * answers with ``CORECLKSPEEDCHANGE``. A boot of the firmware turns PDVFS off
 * again, so the host sends the command after each boot.
 */
/**/
#include "fw.h"
#include "kick.h"

/** How long the load is measured before each decision, in milliseconds. */
#define DVFS_WINDOW_MS          20u
/** Busy time, in percent, from which the maximum frequency is asked for. */
#define DVFS_UP_PERCENT         90u
/** Busy time, in percent, under which a lower frequency is asked for. */
#define DVFS_DOWN_PERCENT       70u
/** The busy time, in percent, that a lower frequency aims at. */
#define DVFS_TARGET_PERCENT     80u
/** How long to wait for the host's answer before asking again, in milliseconds. */
#define DVFS_ANSWER_MS          250u

/** The state of PDVFS. */
static struct {
	/** The limits in Hz; ``max_hz`` is 0 while PDVFS is off. */
	uint32_t min_hz, max_hz;
	/** The last frequency asked for. */
	uint32_t asked_hz;
	/** The host has not answered the last request yet. */
	bool waiting;
	/** ``CR_TIMER`` at the start of the window, and at the last request. */
	uint64_t start, asked;
	/** The total busy time at the start of the window, in ns. */
	uint64_t busy_ns;
} dvfs;

/**
 * Derive the clock-dependent rates from the core clock.
 *
 * Sets ``core_clock_hz``, the GPU timer ticks per millisecond (clock / 256)
 * and the CP0 ``Count`` ticks per millisecond (clock / 2). Neither rate is
 * ever left at zero.
 *
 * Args:
 *     hz: Core clock in Hz; 0 selects 307.2 MHz.
 */
void clock_rates(uint32_t hz)
{
	if (!hz)
		hz = 307200000; /* never run with a zero clock */
	g.core_clock_hz = hz;
	g.timer_ticks_per_ms = hz / 256 / 1000;
	g.count_per_ms = hz / 2 / 1000;
	if (!g.timer_ticks_per_ms)
		g.timer_ticks_per_ms = 1;
	if (!g.count_per_ms)
		g.count_per_ms = 1;
}

/** Start a new window of the load measurement. */
static void dvfs_window(void)
{
	dvfs.start = gpu_timer();
	dvfs.busy_ns = stats_busy_ns();
}

/**
 * Handle ``CORECLKSPEEDCHANGE``.
 *
 * Takes the new clock from the runtime configuration, recomputes the timer
 * rates, moves the pending deadlines to the new rate and re-correlates the
 * GPU and host time. A zero clock is ignored. It is also the host's answer to
 * a request of :c:func:`clock_dvfs_tick`.
 */
void clock_change(void)
{
	uint32_t hz = g.runtime_cfg ? g.runtime_cfg->core_clock_speed : 0;
	uint32_t old = g.core_clock_hz;

	if (!hz)
		return;
	if (hz != old) {
		clock_rates(hz);
		hwr_clock_change(old, hz);
		stats_time_corr();
		perf_clock_change();
	}
	TRACE(SFID_MAIN_93, hz);
	if (dvfs.max_hz) {
		dvfs.waiting = false;
		dvfs_window();
	}
}

/**
 * Handle ``DVFS_CONTROL``: turn PDVFS on or off.
 *
 * Args:
 *     min_hz: The lowest frequency that may be asked for.
 *     max_hz: The highest one. 0 turns PDVFS off, and so does a maximum under
 *         the minimum.
 */
void clock_dvfs_control(uint32_t min_hz, uint32_t max_hz)
{
	memset(&dvfs, 0, sizeof(dvfs));
	if (max_hz >= min_hz && max_hz) {
		dvfs.min_hz = min_hz;
		dvfs.max_hz = max_hz;
		dvfs_window();
	}
	TRACE(SFID_DBG_4, 0xE0950000u | !!dvfs.max_hz, min_hz, max_hz);
}

/**
 * The frequency wanted for a load.
 *
 * Args:
 *     percent: The busy time of the last window, 0 to 100.
 *
 * Returns:
 *     The frequency in Hz, inside the limits.
 */
static uint32_t dvfs_wanted(uint32_t percent)
{
	uint32_t hz = g.core_clock_hz;

	if (percent >= DVFS_UP_PERCENT)
		return dvfs.max_hz;
	if (percent < DVFS_DOWN_PERCENT)
		hz = hz / DVFS_TARGET_PERCENT * percent;
	if (hz < dvfs.min_hz)
		hz = dvfs.min_hz;
	return hz > dvfs.max_hz ? dvfs.max_hz : hz;
}

/**
 * Measure the load and ask the host for another clock, called from the timer
 * tick. Does nothing while PDVFS is off.
 *
 * The same request is not repeated: the host may have no rate closer to it
 * than the one that it has set.
 */
void clock_dvfs_tick(void)
{
	uint64_t now, ns;
	uint32_t ticks, percent, hz;
	struct fwccb_cmd c;

	if (!dvfs.max_hz)
		return;
	now = gpu_timer();
	if (dvfs.waiting) {
		if (now - dvfs.asked < (uint64_t)g.timer_ticks_per_ms * DVFS_ANSWER_MS)
			return;
		dvfs.waiting = false;
		dvfs.asked_hz = 0;
		dvfs_window();
		return;
	}
	ticks = (uint32_t)(now - dvfs.start);
	if (ticks < g.timer_ticks_per_ms * DVFS_WINDOW_MS)
		return;
	if (ticks > g.timer_ticks_per_ms * 1000u) {
		dvfs_window();          /* a recovery held the tick: start again */
		return;
	}
	ns = stats_busy_ns() - dvfs.busy_ns;
	/* busy ns / (window ms * 10^6) in percent; the ns of a window fit in 32 bits */
	percent = (uint32_t)ns / (ticks / g.timer_ticks_per_ms * 10000u);
	if (percent > 100)
		percent = 100;
	dvfs_window();
	hz = dvfs_wanted(percent);
	if (hz == g.core_clock_hz || hz == dvfs.asked_hz)
		return;
	memset(&c, 0, sizeof(c));
	c.cmd_type = ROGUE_CMD_MAGIC(FWCCB_CORE_CLK_RATE_CHANGE);
	c.data[0] = hz;
	if (!fwccb_send(&c))
		return;
	TRACE(SFID_DBG_4, 0xE0950100u | percent, g.core_clock_hz, hz);
	dvfs.asked_hz = hz;
	dvfs.asked = now;
	dvfs.waiting = true;
}
