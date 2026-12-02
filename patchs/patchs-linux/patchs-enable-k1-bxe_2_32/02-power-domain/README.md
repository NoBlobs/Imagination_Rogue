# 02 – pmdomain: driver de power domain da SpacemiT K1/K3

**Origem:** comunidade, Yixun Lan (`dlan@kernel.org`).
**Série:** "[PATCH v5 0/2] PM: spacemit: Add power domain support" (2026-11-18),
<https://patch.msgid.link/20261118-04-k3-pm-support-v5-0-42394acdf3e3@kernel.org>
**Estado:** em review (pedido de merge ao Ulf Hansson). Acked-by do Conor
Dooley no binding, testada na BPI-F3 (Frédéric Mahé) e na OrangePi RV2
(Iker Pedrosa). Mesmo mbox usado em
`../../patchs-community-k3/01-power-domain/`.
**Depende de:** pasta 01 (o driver se liga ao auxiliary device
`spacemit_ccu.k1-apmu-pmdomain`).

## Por que é necessária

O binding da GPU da K1 exige `power-domains`, e o `powervr` faz
`dev_pm_domain_attach` no probe. A GPU fica num domínio de energia próprio
da APMU que, depois do boot, pode estar desligado e isolado. Sem um provider
de genpd o probe da GPU nunca termina, e com o domínio desligado qualquer
acesso aos registradores da GPU trava o barramento.

## Patches

1. `0001-dt-bindings-power-spacemit-Add-power-domain-controll.patch`:
   cria `include/dt-bindings/power/spacemit,k1-power.h` (e o da K3). A GPU da
   K1 é `K1_PMDOMAIN_GPU` = 1.
2. `0002-pmdomain-spacemit-Add-power-domain-driver.patch`:
   `drivers/pmdomain/spacemit/spacemit-pm-domains.c`, um driver genpd
   (`CONFIG_SPACEMIT_PM_DOMAINS`, pode ser módulo). Para a GPU da K1 usa o
   registrador `0xd0` da APMU: ao ligar, seta SLEEP1 (bit 2), depois
   SLEEP2 (bit 3), depois libera o isolamento (bit 1), com esperas de
   15–20 µs entre eles, e espera o bit 0 do registrador de status da APMU;
   ao desligar faz o inverso.

## Notas

- Os IDs começam em 0 (`K1_PMDOMAIN_VPU` = 0). A versão antiga do nosso fork
  (`spacemit,k1-power.h` com `K1_PD_GPU` = 2) **não** é compatível: DTs
  antigos que usem aquele header precisam trocar para `K1_PMDOMAIN_GPU`.
- A sequência de registradores da GPU é a mesma do driver próprio que
  usamos até o v7.4-rc1 (`k1-apmu-pd.c`), que foi o testado com a BXE.
