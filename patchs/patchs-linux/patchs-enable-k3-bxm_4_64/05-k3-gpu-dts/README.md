# 05 – riscv: dts: nó da GPU na K3 e habilitação na Pico-ITX

**Origem:** nosso. Endereço, IRQ, clock e reset tirados do `k3.dtsi` do
kernel vendor (`spacemit-com/linux-6.18`, branch `k3-br-v1.0.y`, nó
`imggpu@cac00000`), reescritos no formato do binding do mainline.
**Depende de:** pasta 02 (`spacemit,k3-power.h` e `K3_PMDOMAIN_GPU`).

## Patches

### 0001 – `riscv: dts: spacemit: k3: Add GPU node`

Em `arch/riscv/boot/dts/spacemit/k3.dtsi`, direto em `soc` (que já é
`dma-noncoherent` e tem `interrupt-parent = <&saplic>`), antes de `eth0`
para manter a ordem de endereços:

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

| Propriedade | Mainline | Vendor |
|---|---|---|
| `compatible` | `spacemit,k3-gpu`, `img,img-bxm-4-64`, `img,img-rogue` | `img,rgx` (DDK proprietário) |
| `reg` | `0xcac00000`, 512 KiB | igual (`reg-names` removido) |
| `interrupts` | APLIC 75, nível alto | igual (`interrupt-names` removido) |
| `clocks` | `CLK_APMU_GPU`, nome `core` | igual, nome `clk_rgx` |
| `resets` | `RESET_APMU_GPU` | igual |
| `power-domains` | `&syscon_apmu K3_PMDOMAIN_GPU` | `&power K3_PMU_GPU_PWR_DOMAIN` (nó que não existe no mainline) |

Ficaram de fora do vendor: `operating-points-v2` (tabela de OPP, de 409 MHz
para cima), `#cooling-cells` e `thermal-zone`. O `powervr` do mainline não
faz DVFS, e o binding não tem essas propriedades.

É o mesmo endereço e o mesmo IRQ da GPU da K1.

### 0002 – `riscv: dts: spacemit: k3-pico-itx: Enable GPU`

`&gpu { status = "okay"; };` em `k3-pico-itx.dts`, depois de `&eth0`. A
GPU não depende de nada da placa, então `k3-com260-ifx` e
`k3-deepcomputing-fml13v05` só precisam da mesma linha; ficaram de fora por
não terem sido testadas.
