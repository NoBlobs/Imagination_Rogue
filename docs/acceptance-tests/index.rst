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
is the kernel built from ``patchs-linux/`` and Mesa built from
``patchs-mesa/`` (see :doc:`/firmware/build-and-toolchain`).

.. toctree::
   :maxdepth: 1

   testgpufwvulkan
   testgpufwlinuxpvr
   igt
   mesa-cts
