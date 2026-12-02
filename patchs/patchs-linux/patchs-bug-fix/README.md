# Patches: correções de bugs do driver `powervr`

Bugs do driver `drivers/gpu/drm/imagination` (mainline) que encontramos
testando a BXE-2-32 da K1. Nenhum é específico da K1 ou da BXE: todos estão
no código comum do driver e afetam qualquer GPU PowerVR suportada (TI AM62,
TH1520, K3…).

Os quatro foram encontrados pela ferramenta de testes de ioctl `linuxfwtest`,
hoje publicada como [testGpuFwLinuxPvr](https://github.com/NoBlobs/testGpuFwLinuxPvr)
(time de ferramentas de teste). Os patches de origem estão em
`../../verificar/linux-bugfixs/`. Aqui eles foram reaplicados sobre o
v7.4-rc4, receberam um autor válido, tags `Fixes:` e mensagens quebradas em
72 colunas. O código é idêntico.

| Pasta | Bug | Gravidade | Quem dispara | `Fixes:` |
|---|---|---|---|---|
| [01-job-cmd-double-free](01-job-cmd-double-free/README.md) | `job->cmd` liberado duas vezes quando o stream de comando é inválido | corrompe o slab, oops/trava | qualquer processo com acesso ao render node | `eaf01ee5ba28` |
| [02-sync-null-syncobj](02-sync-null-syncobj/README.md) | `drm_syncobj_put(NULL)` quando um sinal aponta para um syncobj que não existe | oops (NULL deref) | qualquer processo com acesso ao render node | `eaf01ee5ba28` |
| [03-runtime-idle-apos-irq](03-runtime-idle-apos-irq/README.md) | GPU nunca entra em runtime suspend depois de um comando KCCB sem referência de PM | consumo/calor, sem crash | uso normal (fechar fd, destruir VM/contexto) | `cc1aeedb98ad` |
| [04-hwrt-limite-de-layers](04-hwrt-limite-de-layers/README.md) | `CREATE_HWRT_DATASET` aceita qualquer número de layers | esgota a RAM e trava a máquina; vazamento de objetos | qualquer processo com acesso ao render node | `6eedddab733b` |

Os bugs 01, 02 e 04 podem ser disparados por um processo sem privilégios.
Por isso esses três levam `Cc: stable@vger.kernel.org`.

## Aplicar

Os patches são independentes entre si e das séries de habilitação. Aplicam
sobre o v7.4-rc4 puro e também em cima de `../patchs-enable-k1-bxe_2_32` ou
de `../patchs-enable-k3-bxm_4_64` (testado com `git am` nos três casos).

```bash
cd /home/thalles/0-git/NoBlobs/Imagination_BXE-2-32/patchs/patchs-linux/linux
git switch -c pvr-bug-fix v7.4-rc4
git am ../patchs-bug-fix/0*/*.patch
```

O clone já tem a branch `pvr-bug-fix` com os 4 commits.

## Estado da verificação

- Confirmado lendo o código do v7.4-rc4 que os quatro bugs ainda existem.
- `git am` limpo sobre v7.4-rc4, `k1-bxe-2-32` e `k3-bxm-4-64`.
- Os mesmos diffs já rodam na placa: são as mudanças não commitadas do fork
  `NoBlobs/linux` (branch `IMG-BXE-2-32`), no `powervr.ko` instalado na BPI-F3.
  Os resultados citados em cada README vêm dos relatórios do testGpuFwLinuxPvr.

## Fora daqui

Também não commitadas no fork, mas **não** são correções de bug:

- `DRM_PVR_DEV_QUERY_FW_INFO_GET` + UAPI 1.1.0: a versão aceita upstream
  (`drm-misc-next`, `de30740dccd8`) está em `../patchs-community-pvr/`;
- parâmetros `ctx_switch` e `hcs_deadline_ms`: em `../patchs-experimental/`.

## Antes de enviar upstream

Nenhum patch tem `Signed-off-by`. Adicione o seu depois de revisar. As
mensagens já citam a ferramenta pelo nome atual, com o link público
(<https://github.com/NoBlobs/testGpuFwLinuxPvr>), e descrevem como
reproduzir cada bug pelo ioctl.
