.. SPDX-License-Identifier: GPL-2.0-only
.. Copyright (C) 2026 Thalles Campagnani

==================
Kernel integration
==================

What Linux 7.4 needs to start the GPU of the K1 and the K3, and how to build it. The patches are in
``patches/patches-linux/``, and ``apply-patches.py`` puts them on the ``v7.4`` tag, in the branch ``k1-gpu``.
It is one kernel for both boards. What each group adds is in :doc:`index`.

What each SoC needs
===================

The power domain
----------------

``drivers/pmdomain/spacemit/spacemit-pm-domains.c`` (by Yixun Lan, not in Linux yet) turns the units of the SoC on
and off. The clock controller of the APMU creates its device. The GPU has the control register at APMU
``+0xD0``. On the K1 the status is in APMU ``+0xF0``:

* **Power on**: the two sleep bits (``SLEEP1``, bit 2, and ``SLEEP2``, bit 3), then the isolation (``ISO``, bit 1).
* **Power off**: the same steps in reverse.

On the K3 the hardware does these steps by itself.

The device tree
---------------

The node of the K1, without the table of frequencies:

.. code-block:: dts

   gpu: gpu@cac00000 {
       compatible = "spacemit,k1-gpu", "img,img-bxe-2-32", "img,img-rogue";
       reg = <0x0 0xcac00000 0x0 0x80000>;
       interrupts = <75>;
       clocks = <&syscon_apmu CLK_GPU>;
       clock-names = "core";
       assigned-clocks = <&syscon_apmu CLK_GPU>;
       assigned-clock-rates = <819200000>;
       resets = <&syscon_apmu RESET_GPU>;
       power-domains = <&syscon_apmu K1_PMDOMAIN_GPU>;
       operating-points-v2 = <&gpu_opp_table>;
   };

* It is under ``multimedia-bus``, whose ``dma-ranges`` map the view of the GPU (``0x80000000 → 0x1_00000000``).
* ``01-patches-enable/0012`` sets 819.2 MHz. Without it the GPU stays at the 307.2 MHz that it has after
  reset (:exp:`E091`).
* ``06-patches-performance-FWIF1.2/01-dvfs`` adds the table: 307.2, 409.6, 491.52, 614.4 and 819.2 MHz. The driver
  uses it only with ``powervr.dvfs=linux`` or ``powervr.dvfs=firmware`` (:exp:`E097`).

The node of the K3 has the same address and interrupt, ``K3_PMDOMAIN_GPU``, and no table.
``01-patches-enable/0010–0011`` sets 1 GHz (:exp:`36.56.104.183/E008`). It needs ``CLK_SET_RATE_UNGATE`` in the clock driver:
if the rate changes with the gate closed, a CPU hangs at the first load of ``powervr``.

The number of the GPU
---------------------

The driver only accepts the GPUs of its list. The patches add ``36.29.52.182`` and
``36.56.104.183`` as experimental, so the module needs ``exp_hw_support=1``, and the names of their firmware
files (``powervr/rogue_<b.v.n.c>_v1.fw``).

Building the kernel
===================

With a clone of Linux that has the ``v7.4`` tag in ``patches/patches-linux/linux``:

.. code-block:: sh

   cd patches/patches-linux && ./apply-patches.py
   cd linux
   make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=../build-bxe defconfig
   make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=../build-bxe -j$(nproc) Image modules dtbs

With another configuration, ``CONFIG_SPACEMIT_PM_DOMAINS`` and ``CONFIG_DRM_POWERVR=m`` have to be on.
A module that is built alone needs the configuration of the kernel that loads it (:exp:`E097`).

Debug boot-dump patch
---------------------

``tools/linux-fw-boot-debug-dump.patch`` (uncommitted in the kernel tree)
makes ``powervr`` dump the ``BOOT_DATA`` page whenever firmware boot times
out; it was used during early ``boot.S`` bring-up.

GRUB entry ``img-gpu``
======================

``tools/deploy.sh kernel`` installs the kernel, modules, DTB and initramfs,
backs up ``/boot/efi/EFI/BOOT/grub.cfg`` to ``grub.cfg.bak-img``, and appends
a non-default boot entry with ``powervr`` blacklisted:

.. code-block:: text

   menuentry "Debian 13 - Linux <release> (GPU clean-room FW, powervr blacklisted)" --id img-gpu
       linux /vmlinuz-<release> root=UUID=… … modprobe.blacklist=powervr
       devicetree /spacemit/<release>/k1-bananapi-f3.dtb

Because ``powervr`` is blacklisted at boot, a broken firmware image can never
prevent the board from booting; every test begins with a manual:

.. code-block:: sh

   sudo modprobe powervr exp_hw_support=1

Firmware search path and fallback hazard
========================================

The firmware is installed to
``/lib/firmware/updates/powervr/rogue_36.29.52.182_v1.fw``, which the Linux
firmware loader searches before ``/lib/firmware/powervr/``.

.. warning::

   If the file under ``/lib/firmware/updates/powervr/`` is truncated (for
   example after an unclean power cycle following a SoC hang), the kernel
   silently falls back to ``/lib/firmware/powervr/`` (:exp:`E010`). Always
   check the SHA-256 hash and verify that ``dmesg`` prints
   ``FW version v1.2 (build 1 OS)``.
