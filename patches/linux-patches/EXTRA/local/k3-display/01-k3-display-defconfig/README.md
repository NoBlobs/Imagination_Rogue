# 01 – riscv: defconfig: display of the K3

**Origin:** community (Cody Kang), patch 16 of the v4 series in `../../../community/k3-display/02-display`,
rebased by us.
**Depends on:** the other 15 patches of that series, and `../../../community/k3-display/01-display-clk`.

It enables `CONFIG_DRM_SPACEMIT=m`, `CONFIG_SPACEMIT_INNO_DP=y` (built into that module) and
`CONFIG_DRM_DISPLAY_CONNECTOR=m`. The original does not apply after
`../../../../01-patches-enable/defconfig.md`, which adds `CONFIG_DRM_POWERVR=m` beside the same lines, so
`../../../../apply-patches.py` skips it (`SKIP`) and applies this one. The three added lines are the same.

## What the series gives

The DisplayPort output of the Pico-ITX (alternate mode of the Type-C receptacle) and of the CoM260-IFX. The
eDP panel of the Pico-ITX is not enabled by it.

**It needs a U-Boot of SpacemiT with display support.** The cover letter of v3 names the branch
[k3-br-v1.0.y](https://github.com/spacemit-com/uboot-for-k3-display-verify/tree/k3-br-v1.0.y), or a later
official release.

The clock patch was number 6 of v3. It is not in v4 because it was applied to the `clk-spacemit` branch, but the
display does not work without it, so it has its own folder here.

## Status

- **It runs on the Pico-ITX** (2026-12-29, 1920x1080), with the GPU drawing for it: Vulkan straight on the display, X11 and
  Wayland, see [E010](../../../../../../docs/logRefs/36.56.104.183/E010-display-and-desktops.md). It needs `../11-k3-display-power-domains`.
  The author tested v4 on both boards. We don't have the CoM260-IFX.
- Known problem of v4: one monitor (ViewSonic VX2762-4K-MHDU) does not come back from standby at the first try.
  The author has a fix and plans a v5. There was none on the list on 2026-12-29.
- The K1 has no display series. These modules do nothing on it.
