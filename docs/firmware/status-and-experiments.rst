.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

======================
Status and experiments
======================

State on 2026-12-26, for the BXE-2-32 (SpacemiT K1, Banana Pi BPI-F3) and the
BXM-4-64 (SpacemiT K3, K3 Pico-ITX).

What works
==========

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Feature
     - Verification
   * - ``.fw`` container, MIPS boot, TLB, ``firmware_started``
     - ``FW version v1.2 (build 1 OS)`` (:exp:`E001`, :exp:`E013`)
   * - KCCB, return slots, MTS tasks
     - :exp:`E016`, :exp:`E018`
   * - Runtime PM and warm boot
     - Full ``IDLE → FORCED_IDLE → OFF → power off → warm boot`` cycle
       (:exp:`E005`)
   * - Compute, transfer
     - :exp:`E023`, :exp:`E042`; transfers beside multisampled renders on the
       BXM-4-64: :exp:`36.56.104.183/E006`
   * - Geometry and fragment, render-target arrays, partial renders
     - :exp:`E041`, :exp:`E048`, :exp:`E068`, :exp:`E073`
   * - Hardware recovery (HWR), reset notifications
     - :exp:`E019`, :exp:`E043`, :exp:`E070`, :exp:`E074`, :exp:`E084`,
       :exp:`E085`, :exp:`E086`, :exp:`E093`
   * - Preemption of fragments and compute
     - :exp:`E090`, :exp:`E092`, :exp:`36.56.104.183/E007`; on by default with the patches for Linux
   * - Preemption of geometry, forced preemption
     - :exp:`E095`, :exp:`E096`, :exp:`36.56.104.183/E007`; both off by default
   * - Clock that follows the load, performance counters
     - :exp:`E097`, :exp:`E098`, :exp:`36.56.104.183/E007`; off by default. The clock that follows the load has not run on the
       BXM-4-64
   * - Statistics, HWR log, time correlation, timestamps
     - :exp:`E025`, :exp:`E072`
   * - ``testGpuFwVulkan all``
     - 64 of 64 on both GPUs (:doc:`/acceptance-tests/testgpufwvulkan`)
   * - ``testGpuFwLinuxPvr``
     - 112 of 113 on both GPUs; ``sys-suspend`` cannot run on these boards (:doc:`/acceptance-tests/testgpufwlinuxpvr`)

Open items and next steps
=========================

Waiting for an answer about the GPU (``docs/questions.md``):

* values that the specification of the BXM-4-64 does not have (Q46);
* what both GPUs can do for OpenGL 4.6 and OpenGL ES 3.2 without emulation (Q63 to Q72).

The device tree of our kernel sets the GPU of the K3 to 1 GHz. Without it, it runs at the 307.2 MHz of the reset
(:exp:`36.56.104.183/E007`). Our suites also pass at 1228.8 MHz, its highest clock, and so do the samples
of the CTS, after the correction of a hang at barriers that was in Mesa (:exp:`36.56.104.183/E008`,
:exp:`36.56.104.183/E009`). On the K1 (:exp:`E046`, :exp:`E055`) every suite passes at
307.2 and 819.2 MHz, and 1 GHz corrupts data (:exp:`E091`) unless the core gets more
voltage than its documents allow (:exp:`E094`), so the device tree of our
kernel sets 819.2 MHz.

Clean-room rules
================

Every experiment in :lr:`docs/logRefs/ <>` observes **this firmware** and
the GPU hardware it drives through the public host driver and ``/dev/mem``:

* Never read, run or disassemble the vendor firmware (``rogue_*.fw``,
  ``rgx.fw*``), its dumps or captures.
* Never read vendor DDK / proprietary driver sources or headers.
* Never modify :dc:`docsClean/ <README>`; send specification gaps back via
  ``docs/questions.md``.

Experiment index
================

Each GPU has its own list, with the date, the question and the result of every
experiment: :lr:`BXE-2-32 <36.29.52.182/README.md>` and
:lr:`BXM-4-64 <36.56.104.183/README.md>`.
