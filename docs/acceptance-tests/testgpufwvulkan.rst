.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

=================
testGpuFwVulkan
=================

`testGpuFwVulkan <https://github.com/NoBlobs/testGpuFwVulkan>`_ is the main Vulkan
test battery of the firmware. It has no window: its workloads go through Mesa ``pvr``,
the ``powervr`` kernel driver and the firmware, and **every result is checked on the
CPU**, pixel by pixel or word by word.

A test passes only if every fence signals in time and every value read back is right. A
firmware that skips work or draws garbage fails, even when nothing faults.

The battery is in its own repository, next to this one (``../testGpuFwVulkan``), and is
the same for both GPUs. It uses only the public Vulkan API. The expected values were
also checked on the GPU of a PC (:exp:`E044`).

Build and run
=============

It needs GCC 14 or newer, the Vulkan headers and loader, and ``glslangValidator``:

.. code-block:: sh

   make                                      # build/testGpuFwVulkan
   export VK_DRIVER_FILES=$HOME/mesa-dev/share/vulkan/icd.d/powervr_mesa_icd.riscv64.json
   export PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1
   build/testGpuFwVulkan -k all              # goes on after a failure
   build/testGpuFwVulkan -k -L 60 group:hwr group:prio
   build/testGpuFwVulkan -j bigpb -t 2M      # one test, with a line of JSON
   build/testGpuFwVulkan list

``tools/deploy.sh testGpuFwVulkan`` sends the sources to the board and builds them there. All of
the options are in the ``README.md`` of the suite. ``-B FILE`` compares the results with those
of another run, and then only a test that got worse is a failure.

.. list-table::
   :header-rows: 1
   :widths: 16 84

   * - Exit code
     - Meaning
   * - ``0``
     - Pass
   * - ``1``
     - A value is wrong
   * - ``2``
     - A fence did not signal in time
   * - ``3``
     - The device was lost
   * - ``4``
     - Error in the setup, or a wrong option
   * - ``77``
     - Skipped

Tests
=====

``all`` runs every group except ``hwr``, ``prio`` and ``bench``.

.. list-table::
   :header-rows: 1
   :widths: 12 44 44

   * - Group
     - Tests
     - Parts of the firmware
   * - ``render``
     - ``multiframe``, ``pre-ta``, ``bigpb``, ``bigpb-layers``, ``partial-render``,
       ``input-attach``, ``rta``, ``zs-load``, ``msaa``, ``mrt``, ``sizes``,
       ``render-cread``, ``vertex``, ``indirect``, ``queries``, ``formats``,
       ``secondary``, ``multiview``, ``raster``, ``load-store-none``, ``local-read``,
       ``vertex-ext``
     - Geometry and fragment jobs, both HWRT data of a render target, layers. ``bigpb`` and
       ``partial-render`` run out of parameter memory: the free list grows, then a partial
       render
   * - ``second``
     - ``second-same``, ``second-resubmit``, ``second-newfb``, ``second-newall``,
       ``second-compute``, ``second-xfer``, ``second-split``, ``second-barrier``
     - A second render after other work
   * - ``compute``
     - ``pre-cdm``, ``resources``, ``compute-dims``, ``subgroups``, ``bda``, ``overlap``,
       ``alone``
     - Compute jobs, alone and next to renders. ``alone``: a dispatch with a barrier runs
       without any other job (:exp:`E088`)
   * - ``transfer``
     - ``xfer``, ``buffers``, ``ds-copy``, ``blit-mips``, ``image-copy``, ``xfer-async``,
       ``xfer-msaa``
     - Transfer jobs, alone and next to multisampled renders
   * - ``texture``
     - ``texture``, ``texture2``
     - Texture unit
   * - ``sync``
     - ``sync``, ``sync2``, ``submit-flood``, ``timestamp-load``
     - Fences and semaphores, full client CCBs, timestamps
   * - ``memory``
     - ``memory``, ``sparse``
     - Mappings that change, MMU caches
   * - ``robust``
     - ``robust``, ``robust2``
     - Accesses out of bounds
   * - ``power``
     - ``idle-resume``, ``suspend-after``, ``late-signal``
     - Power-off and warm boot, also with work that waits
   * - ``stress``
     - ``stress``, ``soak``, ``churn``, ``ctx-switch``, ``contexts``, ``prio-mix``,
       ``pb-contexts``
     - Many contexts, more than there are page catalogue slots, that come and go
   * - ``hwr``
     - ``hwr-lockup``, ``hwr-frag``, ``hwr-fault``, ``hwr-3d-fault``, and others
     - Recovery from endless shaders and page faults. Then new devices have to work
   * - ``prio``
     - ``prio-3d``, ``prio-layers``, ``prio-ta``, ``prio-ta-draws``, ``prio-cdm``, ``prio-cdm-shared``
     - A long job of low priority, with short ones of high priority next to it. With
       ``--require-preempt``, a late one is a failure

Results
=======

BXE-2-32
--------

.. list-table::
   :widths: 24 76

   * - Date
     - 2026-12-26
   * - Board
     - Banana Pi BPI-F3 (SpacemiT K1)
   * - Firmware
     - v1.2 of this repository (sha256 ``3f9db78d894c8a3a…``)
   * - Kernel
     - ``7.4.0-00022-gc83ecaf35c99``, with ``patchs/patchs-linux``
   * - Mesa
     - ``f725b21c8d5`` with all of ``patchs/patchs-mesa`` (``--exp all``)
   * - GPU clock
     - 819.2 MHz
   * - Preemption
     - Fragments and compute (``ctx_switch=0xC``)

