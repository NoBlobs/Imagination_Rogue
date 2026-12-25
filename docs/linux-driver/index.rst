.. SPDX-License-Identifier: GPL-2.0-only
.. Copyright (C) 2026 Thalles Campagnani

============
Linux Driver
============

The mainline Linux ``drm/imagination`` driver (``powervr.ko``) and the Mesa
``pvr`` Vulkan driver form the host side of the firmware contract. The
firmware in ``src/`` (built as ``free_rogue_<b.v.n.c>_v1.2.fw``) is a drop-in
``rogue_<b.v.n.c>_v1.fw`` image that
runs under the unmodified mainline ``powervr`` driver. For the BXE-2-32
(``rogue_36.29.52.182_v1.fw``), the only kernel changes on branch
``IMG-BXE-2-32`` add the SpacemiT K1 GPU power domain, the
K1 GPU device-tree node and the experimental BVNC table entry.

These pages document the host-side role, the Linux kernel integration, the
interface with userspace (UAPI), the ``.fw`` container and shared-memory ABI, the runtime protocol between
``powervr.ko`` and the firmware, and the deployment and testing workflow.

.. toctree::
   :maxdepth: 1

   role
   kernel-integration
   uapi
   fw-container-and-abi
   host-protocol
   testing-and-workflow
