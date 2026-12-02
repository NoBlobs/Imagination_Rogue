# 01 – clk: spacemit: auxiliary device do power domain

**Origem:** comunidade, Yixun Lan (`dlan@kernel.org`).
**Série:** "[PATCH 0/2] clk: spacemit: extend to support pm domain driver"
(2026-10-08),
<https://lore.kernel.org/spacemit/20261008-04-k3-clk-pm-aux-v1-0-8372d7307694@kernel.org/>
**Estado:** aplicada em 2026-11-26 na árvore SpacemiT, branch `clk-for-next`
(commits `92abd348af18` e `a2aa2b526090`), prevista para o v7.5. Ainda não
está no v7.4-rc4. É o pré-requisito citado na carta de apresentação da série
de power domain (pasta 02).

Mesmos arquivos de `../../patchs-enable-k1-bxe_2_32/01-clk-pm-aux/`.

## Por que é necessária

Os registradores de energia da GPU da K3 (`0xd0`) ficam dentro da APMU, a
região que o driver de clock `ccu-k3` já mapeia. O CCU expõe sub-funções como
*auxiliary devices* que compartilham o regmap; no v7.4-rc4 só existe o de
reset. Sem estes patches ninguém cria `spacemit_ccu.k3-apmu-pmdomain`, o
driver da pasta 02 nunca faz probe, e a GPU fica em `-EPROBE_DEFER`.

## Patches

1. `0001-…rename-to-generic-ccu-aux-register-func.patch`: renomeia
   `spacemit_ccu_reset_register()` para uma função genérica de registro de
   auxiliary device, sem mudar comportamento.
2. `0002-…register-pm-domain-auxiliary-driver.patch`: acrescenta `pm_name` em
   `struct spacemit_ccu_data` e define `.pm_name = "k3-apmu-pmdomain"` na APMU
   da K3 (e `"k1-apmu-pmdomain"` na K1).

## Notas

Baixados do lore como foram enviados, sem os `Tested-by`/`Reviewed-by` que
vieram depois na thread. Somem quando o v7.5-rc1 sair.
