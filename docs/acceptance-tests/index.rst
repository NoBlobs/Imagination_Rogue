.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

================
Acceptance tests
================

The test suites a firmware build must pass before it is called good. Each one
drives the firmware through a different layer of the host stack, so a failure
points at a different place:

.. list-table::
   :header-rows: 1
   :widths: 24 30 46

   * - Suite
     - Goes through
     - Checks
   * - :doc:`testGpuFwVulkan <testgpufwvulkan>`
     - Vulkan (Mesa ``pvr``), kernel, firmware
     - Rendering, compute, transfers, sync, power and recovery, every result
       checked on the CPU
   * - :doc:`testGpuFwLinuxPvr <testgpufwlinuxpvr>`
     - kernel (DRM UAPI), firmware; no Mesa
     - Kernel/firmware object lifecycle, invalid arguments, runtime PM,
       recovery, and replays of recorded workloads
   * - :doc:`IGT GPU Tools <igt>`
     - kernel (DRM core)
     - The generic DRM tests that apply to a render-only device
   * - :doc:`Mesa Vulkan CTS <mesa-cts>`
     - Vulkan (Mesa ``pvr``), kernel, firmware
     - The Khronos Vulkan conformance suite, run the way Mesa's CI runs it

All of them run on the board with the clean-room firmware only. The host stack
is the kernel with the patches of ``patches/linux-patches/`` and Mesa with the ones
of ``patches/mesa-patches/`` (:doc:`/linux-driver/index`, :doc:`/mesa-driver/index`).

State on 2026-12-26
===================

.. list-table::
   :header-rows: 1
   :widths: 26 37 37

   * - Suite
     - BXE-2-32 (K1)
     - BXM-4-64 (K3)
   * - testGpuFwVulkan
     - 93 of 93 pass, 64 of them in ``all``
     - 93 of 93 pass, 64 of them in ``all``
   * - testGpuFwLinuxPvr
     - 112 of 113 pass; ``sys-suspend`` cannot run on this board
     - 112 of 113 pass; ``sys-suspend`` cannot run on this board
   * - IGT GPU Tools
     - Not run
     - Not run
   * - Vulkan CTS
     - Two samples of about 10000 cases: all of the 1997 and 1996 supported ones pass
     - Two samples of about 10000 cases: all of the 1997 and 1996 supported ones pass

Mesa has more tests of its own, for the features that the patches add: see
:doc:`/mesa-driver/build-and-debug`.

.. toctree::
   :maxdepth: 1

   testgpufwvulkan
   testgpufwlinuxpvr
   igt
   mesa-cts
