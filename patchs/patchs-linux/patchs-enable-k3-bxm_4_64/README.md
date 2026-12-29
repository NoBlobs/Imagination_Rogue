# Patches: the BXM-4-64 GPU of the SpacemiT K3 on Linux 7.4

These patches make the Imagination **BXM-4-64 MC1** GPU of the SpacemiT K3 SoC work with the mainline
`powervr` driver. They were written on a clean **v7.4-rc4** (`b6a9fa34ce41`) and are now applied on
v7.4.

What v7.4-rc4 already has:

- the `spacemit,k3-gpu` + `img,img-bxm-4-64` binding in
  `Documentation/devicetree/bindings/gpu/img,powervr-rogue.yaml` (commit `16f30811a935`, Baihui
  Liang). It requires **one** `power-domains` and one clock;
- the `CLK_APMU_GPU` clock and the `RESET_APMU_GPU` reset of the APMU;
- `#power-domain-cells` in the `syscon_apmu` node, but **no** power domain driver;
- support in `powervr` for the BXM-4-64 **36.52.104.182** (the one of the T-Head TH1520), which is
  **not** the configuration of the K3.

What is missing, and which folder provides it:

| Folder | Origin | Commits | Purpose |
|---|---|---|---|
| [01-clk-pm-aux](01-clk-pm-aux/README.md) | community (Yixun Lan), applied to `spacemit/clk-for-next` | 2 | the CCU of the APMU also creates the auxiliary device of the power domain |
| [02-power-domain](02-power-domain/README.md) | community (Yixun Lan), v5 series under review | 2 | domain IDs + K1/K3 `pmdomain` driver |
| [03-pvr-probe-without-power-domain](03-pvr-probe-without-power-domain/README.md) | community (Baihui Liang), "GPU" series of the wiki, v3 | 1 | `powervr` accepts a node without `power-domains` (alternative) |
| [04-pvr-bxm-4-64](04-pvr-bxm-4-64/README.md) | ours | 1 | `powervr` recognises BVNC 36.56.104.183 (experimental) |
| [05-k3-gpu-dts](05-k3-gpu-dts/README.md) | ours | 2 | `gpu@cac00000` node in `k3.dtsi`, enabled on the Pico-ITX |
| [06-defconfig](06-defconfig/README.md) | ours | 1 | `SPACEMIT_PM_DOMAINS` and `DRM_POWERVR` in the riscv defconfig |
| [07-k3-ufs-dts](07-k3-ufs-dts/README.md) | ours | 1 | `ufs@c0e00000` node, enabled on the Pico-ITX, which has its root filesystem on UFS |
| [08-k3-gpu-clock](08-k3-gpu-clock/README.md) | ours | 2 | GPU at 1 GHz instead of the 307.2 MHz it has after reset, and the correction of the clock driver that it needs |
| [09-k3-display-defconfig](09-k3-display-defconfig/README.md) | community (Cody Kang), rebased | 1 | the DisplayPort output in the riscv defconfig; the drivers are in `../patchs-community-k3/08-display` |
| [10-k3-ufs-defconfig](10-k3-ufs-defconfig/README.md) | ours | 1 | the UFS in the riscv defconfig, built in |
| [11-k3-display-power-domains](11-k3-display-power-domains/README.md) | ours | 2 | the power domains of the display, so that the kernel doesn't turn it off |
| [12-k3-usb-defconfig](12-k3-usb-defconfig/README.md) | ours | 1 | the USB 3 controllers and their PHY in the riscv defconfig |

Folders 01 and 02 are identical to those of `../patchs-enable-k1-bxe_2_32`: the power domain driver is
the same for the K1 and the K3. 06 has the same diff as 05 of the K1, only the commit message differs.
The two series must not be applied together without removing the duplicates.

## Applying

With `../apply-patchs.py`, which builds K1 and K3 together from **v7.4** (branch `k1-gpu`). From the K3
it only applies 04, 05 and 07 to 12 (plus the UFS driver and the display of `../patchs-community-k3`, folders
`07-ufs`, `08-display` and `10-display-clk`): 01 and 02 come from the K1 (same patch-id), 06 has the same
diff as the 05-defconfig of the K1, and 03 is not needed
when the power domain works.

```bash
cd patchs/patchs-linux
./apply-patchs.py
```

04 was regenerated (2026-11-30) to apply after the BXE-2-32 patch
(`../patchs-enable-k1-bxe_2_32/03-pvr-bxe-2-32`): the two BVNCs are in the same `case` of
`PVR_GPU_EXPERIMENTAL`. It therefore no longer applies on its own on a clean kernel.

## Building

```bash
cd patchs/patchs-linux/linux
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=../build-bxm defconfig
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=../build-bxm -j$(nproc) Image modules dtbs
```

With your own `.config`: `CONFIG_SPACEMIT_K3_CCU=y`, `CONFIG_SPACEMIT_PM_DOMAINS=m` (or `y`),
`CONFIG_DRM_POWERVR=m`, and the options of folders 09 (display), 10 (UFS) and 12 (USB).

## Running on the board

1. Firmware: the driver asks for `powervr/rogue_36.56.104.183_v1.fw`. The free firmware of this project
   goes in `/lib/firmware/updates/powervr/`. Imagination also publishes this file in its
   `linux-firmware` repository (<https://gitlab.freedesktop.org/imagination/linux-firmware>, branch
   `powervr`).
2. The core is marked as experimental:

   ```bash
   sudo modprobe powervr exp_hw_support=1
   ```

3. Check in `dmesg | grep -i powervr` the BVNC that the driver read from the GPU. If it is not
   36.56.104.183, folder 04 must be adjusted (see its README).
4. Userspace: Mesa has device info for 36.56.104.183 since commit `1db1038a61a` (September 2025).

## Verification status

- The patches that `../apply-patchs.py` uses apply cleanly on v7.4.
- Cross build on v7.4-rc4 (GCC 16, `W=1`) of `drivers/clk/spacemit/`, `drivers/pmdomain/spacemit/`,
  `drivers/gpu/drm/imagination/` and the `k3-pico-itx`, `k3-com260-ifx` and `k3-deepcomputing-fml13v05`
  DTBs: no errors and no new warnings.
- `dt-validate` was not installed, so `CHECK_DTBS=y` was **not** run.
- **Tested on the K3 Pico-ITX on 2026-12-23** with Linux 7.4 and the free firmware: the BVNC read from
  the GPU is 36.56.104.183, `testGpuFwVulkan all` gives 49 pass, 0 fail and 2 skip, and
  `testGpuFwLinuxPvr` passes without an oops or a leak (see
  [E003](../../../docs/logRefs/36.56.104.183/E003-parity-with-the-bxe.md)).

- **Display, USB and UFS v11: tested on the K3 Pico-ITX on 2026-12-29**, with X11 and Wayland desktops, see
  [E010](../../../docs/logRefs/36.56.104.183/E010-display-and-desktops.md).

## Before sending upstream

Patches 04 to 07, 11 and 12 carry the author's `Signed-off-by`. Patches 01 to 03 are by other authors and must
only be named as dependencies.
