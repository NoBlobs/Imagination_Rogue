# Patches: GPU BXM-4-64 da SpacemiT K3 no Linux 7.4-rc4

Estes patches fazem a GPU Imagination **BXM-4-64 MC1** da SoC SpacemiT K3
funcionar com o driver `powervr` do mainline, a partir do Linux **v7.4-rc4**
puro (`b6a9fa34ce41`).

O que o v7.4-rc4 já tem:

- o binding `spacemit,k3-gpu` + `img,img-bxm-4-64` em
  `Documentation/devicetree/bindings/gpu/img,powervr-rogue.yaml` (commit
  `16f30811a935`, Baihui Liang). Ele exige **um** `power-domains` e um clock;
- o clock `CLK_APMU_GPU` e o reset `RESET_APMU_GPU` da APMU;
- `#power-domain-cells` no nó `syscon_apmu`, mas **sem driver** de power domain;
- suporte no `powervr` à BXM-4-64 **36.52.104.182** (a do T-Head TH1520), que
  **não** é a configuração da K3.

O que falta, e cada pasta fornece:

| Pasta | Origem | Commits | Para quê |
|---|---|---|---|
| [01-clk-pm-aux](01-clk-pm-aux/README.md) | comunidade (Yixun Lan), aplicado em `spacemit/clk-for-next` | 2 | O CCU da APMU passa a criar o auxiliary device do power domain |
| [02-power-domain](02-power-domain/README.md) | comunidade (Yixun Lan), série v5 em review | 2 | IDs dos domínios + driver `pmdomain` K1/K3 |
| [03-pvr-probe-sem-power-domain](03-pvr-probe-sem-power-domain/README.md) | comunidade (Baihui Liang), série "GPU" do wiki, v3 | 1 | `powervr` aceita nó sem `power-domains` (alternativa) |
| [04-pvr-bxm-4-64](04-pvr-bxm-4-64/README.md) | nosso | 1 | `powervr` reconhece o BVNC 36.56.104.183 (experimental) |
| [05-k3-gpu-dts](05-k3-gpu-dts/README.md) | nosso | 2 | Nó `gpu@cac00000` no `k3.dtsi` e habilitação na Pico-ITX |
| [06-defconfig](06-defconfig/README.md) | nosso | 1 | `SPACEMIT_PM_DOMAINS` e `DRM_POWERVR` no defconfig riscv |
| [07-k3-ufs-dts](07-k3-ufs-dts/README.md) | nosso | 1 | Nó `ufs@c0e00000` e habilitação na Pico-ITX, que tem o rootfs na UFS |

As pastas 01 e 02 são idênticas às de `../patchs-enable-k1-bxe_2_32`: o
driver de power domain é o mesmo para K1 e K3. A 06 tem o mesmo diff que a
05 da K1, só muda a mensagem do commit. As duas séries não devem ser
aplicadas juntas sem tirar as duplicatas.

## Aplicar

Pelo `../apply-patchs.py`, que monta K1 e K3 juntas a partir do **v7.4**
(branch `k1-gpu`). Da K3 ele aplica só a 04, a 05 e a 07 (mais o driver UFS de
`../patchs-community-k3/07-ufs`): a 01 e a 02 vêm da K1
(mesmo patch-id), a 06 tem o mesmo diff que a 05-defconfig da K1, e a 03 é
dispensável com o power domain funcionando.

```bash
cd /home/thalles/0-git/NoBlobs/Imagination_BXE-2-32/patchs/patchs-linux
./apply-patchs.py
```

A 04 foi regenerada (2026-11-30) para aplicar depois do patch da BXE-2-32
(`../patchs-enable-k1-bxe_2_32/03-pvr-bxe-2-32`): as duas BVNCs ficam no
mesmo `case` de `PVR_GPU_EXPERIMENTAL`. Por isso ela não aplica mais sozinha
sobre o v7.4-rc4 puro; o original está no histórico da branch `k3-bxm-4-64`.

## Compilar

```bash
cd /home/thalles/0-git/NoBlobs/Imagination_BXE-2-32/patchs/patchs-linux/linux
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=../build-bxm defconfig
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=../build-bxm -j$(nproc) Image modules dtbs
```

Com um `.config` próprio: `CONFIG_SPACEMIT_K3_CCU=y`,
`CONFIG_SPACEMIT_PM_DOMAINS=m` (ou `y`) e `CONFIG_DRM_POWERVR=m`.

## Rodar na placa

1. Firmware: o driver pede `powervr/rogue_36.56.104.183_v1.fw`. A Imagination
   publica esse arquivo no repositório `linux-firmware` dela
   (<https://gitlab.freedesktop.org/imagination/linux-firmware>, branch
   `powervr`). Ele ainda não está no pacote `linux-firmware` do Arch desta
   máquina, que só traz 33.15.11.3, 36.52.104.182 e 36.53.104.796.
2. O núcleo está marcado como experimental:

   ```bash
   sudo modprobe powervr exp_hw_support=1
   ```

3. Conferir em `dmesg | grep -i powervr` o BVNC que o driver leu da GPU. Se
   não for 36.56.104.183, a pasta 04 precisa ser ajustada (ver o README
   dela).
4. Userspace: o Mesa tem device info para 36.56.104.183 desde o commit
   `1db1038a61a` (set/2025).

## Estado da verificação

- Os 9 patches aplicam limpo sobre o v7.4-rc4 com `git am`.
- Compilação cruzada (GCC 16, `W=1`) de `drivers/clk/spacemit/`,
  `drivers/pmdomain/spacemit/`, `drivers/gpu/drm/imagination/` e dos DTBs
  `k3-pico-itx`, `k3-com260-ifx` e `k3-deepcomputing-fml13v05`: sem erros e
  sem warnings novos.
- `dt-validate` não está instalado nesta máquina, então `CHECK_DTBS=y` **não**
  foi rodado.
- **Não testado em hardware K3.** O BVNC vem de fontes externas (ver
  pasta 04), não de uma leitura feita por nós.

## Antes de enviar upstream

Os patches 04–06 não têm `Signed-off-by`: adicione o seu depois de revisar.
Os patches 01–03 são de outros autores e só devem ser citados como
dependência.
