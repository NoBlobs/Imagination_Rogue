.. SPDX-License-Identifier: GPL-2.0-only
.. Copyright (C) 2026 Thalles Campagnani

===============================
Interface with userspace (UAPI)
===============================

A program talks to ``powervr`` with ioctls on the render node
(``/dev/dri/renderD*``). They are declared in ``include/uapi/drm/pvr_drm.h``, and
Mesa keeps a copy of that header. This page lists them, says what the kernel patches
of this repository add, and how a program finds out what a kernel has.

The UAPI is not the interface with the firmware (FWIF), which is in
:doc:`fw-container-and-abi` and :doc:`host-protocol`:

.. list-table::
   :header-rows: 1
   :widths: 14 30 26 30

   * - Interface
     - Between
     - Declared in
     - Version
   * - UAPI
     - Program (Mesa) and kernel
     - ``pvr_drm.h``
     - ``drmGetVersion()``, or ``Initialized powervr 1.2.0`` in ``dmesg``
   * - FWIF
     - Kernel and firmware
     - ``pvr_rogue_fwif*.h`` in the kernel, ``src/include/fwif.h`` here
     - ``FW version v1.2 (build 1 OS)`` in ``dmesg``, or
       ``DRM_PVR_DEV_QUERY_FW_INFO_GET``

Versions
========

.. list-table::
   :header-rows: 1
   :widths: 10 58 32

   * - UAPI
     - Adds
     - Comes from
   * - 1.0
     - The first interface
     - Linux 7.4
   * - 1.1
     - ``DRM_PVR_DEV_QUERY_FW_INFO_GET``
     - ``patchs-linux/patchs-community-pvr``
   * - 1.2
     - ``GET_CONTEXT_STATE``, timestamps of jobs, memory cached on the CPU,
       ``VM_BIND``
     - ``patchs-linux/patchs-vk1.4``

The UAPI and the FWIF both stay at **1.2** for now, one more than the versions of the
manufacturer, also when something is added. So the version does not say everything
that a kernel has: see `Finding out what a kernel has`_.

.. warning::

   What 1.2 adds is **local to this repository**. It was not accepted in Linux, and
   the numbers, the fields and the version may change. Build the kernel, Mesa and
   the firmware from the same revision.

Ioctls
======

All of them work on the render node, without special permissions. The type is
``DRM_IOCTL_PVR_`` followed by the name.

.. list-table::
   :header-rows: 1
   :widths: 9 33 9 49

   * - Number
     - Name
     - Since
     - What it does
   * - ``0x00``
     - ``DEV_QUERY``
     - 1.0
     - Information about the GPU, the heaps, the firmware (`Device queries`_)
   * - ``0x01``
     - ``CREATE_BO``
     - 1.0
     - Creates a buffer object (`Memory`_)
   * - ``0x02``
     - ``GET_BO_MMAP_OFFSET``
     - 1.0
     - Offset for ``mmap()`` on the device file
   * - ``0x03``, ``0x04``
     - ``CREATE_VM_CONTEXT``, ``DESTROY_VM_CONTEXT``
     - 1.0
     - An address space of the GPU
   * - ``0x05``, ``0x06``
     - ``VM_MAP``, ``VM_UNMAP``
     - 1.0
     - Changes a mapping at once
   * - ``0x07``, ``0x08``
     - ``CREATE_CONTEXT``, ``DESTROY_CONTEXT``
     - 1.0
     - A context for jobs: render, compute or transfer (`Contexts and jobs`_)
   * - ``0x09``, ``0x0a``
     - ``CREATE_FREE_LIST``, ``DESTROY_FREE_LIST``
     - 1.0
     - The memory that the Parameter Manager gives to geometry
   * - ``0x0b``, ``0x0c``
     - ``CREATE_HWRT_DATASET``, ``DESTROY_HWRT_DATASET``
     - 1.0
     - The state of a render target, shared by its geometry and fragment jobs
   * - ``0x0d``
     - ``SUBMIT_JOBS``
     - 1.0
     - Submits jobs, with the sync objects to wait for and to signal
   * - ``0x0e``
     - ``GET_CONTEXT_STATE``
     - 1.2
     - Says if a context lost work in a GPU reset (`Lost contexts`_)
   * - ``0x0f``
     - ``VM_BIND``
     - 1.2
     - Changes mappings in the order of sync objects (`Queued mappings`_)

Rules for the arguments:

* Padding, and flags that are not defined, must be zero. If not, the call fails.
* Arrays are a ``struct drm_pvr_obj_array``: the count, the size of each element
  (*stride*) and the pointer. With the stride, an old program works with a new
  kernel, which fills the fields that are missing with zeros. A new program works
  with an old kernel only if the fields that it does not know are zero.

Device queries
==============

``DEV_QUERY`` fills one struct for each type. With a null pointer it only returns the
size of the struct.

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - ``DRM_PVR_DEV_QUERY_…``
     - Returns
   * - ``GPU_INFO_GET``
     - The BVNC, 16 bits for each number, and the number of phantoms
   * - ``RUNTIME_INFO_GET``
     - Limits of the free lists, and sizes of the common store
   * - ``QUIRKS_GET``, ``ENHANCEMENTS_GET``
     - Numbers of the hardware bugs (BRN) and improvements (ERN) that a program
       has to know
   * - ``HEAP_INFO_GET``
     - Address, size and page size of each heap: general, PDS, USC, region headers,
       visibility test, transfer
   * - ``STATIC_DATA_AREAS_GET``
     - Places in the heaps that are reserved for small programs that all contexts use
   * - ``FW_INFO_GET`` (1.1)
     - Version of the firmware. Since 1.2 also ``flags``, with what it supports

