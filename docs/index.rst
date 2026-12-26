.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

======================================================
Imagination Rogue B-Series free firmware documentation
======================================================

This is the project documentation for the free (GPLv3, GNU C23) firmware that
runs on the internal MIPS microcontroller of **Imagination Rogue B-Series**
GPUs. It is a clean-room implementation running under the mainline
Linux ``powervr`` driver (with the experimental BVNC entry and the SoC
enablement; bug fixes and the additions for Vulkan 1.4 are optional patches) and the Mesa ``pvr`` Vulkan driver. One source tree builds a
firmware per GPU core (``make BVNC=<b.v.n.c>``, :doc:`firmware/build-and-toolchain`):

.. list-table::
   :header-rows: 1
   :widths: 22 18 16 44

   * - GPU
     - BVNC
     - SoC
     - State
   * - **BXE-2-32**
     - ``36.29.52.182``
     - SpacemiT K1
     - Runs Vulkan on the board (status below)
   * - **BXM-4-64**
     - ``36.56.104.183``
     - SpacemiT K3
     - Runs Vulkan on the board, with the same results
       (:exp:`36.56.104.183/E003`)

The documentation is written directly from the implementation in ``src/``,
the host integration on the ``IMG-BXE-2-32`` Linux branch, and black-box
board experiments recorded in :lr:`docs/logRefs/ <>`. It complements — and
never modifies — the read-only clean-room specifications, one per GPU:
:dc:`docsClean/BXE-2-32/ <README>` and :dcm:`docsClean/BXM-4-64/ <README>`.

Clean-room sources used by the clean team:

* the clean specification of each GPU in ``docsClean/<gpu>/``;
* the public upstream Linux ``drm/imagination`` headers and driver;
* public Mesa (``pvr`` Vulkan driver and ``rogue_cr.xml``);
* public MIPS32r2 / microMIPS architecture documents;
* black-box experiments on the board with **this** firmware
  (:lr:`docs/logRefs/ <>`).

Gaps in the specification are sent back as questions in ``docs/questions.md``
or investigated through experiments on our own firmware.

.. toctree::
   :maxdepth: 2
   :caption: Contents

   hardware/index
   linux-driver/index
   mesa-driver/index
   firmware/index
   firmware-source/index
   acceptance-tests/index
   Git Repository <https://github.com/NoBlobs/Imagination_Rogue>

Current status
==============

State on 2026-12-25, for both GPUs unless noted: the BXE-2-32 on a Banana Pi BPI-F3
(SpacemiT K1) and the BXM-4-64 on a K3 Pico-ITX (SpacemiT K3), Linux 7.4 with the
patches of ``patchs/patchs-linux``, and Mesa ``pvr`` with the ones of
``patchs/patchs-mesa``. The BXM-4-64 has not run the firmware and the patches of that day yet:
its last run is of 2026-12-24.

.. list-table::
   :header-rows: 1
   :widths: 32 68

   * - Area
     - State
   * - Boot, MIPS TLB/remap, ``firmware_started`` handshake, trace buffer
     - Works (``FW version v1.2 (build 1 OS)``)
   * - Kernel CCB, FWCCB, host IRQ
     - Works
   * - Client CCB, UFO fences/updates, BIF slots
     - Works. With more than 7 contexts at the same time the BXM-4-64 sometimes
       hangs a transfer (:exp:`36.56.104.183/E006`, Q51)
   * - Runtime PM (idle → power off → warm boot)
     - Works. Between a geometry and its fragment, only the BXE-2-32 is known to keep the
       render (:exp:`E071`, :exp:`E075`, Q47)
   * - Compute, transfer
     - Work
   * - Geometry and fragment, render-target arrays, partial renders
     - Work. Partial renders need a patch for Mesa (:exp:`E073`)
   * - Hardware recovery (HWR)
     - Works. A hang without a page fault is found in 0.1 to 0.4 s on the BXE-2-32
       (:exp:`E074`), and by the 30 s deadline on the BXM-4-64. Work of others that is lost
       in the reset is reported to them (:exp:`E085`)
   * - Statistics, time correlation, timestamps of jobs
     - Work. Timestamps need the kernel patches (:exp:`E072`)
   * - Preemption (context switch)
     - Works on the BXE-2-32. Fragments and compute are on by default with our kernel patches,
       geometry is off (:exp:`E092`, :exp:`E095`)
   * - Clock that follows the load, performance counters
     - Work on the BXE-2-32, off by default (:exp:`E097`, :exp:`E098`)
   * - ``testGpuFwVulkan all``
     - No failure on either GPU (:doc:`acceptance-tests/testgpufwvulkan`)
   * - ``testGpuFwLinuxPvr``
     - 112 of 113 pass, and one cannot run, on the BXE-2-32 (:doc:`acceptance-tests/testgpufwlinuxpvr`)

See :doc:`firmware/status-and-experiments` for what is open.

Provenance labels
=================

Register and hardware tables cite where each offset, name or behaviour comes
from:

**P** (public)
   Public upstream Linux ``drm/imagination`` headers (``pvr_rogue_cr_defs.h``,
   ``pvr_rogue_fwif*.h``) or public Mesa (``rogue_cr.xml``).
**S** (spec) / **O** (spec observation) / **D** (spec statement)
   The clean-room specification in :dc:`docsClean/ <README>`.
**E** (experiment)
   Established by black-box experiment on the board with this firmware,
   recorded in :lr:`docs/logRefs/ <>`.

Licenses
========

Each part of this documentation carries its own SPDX license identifier on its
first line:

* ``hardware/`` — ``CC-BY-SA-4.0`` (matching :dc:`docsClean/ <README>`);
* ``linux-driver/`` — ``GPL-2.0-only`` (matching the Linux kernel);
* ``mesa-driver/`` — ``MIT`` (matching Mesa);
* ``firmware/``, ``firmware-source/``, ``acceptance-tests/`` and the top-level Sphinx files —
  ``GPL-3.0-or-later`` (matching the project ``LICENSE``).
