<!-- SPDX-License-Identifier: GPL-2.0-only -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# 07-k1-display — SpacemiT K1 HDMI display driver

Port of the SpacemiT K1 Saturn display driver (DPU, HDMI, MIPI DSI/D-PHY), derived from
SpacemiT's display code, to Linux 7.4.

## Why a separate directory (`drivers/gpu/drm/spacemit-k1/`)

The same kernel branch also carries the upstream-bound SpacemiT K3 Saturn DPU driver
(`../../../community/k3-display/02-display`) under `drivers/gpu/drm/spacemit/` (`CONFIG_DRM_SPACEMIT`).
Placing the K1 port in `drivers/gpu/drm/spacemit-k1/` (`CONFIG_DRM_SPACEMIT_K1`,
`CONFIG_SPACEMIT_K1_HDMI`, `CONFIG_SPACEMIT_K1_MIPI_PANEL`) lets both drivers coexist cleanly in
one kernel image without conflicting symbols or Kconfig entries.

## Patches

1. `0001-drm-spacemit-k1-add-SpacemiT-K1-Saturn-display-drive.patch`: driver sources, headers
   (`include/dt-bindings/display/spacemit-dpu.h`, `include/soc/spacemit/spacemit_panel.h`),
   `Kconfig` and `Makefile`, with Linux 7.4 DRM API updates, modular (`=m`) support, and
   hardware bring-up fixes (clearing all 16 CMPS composer layers left by U-Boot/`simpledrm`,
   waiting for `ctl2_nml_cfg_rdy` before stopping the HDMI PLL, clearing `OUTCTRL`
   `underflow0/1_irq_status` in `dpu_isr()`, and fixing `spacemit_drm_unbind()` /
   `devm_request_irq()`).
2. `0002-riscv-dts-spacemit-add-K1-HDMI-display-nodes-and-ena.patch`: HDMI pinctrl (GPIO 86–89),
   `display_subsystem_hdmi`, `dpu_online2_hdmi` and `hdmi` under `multimedia-bus` in `k1.dtsi`,
   plus the 768 KiB `dpu_resv` pool (`0x2ff40000`) and HDMI enablement on `k1-bananapi-f3.dts`.
3. `0003-riscv-defconfig-spacemit-k1-enable-HDMI-display-driv.patch`: enables
   `CONFIG_DRM_SPACEMIT_K1=m` and `CONFIG_SPACEMIT_K1_HDMI=m` in `arch/riscv/configs/defconfig`.

## Verification

- Tested on the Banana Pi BPI-F3 (16 GiB, SpacemiT K1) on Linux 7.4.0 with HDMI at 1920x1080@60Hz
  (EDID detection, `spacemitdrmfb` console handoff from `simpledrm`, zero DPU underflows, steady
  ~120 IRQs/s on `DPU_ONLINE` for 60 Hz EOF + VSYNC) alongside `powervr` (BXE-2-32, free firmware
  v1.2).
