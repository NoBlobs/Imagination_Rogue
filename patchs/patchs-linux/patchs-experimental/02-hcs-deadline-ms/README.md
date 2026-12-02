# 02 – Parâmetro `hcs_deadline_ms`

**Arquivo:** `drivers/gpu/drm/imagination/pvr_fw.c` (`fw_runtime_cfg_init()`)
**Experimento:** E059 e E060 (`Imagination_BXE-2-32/docs/logRefs/`)
**Depende de:** 01, para fazer efeito (sem context switch não há store para
forçar) e porque o patch tem o contexto dele.

## O que faz

O mainline deixa `rogue_fwif_runtime_cfg.hcs_deadline_ms` em 0, então o
firmware nunca força um *hard context switch* (HCS). Este patch cria o
parâmetro `hcs_deadline_ms` (padrão 0) e escreve o valor nesse campo: um
store de contexto que demorar mais que o prazo é forçado.

## Cuidado: não use um prazo curto

Na BPI-F3, com o firmware aberto (E060):

| Parâmetros | `-k all` | `prio-ta` | Resets |
|---|---|---|---|
| `ctx_switch=0x6` | 48 / 0 / 2 | passa | 0 |
| `ctx_switch=0x6 hcs_deadline_ms=500` | 48 / 0 / 2 | **falha**: HCS no TA, e o TA seguinte trava em `0x0C68` | 3 |

Quando o HCS dispara durante um store de geometria (TA), o estado fica preso
dentro do VDM/TA e o soft reset da recuperação não limpa. O próximo kick de
geometria nunca vê `0x0C68` voltar a 0. Isso está em aberto (pergunta Q44).
Os stores de 3D e compute não são afetados.

**Na prática:** deixe em 0 (padrão), ou use um prazo maior que o TA mais
longo.
