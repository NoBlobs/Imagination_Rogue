.. SPDX-License-Identifier: MIT
.. Copyright (C) 2026 Thalles Campagnani

======================
Mesa Driver (Overview)
======================

``pvr`` is the Vulkan driver of Mesa for PowerVR GPUs, in ``src/imagination/``. It
compiles the shaders, writes the commands for the GPU, and gives them to the kernel.
OpenGL and OpenGL ES run on top of it, with Zink.

These pages describe the driver as this project uses it: Mesa ``main`` at
``f725b21c8d5`` with the patches of ``patches/patches-mesa/``, on the BXE-2-32 and the
BXM-4-64. Mesa has its own page about the driver:
`PowerVR <https://docs.mesa3d.org/drivers/powervr.html>`_.

.. code-block:: text

   application
      │  Vulkan
   Mesa pvr ────── PCO: shaders          PDS programs
      │  ioctls (UAPI)
   powervr.ko
      │  shared memory (FWIF)
   firmware of this repository
      │  registers
   GPU

What the patches add
====================

.. list-table::
   :header-rows: 1
   :widths: 24 60 16

   * - Group
     - What it has
     - By default
   * - ``patches-bug-fix``
     - 13 bugs of the driver. The last two are for the preemption of compute and geometry
     - On
   * - ``patches-vk1.4``
     - 36 folders: what Vulkan 1.3 and 1.4 require, and optional features, up to ``robustBufferAccess2``
     - The code is there, but not reported
   * - ``patches-performance``
     - 10 folders: a pipeline cache, multi draw, dynamic states, pipeline libraries, multisampling that stays in the tiles
     - In part
   * - ``EXP-*``
     - 20 patches that turn the new features on
     - Off: ``apply-patches.py --exp all``

.. list-table::
   :header-rows: 1
   :widths: 50 50

   * - Built with
     - Reports
   * - The numbered patches only
     - Vulkan 1.2. OpenGL 3.2 and OpenGL ES 3.1 with Zink
   * - ``--exp all``
     - Vulkan 1.4. OpenGL 3.3 and OpenGL ES 3.1 with Zink

An ``EXP-*`` patch stays off until its feature passes the tests on both boards. The complete list is in
:doc:`patches-and-features`.

What it needs from the kernel and the firmware
==============================================

The driver works with any firmware that the kernel accepts, and asks for each feature when it opens the
GPU (:doc:`kernel-interface`). With our kernel and firmware there are two things to know:

* **Timestamps** need both of them. Without them the driver reports Vulkan 1.3 and not 1.4.
* **Preemption** needs this Mesa. Our kernel lets the firmware stop compute jobs by default, and another
  Mesa loses the device at the first one (:exp:`E092`). Load the module with ``ctx_switch=0x4`` to use one.
  The preemption of geometry, which is off, needs this Mesa too (:exp:`E095`).

State
=====

On the BXE-2-32, with ``--exp all``, all of the tests of testGpuFwVulkan pass, and all of the supported cases of a
sample of the Vulkan CTS (:doc:`/acceptance-tests/index`). The complete CTS never ran, so the driver
is **not conformant**. The BXM-4-64 passes the same tests, and two samples.

Geometry and tessellation shaders are missing. The public files have signs of geometry shaders in the
hardware, but not how to program them: Q63 to Q66 of ``docs/questions.md`` ask for it.

Mesa chooses Zink for OpenGL by itself. A small test of it passes on both GPUs (:exp:`E101`), but the
conformance tests of OpenGL never ran.

Pages
=====

.. toctree::
   :maxdepth: 1

   architecture
   compiler
   kernel-interface
   patches-and-features
   build-and-debug

The patches are for use with this project. The developers of the driver
`do not accept code made with language models
<https://gitlab.freedesktop.org/mesa/mesa/-/blob/main/src/imagination/README.md>`_, so
they are not meant to be sent to Mesa as they are.
