.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

===================
testGpuFwLinuxPvr
===================

`testGpuFwLinuxPvr <https://github.com/NoBlobs/testGpuFwLinuxPvr>`_ drives the
firmware and the ``powervr`` kernel driver through the DRM UAPI
(:doc:`/linux-driver/uapi`) directly, **without Mesa**. It complements :doc:`testgpufwvulkan`: a Vulkan
failure can come from Mesa, the kernel or the firmware, while this suite
removes Mesa from the path and covers what Mesa never sends.

It is written from the public UAPI header (``pvr_drm.h``) and the mainline
driver source; it contains no firmware structure.

Run
===

.. code-block:: sh

   make                                     # build/testGpuFwLinuxPvr, build/liblfwt-rec.so
   sudo ./build/testGpuFwLinuxPvr -k all
   sudo ./build/testGpuFwLinuxPvr record -o mf.lfwt -- testGpuFwVulkan multiframe
   sudo ./build/testGpuFwLinuxPvr -k -R mf.lfwt group:rec

``all`` runs the groups ``uapi``, ``life`` and ``pm``, and ``rec`` when a recording is
given. The options, every test, recordings and the kernel patches that some tests need are in
the `documentation of the suite
<https://github.com/NoBlobs/testGpuFwLinuxPvr/blob/main/docs/index.rst>`__.

Results
=======

BXE-2-32
--------

Run on 2026-12-26 with the firmware v1.2 (sha256 ``3f9db78d894c8a3a…``) and Linux
``7.4.0-00022-gc83ecaf35c99`` with the patches of this repository and the two test patches of the
suite. The recordings were made on the board, of ``testGpuFwVulkan`` ``multiframe`` and ``pre-cdm``.
The preemption of fragments and compute was on (``ctx_switch=0xC``, :exp:`E092`), and the device tree set the GPU to
819.2 MHz. Older firmwares had the same result without preemption (:exp:`E086`) and with that of the fragments only
(:exp:`E090`).

**112 of the 113 tests pass**, without a warning in the kernel log. ``sys-suspend`` did not run: the
board has no alarm that wakes it up.

All but ``fuzz-stream`` and ``soak`` also ran with the preemption of geometry on (``ctx_switch=0xE``, :exp:`E095`) and
the clock that follows the load, chosen by Linux and by the firmware (:exp:`E097`): 111 of 111 pass with each.

The firmware after it (sha256 ``191b9e90e9672cd3…``) also passes 112 of 113, at 307.2 MHz (:exp:`E100`).

.. list-table::
   :header-rows: 1
   :widths: 14 12 74

   * - Group
     - Result
     - What it covers
   * - ``uapi``
     - 17/17
     - Valid and invalid arguments, the limits of each object, ``VM_BIND``, random ioctls
   * - ``life``
     - 6/6
     - Contexts, render targets, files and processes that come and go; leaks
   * - ``pm``
     - 4/4
     - Runtime suspend, also while replays run
   * - ``stream``
     - 2/2
     - Malformed command streams
   * - ``hwr``
     - 20/20
     - Recovery: 100 guilty jobs in a row, faults around power-offs, next to innocent replays, with binds and
       fences that wait
   * - ``rec``
     - 22/22
     - Recordings that give the same pages with other orders, priorities, power-offs, copies at once, and with
       jobs that fault or hang
   * - ``fwcmd``
     - 35/35
     - Commands sent to the firmware by hand, valid and not (test patches of the kernel)
   * - ``device``
     - 4/5
     - The driver unbound while in use and loaded again, other firmwares, a firmware that stalls. ``sys-suspend``: not
       run
   * - ``fuzz``
     - 1/1
     - ``fuzz-stream``, 40 runs: 800 replays with mutated registers
   * - ``stress``
     - 1/1
     - ``soak``: 600 s, 8812 rounds, 102222 checks, no leak

The group ``hwr`` also passes with the test firmware whose recoveries all fail and end in a GPU restart
(``TEST_FW_GPU_RESTART_ON_HWR``, :exp:`E086`).

BXM-4-64
--------

Run on 2026-12-26 with the firmware v1.2 (sha256 ``fc0a07f69da96f4b…``) and the driver with our patches
(:exp:`36.56.104.183/E007`): **112 of 113 pass**, and nothing fails.

* ``all`` with recordings: 43 of 43;
* ``hwr``: 20 of 20. 15 of them also pass with the test firmware whose recoveries all fail and end in a GPU restart; the
  other 5 did not run with it;
* ``fwcmd``, with the test-only kernel patches: 35 of 35;
* ``rec-gap`` also passes without ``02-patches-bugs-fix/06-power-between-geometry-and-fragment``, with the GPU off between each
  geometry and its fragment;
* ``soak``: 300 s, 10555 rounds, 177707 checks, no leak; ``fuzz-stream``: 20 mutated replays.

``sys-suspend`` did not run: this board has no alarm that wakes it up either.

The tests that load the module again use ``modprobe``. To run them with a driver that is not installed, make a module
tree with ``depmod -b <dir>`` and set ``MODPROBE_OPTIONS="-d <dir>"``.

Tests of 2026-12-25 that found something
----------------------------------------

.. list-table::
   :header-rows: 1
   :widths: 34 46 20

   * - Test
     - Bug
     - Fixed in
   * - ``bind-gate``, ``hwr-matrix``, ``prio-latency``
     - After a reset, the firmware discarded a render that only waited, without telling the
       application: a blank image and no error
     - ``src/pm.c`` (:exp:`E085`)
   * - ``dev-unbind``
     - The driver could not be unbound while in use
     - ``02-patches-bugs-fix/10-unbind-while-in-use``
   * - ``null-threads``, with a firmware that asks for a restart
     - The driver gave up the hard reset of a GPU that hangs, and the device was lost
     - ``02-patches-bugs-fix/09-hard-reset-of-a-hung-gpu``
   * - ``hwr-storm``, with the same firmware
     - After the restart, the firmware forgot the jobs that waited, and they never ended
     - ``src/sched.c`` (:exp:`E086`)
   * - ``hwr-pm``, with the same firmware
     - The IRQ handler of the driver and a runtime suspend waited for each other
     - ``02-patches-bugs-fix/11-irq-handler-waits-for-suspend``

Older bugs that it found
------------------------

They are fixed: :exp:`E061`, :exp:`E062` and :exp:`E063` in the firmware.
