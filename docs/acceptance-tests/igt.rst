.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

===============
IGT GPU Tools
===============

`IGT GPU Tools <https://gitlab.freedesktop.org/drm/igt-gpu-tools>`_
(``igt-gpu-tools``) is the test suite of the Linux DRM subsystem, used by the
kernel's own CI. It has no ``powervr``-specific tests, and both GPUs are
render-only devices with no display, so only the generic DRM tests apply:

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Tests
     - Checks
   * - ``core_getversion``, ``core_auth``, ``core_getclient``
     - Driver identification and the render node
   * - ``syncobj_basic``, ``syncobj_wait``, ``syncobj_timeline``
     - DRM sync objects, which the ``powervr`` jobs signal through the
       firmware
   * - ``prime_self_import``
     - dma-buf export and import of ``powervr`` BOs

``kms_*`` tests need a display controller and do not apply.

Run
===

On the board, with ``powervr`` loaded:

.. code-block:: sh

   meson setup build -Dtests=enabled && ninja -C build
   sudo IGT_DEVICE=drm:/dev/dri/renderD128 ./build/tests/syncobj_wait

Results
=======

Not run yet, on either board. ``testGpuFwLinuxPvr`` already covers the sync objects
and the dma-buf export and import of ``powervr`` (:doc:`testgpufwlinuxpvr`).
