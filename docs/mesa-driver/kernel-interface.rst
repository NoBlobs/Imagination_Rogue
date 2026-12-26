.. SPDX-License-Identifier: MIT
.. Copyright (C) 2026 Thalles Campagnani

====================
Use of the kernel
====================

The code is in ``vulkan/winsys/powervr/``. The ioctls themselves are in
:doc:`/linux-driver/uapi`.

What the driver creates
=======================

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - When
     - What
   * - The GPU is opened
     - One VM context, with the heaps that the kernel reports. All of the program uses it
   * - A queue is created
     - A context for each type of job that it needs: render, compute, transfer
   * - Memory is allocated
     - A buffer object, and its mapping in the general heap
   * - A render target is first used
     - An HWRT data set, with the free list of the queue and the global one
   * - Work is submitted
     - ``SUBMIT_JOBS``, with a sync object for each job

What depends on the kernel and the firmware
===========================================

The driver asks once, when it opens the GPU. If something is missing, it goes on without it:

.. list-table::
   :header-rows: 1
   :widths: 24 38 38

   * - What
     - How it is found
     - Without it
   * - Version of the firmware
     - ``FW_INFO_GET``, with UAPI 1.1
     - 1.0 is assumed, and layers are not drawn in one render (``gs_rta_support``)
   * - Lost contexts
     - UAPI 1.2
     - A GPU reset is not reported to the application
   * - Timestamps
     - ``DRM_PVR_FW_INFO_TIMESTAMPS``
     - ``timestampValidBits`` is 0, and ``EXP-report-vulkan-1.4`` reports 1.3
   * - Cached memory
     - UAPI 1.2
     - There is only the coherent memory type
   * - Queued sparse binds
     - An empty ``VM_BIND``
     - The CPU waits for the semaphores, and then uses ``VM_MAP``

The preemption is the other way around: the kernel turns it on and cannot see if this Mesa has the
patches for it. With another Mesa, compute must not be preempted: ``ctx_switch=0x4``
(:doc:`/linux-driver/index`, :exp:`E092`).

Sparse resources
================

All of the addresses of a sparse resource are always mapped. Where the application did not bind
memory, there is a buffer of 2 MiB that all of the sparse resources share. So an access there does
not fault, but it reads undefined values.

``vkQueueBindSparse()`` has to wait for semaphores before it changes a mapping. With
``EXP-queue-sparse-binds`` and a kernel with ``VM_BIND``, the kernel waits (:exp:`E077`).

Errors
======

After a wait, and after a submission that fails, the driver calls ``GET_CONTEXT_STATE``. If the
context lost work it prints ``GPU reset`` with the cause, and returns ``VK_ERROR_DEVICE_LOST``.
The application then has to create a new device.
