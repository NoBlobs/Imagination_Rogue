.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

===================
Firmware (Overview)
===================

The free firmware for the Imagination Rogue B-Series GPUs. It runs on the small MIPS processor
inside the GPU, and is what makes the GPU work: it starts the units, gives them the jobs that
the kernel sends, chooses which job runs, answers the interrupts, and recovers the GPU when a
job hangs. The kernel driver never starts a job by itself (:doc:`/linux-driver/index`).

.. code-block:: text

   powervr.ko
      │  commands and jobs, in shared memory (FWIF 1.2)
   firmware ─── kccb, sched ── kick, geom, frag, pm ── hwr, power, clock, perf
      │  registers and interrupts
   geometry · fragment · compute · transfer

What it does
============

.. list-table::
   :header-rows: 1
   :widths: 24 60 16

   * - Part
     - What it does
     - By default
   * - Jobs
     - Geometry, fragment, compute and transfer, of up to 256 contexts, with fences between them
       (:doc:`scheduler-and-kicks`)
     - On
   * - Memory of the geometry
     - Gives pages to the Parameter Manager. When there are no more, it asks the kernel for them, or
       draws what there is and goes on (partial render)
     - On
   * - Preemption
     - Stores a job that runs, to let an urgent one go first (:exp:`E092`, :exp:`E095`)
     - Fragments and compute on, geometry off, transfers never
   * - Recovery
     - Finds a hang or a page fault, resets the GPU, and tells the kernel which contexts
       lost work. The others go on (:doc:`power-hwr-and-stats`)
     - On
   * - Forced preemption
     - Resets the GPU if a job takes too long to store. That job is lost (:exp:`E096`)
     - Off
   * - Power
     - Lets the kernel turn the GPU off when it is idle, and starts again with the next job
     - On
   * - Clock
     - Chooses the clock by the load, between two limits (:exp:`E097`)
     - Off
   * - Performance counters
     - Writes a record for each job (:exp:`E098`)
     - Off
   * - Times
     - Use of the GPU, start and end of each job, timestamps for Vulkan
     - On

"By default" is with our kernel, which chooses the preemption, the clock and the counters
(:doc:`/linux-driver/index`). Without its patches, nothing is preempted and the clock is fixed.

How it is made
==============

* Freestanding GNU C23 and microMIPS32r2 assembly, in ``src/``. There is no operating system, no
  threads and no main loop: everything runs in interrupts (:doc:`architecture`).
* One tree for both GPUs. What is different is in ``src/bvnc/<b.v.n.c>/``.
* ``make`` gives ``build/free_rogue_<b.v.n.c>_v1.2.fw``, the file that the kernel
  loads (:doc:`build-and-toolchain`).
* It is a clean-room implementation: the firmware of the manufacturer is never read or run
  for it (:doc:`status-and-experiments`).

State
=====

On the BXE-2-32 (``36.29.52.182``, SpacemiT K1), all of the tests that the board can run pass. The
BXM-4-64 (``36.56.104.183``, SpacemiT K3) ran an older version, and has not run
what was added since 2026-12-25. The results are in :doc:`/acceptance-tests/index`, and what is open in
:doc:`status-and-experiments`.

Unless a page says otherwise, the behaviour described here was measured on the BXE-2-32.

Pages
=====

The reference of every source file, function and structure, generated from the comments in
``src/``, is in :doc:`/firmware-source/index`.

.. toctree::
   :maxdepth: 1

   architecture
   build-and-toolchain
   boot-and-runtime
   scheduler-and-kicks
   power-hwr-and-stats
   status-and-experiments
