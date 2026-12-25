.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

======================
Status and experiments
======================

State on 2026-12-25, for the BXE-2-32 (SpacemiT K1, Banana Pi BPI-F3) and the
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
     - :exp:`E019`, :exp:`E043`, :exp:`E070`
   * - Statistics, HWR log, time correlation, timestamps
     - :exp:`E025`, :exp:`E072`
   * - ``testGpuFwVulkan all``
     - 51 of 51 with version 0.3 on both GPUs, 61 of 61 with version 0.4 on the
       BXM-4-64 (:doc:`/acceptance-tests/testgpufwvulkan`)

Open items and next steps
=========================

Waiting for an answer about the GPU (``docs/questions.md``):

* **Transfers that hang with more than 7 contexts** on the BXM-4-64 (Q51,
  :exp:`36.56.104.183/E006`).
* **Page faults when the MMU caches are invalidated during a job** on the
  BXM-4-64 (Q48, :exp:`36.56.104.183/E004`).
* **Power-off between a geometry and its fragment** (Q47, :exp:`E071`).
* **Hangs without a page fault** are only found by the 30 s deadline (Q45,
  :exp:`E070`).
* **Forced context switches** (Q44, :exp:`E059`) and values that the
  specification of the BXM-4-64 does not have (Q46).
* **Sample positions**: which jobs write them (Q52). Nothing fails now.

In the default build, but **not run on a board yet**:

* the choice of the least recently used page catalogue slot (``bif_victim()`` in
  ``src/kick.c``, both GPUs);
* the write of the sample positions for transfers with one sample, on the
  BXE-2-32 only: it passes on the BXM-4-64 (:exp:`36.56.104.183/E006`);
* the wait for the running tasks before an MMU cache invalidation
  (``drain_tasks()`` in ``src/mmu.c``, BXM-4-64 only).

Not measured: the clock of the GPU of the K3. The mainline driver doesn't change
it, and it was only measured on the K1 (:exp:`E046`, :exp:`E055`).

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
