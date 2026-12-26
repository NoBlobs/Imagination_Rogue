# Patches: the BXE-2-32 GPU of the SpacemiT K1 on Linux 7.4

These patches make the Imagination **BXE-2-32 MC1** GPU (BVNC `36.29.52.182`) of the SpacemiT K1 SoC
work with the mainline `powervr` driver. They were written on a clean **v7.4-rc4** (`b6a9fa34ce41`)
and also apply on v7.4.

What v7.4-rc4 already has:

- the `spacemit,k1-gpu` + `img,img-bxe-2-32` binding in
  `Documentation/devicetree/bindings/gpu/img,powervr-rogue.yaml`;
- the `CLK_GPU` clock and the `RESET_GPU` reset of the APMU;
- `#power-domain-cells` in the `syscon_apmu` node, but **no** power domain driver.

What is missing, and which folder provides it:

| Folder | Origin | Commits | Purpose |
|---|---|---|---|
| [01-clk-pm-aux](01-clk-pm-aux/README.md) | community (Yixun Lan), applied to `spacemit/clk-for-next` | 2 | the CCU of the APMU also creates the auxiliary device of the power domain |
| [02-power-domain](02-power-domain/README.md) | community (Yixun Lan), v5 series under review | 2 | domain IDs + K1/K3 `pmdomain` driver |
| [03-pvr-bxe-2-32](03-pvr-bxe-2-32/README.md) | ours | 1 | `powervr` accepts BVNC 36.29.52.182 (experimental) |
| [04-k1-gpu-dts](04-k1-gpu-dts/README.md) | community (Iker Pedrosa), v2 under review | 1 | `gpu@cac00000` node in `k1.dtsi`, enabled on every K1 board |
| [05-defconfig](05-defconfig/README.md) | ours | 1 | `SPACEMIT_PM_DOMAINS` and `DRM_POWERVR` in the riscv defconfig |
| [06-k1-gpu-clock](06-k1-gpu-clock/README.md) | ours | 1 | GPU at 819.2 MHz instead of the 307.2 MHz it has after reset |

The order matters: each folder depends on the previous ones (the DT uses `K1_PMDOMAIN_GPU` from
folder 02, and the power domain needs the auxiliary device of folder 01).

## Applying

With `../apply-patchs.py`, which builds K1 and K3 together from v7.4 (branch `k1-gpu`):

```bash
cd patchs/patchs-linux
./apply-patchs.py
```

To apply only this series, from the kernel tree in `patchs/patchs-linux/linux`:

```bash
git switch -c k1-bxe-2-32 v7.4
git am ../patchs-enable-k1-bxe_2_32/0*/*.patch
```

The `0*/*.patch` glob already gives the right order (folder, then patch number).

## Building

```bash
cd patchs/patchs-linux/linux
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=../build-bxe defconfig
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=../build-bxe -j$(nproc) Image modules dtbs
```

With your own `.config`, just make sure it has:

```
CONFIG_SPACEMIT_K1_CCU=y
CONFIG_SPACEMIT_PM_DOMAINS=m   (or y)
CONFIG_DRM_POWERVR=m
```

## Running on the board

1. Firmware: the driver asks for `powervr/rogue_36.29.52.182_v1.fw`. The free firmware of this project
   goes in `/lib/firmware/updates/powervr/`. Imagination also publishes a binary
   `rogue_36.29.52.182_v1.fw` in <https://gitlab.freedesktop.org/imagination/linux-firmware> (branch
   `powervr`); the one in `updates/` takes priority over the one of the package.
2. The core is marked as experimental, so the module only binds with:

   ```bash
   sudo modprobe powervr exp_hw_support=1
   ```

   or `powervr.exp_hw_support=1` on the kernel command line, or `options powervr exp_hw_support=1` in
   `/etc/modprobe.d/`.
3. Check: `dmesg | grep -i powervr` shows BVNC 36.29.52.182 and the firmware version;
   `/dev/dri/renderD*` appears; `/sys/kernel/debug/pm_genpd/` lists the `gpu` domain.

## Verification status

- The 7 patches apply cleanly with `git am`.
- Cross build on v7.4-rc4 (GCC 16, `W=1`) of `drivers/clk/spacemit/`, `drivers/pmdomain/spacemit/`,
  `drivers/gpu/drm/imagination/` and the DTBs of the BPI-F3 and Milk-V Jupiter: no errors and no new
  warnings (the kernel-doc warnings in `pvr_mmu.c` are already in mainline).
- `dt-validate` (dtschema) was not installed, so `make CHECK_DTBS=y` was **not** run.
- **Tested on the BPI-F3 on 2026-12-23** with Linux 7.4 and the free firmware: `testGpuFwVulkan all`
  gives 49 pass, 0 fail and 2 skip.

## Before sending upstream

Patches 03 and 05 (ours) carry the author's `Signed-off-by`. Patches 01, 02 and 04 are by other
authors and are already making their way through the list; they must not be sent again, only named as
dependencies. 03 is the only one missing on lore for the K1 GPU to work: nobody has sent the entry for
BVNC 36.29.52.182.
