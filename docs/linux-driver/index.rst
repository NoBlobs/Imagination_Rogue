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
``patches/patches-linux/``, which make one kernel for the BXE-2-32 (SpacemiT K1) and the BXM-4-64 (SpacemiT K3).

What the patches add
====================

.. list-table::
   :header-rows: 1
   :widths: 30 54 16

   * - Group
     - What it has
     - By default
   * - ``00-patches-community-pvr``
     - Firmware version query
     - On
   * - ``01-patches-enable``
     - Experimental GPU IDs, power domains, device trees, defconfig and initial GPU clock rates
     - On
   * - ``02-patches-bugs-fix``
     - Twelve common driver fixes
     - On
   * - ``03-patches-new-features``
     - Context switching
     - Fragments only on K1 and K3
   * - ``04-patches-supported``
     - GPU support promotions for validation
     - Opt in with ``--supported``
   * - ``05-patches-new-features-UAPI1.2``
     - Lost contexts, CPU-cached memory and VM_BIND
     - On
   * - ``06-patches-performance-FWIF1.2``
     - Dynamic clocks and counters
     - Fixed clock, counters off
   * - ``07-patches-new-features-UAPI1.3-FWIF1.2``
     - Job timestamps with supporting firmware
     - On
   * - ``08-patches-experimental``
     - Hard context switch deadline
     - Opt in with ``--until 08``
   * - ``EXTRA/``
     - EEPROM, UFS, display and USB
     - On

Use ``--numbered-only`` to omit board extras or ``--review`` for 00 and 02 alone.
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
     - ``auto``
     - Select by BVNC, use ``none`` or ``all``, or join engine names with underscores.
       Example: ``powervr.ctx_switch=geometry_fragment_compute``. The fourth name is ``tdm``.
       Geometry and compute require matching Mesa fixes. Numeric masks are invalid.
   * - ``hcs_deadline_ms``
     - 0 (folder 08 only)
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
