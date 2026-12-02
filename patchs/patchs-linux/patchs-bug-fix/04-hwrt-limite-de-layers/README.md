# 04 – `CREATE_HWRT_DATASET` sem limite de layers

**Arquivo:** `drivers/gpu/drm/imagination/pvr_hwrt.c`
**Fixes:** `6eedddab733b` ("drm/imagination: Implement free list and HWRT create and destroy ioctls"), v6.8
**Origem:** `verificar/linux-bugfixs/0004-drm-imagination-bound-hwrt-dataset-layers.patch`
(testGpuFwLinuxPvr, antigo linuxfwtest, testes `rt-limits` e `hwrt-layers`). É o relatório "FW 0003",
que o E062 (`Imagination_BXE-2-32/docs/logRefs/E062-fw0002-cleanup-types.md`)
mostrou ser um bug do kernel e não do firmware.

## Os bugs

1. **Sem limite.** `args->layers` (u32) é usado sem checagem. Com mais de um
   layer, `hwrt_init_fw_structure()` cria dois objetos de firmware (SRTC e
   RAA) de `layers * sizeof(u32)` bytes cada, e as páginas são alocadas
   antes do mapeamento no espaço do firmware. Com `layers = UINT32_MAX` o
   primeiro objeto sozinho pede 16 GiB: a memória acaba e a máquina para de
   responder, sem oops no console. Só desligando a placa ela volta. Com
   2^24 layers a criação falha com `-ENOSPC`, mas só depois de alocar
   ~70 MiB.
2. **Truncamento e vazamento.** `hwrt->max_rts` é `u16`, atribuído do `u32`
   `args->layers`. A criação testa `args->layers > 1`, mas a destruição
   (`hwrt_data_fini_fw_structure()`) testa `hwrt->max_rts > 1`. Com 65536
   layers (`max_rts` = 0), os dois objetos são criados e nunca liberados.

Ambos podem ser disparados por qualquer processo que abra o render node.

## A correção

```c
#define PVR_HWRT_MAX_LAYERS 2048
...
	if (!args->layers || args->layers > PVR_HWRT_MAX_LAYERS)
		return -EINVAL;
```

no começo de `hwrt_init_kernel_structure()`, antes de qualquer alocação.

- **0 layers:** recusado, porque não faz sentido e cairia no caminho
  `max_rts` = 0.
- **2048:** a profundidade máxima de texture array desses núcleos, que é
  também o valor que o Mesa anuncia (`maxImageArrayLayers`) e o tamanho do
  bitmap de RTC usado pelo firmware. Cabe com folga em `u16`, então a
  inconsistência criação/destruição some junto.

## Para upstream

O Mesa devolve 2048 para toda a arquitetura Rogue
(`rogue_get_render_size_max_z()` em
`src/imagination/include/hwdef/rogue_hw_utils.h`), então uma constante
serve para todos os núcleos que o driver suporta hoje (AXE, BXE, BXM, BXS).
Se um dia o driver ganhar outra arquitetura, o limite deveria vir do device
info.