All of the 93 tests pass. ``all``: **64 pass, 0 fail, 0 skip**, without a fault, a reset or a warning
in the kernel log. The firmware after it (sha256 ``191b9e90e9672cd3…``) has the same results at 307.2 MHz, on another
board and with ``ctx_switch`` ``0``, ``0xC`` and ``0xE`` (:exp:`E100`).

.. list-table::
   :header-rows: 1
   :widths: 20 20 20 20 20

   * - render
     - second
     - compute
     - transfer
     - texture
   * - 22/22
     - 8/8
     - 7/7
     - 7/7
     - 2/2

.. list-table::
   :header-rows: 1
   :widths: 20 20 20 20 20

   * - sync
     - memory
     - robust
     - power
     - stress
   * - 4/4
     - 2/2
     - 2/2
     - 3/3
     - 7/7

The other 29 are not in ``all``. They pass too:

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Tests
     - What they show
   * - ``hwr-lockup``, ``hwr-frag``, ``hwr-geom-lockup``
     - A shader that never ends is stopped after 30 s, and new devices work
   * - ``hwr-fault``, ``hwr-3d-fault``, ``hwr-cs-fault``, ``hwr-fs-fault``,
       ``hwr-geom-fault``, ``hwr-xfer-fault``
     - A page fault of each kind of job. A device that works at the same time gives
       the right pixels, or gets its loss reported if the reset took its job
   * - ``hwr-repeat``, ``bench-recovery``
     - 8 and 5 faults in a row
   * - ``mmu-busy``, ``mmu-xfer``
     - Memory that is mapped and unmapped, and sparse binds, while jobs run
   * - ``contexts-many``, ``xfer-crowd``, ``kill-busy``
     - 20 and 12 devices at once, and 8 processes killed while their jobs run
   * - the other ``bench-*`` (7)
     - The time of small and of long jobs. At 307.2 MHz, a small dispatch takes 0.8 ms from the
       submission to the fence, a render 2.2 ms, a copy 0.7 ms; 0.9 ms more when the GPU was powered off
   * - ``prio-3d``, ``prio-layers``, ``prio-ta``, ``prio-ta-draws``, ``prio-cdm``, ``prio-cdm-shared``
     - The results are right. With preemption, an urgent render waits for 0.1 s at worst, and an urgent
       dispatch for 2 ms if the long job has short workgroups (:exp:`E092`). Next to a long geometry it
       waits for 0.8 s; with the preemption of geometry, for 9 ms (:exp:`E095`)

**The same 93 tests also pass with the preemption of geometry** (``ctx_switch=0xE``), and ``all`` also passed with the
clock that follows the load, chosen by Linux and by the firmware (63 of 63, before ``robust2``, :exp:`E097`).

Our kernel turns the preemption of fragments and compute on by default. The 89 tests of the version before, without ``prio-cdm-shared``, passed without it at
307.2 MHz (firmware ``9d27b85e2fc5891f…``) and with ``ctx_switch=0x4`` at 307.2 and 819.2 MHz (:exp:`E090`,
:exp:`E091`). Without preemption, work of high priority waits for the job that runs, 1.4 s at worst. Long jobs are up to 2.67 times
faster at 819.2 MHz.

BXM-4-64
--------

Run on 2026-12-26 on the K3 Pico-ITX, with the firmware v1.2 (sha256 ``fc0a07f69da96f4b…``), Linux
7.4 and the same Mesa, at 307.2 MHz (:exp:`36.56.104.183/E007`):

* ``all``: **64 pass, 0 fail**, with ``ctx_switch=0xC`` (the default) and ``0xE``, without a reset;
* the other 29 (recovery, priority, load and benchmarks): **29 pass**. ``kill-busy`` takes 229 s;
* ``all`` with ``ctx_switch=0``: 64 pass, 0 fail;
* all of the 93 also pass at 1000 and at 1228.8 MHz (:exp:`36.56.104.183/E008`).

Older results
-------------

.. list-table::
   :header-rows: 1
   :widths: 16 20 26 38

   * - Date
     - GPU
     - ``all``
     - Notes
   * - 2026-11-30
     - BXE-2-32
     - 48 pass, 2 skip
     - The same as the firmware of the manufacturer, test by test, with the same kernel and Mesa
       (:dc:`testGpuFwVulkan-results`)
   * - 2026-12-01
     - BXM-4-64
     - 11 pass, 38 fail, 2 skip
     - First runs. Large transfers faulted; fixed since then
       (:exp:`36.56.104.183/E001`, :exp:`36.56.104.183/E002`)
   * - 2026-12-24
     - Both
     - 51 pass
     - Version 0.3, with sparse resources and local reads in Mesa

Acceptance oracle
=================

``tools/oracle.sh`` runs some of these tests in stages, and also looks for the jobs in the trace of
the firmware: a stage passes only if the test passes and the trace has the kicks and no failure.

.. list-table::
   :header-rows: 1
   :widths: 14 86

   * - Stage
     - Tests
   * - B
     - ``multiframe``, ``pre-ta``, ``pre-cdm``, ``xfer``, ``bigpb``, ``input-attach``, ``rta``
   * - D
     - ``xfer``, with the GPU suspended before
   * - E
     - ``hwr-lockup``, ``hwr-fault``. Only with ``oracle.sh E``
   * - F
     - The other tests and ``prio-*``. Only with ``oracle.sh F``

``TESTGPUFWVULKAN`` and ``TESTGPUFWVULKAN_ARGS`` give another binary and more options.
