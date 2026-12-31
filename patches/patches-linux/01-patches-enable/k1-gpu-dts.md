# 0009 – riscv: dts: GPU node of the K1

**Origin:** community, Iker Pedrosa (`ikerpedrosam@gmail.com`). It is the **GPU** entry of the wiki
`../EXTRA/unused/patches-community-k1/Home.mediawiki`.
**Series:** "[PATCH v2] riscv: dts: spacemit: k1: add PowerVR GPU device node" (2026-11-18),
<https://patch.msgid.link/20261118-orangepi-gpu-v2-1-f68676f844eb@gmail.com>
**Status:** under review. It has `Reviewed-by` from Yixun Lan (SpacemiT maintainer) and Troy Mitchell,
and `Tested-by` from Frédéric Mahé on the BPI-F3. Same file as in `../EXTRA/unused/patches-community-k1/04-gpu/`.
**Depends on:** patches 0005 and 0006 (`#include <dt-bindings/power/spacemit,k1-power.h>` and `K1_PMDOMAIN_GPU`).
Without it the DT does not compile.

## The patch

In `arch/riscv/boot/dts/spacemit/k1.dtsi`, inside `multimedia-bus` (which already brings the
`dma-ranges` of the media masters):

```dts
gpu: gpu@cac00000 {
	compatible = "spacemit,k1-gpu", "img,img-bxe-2-32", "img,img-rogue";
	reg = <0x0 0xcac00000 0x0 0x80000>;
	interrupts = <75>;
	clocks = <&syscon_apmu CLK_GPU>;
	clock-names = "core";
	resets = <&syscon_apmu RESET_GPU>;
	power-domains = <&syscon_apmu K1_PMDOMAIN_GPU>;
};
```

| Property | Value | Where it comes from |
|---|---|---|
| `reg` | `0xcac00000`, 512 KiB | GPU register window; it ends where `eth0` starts (`0xcac80000`) |
| `interrupts` | PLIC 75 | GPU IRQ |
| `clocks` | `CLK_GPU` of the APMU | already in the `ccu-k1` of v7.4-rc4 |
| `resets` | `RESET_GPU` of the APMU | already in the `reset-spacemit-k1` of v7.4-rc4 |
| `power-domains` | `K1_PMDOMAIN_GPU` | patches 0005 and 0006; the binding makes it mandatory for `spacemit,k1-gpu` |

The values are the same as in the node that we had written, which this one replaced.

## Difference from our previous node

| | Ours (replaced) | This one (Iker v2) |
|---|---|---|
| Patches | 2: node in `k1.dtsi` with `status = "disabled"` + `&gpu { status = "okay"; }` on the BPI-F3 | 1: node without `status`, that is, enabled on **every** K1 board |
| Property order | `clocks` before `interrupts` | `interrupts` before `clocks` |

Iker's v1 (RFC, 2026-10-15) had the same shape as ours, enabled on the OrangePi RV2. The per-board
enablement went away in v2, because the GPU does not depend on anything on the board. Using the version
under review avoids sending a competing patch to the list.

## Effect of being enabled on every board

While patch 0001 marks the core as experimental, a kernel with `powervr` and without `exp_hw_support=1`
logs this at boot on any K1 board:

```
powervr cac00000.gpu: [drm] *ERROR* Unsupported GPU! Set 'exp_hw_support' to bypass this check.
```

and the probe fails with `-ENODEV`. Nothing hangs; this is the expected behaviour until the core
becomes `PVR_GPU_SUPPORTED`.
