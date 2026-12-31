.. SPDX-License-Identifier: MIT
.. Copyright (C) 2026 Thalles Campagnani

==================
Build and debug
==================

Applying the patches
====================

``patches/mesa-patches/apply-patches.py`` makes the branch ``pvr-bxe-2-32`` in the clone
``patches/mesa-patches/mesa`` again, from the patches:

.. code-block:: sh

   cd patches/mesa-patches
   ./apply-patches.py --dry-run    # only lists the patches
   ./apply-patches.py              # the numbered ones
   ./apply-patches.py --exp all    # and the EXP-* ones

It stops if the clone has changes that are in no patch. ``--force`` discards the **commits** that are in no
patch, so export them before.

Building on the board
=====================

LLVM and libclc have to be installed. The driver goes to a folder of its own, and the Mesa of the
system does not change:

.. code-block:: sh

   meson setup build -Dprefix=$HOME/mesa-dev -Dbuildtype=release \
     -Dvulkan-drivers=imagination -Dgallium-drivers= -Dplatforms= \
     -Dglx=disabled -Degl=disabled -Dgbm=disabled -Dopengl=false \
     -Dgles1=disabled -Dgles2=disabled -Dllvm=enabled -Dvulkan-layers= \
     -Dtools= -Dvideo-codecs=
   ninja -C build install

This builds only Vulkan. OpenGL can use the Zink and the EGL of the system, which load this driver with
``VK_DRIVER_FILES``. To build them too, use ``-Dgallium-drivers=zink -Degl=enabled -Dgbm=enabled -Dopengl=true -Dgles2=enabled``.

Running
=======

.. code-block:: sh

   export VK_DRIVER_FILES=$HOME/mesa-dev/share/vulkan/icd.d/powervr_mesa_icd.riscv64.json
   vulkaninfo --summary

The driver is not conformant and says so, but ``patches-vk1.4/37-start-without-variable`` lets the BXE-2-32 and
the BXM-4-64 start. A Mesa without this patch needs ``PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1``. The kernel module needs
``exp_hw_support=1`` (:doc:`/linux-driver/testing-and-workflow`).

Without a GPU
-------------

``-Dtools=drm-shim`` also builds a library that answers the ioctls and runs nothing. With it, the driver
compiles shaders on a PC:

.. code-block:: sh

   export LD_PRELOAD=build/src/imagination/drm-shim/libpowervr_noop_drm_shim.so
   export PVR_SHIM_DEVICE_BVNC=36.29.52.182   # BXM-4-64: 36.56.104.183

It finds crashes and wrong code of the compiler, but no wrong images, and it has no sync objects.

Variables
=========

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Variable
     - What it does
   * - ``PVR_DEBUG=info``
     - Prints the driver, the kernel and the firmware
   * - ``PVR_DEBUG=cs``
     - Prints the commands of each job
   * - ``PVR_DEBUG=bo_track``
     - Follows the buffer objects that are in use
   * - ``PVR_DEBUG=vk_desc``
     - Prints the layouts of the descriptor sets
   * - ``PVR_DEBUG=fbc``
     - Compresses attachments (``EXP-framebuffer-compression``)
   * - ``PCO_DEBUG_PRINT=vs,fs,cs``
     - Prints the shaders. ``nir``, ``passes``, ``ra``, ``binary`` and ``stats`` print more
   * - ``PCO_DEBUG=ra_force_spill``
     - Puts registers in memory, to test that path
   * - ``PCO_DEBUG=ra_no_coalesce``
     - Gives each component of a vector its own register, to test the path of
       ``10-spilled-vectors``
   * - ``PCO_DEBUG=reindex,val_skip``
     - Numbers the IR again after each pass; skips its validation
   * - ``MESA_SHADER_CACHE_DISABLE=true``
     - Compiles everything again. Use it when shaders are printed or measured
   * - ``MESA_VK_VERSION_OVERRIDE=1.4``
     - Reports another version

Tests
=====

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Test
     - Where
   * - ``testGpuFwVulkan``
     - :doc:`/acceptance-tests/testgpufwvulkan`
   * - ``vk1.4-test``, ``vk1.4-options``
     - ``patches-vk1.4/test``: each feature of Vulkan 1.4, required and optional
   * - ``perf-test``
     - ``patches-performance/test``: each faster path against the usual one
   * - The conformance tests
     - :doc:`/acceptance-tests/mesa-cts`

If a program stops with ``VK_ERROR_DEVICE_LOST``, look for ``GPU reset`` in its output and in ``dmesg``. A page
fault has the address. A hang without one is often a wrong shader or too many registers
(:doc:`compiler`).
