# 05 – riscv: dts: GPU node of the K3, enabled on the Pico-ITX

**Origin:** ours. The address, IRQ, clock and reset come from the `k3.dtsi` of the vendor kernel
(`spacemit-com/linux-6.18`, branch `k3-br-v1.0.y`, node `imggpu@cac00000`), rewritten in the format of
the mainline binding.
**Depends on:** folder 02 (`spacemit,k3-power.h` and `K3_PMDOMAIN_GPU`).

## Patches

### 0001 – `riscv: dts: spacemit: k3: Add GPU node`

In `arch/riscv/boot/dts/spacemit/k3.dtsi`, directly under `soc` (which is already `dma-noncoherent` and
has `interrupt-parent = <&saplic>`), before `eth0` to keep the address order:

```dts
gpu: gpu@cac00000 {
	compatible = "spacemit,k3-gpu", "img,img-bxm-4-64",
		     "img,img-rogue";
	reg = <0x0 0xcac00000 0x0 0x80000>;
	clocks = <&syscon_apmu CLK_APMU_GPU>;
	clock-names = "core";
	interrupts = <75 IRQ_TYPE_LEVEL_HIGH>;
	power-domains = <&syscon_apmu K3_PMDOMAIN_GPU>;
	resets = <&syscon_apmu RESET_APMU_GPU>;
	status = "disabled";
};
```

| Property | Mainline | Vendor |
|---|---|---|
| `compatible` | `spacemit,k3-gpu`, `img,img-bxm-4-64`, `img,img-rogue` | `img,rgx` (proprietary DDK) |
| `reg` | `0xcac00000`, 512 KiB | same (`reg-names` removed) |
| `interrupts` | APLIC 75, level high | same (`interrupt-names` removed) |
| `clocks` | `CLK_APMU_GPU`, name `core` | same, name `clk_rgx` |
| `resets` | `RESET_APMU_GPU` | same |
| `power-domains` | `&syscon_apmu K3_PMDOMAIN_GPU` | `&power K3_PMU_GPU_PWR_DOMAIN` (a node that does not exist in mainline) |

Left out from the vendor node: `operating-points-v2` (OPP table, from 409 MHz up), `#cooling-cells` and
`thermal-zone`. The mainline `powervr` has no DVFS, and the binding does not have these properties.

The address and the IRQ are the same as for the GPU of the K1.

### 0002 – `riscv: dts: spacemit: k3-pico-itx: Enable GPU`

`&gpu { status = "okay"; };` in `k3-pico-itx.dts`, after `&eth0`. The GPU does not depend on anything
on the board, so `k3-com260-ifx` and `k3-deepcomputing-fml13v05` only need the same line; they were left
out because they were not tested.
