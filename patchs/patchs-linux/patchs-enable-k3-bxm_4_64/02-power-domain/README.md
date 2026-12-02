# 02 – pmdomain: driver de power domain da SpacemiT K1/K3

**Origem:** comunidade, Yixun Lan (`dlan@kernel.org`).
**Série:** "[PATCH v5 0/2] PM: spacemit: Add power domain support" (2026-11-18),
<https://patch.msgid.link/20261118-04-k3-pm-support-v5-0-42394acdf3e3@kernel.org>
(o wiki `../../patchs-community-k3/Home.mediawiki` ainda aponta para a v3).
**Estado:** em review. Mesmo mbox de
`../../patchs-community-k3/01-power-domain/`.
**Depende de:** pasta 01.

## Por que é necessária

O binding da K3 que entrou no mainline exige um `power-domains` para
`spacemit,k3-gpu`, e o `powervr` faz `dev_pm_domain_attach` no probe. Este é
o provider desse domínio.

## Patches

1. `0001-dt-bindings-power-…-controll.patch`: cria
   `include/dt-bindings/power/spacemit,k3-power.h` (e o da K1). A GPU da K3 é
   `K3_PMDOMAIN_GPU` = 1.
2. `0002-pmdomain-spacemit-Add-power-domain-driver.patch`:
   `drivers/pmdomain/spacemit/spacemit-pm-domains.c`
   (`CONFIG_SPACEMIT_PM_DOMAINS`).

## Como a K3 liga a GPU

Diferente da K1, na K3 o domínio da GPU usa o **modo hardware**
(`use_hw = true`): para ligar, o driver seta `auto_pwr_on` (bit 0) e
`hw_mode` (bit 4) no registrador `0xd0` da APMU, espera ~300 µs e confere o
bit 8 do registrador de status. A sequência de SLEEP1/SLEEP2/ISO fica a cargo
do próprio hardware.

## Notas

O kernel vendor (`spacemit-com/linux-6.18`, `k3.dtsi`) usa um nó de power
domain próprio (`&power K3_PMU_GPU_PWR_DOMAIN`), que não existe no mainline.
