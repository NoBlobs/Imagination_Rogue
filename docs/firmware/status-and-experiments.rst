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
     - :exp:`E019`, :exp:`E043`, :exp:`E070`, :exp:`E074`, :exp:`E084`,
       :exp:`E085`
   * - Statistics, HWR log, time correlation, timestamps
     - :exp:`E025`, :exp:`E072`
   * - ``testGpuFwVulkan all``
     - Version 0.4: 62 of 62 on the BXE-2-32, 61 of 61 on the BXM-4-64 (:doc:`/acceptance-tests/testgpufwvulkan`)
   * - ``testGpuFwLinuxPvr``
     - 112 of 113 on the BXE-2-32; ``sys-suspend`` cannot run there (:doc:`/acceptance-tests/testgpufwlinuxpvr`)

Open items and next steps
=========================

Waiting for an answer about the GPU (``docs/questions.md``):

* values that the specification of the BXM-4-64 does not have (Q46);
* whether the host is told about a render that is discarded after a reset (Q54);
* how many registers a fragment task with several samples can use (Q53). On the
  BXE-2-32 it is 384 (:exp:`E083`), and Mesa uses the same on the BXM-4-64.

Implemented from the answers and tested on the BXE-2-32, but **not run on the
BXM-4-64 yet**:

* the sequence that changes the owner of a page catalogue slot (Q51,
  :exp:`E076`), for the **transfers that hang with more than 7 contexts**
  (:exp:`36.56.104.183/E006`);
* the state of the parameter manager over a **power-off between a geometry and
  its fragment** (Q47, :exp:`E075`);
* the sample positions, written to ``0x0FA8`` only (Q52, :exp:`E076`).

Still different on the BXM-4-64:

* an MMU cache invalidation waits for the running tasks (``drain_tasks()`` in
  ``src/mmu.c``, never run on a board). The answer to Q48 says that this is not
  needed; it stays until the **page faults** of :exp:`36.56.104.183/E004` are gone
  without it;
* a **hang without a page fault** is only found by the 30 s deadline. The progress
  check of the BXE-2-32 (Q45, :exp:`E074`) is off there.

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
