# 01 – Parâmetro `ctx_switch`

**Arquivo:** `drivers/gpu/drm/imagination/pvr_fw.c` (`fw_osdata_init()`)
**Experimento:** E060 (`Imagination_BXE-2-32/docs/logRefs/E060-kernel-ctx-switch-param.md`)

## O que faz

O mainline deixa `rogue_fwif_osdata.fw_os_config_flags` em 0, então o
firmware nunca liga o context switch (preempção) em nenhum data master. Este
patch cria o parâmetro `ctx_switch` (padrão 0) e escreve o valor nesse campo,
mascarado com `ROGUE_FWIF_INICFG_OS_CTXSWITCH_DM_ALL`:

| Bit | Data master | Macro |
|---|---|---|
| `0x1` | TDM (transfer) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_TDM_EN` |
| `0x2` | geometria (TA) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_GEOM_EN` |
| `0x4` | fragmento (3D) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_FRAG_EN` |
| `0x8` | compute (CDM) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_CDM_EN` |

As macros e o campo já existem no v7.4-rc4; só falta quem escreva nele.

## Resultado na BPI-F3 (E060, firmware aberto, build padrão)

| Parâmetros | `testGpuFwVulkan -k all` | `stress` | latência do probe `prio-3d` (média / pior) | Resets |
|---|---|---|---|---|
| nenhum | 48 / 0 / 2 | 20/20 | 152 / 1437 ms | 0 |
| `ctx_switch=0x6` | 48 / 0 / 2 | 20/20 | **65 / 106 ms** | 0 |

Com `0x6` (geometria + fragmento) o firmware preempta o 3D sem build de
teste, e nada regride.
