# 04 – riscv: dts: nó da GPU na K1

**Origem:** comunidade, Iker Pedrosa (`ikerpedrosam@gmail.com`). É a entrada
**GPU** do wiki `../../patchs-community-k1/Home.mediawiki`.
**Série:** "[PATCH v2] riscv: dts: spacemit: k1: add PowerVR GPU device node"
(2026-11-18),
<https://patch.msgid.link/20261118-orangepi-gpu-v2-1-f68676f844eb@gmail.com>
**Estado:** review. Tem `Reviewed-by` de Yixun Lan (mantenedor SpacemiT) e de
Troy Mitchell, e `Tested-by` de Frédéric Mahé na BPI-F3. Mesmo arquivo de
`../../patchs-community-k1/04-gpu/`.
**Depende de:** pasta 02 (`#include <dt-bindings/power/spacemit,k1-power.h>`
e `K1_PMDOMAIN_GPU`). Sem ela o DT não compila.

## O patch

Em `arch/riscv/boot/dts/spacemit/k1.dtsi`, dentro de `multimedia-bus` (que já
traz o `dma-ranges` dos masters de mídia):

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

| Propriedade | Valor | De onde vem |
|---|---|---|
| `reg` | `0xcac00000`, 512 KiB | Janela de registradores da GPU; termina onde começa `eth0` (`0xcac80000`) |
| `interrupts` | PLIC 75 | IRQ da GPU |
| `clocks` | `CLK_GPU` da APMU | Já existe no `ccu-k1` do v7.4-rc4 |
| `resets` | `RESET_GPU` da APMU | Já existe no `reset-spacemit-k1` do v7.4-rc4 |
| `power-domains` | `K1_PMDOMAIN_GPU` | Pasta 02; o binding torna obrigatório para `spacemit,k1-gpu` |

Os valores são os mesmos do nó que tínhamos escrito, que foi substituído por
este.

## Diferença para o nosso nó anterior

| | Nosso (substituído) | Este (Iker v2) |
|---|---|---|
| Patches | 2: nó no `k1.dtsi` com `status = "disabled"` + `&gpu { status = "okay"; }` na BPI-F3 | 1: nó sem `status`, ou seja, ligado em **todas** as placas K1 |
| Ordem das propriedades | `clocks` antes de `interrupts` | `interrupts` antes de `clocks` |

A v1 do Iker (RFC, 15/10) tinha o mesmo formato do nosso, com a habilitação
na OrangePi RV2. Na v2 a habilitação por placa saiu, porque a GPU não depende
de nada da placa. Usar a versão em review evita mandar para a lista um patch
concorrente.

A versão anterior está na branch `k1-bxe-2-32-old` do clone.

## Efeito de ficar ligado em todas as placas

Enquanto a pasta 03 marcar o núcleo como experimental, um kernel com
`powervr` e sem `exp_hw_support=1` vai logar no boot de qualquer placa K1:

```
powervr cac00000.gpu: [drm] *ERROR* Unsupported GPU! Set 'exp_hw_support' to bypass this check.
```

e o probe falha com `-ENODEV`. Não trava nada; é o comportamento esperado
até o núcleo virar `PVR_GPU_SUPPORTED`.
