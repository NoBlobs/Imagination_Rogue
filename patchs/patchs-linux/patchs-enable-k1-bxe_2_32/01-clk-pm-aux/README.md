# 01 – clk: spacemit: auxiliary device do power domain

**Origem:** comunidade, Yixun Lan (`dlan@kernel.org`).
**Série:** "[PATCH 0/2] clk: spacemit: extend to support pm domain driver"
(2026-10-08),
<https://lore.kernel.org/spacemit/20261008-04-k3-clk-pm-aux-v1-0-8372d7307694@kernel.org/>
**Estado:** aplicada em 2026-11-26 na árvore SpacemiT, branch `clk-for-next`
(commits `92abd348af18` e `a2aa2b526090`), prevista para o v7.5. Ainda não
está no v7.4-rc4. Testada por Iker Pedrosa na OrangePi RV2.

## Por que é necessária

Na K1 os registradores de controle de energia dos blocos (VPU, GPU, LCD…)
ficam dentro da APMU, a mesma região que o driver de clock `ccu-k1` já mapeia.
Em vez de dois drivers disputando o mesmo `reg`, o CCU expõe sub-funções como
*auxiliary devices* que compartilham o regmap. O v7.4-rc4 só faz isso para o
reset (`k1-apmu-reset`). Sem estes patches, ninguém cria o device que o
driver de power domain (pasta 02) procura, o domínio da GPU nunca é
registrado e o `powervr` fica em `-EPROBE_DEFER` para sempre.

## Patches

1. `0001-clk-spacemit-rename-to-generic-ccu-aux-register-func.patch`:
   renomeia `spacemit_ccu_reset_register()` para uma função genérica de
   registro de auxiliary device (recebe o nome do device), sem mudar
   comportamento.
2. `0002-clk-spacemit-register-pm-domain-auxiliary-driver.patch`:
   acrescenta `pm_name` em `struct spacemit_ccu_data`, define
   `.pm_name = "k1-apmu-pmdomain"` na APMU da K1 (e o equivalente da K3) e
   registra esse device no probe do CCU. O device aparece como
   `spacemit_ccu.k1-apmu-pmdomain.N` no barramento auxiliary.

## Arquivos tocados

`drivers/clk/spacemit/ccu_common.{c,h}`, `ccu-k1.c`, `ccu-k3.c`.

## Notas

- Baixados do lore como foram enviados (sem os `Tested-by`/`Reviewed-by` que
  o Iker mandou depois na thread). Quando o v7.5-rc1 sair, esta pasta
  some: os commits já estarão no mainline.
