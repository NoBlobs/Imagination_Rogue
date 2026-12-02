# 03 – drm/imagination: probe sem `power-domains`

**Origem:** comunidade, Baihui Liang (SpacemiT). É a entrada **GPU** do wiki
`../../patchs-community-k3/Home.mediawiki`.
**Série:** "[PATCH v3 0/2] drm/imagination: support GPU probe without
power-domains" (2026-07-28),
<https://lore.kernel.org/spacemit/20260728010513.1627950-1-liangbaihui@linux.spacemit.com/>
**Estado:** review. Na thread, Krzysztof Kozlowski pediu mudanças no binding,
e o autor prometeu uma v4 (2026-07-29) que ainda não apareceu.
**Depende de:** nada.

## O que faz

Em `pvr_power_domains_init()` (`drivers/gpu/drm/imagination/pvr_power.c`),
um nó sem a propriedade `power-domains` (`-ENOENT`) deixa de derrubar o
probe: o driver segue como se não houvesse domínio para anexar.

## Só o patch 2/2

A série tem dois patches. O 1/2 (binding `spacemit,k3-gpu`) **não** está
aqui porque o v7.4-rc4 já tem uma versão diferente dele, aceita em out/2026
(`16f30811a935`, também do Baihui Liang). Essa versão aceita
trata a K3 igual ao TH1520 e **exige** um `power-domains`, o contrário do que
a v3 propunha. Aplicar o 1/2 daria conflito.

## Precisa mesmo?

Com as pastas 01, 02 e 05, o nó da GPU descreve o domínio e este patch não
muda nada (o `-ENOENT` nunca acontece). Ele está aqui como **alternativa**:
se o domínio da GPU gerenciado pelo Linux der problema na K3 (o autor diz
que no vendor o bootloader liga a GPU e o Linux nunca mexe), basta tirar a
linha `power-domains` do nó para o `powervr` fazer probe com a GPU já ligada
pelo bootloader. Esse DT não passa no `dt-validate` do binding atual.

Pode ser pulado com segurança quando o power domain funciona.
