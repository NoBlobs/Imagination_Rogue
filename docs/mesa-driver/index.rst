.. SPDX-License-Identifier: MIT
.. Copyright (C) 2026 Thalles Campagnani

===========
Mesa Driver
===========

``pvr`` is the Vulkan driver of Mesa for PowerVR GPUs, in ``src/imagination/``. It
compiles the shaders, writes the commands for the GPU, and gives them to the kernel.
OpenGL and OpenGL ES run on top of it, with Zink.

These pages describe the driver as this project uses it: Mesa ``main`` at
``f725b21c8d5`` with the patches of ``patchs/patchs-mesa/``, on the BXE-2-32 and the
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

.. note::

   The driver does not know our firmware. It works with any firmware that the kernel
   accepts, and only timestamps need this one (:doc:`kernel-interface`).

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
