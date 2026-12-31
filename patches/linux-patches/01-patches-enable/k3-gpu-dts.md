# 0008 – riscv: dts: GPU node of the K3, enabled by default

**Origin:** ours. The address, IRQ, clock and reset come from the `k3.dtsi` of the vendor kernel
(`spacemit-com/linux-6.18`, branch `k3-br-v1.0.y`, node `imggpu@cac00000`), rewritten in the format of
the mainline binding.
**Depends on:** patches 0005 and 0006 (`spacemit,k3-power.h` and `K3_PMDOMAIN_GPU`).

## Patches

### 0008 – `riscv: dts: spacemit: k3: Add GPU node`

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

The GPU uses only SoC resources. Omitting `status` enables it on all K3 boards without board overrides.
