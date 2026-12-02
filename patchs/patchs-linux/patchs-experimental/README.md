# Patches experimentais do driver `powervr`

Mudanças **locais**, para experimento. Não são correções de bug nem recursos
para upstream: os mantenedores de DRM em geral não aceitam parâmetros de
módulo como interface de política. Ficam aqui para quem precisa reproduzir os
experimentos do firmware aberto da BXE-2-32
(`Imagination_BXE-2-32/docs/logRefs/E060-kernel-ctx-switch-param.md`).

| Pasta | Parâmetro | Escreve em | Padrão |
|---|---|---|---|
| [01-ctx-switch](01-ctx-switch/README.md) | `ctx_switch` | `rogue_fwif_osdata.fw_os_config_flags` | 0 (sem preempção, igual ao mainline) |
| [02-hcs-deadline-ms](02-hcs-deadline-ms/README.md) | `hcs_deadline_ms` | `rogue_fwif_runtime_cfg.hcs_deadline_ms` | 0 (sem hard context switch, igual ao mainline) |

Com os dois em 0, o driver se comporta exatamente como o mainline.

## Aplicar

Os dois mexem só em `drivers/gpu/drm/imagination/pvr_fw.c`. A ordem importa
(o 02 tem contexto do 01).

```bash
cd /home/thalles/0-git/NoBlobs/Imagination_BXE-2-32/patchs/patchs-linux/linux
git switch -c pvr-experimental v7.4-rc4
git am ../patchs-experimental/0*/*.patch
```

O clone já tem a branch `pvr-experimental` com os 2 commits. O diff é
idêntico às mudanças não commitadas do fork `NoBlobs/linux` (branch
`IMG-BXE-2-32`), que são as do `powervr.ko` instalado na BPI-F3.

Aplicam também em cima de `../patchs-enable-k1-bxe_2_32`, `../patchs-bug-fix`
e `../patchs-community-pvr`.

## Uso

```bash
sudo modprobe -r powervr
sudo modprobe powervr exp_hw_support=1 ctx_switch=0x6
```

Os valores são lidos uma vez, quando o firmware é inicializado no probe
(permissão `0400`). Para mudar, recarregue o módulo.

## Caminho para upstream, se um dia fizer sentido

Se os testes mostrarem que a preempção de geometria e fragmento
(`ctx_switch=0x6`) é o comportamento certo para todos os núcleos (ou para
os que a suportam), o patch para upstream seria ligar isso **por padrão** no
driver, sem parâmetro. O prazo de HCS só deve ser proposto depois que o
problema do store de geometria (Q44) estiver resolvido.

## Antes de usar

Nenhum patch tem `Signed-off-by`, já que não são para envio.
