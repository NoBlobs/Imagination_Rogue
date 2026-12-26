.. SPDX-License-Identifier: MIT
.. Copyright (C) 2026 Thalles Campagnani

====================
Patches and features
====================

Mesa changes only with patches, in ``patchs/patchs-mesa/``. The details of each one, and how it was
tested, are in the ``README.md`` of the groups:

.. list-table::
   :header-rows: 1
   :widths: 24 50 26

   * - Group
     - What it has
     - Applied
   * - `patchs-bug-fix <https://github.com/NoBlobs/Imagination_Rogue/tree/main/patchs/patchs-mesa>`_
     - Bugs of the driver
     - Always
   * - `patchs-vk1.4 <https://github.com/NoBlobs/Imagination_Rogue/tree/main/patchs/patchs-mesa/patchs-vk1.4>`_
     - What Vulkan 1.4 requires, and optional features
     - Always
   * - `patchs-performance <https://github.com/NoBlobs/Imagination_Rogue/tree/main/patchs/patchs-mesa/patchs-performance>`_
     - Optional paths that are faster
     - Always
   * - ``EXP-*``
     - Turn the new features on
     - With ``--exp``

The numbered patches have the code, and most of it does nothing until its ``EXP-*`` patch turns it on.
A feature leaves ``EXP-*`` when both boards pass the tests.

Versions of Vulkan
==================

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Driver
     - Reports
   * - Mesa ``f725b21c8d5``, or only the numbered patches
     - Vulkan 1.2
   * - With ``--exp all``
     - Vulkan 1.4, or 1.3 if the kernel or the firmware have no timestamps

The driver is **not conformant**. Of the conformance tests, only a sample ran, on the BXE-2-32
(:doc:`/acceptance-tests/mesa-cts`).

What ``EXP-*`` turns on
=======================

.. list-table::
   :header-rows: 1
   :widths: 46 38 16

   * - Patch
     - Feature
     - Ran on
   * - ``EXP-enable-buffer-device-address``
     - ``bufferDeviceAddress``
     - K1, K3
   * - ``EXP-enable-vulkan-1.3-features``
     - Image robustness, control and feedback of the creation of pipelines
     - K1, K3
   * - ``EXP-enable-vulkan-1.4-features``
     - Variable pointers, pipeline robustness, ``maintenance6``, small integers, local read
     - K1, K3
   * - ``EXP-enable-optional-features``
     - 64-bit integers, ASTC, host image copies, descriptor indexing, viewports, lines, and others
     - K1, K3
   * - ``EXP-enable-4444-formats``
     - ``VK_EXT_4444_formats``: 4-bit colors with the alpha in the high bits (:exp:`E089`)
     - K1
   * - ``EXP-enable-robust-buffer-access2``
     - ``robustBufferAccess2``: what is out of the bounds of a buffer reads exactly zero (:exp:`E099`)
     - K1
   * - ``EXP-enable-sparse``
     - Sparse buffers and images
     - K1, K3
   * - ``EXP-enable-fragment-subgroups``
     - Subgroups in fragment shaders, quad operations
     - K1
   * - ``EXP-enable-cached-memory``
     - Memory cached on the CPU
     - K1, K3
   * - ``EXP-enable-multi-draw``
     - ``VK_EXT_multi_draw``, ordered reads of attachments
     - K1, K3
   * - ``EXP-enable-dynamic-states``
     - The rest of the dynamic states
     - K1, K3
   * - ``EXP-enable-graphics-pipeline-library``
     - Pipelines made of libraries
     - K1, K3
   * - ``EXP-enable-graphics-pipeline-library-fast-linking``
     - Libraries that are linked without compiling
     - K1
   * - ``EXP-enable-render-to-single-sampled``
     - Samples that stay in the tiles
     - K1, K3
   * - ``EXP-enable-pixel-merging``
     - Pixels of neighbouring triangles in the same task
     - K1, K3
   * - ``EXP-group-vertex-attributes``
     - One DMA for attributes that follow each other
     - K1, K3
   * - ``EXP-native-float16``
     - 16-bit floats with the instruction for them
     - K1
   * - ``EXP-framebuffer-compression``
     - Compressed attachments, with ``PVR_DEBUG=fbc``
     - K1
   * - ``EXP-queue-sparse-binds``
     - Sparse binds done by the kernel
     - K1
   * - ``EXP-report-vulkan-1.4``
     - The version 1.4
     - K1, K3

K1 is the BXE-2-32 and K3 the BXM-4-64.

What the hardware does not do
=============================

These features exist, but the shaders do the work, so they cost more:

* **More than one viewport:** the hardware reads only one.
* **Rectangular, smooth and stippled lines, and polygons as lines or points:** the vertex shader makes
  triangles out of them, and runs several times for each vertex.
* **Minimum and maximum filters:** the shader reads each texel.
* **Different textures in one group** of invocations: a loop uses one after the other.

Geometry and tessellation shaders, sparse residency information in shaders, and protected memory are
missing.
