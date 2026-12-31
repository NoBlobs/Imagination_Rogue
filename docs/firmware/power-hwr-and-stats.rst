.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

=================================
Power, HWR, statistics and trace
=================================

Power management (``src/power.c``)
==================================

``update_pow_state()`` keeps ``sysdata.pow_state`` accurate: ``ON`` while any
DM is busy or any context has pending commands, ``FORCED_IDLE`` under a host
forced-idle request, and ``IDLE`` otherwise.

``pow_handle()`` handles ``KCCB_POW`` requests and signals completion by
writing ``1`` to ``*fwptr(osdata.power_sync_fw_addr)``:

* ``FORCED_IDLE_REQ`` (force/timeout): sets ``g.forced_idle = true``,
  ``pow_state = FORCED_IDLE``, sync = ``1``.
* ``FORCED_IDLE_REQ`` (cancel): clears ``g.forced_idle``, restores
  ``pow_state = IDLE``, sync = ``1``.
* ``OFF_REQ``: traces ``POW_59`` and ``MAIN_145``/``MAIN_144``, saves the state
  of the parameter manager (``pm_power_off_save()``), flushes the whole SLC (``bvnc_pow_off()``), calls ``tlb_flush_dynamic()``, sets
  ``pow_state = OFF``, masks the CP0 timer interrupt, sets
  ``g.powered_off = true``, sync = ``1``.
* ``NUM_UNITS_CHANGE`` / ``APM_LATENCY_CHANGE``: acknowledges with sync =
  ``1``.

A render whose fragment is kicked after a power-off keeps its state: the stack
pointers and catalogue bases go to the HWRTData and the free lists are stored at
``OFF_REQ``, and the next kick loads them again (:exp:`E075`). Both GPUs pass without the
kernel patch ``02-patches-bugs-fix/06-power-between-geometry-and-fragment``
(:exp:`36.56.104.183/E007`), which keeps the GPU on until the fragment is submitted. With this
firmware it is only a second protection.

Per-job dust power (``POW_RASCALDUST``) is not needed because mainline
``powervr`` does not enable it; dusts are powered on at boot and after HWR.

Hardware recovery (``src/hwr.c``)
=================================

Triggered by either:

* ``EVENT_STATUS.MMU_PAGE_FAULT`` (``kick_events()`` first traces ``HWR_80``
  with ``BIF_FAULT_BANK0_MMU_STATUS`` and ``REQ_STATUS``), or
* ``hwr_watchdog()`` on the 1 ms timer tick whenever a DM has been busy for
  longer than its context's ``max_deadline_ms`` (30 s from mainline host,
  30 s fallback; :exp:`E021`), or
* ``progress_check()``, on the same tick, when nothing moved in a DM for several
  checks (``BVNC_PROGRESS_CHECK``; :exp:`E074`, :exp:`36.56.104.183/E007`). It samples the
  registers and the USC slots of the DM every 31250 ticks of ``CR_TIMER``: about
  0.1 s for a geometry, fragment or transfer, and 0.4 s for compute. A shader that
  waits for memory changes the state of its slots in few of the reads, so a check
  reads them up to 32 times before it says that nothing moved (:exp:`E084`), or
* ``pm_error_recover()``, when a poll of the parameter manager ends without its value
  (``pm_poll()``: 78125 ticks of ``CR_TIMER``, twice as many for ``PM_3D_MEM_FREE``;
  Q57, :exp:`E093`). The kick or the completion stops there, its job stays marked as
  running, and the scheduler resets the GPU before it starts anything else. All of the
  jobs that run are innocent, and the log of recoveries has the register.

Every data master that runs at the reset loses its command. Only the one that
caused it is reported as guilty, with the fault address; the others are
reported as innocent (:exp:`E070`). If several ran at a lockup, none can be
blamed and all are reported as innocent. An endless loop makes progress, so only
the deadline ends it.

A render that only waits can be lost too: its geometry is done, and the reset loses
the pages. When the host marks its HWRTData as ``HWR``, ``hwrt_discard()`` retires the
fragment job without running it (Q42) and reports its context as innocent
(:exp:`E085`). The reference does not report it (Q54).

A context store is forced when it takes longer than ``runtime_cfg.hcs_deadline_ms``
(:exp:`E096`). It is 0 by default, which is never; the reference ignores it (Q44). The
forced switch is a recovery: the interrupted job is lost, with the reset reason 5.

``hwr_recover()`` executes the reset sequence (:dc:`hardware-recovery`,
:exp:`E019`, where it took about 0.28 ms):

1. Clear ``HARDWARE_OK`` and set ``RESET_IN_PROGRESS`` in
   ``sysdata.hwr_state_flags``.
2. Stall the BIF and wait for it, invalidate the MMU caches and the SLC, and wait for idle.
3. Clear ``PM_PARTIAL_RENDER_ENABLE = 0``.
4. Pulse ``SOFT_RESET`` via broadcast (leaves the MIPS core and MTS wrapper
   running). On the BXE-2-32: ``0xF3FFFC1D`` / ``0xFFEFFFF8``, then the high word
   with bit 2, then ``0x13FFFC1D`` / ``0xFFEFFE00``, then ``0``.
5. Re-run ``gpu_power_on()`` and ``gpu_units_init()``, end the stall, then ``bif_rebuild()``. Steps 2 to 5,
   without the last call, are ``bvnc_hwr_reset()`` (``seq.c``).
6. Clear all GPU events and discard the running command on every busy DM
   (its trailing UFO updates still execute so host fences complete).
7. Record a ``rogue_hwrinfo`` entry and queue a FWCCB
   ``CONTEXT_RESET_NOTIFICATION`` for each discarded command (:exp:`E025`).
