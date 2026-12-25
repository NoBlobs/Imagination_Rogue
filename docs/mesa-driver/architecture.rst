.. SPDX-License-Identifier: MIT
.. Copyright (C) 2026 Thalles Campagnani

=======================
Structure of the driver
=======================

Source folders
==============

Everything is in ``src/imagination/`` of Mesa:

.. list-table::
   :header-rows: 1
   :widths: 26 74

   * - Folder
     - Contents
   * - ``vulkan/``
     - The Vulkan driver: objects, command buffers, render passes, queues
   * - ``vulkan/winsys/``
     - What talks to the kernel. ``powervr/`` is for the Linux driver, and
       ``pvrsrvkm/`` for the one of the manufacturer, which this project does not use
   * - ``pco/``
     - The compiler of shaders (:doc:`compiler`)
   * - ``pdsc/``, ``vulkan/pds/``
     - Programs of the PDS, see below
   * - ``csbgen/``
     - XML with the layout of registers and commands. Headers are generated from it
   * - ``common/``
     - ``device_info/`` has the features of each GPU, by BVNC
   * - ``drm-shim/``
     - A kernel that does nothing, to run the compiler on a PC
       (:doc:`build-and-debug`)

A file with the name ``pvr_arch_*.c`` is compiled once for each architecture. Both GPUs
of this project are Rogue.

What runs on the GPU
====================

.. list-table::
   :header-rows: 1
   :widths: 14 86

   * - Program
     - What it does
   * - **USC**
     - Runs the shaders. Besides those of the application, the driver has small ones: to
       load and store tiles, to clear, to copy, for queries
   * - **PDS**
     - Runs before each USC task. It loads the attributes, the constants and the state of
       the textures into the registers, and starts the task

From a draw to the GPU
======================

A command buffer is split into sub-commands, and each one becomes one or two jobs:

.. list-table::
   :header-rows: 1
   :widths: 20 34 46

   * - Sub-command
     - Jobs
     - Comes from
   * - Graphics
     - Geometry, then fragment
     - A render, with all of its draws
   * - Compute
     - Compute
     - ``vkCmdDispatch``
   * - Transfer
     - Transfer
     - Copies, fills, clears outside of a render
   * - Query
     - Compute
     - Results of queries
   * - Event
     - None, only sync objects
     - Barriers and events

The GPU renders in tiles. The geometry job runs the vertex shaders and sorts the
triangles by tile, into memory that the Parameter Manager takes from a *free list*. The
fragment job then draws each tile in memory inside of the GPU, and writes it out at the
end. Because of this:

* A load operation is a program that runs at the start of a tile, and a store operation is
  one at its end. What is neither loaded nor stored costs no memory access.
* With more than one sample, the samples can stay in the tile, and only the resolved
  image is written.
* If the geometry does not fit in the free list, the firmware draws what there is and
  goes on. This is a *partial render*: the driver gives it programs that keep
  what is in the tiles (:exp:`E073`).

Queues
======

There are two queue families: one for everything, and one that only does transfers.
Each type of job has its own context in the kernel, so work of different types can run
at the same time. The driver gives each job the sync objects of the ones that it depends
on.

Memory
======

The CPU and the GPU use the same memory, so there is one heap.

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Memory type
     - Notes
   * - Device local, host visible, coherent
     - Fast to write on the CPU, slow to read
   * - Device local, host visible, cached
     - Fast to read. The application has to flush and invalidate. Only with
       ``EXP-enable-cached-memory`` and a kernel with ``DRM_PVR_BO_CPU_CACHED``
