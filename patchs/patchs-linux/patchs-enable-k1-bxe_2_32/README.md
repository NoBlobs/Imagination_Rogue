# Patches: GPU BXE-2-32 da SpacemiT K1 no Linux 7.4-rc4

Estes patches fazem a GPU Imagination **BXE-2-32 MC1** (BVNC `36.29.52.182`)
da SoC SpacemiT K1 funcionar com o driver `powervr` do mainline, a partir do
Linux **v7.4-rc4** puro (`b6a9fa34ce41`).

O que o v7.4-rc4 já tem:

- o binding `spacemit,k1-gpu` + `img,img-bxe-2-32` em
  `Documentation/devicetree/bindings/gpu/img,powervr-rogue.yaml`;
- o clock `CLK_GPU` e o reset `RESET_GPU` da APMU;
- `#power-domain-cells` no nó `syscon_apmu`, mas **sem driver** de power domain.

O que falta, e cada pasta fornece:

| Pasta | Origem | Commits | Para quê |
|---|---|---|---|
| [01-clk-pm-aux](01-clk-pm-aux/README.md) | comunidade (Yixun Lan), aplicado em `spacemit/clk-for-next` | 2 | O CCU da APMU passa a criar o auxiliary device do power domain |
| [02-power-domain](02-power-domain/README.md) | comunidade (Yixun Lan), série v5 em review | 2 | IDs dos domínios + driver `pmdomain` K1/K3 |
| [03-pvr-bxe-2-32](03-pvr-bxe-2-32/README.md) | nosso | 1 | O `powervr` aceita o BVNC 36.29.52.182 (experimental) |
| [04-k1-gpu-dts](04-k1-gpu-dts/README.md) | comunidade (Iker Pedrosa), v2 em review | 1 | Nó `gpu@cac00000` no `k1.dtsi`, ligado em todas as placas K1 |
| [05-defconfig](05-defconfig/README.md) | nosso | 1 | `SPACEMIT_PM_DOMAINS` e `DRM_POWERVR` no defconfig riscv |

A ordem importa: cada pasta depende das anteriores (o DT usa
`K1_PMDOMAIN_GPU` da pasta 02, o power domain precisa do auxiliary device da
pasta 01).

## Aplicar

```bash
cd /home/thalles/0-git/NoBlobs/Imagination_BXE-2-32/patchs/patchs-linux/linux
git switch -c k1-bxe-2-32 v7.4-rc4
git am ../patchs-enable-k1-bxe_2_32/0*/*.patch
```

O glob `0*/*.patch` já sai na ordem certa (pasta e depois número do patch).
O clone já tem a branch `k1-bxe-2-32` com esses 7 commits aplicados. A versão
anterior, com o nosso nó de DT, ficou na branch `k1-bxe-2-32-old`.

## Compilar

```bash
cd /home/thalles/0-git/NoBlobs/Imagination_BXE-2-32/patchs/patchs-linux/linux
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=../build-bxe defconfig
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=../build-bxe -j$(nproc) Image modules dtbs
```

Com um `.config` próprio, basta garantir:

```
CONFIG_SPACEMIT_K1_CCU=y
CONFIG_SPACEMIT_PM_DOMAINS=m   (ou y)
CONFIG_DRM_POWERVR=m
```

## Rodar na placa

1. Firmware: o driver pede `powervr/rogue_36.29.52.182_v1.fw`. O firmware
   aberto deste projeto (`Imagination_BXE-2-32`, `build/rogue_36.29.52.182_v1.fw`)
   vai em `/lib/firmware/updates/powervr/`. A Imagination também publica um
   `rogue_36.29.52.182_v1.fw` binário em
   <https://gitlab.freedesktop.org/imagination/linux-firmware> (branch
   `powervr`); o de `updates/` tem prioridade sobre o do pacote.
2. O núcleo está marcado como experimental, então o módulo só faz bind com:

   ```bash
   sudo modprobe powervr exp_hw_support=1
   ```

   ou `powervr.exp_hw_support=1` na linha de comando do kernel, ou
   `options powervr exp_hw_support=1` em `/etc/modprobe.d/`.
3. Conferir: `dmesg | grep -i powervr` mostra o BVNC 36.29.52.182 e a versão
   do firmware; `/dev/dri/renderD*` aparece; `/sys/kernel/debug/pm_genpd/`
   lista o domínio `gpu`.

## Estado da verificação

- Os 7 patches aplicam limpo sobre o v7.4-rc4 com `git am`.
- Compilação cruzada (GCC 16, `W=1`) de `drivers/clk/spacemit/`,
  `drivers/pmdomain/spacemit/`, `drivers/gpu/drm/imagination/` e dos DTBs da
  BPI-F3 e Milk-V Jupiter: sem erros e sem warnings novos (os avisos de
  kernel-doc em `pvr_mmu.c` já existem no mainline).
- `dt-validate` (dtschema) não está instalado nesta máquina, então
  `make CHECK_DTBS=y` **não** foi rodado.
- **Não testado na placa** com esta combinação exata. A versão anterior
  (commit `00c08d3af3f6` do fork `NoBlobs/linux`, sobre v7.4-rc1) usava um
  driver de power domain próprio com a mesma sequência de registradores
  (`0xd0`, bits SLEEP1/SLEEP2/ISO) e foi a usada nos testes até agora.

## Antes de enviar upstream

Os patches 03 e 05 (nossos) não têm `Signed-off-by`: adicione o seu
(`git rebase --signoff v7.4-rc4..` na branch, ou `git commit --amend -s`)
depois de revisar. Os patches 01, 02 e 04 são de outros autores e já seguem o
caminho deles na lista; não devem ser reenviados, só citados como dependência.
O 03 é o único que falta no lore para a GPU da K1 funcionar: ninguém enviou a
entrada do BVNC 36.29.52.182.
