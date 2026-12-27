.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

=================
Mesa Vulkan CTS
=================

Mesa tests its ``pvr`` Vulkan driver in its CI with the Khronos
`VK-GL-CTS <https://github.com/KhronosGroup/VK-GL-CTS>`_ (``deqp-vk``), run by
`deqp-runner <https://gitlab.freedesktop.org/mesa/deqp-runner>`_. The
configuration is in Mesa's ``src/imagination/ci/``:

* ``deqp-pvr-vk.toml``: the ``vk-main`` mustpass list, groups of 10000 tests,
  180 s timeout, renderer check ``PowerVR``;
* ``<gpu>-fails.txt``, ``<gpu>-flakes.txt``, ``<gpu>-skips.txt``: the expected
  failures, flaky tests and skipped tests of each CI device. Mesa has them for
  AXE-1-16M and BXS-4-64 (with the manufacturer's firmware), **not** for the
  BXE-2-32.

Running the same configuration on the board shows what the clean-room
firmware changes for the CTS. Without a BXE-2-32 expectation file, the first
complete run becomes the reference for the next ones.

Run
===

On the board, with ``deqp-vk`` and ``deqp-runner`` built for riscv64:

.. code-block:: sh

   export VK_DRIVER_FILES=$HOME/mesa-dev/share/vulkan/icd.d/powervr_mesa_icd.riscv64.json
   export PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 MESA_VK_IGNORE_CONFORMANCE_WARNING=1
   deqp-runner suite --suite deqp-pvr-vk.toml --output out-cts \
       --skips <skips.txt> --baseline <fails.txt>

The ``vk-main`` list has several million cases: on the BPI-F3 a full
run takes many hours, so it can be split with ``--fraction``.

A sample without deqp-runner
============================

``tools/cts-run.py`` needs only Python. It takes one case of each ``N``,
spread over all of the groups, and writes one line per case:

.. code-block:: sh

   cts-run.py ./deqp-vk <CTS>/mustpass/main/vk-default out --step 40

It starts ``deqp-vk`` again after a crash, a lost device or 60 s without
output, and the case that was running counts as ``Crash`` or ``Timeout``. The
same command goes on where the last one stopped. ``--first K`` takes another
sample, ``--only api,draw`` some groups, and ``--skip FILE`` leaves out the
cases of a list, for example Mesa's ``<gpu>-skips.txt``.

Cross build
===========

Building ``deqp-vk`` on the board takes hours and more memory than it has to
spare. On a PC, with a riscv64 C++ cross compiler and a copy of the headers and
libraries of the board (``sysroot``):

.. code-block:: sh

   python3 external/fetch_sources.py
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
       -DCMAKE_TOOLCHAIN_FILE=riscv64.cmake -DDEQP_TARGET=vulkan_headless
   ninja -C build deqp-vk

``vulkan_headless`` is needed: the ``default`` target without X11 or Wayland
ends with "Vulkan is not supported". The window system tests are not
supported with it. ``deqp-vk`` also needs the ``vulkan`` data directory of
the build next to it.

Results
=======

**No complete run yet.** A sample is not a conformance run.

BXM-4-64
--------

Samples of 2026-12-26 at 1228.8 MHz, with the firmware v1.2 (sha256 ``fc0a07f69da96f4b…``) and the same
kernel, Mesa and CTS as below (:exp:`36.56.104.183/E009`):

.. list-table::
   :header-rows: 1
   :widths: 40 16 24 20

   * - Sample
     - Pass
     - Not supported
     - Fail or lost device
   * - ``vk-default``, one of each 320
     - 1997
     - 8049
     - 0
   * - ``vk-default``, one of each 320, ``--first 160``
     - 1996
     - 8049
     - 0
   * - ``robustness``, one of each 40
     - 1035
     - 1427
     - 0

The first run of the second sample had three failures (:exp:`36.56.104.183/E008`), all of them errors of Mesa
that the BXE-2-32 has too:

.. list-table::
   :header-rows: 1
   :widths: 40 36 24

   * - Cases
     - Cause
     - Fixed in
   * - ``memory_model.*.image.guard_nonlocal.workgroup.comp``
     - The tasks that wait at a barrier used the registers that the last one needed to start
     - ``15-barrier-registers``
   * - ``image.host_image_copy.simple.*`` with ETC2, EAC and ASTC
     - The layers of the buffer, and the rows of linear images, were not counted in blocks
     - ``16-block-copies``

BXE-2-32
--------

A sample of 2026-12-26 with the firmware v1.2 (sha256 ``3f9db78d894c8a3a…``), Linux
``7.4.0-00022-gc83ecaf35c99`` with the patches of this repository, and Mesa ``f725b21c8d5`` with all of
the patches (``--exp all``). VK-GL-CTS 1.4.7.2, one case of each 320 of ``vk-default``. The preemption of
fragments and compute was on (``ctx_switch=0xC``, :exp:`E092`), with the GPU at 819.2 MHz.

.. list-table::
   :header-rows: 1
   :widths: 20 20 24 18 18

   * - Cases
     - Pass
     - Not supported
     - Fail
     - Crash or reset
   * - 10046
     - 1996
     - 8050
     - 0
     - 0

The firmwares before this one passed all of the 1964 cases that were supported before
``robustBufferAccess2``, also with the preemption of fragments only, at 307.2 MHz (:exp:`E090`) and
at 819.2 MHz (:exp:`E091`). Without preemption, and before ``VK_EXT_4444_formats``, all of the 1941 cases that were
supported passed.

With the corrections of :exp:`36.56.104.183/E009`, both samples of the BXM-4-64 above pass here too: 1997 of 1997 and
1996 of 1996.

With the preemption of geometry too (``ctx_switch=0xE``, :exp:`E095`) the result is the same. With six processes of ``deqp-vk`` at
the same time, the sample takes 4 minutes.

``dEQP-VK.robustness.*``, one case of each 40 (2461 cases): 711 pass, 1750 are not supported (:exp:`E099`).

Other cases:

* 1490 cases with the 4444 formats, with the firmware before this one: 880 pass, 610 are not supported (:exp:`E089`);
* 271 cases of interpolation with several samples: 99 pass, 172 are not supported. 7 of them failed before
  ``11-centroid`` (:exp:`E087`).

The first complete run of the sample (:exp:`E082`) passed 1932 of 1941. The other 9 are fixed:

.. list-table::
   :header-rows: 1
   :widths: 36 40 24

   * - Cases
     - Cause
     - Fixed in
   * - 2 GPU resets, ``synchronization*.*.write_image_fragment_*.image_128x128_r32g32b32a32_sfloat``
     - The progress check of the firmware took a long job for a hang
     - ``src/hwr.c`` (:exp:`E084`)
   * - 1 GPU reset, ``robustness.index_access.draw_indexed_*``
     - Indices were read after the end of the index buffer
     - ``33-index-buffer-bounds``
   * - 2 crashes, ``ssbo.phys.layout.*``
     - The compiler could not put vectors in memory when the registers ran out
     - ``10-spilled-vectors``
   * - 2 fails, ``robustness2.*.storage_texel_buffer.no_fmt_qual.null_descriptor.*``
     - A load of a null descriptor returned an alpha of one
     - ``32-null-descriptors``
   * - 1 fail, ``synchronization2.cross_instance.*_read_vertex_input.*``
     - A semaphore did not wait with the stages ``INDEX_INPUT`` and
       ``VERTEX_ATTRIBUTE_INPUT``
     - ``09-synchronization2-stages``
   * - 1 fail, ``sampler.*.astc_12x12_srgb_block.*.all_mode_clamp_to_border_*``
     - The border color of ASTC textures has 16 bits for each component, not 8
     - ``15-astc-and-host-copy``
