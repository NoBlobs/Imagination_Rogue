.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

===================
Firmware (Overview)
===================

Implementation of the free Imagination Rogue B-Series GPU firmware in
``src/``. It is written in freestanding GNU C23 (GCC 16, ``-std=gnu23``) and
microMIPS32r2 assembly, linked into a four-segment ELF32 image and packed
into ``build/free_rogue_<b.v.n.c>_v<FWIF>.fw`` (FWIF 1.1) by ``tools/mkfw.py``; the per-GPU code
and constants live in ``src/bvnc/<b.v.n.c>/`` (:doc:`build-and-toolchain`).
Unless a page says otherwise, the runtime behaviour described here is the
one measured on the BXE-2-32 (``36.29.52.182``, SpacemiT K1).

These pages document the source layout, interrupt-driven runtime, toolchain
and compile-time experiment knobs, boot and TLB refill path, client CCB
scheduler and data-master kicks, power/HWR/statistics modules, and the
current bring-up status and experiment log.

The reference of every source file, function and structure, generated
from the comments in ``src/``, is in :doc:`/firmware-source/index`.

.. toctree::
   :maxdepth: 1

   architecture
   build-and-toolchain
   boot-and-runtime
   scheduler-and-kicks
   power-hwr-and-stats
   test-harness
   status-and-experiments
