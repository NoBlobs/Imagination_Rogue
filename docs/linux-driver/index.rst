.. SPDX-License-Identifier: GPL-2.0-only
.. Copyright (C) 2026 Thalles Campagnani

=======================
Linux Driver (Overview)
=======================

``powervr`` (``drivers/gpu/drm/imagination/``) is the driver of Linux for PowerVR GPUs. It gives power and
a clock to the GPU, loads the firmware, manages the memory of each program, and passes the jobs of
Mesa to the firmware. It does not start the jobs on the GPU: the firmware does
(:doc:`/firmware/index`).

.. code-block:: text

   Mesa pvr
      │  ioctls (UAPI 1.2)
   powervr.ko ─── memory (VM), jobs and sync objects, power, clock
      │  shared memory (FWIF 1.2)
   firmware of this repository
      │  registers
   GPU

These pages describe the driver as this project uses it: Linux 7.4 with the patches of
``patchs/patchs-linux/``, which make one kernel for the BXE-2-32 (SpacemiT K1) and the BXM-4-64 (SpacemiT K3).

What the patches add
====================

.. list-table::
   :header-rows: 1
   :widths: 30 54 16

   * - Group
     - What it has
     - By default
   * - ``patchs-enable-k1-bxe_2_32``, ``patchs-enable-k3-bxm_4_64``
     - The power domain, the device tree, the number of each GPU, and the ported K1 HDMI display driver
     - On
   * - ``patchs-community-*``
     - Work of others that is not in Linux yet. ``-pvr`` lets Mesa ask for the version of the firmware,
       and ``-k3`` has the drivers of the UFS and of the display
     - On
   * - ``patchs-bug-fix``
     - Eleven bugs of the driver. Three of them can be triggered by any program
     - On
   * - ``patchs-vk1.4``
     - What Mesa needs for Vulkan 1.4: lost contexts, timestamps, memory cached on the CPU, and
       changes of the memory map in the order of the queue (``VM_BIND``)
     - On
   * - ``patchs-experimental``
     - The parameters for the preemption
     - Fragments and compute
   * - ``patchs-performance``
     - The clock that follows the load, and the performance counters
     - Off

Only the first group is needed to start the GPU. All of the results of this project are with all of the groups.
The display of the K3 and the ported HDMI display of the K1 were added on 2026-12-29: the results before
:exp:`36.56.104.183/E010` don't have them.

Parameters
==========

They are read when the module is loaded, also from the command line of the kernel (GRUB), as
``powervr.dvfs=linux``:

.. list-table::
   :header-rows: 1
   :widths: 28 14 58

   * - Parameter
     - Default
     - What it does
   * - ``exp_hw_support``
     - 0
     - 1 is **required**: the driver still calls both GPUs experimental
   * - ``ctx_switch``
     - ``0xC``
     - What can be preempted: ``0x2`` geometry, ``0x4`` fragments, ``0x8`` compute. Compute and geometry need
       our Mesa (:exp:`E092`, :exp:`E095`)
   * - ``hcs_deadline_ms``
     - 0
     - Resets the GPU if a preemption takes longer. The job that is stopped is lost (:exp:`E096`)
   * - ``dvfs``
     - ``fixed``
     - ``linux`` or ``firmware`` chooses who changes the clock with the load. ``fixed`` uses the clock of
       the device tree, 819.2 MHz on the K1 and 1 GHz on the K3 (:exp:`E097`)
   * - ``dvfs_min_mhz``, ``dvfs_max_mhz``
     - 0
     - The limits of the clock. 0 is the lowest and the highest of the device tree

The performance counters are not a parameter: ``tools/pvr-perf.py`` turns them on while it reads them
(:exp:`E098`).

Versions
========

The interface with Mesa (UAPI) and the one with the firmware (FWIF) are both **1.2**. They stay at 1.2 when
something is added, so a program asks for each feature (:doc:`uapi`). Build the kernel, Mesa and the
firmware from the same revision of this repository.

State
=====

On the BXE-2-32, 112 of the 113 tests of testGpuFwLinuxPvr pass, and the other one can't run on that board
(:doc:`/acceptance-tests/testgpufwlinuxpvr`). The BXM-4-64 runs the same patches
(:exp:`36.56.104.183/E007`), but its clock can't change, because our device tree has no frequencies for it yet.

Pages
=====

.. toctree::
   :maxdepth: 1

   role
   kernel-integration
   uapi
   fw-container-and-abi
   host-protocol
   testing-and-workflow