8. Restore ``HARDWARE_OK | DM_RUNNING_OK``, increment ``CR_DBG_HWR_COUNT``,
   and reschedule.

If the reset fails three times (:exp:`E086`), the recovery still ends like this, but sets
``FW_FAULT`` and starts no new work. When no data master is busy it asks the host for a
restart (``REQUEST_GPU_RESTART``), once. After the warm boot, ``sched_init()`` keeps the contexts
that still have commands and runs them, because the host does not kick them again. This was only
tested with a firmware that counts good resets as failed.

Traces emitted during recovery: ``HWR_32``, ``HWR_28``, ``HWR_61``,
``MAIN_27``, ``HWR_14``, ``HWR_25`` and ``HWR_62``.

Statistics and HWR reporting (``src/stats.c``)
==============================================

Verified in :exp:`E025`:

* **Time correlation**: appends an entry to ``gpu_util_fwcb.time_corr[]`` at
  every boot and on ``KCCB_CORECLKSPEEDCHANGE``, then bumps
  ``time_corr_seq_count``. A host that wants timestamps adds an entry with its
  own time after each boot.
* **Timestamps** (:exp:`E072`): ``POST_TIMESTAMP`` writes the time in
  nanoseconds, counted from the newest entry of ``time_corr[]``, and then a word
  that says that it is available, to a GPU address of the client
  (``gpu_write_timestamp()`` in ``src/mmu.c``). The payload of the command is
  **local** (``struct cmd_post_timestamp``): the public header only names the
  command. The kernel patch is ``patches-linux/07-patches-new-features-UAPI1.3-FWIF1.2/01-job-timestamp``.
* **Utilisation**: accumulates elapsed nanoseconds into
  ``stats_counters[ACTIVE | BLOCKED | IDLE]``, updates
  ``last_word = time | state``, updates ``sysdata.start_idle_time`` on idle,
  and traces ``POW_2``, ``POW_22`` and ``DBG_20``.
* **HWR log & FWCCB**: populates ``rogue_hwrinfo`` (first 8 entries kept,
  last 8 ring-buffered, plus per-DM counters) and sends FWCCB
  ``CONTEXT_RESET_NOTIFICATION`` (105).

Clock (``src/clock.c``)
=======================

``clock_change()`` handles ``CORECLKSPEEDCHANGE``. The host sets the clock, also
while jobs run, and the firmware only needs the frequency to count time.

The firmware can choose the clock too. It does nothing until the host sends
``DVFS_CONTROL`` (240, **local**) with the lowest and the highest frequency, after each
boot. Then ``clock_dvfs_tick()`` looks at the load of each 20 ms: from 90 % on it asks
for the maximum, and below 70 % for the clock that would give 80 %. The request is the
public ``CORE_CLK_RATE_CHANGE`` (108), and the host answers with ``CORECLKSPEEDCHANGE``
(:exp:`E097`).

Performance counters (``src/perf.c``)
=====================================

The host gives a buffer in ``runtime_cfg.hwperf_buf_fw_addr``, with what each counter
counts, and sends ``HWPERF_UPDATE_CONFIG``. The firmware reads the counters at the start
and at the end of each job and writes a record to the ring of the buffer
(``struct perf_record``, **local**). If the ring is full, the record is lost and counted.
Without a buffer it reads no counter (:exp:`E098`).

Trace points emitted (``src/util.c``)
=====================================

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - SFID
     - Event
   * - ``DBG_4``
     - Pre-init MTS register snapshot; ``0xDEAD00cc, EPC, BadVAddr`` on fatal
       exception
   * - ``POW_7``, ``MAIN_69``
     - Dust power on; ``GPU Units init (# mask: …)``
   * - ``POW_23``, ``MAIN_176``
     - End of firmware init
   * - ``MTS_19`` / ``MTS_17``
     - KCCB command picked / return value
   * - ``MAIN_14``
     - ``KICK``: new write offset, DM, context
   * - ``MTS_9``
     - Task dispatched to a DM
   * - ``BIF_14``, ``BIF_19``
     - Memory context bound to a BIF slot
   * - ``MAIN_122`` / ``MAIN_6``
     - Compute kick / compute finished
   * - ``MAIN_4``
     - 3D transfer (``TQ_3D``) finished
   * - ``MAIN_22``
     - UFO update
   * - ``MAIN_171`` / ``MAIN_172``
     - Bad cCCB command / unimplemented task retired immediately
   * - ``MAIN_93``
     - Clock speed change
   * - ``POW_2``, ``POW_22``, ``POW_19``, ``POW_59``, ``POW_6``,
       ``MAIN_145``, ``MAIN_144``
     - Idle timer and power-state transitions
   * - ``HWR_13``
     - ``cr_poll32`` timeout (also stored in ``sysdata.cr_poll_*``)
   * - ``HWR_80``, ``HWR_32``, ``HWR_28``, ``HWR_61``, ``MAIN_27``,
       ``HWR_14``, ``HWR_25``, ``HWR_62``
     - MMU fault dump and HWR sequence
   * - ``MAIN_90``
     - FWCCB ring full
   * - ``CSW_*``
     - Preemption: ``CSW_38`` says who asks whom, ``CSW_11``/``5``/``17`` that the store of a fragment, compute or
       geometry job started, ``CSW_7``/``1``/``13`` that it was stored, ``CSW_8``/``2``/``14`` that it goes on
   * - ``HWR_60``, ``MAIN_132``
     - A store that took longer than ``hcs_deadline_ms``
   * - ``SPM_*``, ``PM_*``, ``RTD_*``
     - Out of memory, partial renders, loads and stores of the free lists