Memory
======

``CREATE_BO`` allocates memory, and the program chooses where the GPU sees it, inside of
one of the heaps. Flags:

.. list-table::
   :header-rows: 1
   :widths: 44 9 47

   * - ``DRM_PVR_BO_…``
     - Since
     - Meaning
   * - ``BYPASS_DEVICE_CACHE``
     - 1.0
     - The GPU does not cache it
   * - ``PM_FW_PROTECT``
     - 1.0
     - Only for the Parameter Manager and the firmware. Not with CPU access
   * - ``ALLOW_CPU_USERSPACE_ACCESS``
     - 1.0
     - Can be mapped by the program. Write-combined, so it is slow to read
   * - ``CPU_CACHED``
     - 1.2
     - The mapping of the program is cached

With ``CPU_CACHED`` the program cleans the caches of the CPU after it writes, and
invalidates them before it reads, because the GPU of these boards does not see them.
The kernel only does that when it creates the object. The flag needs
``ALLOW_CPU_USERSPACE_ACCESS``, and the object cannot be exported.

Queued mappings
---------------

``VM_MAP`` and ``VM_UNMAP`` take effect before the ioctl returns. ``VM_BIND`` queues a
list of map and unmap operations, for ``vkQueueBindSparse()``:

* The kernel executes the list when the sync objects to wait for have signalled, and
  then signals the other ones. The CPU does not wait.
* The lists of a VM context run in the order of the calls. Those of different VM
  contexts do not wait for each other.
* A map replaces what is in the range. An unmap can cover several mappings, parts of
  them, or none. With ``VM_UNMAP`` the range has to be the one of a mapping.
* All of the arguments are checked and all of the memory is allocated before
  anything is queued. A call that fails did nothing.
* A list without operations only orders the sync objects.
* When the VM context is destroyed, or the file closed, what has not started is
  cancelled, and its fences signal with an error.

There is no order between ``VM_BIND`` and ``VM_MAP`` or ``VM_UNMAP``, so do not use both
on the same addresses while a list waits.

Contexts and jobs
=================

A context has a type (render, compute or transfer), a VM context and a priority: low,
normal or high. The high one needs ``CAP_SYS_NICE``, or to be the DRM master.

Each job of ``SUBMIT_JOBS`` has a type (geometry, fragment, compute or transfer), the
stream with the values of the registers, and the list of sync objects, binary or
timeline. If the ioctl fails, ``jobs.count`` is the index of the job with the error.

Timestamps
----------

Since 1.2, ``drm_pvr_job.timestamp_addr`` is the GPU address of a
``struct drm_pvr_job_timestamp``. The firmware writes it when the job ends, before the
sync objects signal:

.. list-table::
   :header-rows: 1
   :widths: 24 76

   * - Field
     - Value
   * - ``time_ns``
     - Time of the end, in nanoseconds of ``CLOCK_MONOTONIC_RAW``
   * - ``available``
     - 1, after ``time_ns`` is written

The address is aligned to 16 bytes, and zero means no timestamp. If the GPU cannot
write there, the job ends as usual and nothing is written. It needs a firmware with
timestamps, which only the one of this repository has (:exp:`E072`).

Lost contexts
-------------

When the GPU is reset, the job that was running is lost. ``GET_CONTEXT_STATE`` returns:

.. list-table::
   :header-rows: 1
   :widths: 38 62

   * - ``DRM_PVR_CONTEXT_STATE_…``
     - Meaning
   * - ``LOST``
     - A job did not complete. New jobs are refused with ``EIO``, and the context can
       only be destroyed
   * - ``GUILTY``
     - It was a job of this context that caused the reset
   * - ``PAGE_FAULT``
     - The cause was an invalid access, and ``fault_address`` has its address

The fences of the lost jobs signal with an error, but a wait for a sync object does
not return it. So a program has to ask after a wait, as Mesa does to report
``VK_ERROR_DEVICE_LOST``.

Finding out what a kernel has
=============================

.. list-table::
   :header-rows: 1
   :widths: 27 73

   * - What
     - How
   * - Version of the firmware
     - ``FW_INFO_GET``, if the UAPI is 1.1 or newer
   * - ``GET_CONTEXT_STATE``
     - The UAPI is 1.2 or newer
   * - Timestamps
     - ``FW_INFO_GET`` returns ``DRM_PVR_FW_INFO_TIMESTAMPS`` in ``flags``. This also
       says that the firmware has them
   * - ``CPU_CACHED``
     - Create a small object with the flag: ``EINVAL`` if the kernel does not have it
   * - ``VM_BIND``
     - A call with a valid VM context and nothing else: it succeeds and does nothing, or
       fails with ``EINVAL``

.. note::

   Mesa only checks that the UAPI is 1.2 for ``CPU_CACHED``. A module of these patches
   that was built before 2026-12-25 can say 1.2 without having it.

For example, for ``VM_BIND``:

.. code-block:: c

   struct drm_pvr_ioctl_vm_bind_args args = { .vm_context_handle = vm };
   bool has_vm_bind = !drmIoctl(fd, DRM_IOCTL_PVR_VM_BIND, &args);

Changing the UAPI
=================

* The kernel changes only with patches, in ``patchs/patchs-linux/``. The folders of
  ``patchs-vk1.4`` say why each part exists, and how it was tested.
* The version stays 1.2. Give each new feature a way to find out if it is there.
* New fields go at the end of a struct, and zero has to mean the old behaviour.
* Copy the header to ``include/drm-uapi/pvr_drm.h`` of Mesa, as a patch too, and add
  the case to ``testGpuFwLinuxPvr`` (:doc:`/acceptance-tests/testgpufwlinuxpvr`).
