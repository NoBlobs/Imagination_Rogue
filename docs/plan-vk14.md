<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Plano: Vulkan 1.4 na BXE-2-32 e na BXM-4-64

| GPU | BVNC | SoC e placa |
|---|---|---|
| **BXE-2-32 MC1** | `36.29.52.182` | SpacemiT K1, BPI-F3 |
| **BXM-4-64 MC1** | `36.56.104.183` | SpacemiT K3, Pico-ITX |

Escrito em 2026-12-23 sobre:

| Componente | Base analisada |
|---|---|
| Firmware | `src/` em `84a24f8` + as correções E067, E068 (BXE) e E001 (BXM), ainda sem commit; versão 1.1 |
| Linux | v7.4 + `patchs/patchs-linux`, UAPI `powervr` 1.1.0 |
| Mesa | `27.0.0-devel` (`f725b21c8d5`) + os 3 patches de `patchs/patchs-mesa` |
| Requisitos | `vk.xml` do Mesa (header 370) e a [proposta VK_VERSION_1_4](https://docs.vulkan.org/features/latest/features/proposals/VK_VERSION_1_4.html) |

O levantamento foi feito lendo o código. **Nada foi executado nas placas para este plano.**
Os itens marcados **[confirmar]** são hipóteses que precisam de um experimento.

**Regra geral:** toda tarefa vale para as duas GPUs, e só está pronta quando passa **nas duas
placas**. O que for exclusivo de uma GPU está marcado com **(só BXE)** ou **(só BXM)**.

## 1. Resumo

- O Mesa anuncia hoje **Vulkan 1.2** (`pvr_physical_device.c:622`).
- **As duas GPUs têm a mesma lista de pendências obrigatórias**, porque usam o mesmo código do
  Mesa e do kernel. Uma implementação atende às duas; o que dobra é a validação.
- **As duas partem do mesmo ponto:** `testGpuFwVulkan all` dá 49 pass, 0 fail e 2 skip em ambas.
- **A maior parte do trabalho está no Mesa.** O que falta de obrigatório é compilador
  (tipos de 8 e 16 bits, subgroups no fragment), limites e extensões.
- **Só um requisito obrigatório pode exigir ABI nova: timestamps.** Hoje o firmware
  descarta os comandos de timestamp, o kernel não os envia e o Mesa anuncia 0 bits
  válidos. A seção 3 traz o experimento que decide o caminho.
- Fora isso, o firmware e o kernel precisam de **robustez**: o CTS exercita caminhos que a
  bateria atual cobre pouco (partial render em camadas, 8 attachments, faults, filas em
  paralelo).
- "Todas as funcionalidades" se divide em três níveis:

| Nível | Conteúdo | Meta |
|---|---|---|
| **A** | O que a 1.4 obriga | Marcos M1 a M3 |
| **B** | Opcional e viável nestas GPUs | Marco M4 |
| **C** | Sem suporte no hardware | Não anunciar (seção 7) |

A 1.4 pode ser anunciada corretamente só com o nível A. Os níveis B e C não bloqueiam.

### Diferenças entre as GPUs que afetam o plano

| Recurso | BXE-2-32 | BXM-4-64 | Efeito |
|---|---|---|---|
| Common store (dwords) | 13312 | 19456 | A BXE é o pior caso para registradores shared (ME-1) |
| `unified_store_depth` | 128 | 256 | A BXE é o pior caso para temporários (ME-1, ME-4) |
| `usc_slots` | 32 | 64 | As duas comportam workgroups de 256 |
| Tiles em voo | 2 | 6 | A BXM exige mais do 3D e dos tile buffers (ME-9, FW-4) |
| `max_partitions` | 8 | 12 | Muda o cálculo de partições de pixel (ME-9) |
| `uvs_vtx_entries` | 288 | 144 | A BXM usa outro caminho para saídas de vértice grandes (`pvr_arch_cmd_buffer.c:8521`) |
| Registros de TPU por data master | Não | Sim | Caminho próprio no compute (`pvr_arch_job_compute.c:126`) |
| Errata BRN 44079 | Não | Sim | Declarada pelo firmware ao kernel |
| Clock | 307,2 MHz fixo | 409,6 a 1228,8 MHz no kernel do fabricante | Muda a unidade do `CR_TIMER` (D1, KM-6) |

São iguais nas duas: tile de 16x16, 4 registradores de saída por pixel, MSAA até 4x, ASTC, suporte
a render em camadas, um só núcleo físico e transferências por `TQ_3D`.

## 2. O que falta para o nível A (igual nas duas GPUs)

### 2.1 Features e extensões

| Versão | Falta | Estado no `pvr` | Tarefa |
|---|---|---|---|
| 1.3 | `bufferDeviceAddress` | Desligada, mas `GetBufferDeviceAddress` e o lowering de endereço global já existem | ME-2 |
| 1.3 | `robustImageAccess` | Ausente | ME-3 |
| 1.3 | `pipelineCreationCacheControl` e creation feedback | Ausentes | ME-3 |
| 1.3 | Formatos `A4R4G4B4` e `A4B4G4R4` | `VK_EXT_4444_formats` ausente | ME-3 |
| 1.4 | `shaderInt8`, `shaderInt16` | Desligadas | ME-4 |
| 1.4 | `storageBuffer8BitAccess`, `storageBuffer16BitAccess` | Desligadas | ME-4 |
| 1.4 | `variablePointers`, `variablePointersStorageBuffer` | Desligadas | ME-5 |
| 1.4 | `maintenance6` | Ausente, mas os comandos `*2KHR` de bind e push já existem | ME-6 |
| 1.4 | `pipelineRobustness` | Ausente | ME-6 |
| 1.4 | `dynamicRenderingLocalRead` | Ausente (`local-read` dá skip) | ME-7 |
| 1.4 | Subgroups no fragment e operações `QUAD` | Só compute, sem `QUAD` | ME-8 |
| 1.4 | Fila extra de transferência **ou** `hostImageCopy` | Uma única família de filas | ME-10 |

### 2.2 Limites

| Limite | Hoje | 1.4 exige | Tarefa |
|---|---|---|---|
| `maxColorAttachments` | 4 | 8 | ME-9 |
| `maxFragmentCombinedOutputResources` | 4 | 16 | ME-9 |
| `maxPushConstantsSize` | 128 | 256 | ME-1 |
| `maxBoundDescriptorSets` | 4 | 7 | ME-1 |
| `maxUniformBufferRange` | 16384 | 65536 | ME-1 |
| `maxPerStageDescriptorUniformBuffers` | 13 | 15 | ME-1 |
| `maxPerStageResources` | 57 | 200 | ME-1 |
| `maxDescriptorSetUniformBuffers` | 36 | 90 (*) | ME-1 |
| `maxDescriptorSetStorageBuffers` | 12 | 96 (*) | ME-1 |
| `maxDescriptorSetStorageImages` | 12 | 144 (*) | ME-1 |
| `maxComputeWorkGroupInvocations` | 128 | 256 | ME-1, FW-4 |
| `maxComputeWorkGroupSize` | 128, 128, 64 | 256, 256, 64 | ME-1, FW-4 |
| `timestampComputeAndGraphics` | false | true | ME-11 |

(*) O valor é "n × limite por estágio". Com só 3 estágios de shader o mínimo real pode ser
menor **[confirmar na tabela de limites da spec]**. A meta segura é o valor cheio.

Já atendem: imagens 1D/2D/Cube de 8192, 3D de 2048, 2048 camadas, framebuffer e viewport de
8192, ponto até 511 e as precisões de ponto, linha, texel e mipmap.

## 3. Decisões a tomar antes de codar

### D1. Timestamps: shader ou firmware?

| | Caminho A: shader | Caminho B: firmware |
|---|---|---|
| Como | Job de compute interno lê o registrador especial `timer_80ns` da USC (`pco_isa.py:108`) e grava no query pool | Firmware grava `CR_TIMER` no fim do job (`PRE_TIMESTAMP` / `POST_TIMESTAMP`) |
| Mexe em | Só Mesa | Firmware, UAPI do kernel e Mesa |
| Período | 80 ns, a julgar pelo nome | 256 ciclos. BXE: 833 ns a 307,2 MHz. BXM: de 625 ns (409,6 MHz) a 208 ns (1228,8 MHz) |
| Largura | **[confirmar]** | 48 bits |

O Vulkan só aceita `timestampValidBits` igual a 0 ou entre 36 e 64. Se `timer_80ns` tiver
apenas 32 bits, ele dá a volta em cerca de 343 s e não serve sozinho.

**Recomendação:** fazer primeiro o experimento ME-11.1, que é barato, **nas duas placas**. Com 36
bits ou mais em ambas, seguir pelo caminho A e não criar ABI. Caso contrário, seguir pelo B nas
duas, para não manter dois mecanismos.

O caminho A é ainda mais vantajoso na BXM: `timestampPeriod` é um valor fixo no Vulkan, e no
caminho B a unidade muda se o clock mudar.

### D2. Fila de transferência ou `hostImageCopy`?

**Recomendação: fila de transferência primeiro.** O contexto de transferência já existe nas
três camadas, então o trabalho é expor uma segunda família no Mesa. `hostImageCopy` exige
converter o layout twiddled na CPU e fica no nível B.

Limitação: `TQ_3D` usa o mesmo data master do fragment. A fila atende à spec, mas **não**
transfere em paralelo com um render.

### D3. Tipos de 8 e 16 bits: nativos ou emulados?

**Recomendação: emular em registradores de 32 bits** (`nir_lower_bit_size`), com load e store
do tamanho certo. O alocador de registradores ainda não trata vários tamanhos
(`pco_ra.c:504`). O uso nativo de F16 e U16 é otimização posterior.

### D4. Uma implementação ou uma por GPU?

**Recomendação: uma só, com valores vindos do device info.** Nenhuma feature obrigatória pede
código separado. Regras:

- limites iguais nas duas, dimensionados pelo pior caso (em geral a BXE);
- a versão sobe **por GPU**. Hoje `get_api_version()` não recebe o device, então elevar o número
  anunciaria 1.4 também em GPUs que ninguém testou (ME-14);
- no firmware, constantes e sequências ficam em `src/bvnc/<BVNC>/`, nunca copiadas de uma GPU para
  a outra, como manda o processo clean-room.

## 4. Firmware

Regra de clean-room: as fontes são `docsClean/BXE-2-32/` e `docsClean/BXM-4-64/`, cada uma só para
a sua GPU, os headers públicos e os experimentos.
Cada lacuna vira pergunta em `docs/questions.md`, a partir da Q45.

Tamanho: **P** pequeno, **M** médio, **G** grande.

### FW-0. Igualar a BXM-4-64 à BXE-2-32 (M, nível A)

A BXM passou a funcionar em 2026-12-23 (E001), então tem bem menos horas de teste.

- **Fazer (só BXM):**
  1. rodar os grupos `hwr` e `prio`, sem resultado registrado na K3, e as séries longas de `stress`;
  2. rodar o `testGpuFwLinuxPvr` na K3;
  3. fechar os pontos abertos do fim de `src/bvnc/36.56.104.183/bvnc.h`: máscara de unidades do
     pedido de energia (hoje 0), valores de over-allocation (`0x4050` e `0x06D8`), modo de filtro da
     TPU e soft reset da recuperação. O que `docsClean` não responder vira pergunta;
  4. descobrir de quais registradores a ordem do `0x0630` depende (aberto em E001).
- **Fazer (as duas):** separar `build/obj/` por BVNC no `src/Makefile`. Hoje a pasta é
  compartilhada, e um build da K3 feito após um da K1 saiu com código da K1 (E001).
- **Pronto quando:** toda a bateria tem o mesmo resultado nas duas placas, ou a diferença está
  explicada em `docs/logRefs/`.

### FW-1. Partial render: casos restantes (M, nível A)

- **Já resolvido:** as páginas perdidas entre camadas, que faziam `bigpb-layers` falhar (E067 e
  E068). A correção está em `src/frag.c` e passa nas duas GPUs.
- **Falta:**
  1. partial render de um render **em camadas**: usa o laço corrigido, mas nenhum teste o aciona;
  2. `bigpb` com 5 milhões de triângulos falhava na BXE depois de um partial render, com todos os
     pixels zerados (E067). Não foi repetido após E068;
  3. estressar a BXM com `max_pages` pequeno, pendência listada em
     `docsClean/BXM-4-64/observed-sequences.md`.
- **Por que é nível A:** multiview e render em camadas são obrigatórios, e o CTS pode combiná-los
  com pouca memória de parâmetros.
- **Código:** `src/frag.c`, `src/pm.c`, `src/geom.c`.
- **Pronto quando:** `bigpb` em 5M e um teste novo de partial render em camadas passam 20 vezes
  seguidas nas duas placas.

### FW-2. Timestamps (M, nível A, só no caminho B de D1)

- **Problema:** `PRE_TIMESTAMP` retorna sem fazer nada (`src/kick.c:676`) e
  `POST_TIMESTAMP` é apenas consumido (`src/sched.c:547`).
- **Perguntar (Q45):** formato do payload, tipo do endereço (GPU ou firmware), unidade gravada
  e ordem em relação ao `UPDATE`. O header público define os IDs, mas não a estrutura.
- **Fazer:**
  1. gravar `gpu_timer()` antes do kick e depois do flush de conclusão;
  2. se o endereço for da GPU, criar um `gpu_write()` ao lado do `gpu_read()` de `src/mmu.c`;
  3. garantir a barreira de escrita antes de sinalizar o UFO;
  4. manter a contagem monotônica após power-off, já que cada religada faz um boot completo;
  5. gravar em unidade independente do clock, ou converter com a correlação que o firmware já
     publica em `src/stats.c`. Sem isso o DVFS da K3 (KM-6) quebra os valores.
- **Pronto quando:** dois timestamps em volta de um job têm diferença coerente com o tempo de
  CPU, inclusive depois de um runtime suspend.

### FW-3. Faults e recuperação (M, nível A)

- **Problema:** os 4 testes do grupo `hwr` falham na BXE, e na BXM não há resultado (FW-0).
  Com `bufferDeviceAddress`, um ponteiro inválido do aplicativo vira um caso comum.
- **Fazer:** garantir que toda falha de MMU em CDM, TA, 3D e TQ gere
  `CONTEXT_RESET_NOTIFICATION` com contexto, job e endereço, sem afetar outros contextos.
- **Código:** `src/hwr.c` e o reset de cada GPU em `src/bvnc/*/seq.c`, que é diferente nas duas.
- **Pronto quando:** um fault em cada data master é notificado e um segundo processo em
  paralelo termina com resultado correto. Depende de KM-2 para chegar ao aplicativo.

### FW-4. Validar as cargas novas (M, nível A)

Não se espera código novo, mas estes casos nunca rodaram:

- 8 color attachments com tile buffers, com e sem partial render. Na BXM, com 6 tiles em voo;
- workgroup de 256 invocações com barreira, em vários contextos;
- acesso global por endereço (BDA), inclusive o flush da MCU e do SLC no fim do job;
- fila de transferência concorrendo com render e compute. Na BXM, incluir cópias grandes: eram elas
  que falhavam antes de E001.

**Pronto quando:** há um teste no `testGpuFwVulkan` para cada caso, com resultado igual ao do
firmware do fabricante.

### FW-5. Concorrência entre processos (M, nível A)

- **Problema:** `rec-parallel` lê zeros de forma intermitente na BXE (E063), e a causa não foi
  encontrada; a suspeita é o kernel ou a ferramenta. Falhas assim aparecem como testes instáveis
  no CTS, que roda em paralelo.
- **Fazer:** rodar o mesmo teste na BXM. Se falhar igual, a causa é comum às duas, e o kernel e a
  ferramenta ganham força como suspeitos. Se não falhar, procurar no que é exclusivo da BXE.
- **Pronto quando:** `rec-parallel` passa 100 vezes seguidas nas duas placas.

### FW-6. Preempção (G, nível B)

- **Fazer:** resolver a Q44 (troca forçada durante o store do TA) e validar a preempção do 3D
  por padrão. Só foi medida na BXE; repetir as medições na BXM.
- `VK_KHR_global_priority` já é anunciada e não obriga preempção. O ganho é de latência.
- **Pronto quando:** `prio` e `stress` passam com KM-5 ligado por padrão.

### FW-7. Sparse (P, nível B)

- **Fazer:** validar a invalidação de MMU por faixa enquanto há jobs do mesmo contexto em
  execução. Depende de KM-4.

## 5. Driver Linux (`drivers/gpu/drm/imagination`)

Correções vão para `patchs-bug-fix`. Features vão para uma pasta nova, por exemplo
`patchs-vk1.4`. Toda mudança de UAPI é aditiva e incrementa `PVR_DRIVER_MINOR`.

### KM-1. Consolidar a base (P, nível A)

- **Fazer:** manter `FW_INFO_GET` aplicado (já aceito em `drm-misc-next`) e enviar upstream os
  4 patches de `patchs-bug-fix` e os de habilitação das duas GPUs. As duas ainda são
  `PVR_GPU_EXPERIMENTAL` e exigem `exp_hw_support=1`. Os bugs 01, 02 e 04 podem ser
  disparados por qualquer processo com acesso ao render node, então têm prioridade.
- Nenhum desses patches tem `Signed-off-by`; o autor precisa revisar e assinar antes do envio.
- Atualizar o README de `patchs-enable-k3-bxm_4_64`, que ainda diz "não testado em hardware K3".
- **Pronto quando:** o `testGpuFwLinuxPvr` passa sem oops nem vazamento nas duas placas, com o mesmo
  kernel.

### KM-2. Informar jobs perdidos (M, nível A)

- **Problema:** a notificação de reset só é impressa no log (`pvr_ccb.c:165`) e não há nenhum
  `dma_fence_set_error()` no driver. A fence do job culpado sinaliza como sucesso, e o
  aplicativo nunca recebe `VK_ERROR_DEVICE_LOST`.
- **Fazer:**
  1. ao receber a notificação, marcar o contexto e pôr erro na fence do job;
  2. recusar novos jobs em contexto perdido;
  3. expor o estado do contexto à userspace, com uma consulta nova.
- **Pronto quando:** `hwr-lockup` e `hwr-frag` retornam `VK_ERROR_DEVICE_LOST` com ME-13.
- A spec não exige detectar todo travamento, mas sem isso resultados errados passam por
  corretos durante o CTS.

### KM-3. Timestamps e correlação de relógio (M)

- **Nível A, só no caminho B de D1:**
  1. novo parâmetro de job com o endereço do timestamp, validado contra a VM do contexto;
  2. emitir `PRE_TIMESTAMP` e `POST_TIMESTAMP` em volta do comando, em `pvr_queue.c`;
  3. somar o tamanho deles em `job_cmds_size()`, senão o CCB pode estourar;
  4. expor a frequência do timer.
- **Nível B, nos dois caminhos:** consulta que lê o timer da GPU e o relógio da CPU juntos,
  para `VK_KHR_calibrated_timestamps`.
- **Pronto quando:** há um teste novo no `testGpuFwLinuxPvr`, com endereço inválido incluído.

### KM-4. VM bind assíncrono e sparse (G, nível B)

- **Problema:** `VM_MAP` e `VM_UNMAP` são síncronos e `flags` precisa ser 0.
- **Fazer:** ioctl de bind em lote com syncobjs de espera e sinal, mais um tipo de mapeamento
  nulo para páginas não residentes. O driver já usa `drm_gpuvm`, que serve de base.
- **[confirmar]** se a MMU aceita leitura de zeros e descarte de escrita em página não
  mapeada. Sem isso, usar uma página fictícia: atende `sparseBinding`, mas não
  `residencyNonResidentStrict`.
- **Pronto quando:** o teste `sparse` do `testGpuFwVulkan` roda e passa.

### KM-5. Preempção por padrão (P, nível B)

- **Fazer:** trocar o parâmetro experimental `ctx_switch` por um padrão ligado para os núcleos
  validados, um de cada vez. Depende de FW-6.

### KM-6. Clock da K3 (M, nível B, só BXM)

- **Problema:** o `powervr` não faz DVFS, e o device tree da K3 não traz a tabela de frequências. O
  kernel do fabricante varia de 409,6 a 1228,8 MHz. Não achei registro do clock real da GPU com o
  nosso kernel **[confirmar]**.
- **Fazer:**
  1. medir o clock real, como foi feito na K1 (E046 e E055), e fixar um valor seguro;
  2. só depois avaliar OPP com `devfreq`, incluindo tensão e limite térmico.
- **Cuidado:** não subir a frequência sem controlar a tensão. A documentação associa 1228,8 MHz a
  950 mV e 409,6 MHz a 800 mV.
- Não é requisito do Vulkan, mas define o tempo do CTS e o desempenho da BXM.
- **Pronto quando:** o clock está documentado e estável durante a bateria inteira.

### O que não precisa de kernel

8 e 16 bits, BDA, subgroups, local read, 8 attachments e a segunda família de filas usam a UAPI
atual. Na captura e replay de endereços (nível B), quem escolhe o endereço já é a userspace.

## 6. Driver Mesa (`src/imagination`)

Uma única série por tarefa atende às duas GPUs, em `patchs/patchs-mesa`. Cada feature só
é ligada em `pvr_physical_device.c` **no commit final da sua série**, depois dos testes.

**Política de contribuição:** o `src/imagination/README.md` do Mesa **recusa código gerado por
LLM**, e o `AGENTS.md` pede que agentes não alterem esse diretório nem abram merge requests.
Isso exige uma decisão antes de ME-1:

- **Para enviar upstream:** uma pessoa que entenda o código escreve a série. LLM só para o que
  a política não cobre, como executar testes e organizar resultados.
- **Para manter só neste repositório:** a escolha é do projeto, mas os commits feitos com LLM
  devem levar `Generated-by: LLM` ou `Assisted-by: LLM`, e essas séries não vão para upstream.

### ME-1. Limites (M, nível A)

- **Sets, 4 para 7:** aumentar `PVR_MAX_DESCRIPTOR_SETS` e revisar os arrays que o usam
  (`pco_data.h:215`, `pvr_common.h:240`).
- **Push constants, 128 para 256 bytes:** aumentar `PVR_MAX_PUSH_CONSTANTS_SIZE` e rever o uso
  de registradores shared.
- **UBO de 64 KiB:** conferir o DMA e o caminho de acesso por endereço.
- **Compute de 256:** o hardware comporta. O código já calcula 512 nas duas GPUs, mas o valor não
  é usado (`max_compute_work_group_invocations`). Corrigir também `maxComputeWorkgroupSubgroups`.
- **Descritores:** testar no valor máximo, não só mudar o número.
- **Risco:** mais registradores shared elevam a pressão, e **o spilling não está
  implementado** (`pvr_arch_pipeline.c:2836`). Pode ser preciso implementá-lo aqui. A BXE deve
  esbarrar nisso antes, por ter menos registradores; se couber nela, tende a caber na BXM.
- **Pronto quando:** `dEQP-VK.api.info.*` e `binding_model.*` passam.

### ME-2. `bufferDeviceAddress` (M, nível A)

- **Fazer:** ligar a feature, validar load, store e atomics globais e a robustez dos demais
  acessos. Descobrir antes por que ela está desligada se `features.txt` já a lista como pronta.
- `captureReplay` fica no nível B.
- **Pronto quando:** `dEQP-VK.binding_model.buffer_device_address.*` passa.

### ME-3. Restante da 1.3 (M, nível A)

- `robustImageAccess`: leitura fora dos limites retorna zero e escrita é descartada.
- Cache control e creation feedback: tratar as flags de pipeline com a infraestrutura comum
  do runtime Vulkan do Mesa.
- Formatos 4444: entradas nas tabelas de formato e swizzle.
- **Pronto quando:** `robustness.image_robustness.*`, `pipeline.*.creation_*` e os testes de
  formato passam. Este é o fim do marco M1.

### ME-4. Inteiros de 8 e 16 bits (G, nível A)

- **Fazer:**
  1. reduzir a ALU de 8 e 16 bits a 32 bits, com atenção a overflow, shifts e conversões;
  2. loads: ler a palavra e extrair;
  3. stores: usar o tamanho do próprio `ST`. A ISA descrita no Mesa já prevê 8, 16 e 32 bits
     (campo `dsize`, `pco_isa.py:1805`); falta usá-lo e validar na placa.
- **Cuidado:** ler, modificar e gravar a palavra inteira **não é aceitável**. Duas invocações
  gravando bytes vizinhos perderiam dados. A alternativa correta é usar atomics.
- As variantes de UBO, push constant e entrada/saída são nível B e reaproveitam o trabalho.
- **Pronto quando:** `spirv_assembly.*.8bit_storage.*`, `*.16bit_storage.*` e os testes de tipos
  passam.

### ME-5. Variable pointers (M, nível A)

- **Fazer:** suportar ponteiros selecionados em tempo de execução, tanto em SSBO quanto em
  memória shared. O formato atual (`vec2_index_32bit_offset`) carrega índice e offset. O ponto a
  verificar é o descritor deixar de ser constante, inclusive entre invocações.
- **Pronto quando:** `spirv_assembly.*.variable_pointers.*` passa.

### ME-6. `maintenance6` e `pipelineRobustness` (M, nível A)

- `maintenance6`: status por bind, `vkCmdPushDescriptorSet*2`, bind de index buffer nulo e as
  propriedades novas.
- `pipelineRobustness`: robustez por pipeline e por estágio, e não mais por device. Incluir a
  escolha na chave do cache.
- `robustBufferAccess2` é opcional e está desligada. Não anunciar por engano.
- **Pronto quando:** `robustness.pipeline_robustness.*` e os testes de `maintenance6` passam.

### ME-7. `dynamicRenderingLocalRead` (M, nível A)

- **Fazer:** ler o attachment dos registradores de saída ou do tile buffer, como já ocorre com
  input attachments. Suportar o remapeamento de locations e índices e as barreiras por região.
- O mínimo da 1.4 é cor com uma amostra e recursos de storage. Depth/stencil e MSAA são
  propriedades opcionais.
- **Pronto quando:** `local-read` e `dynamic_rendering.*local_read*` passam.

### ME-8. Subgroups no fragment e quad (G, nível A)

- **Fazer:** levar o lowering de subgroups ao estágio de fragment, com máscara correta para
  helper invocations, discard e demote. Implementar broadcast e swap de quad.
- **Risco:** o lowering atual foi feito para compute (`pco_nir_sync.c`). Pode depender de
  memória ou barreiras que o fragment não tem **[confirmar]**.
- **Pronto quando:** `dEQP-VK.subgroups.*` passa em compute e fragment.

### ME-9. Oito color attachments (G, nível A)

- **Contexto:** as duas GPUs têm 4 registradores de saída por pixel. O excedente vai para tile buffers
  em memória, e o Mesa já aceita até 7. O PBE tem 8 emissões, exatamente o necessário.
- **Fazer:** elevar os limites e testar formatos de 128 bits, blending, MSAA, load, store e
  resolve no pior caso. Sem emissão livre no PBE, o resolve já cai para transferência
  (`pvr_arch_hw_pass.c:1292`).
- **Diferença entre as GPUs:** partições e tiles em voo entram no cálculo de recursos do pixel
  (`pvr_arch_job_common.c:366`), então o pior caso precisa ser testado em cada uma.
- **Pronto quando:** testes de 8 attachments passam com e sem partial render. Depende de FW-4.

### ME-10. Família de filas de transferência (M, nível A)

- **Problema:** a criação de filas assume uma família única (`pvr_arch_queue.c:183`).
- **Fazer:** expor uma segunda família só com `TRANSFER`, criando apenas o contexto de
  transferência. Tratar transferência de posse e semáforos entre famílias. Garantir que nenhum
  comando permitido nessa fila recorra a compute ou render.
- **Pronto quando:** `api.copy_and_blit.*` passa na fila dedicada, junto com os testes de
  sincronização entre filas.

### ME-11. Timestamps (M, nível A)

- **ME-11.1, experimento de D1:** um shader de compute grava `timer_80ns` várias vezes. Medir
  período, largura, monotonicidade e o efeito do power-off **nas duas placas**. Na BXM, repetir
  com outro clock se KM-6 permitir. Registrar em `docs/logRefs/`, na pasta de cada GPU.
- **ME-11.2:** aceitar `VK_QUERY_TYPE_TIMESTAMP` no query pool, no reset, na cópia e na leitura.
- **ME-11.3:** implementar `CmdWriteTimestamp2`, hoje `UNREACHABLE`
  (`pvr_arch_cmd_buffer.c:10569`). Dentro de um render pass, gravar no fim do render.
- **ME-11.4:** preencher `timestampPeriod`, `timestampValidBits` e
  `timestampComputeAndGraphics`.
- **Pronto quando:** `dEQP-VK.pipeline.*.timestamp.*` passa.

### ME-12. Recarga após partial render (M, nível A) [confirmar]

- **Hipótese:** após um partial render, `pds_pr_bgnd` seria igual ao programa de clear, e a cor já
  armazenada não seria recarregada. O `patchs/patchs-mesa/README.md` ainda a marca como não provada,
  e a falha que a motivou veio do firmware (E068).
- **Fazer:** com o teste novo de FW-1, verificar se a cor sobrevive ao partial render. Só se a
  hipótese se confirmar, gerar um programa que recarregue cor, profundidade e tile buffers da
  camada certa. Caso contrário, encerrar a tarefa.

### ME-13. Perda de device (P, nível A)

- **Fazer:** consultar o estado de KM-2 nas esperas e no submit e marcar o device como perdido.
  Hoje só `pvr_query.c:282` e o winsys antigo retornam esse erro.

### ME-14. Anunciar a versão (P, nível A)

- Fazer `get_api_version()` (`pvr_physical_device.c:616`) receber o device e subir a versão **por
  GPU**: 1.3 ao fim de M1 e 1.4 ao fim de M2. Uma placa pode subir antes da outra. O mesmo vale
  para features e limites que não foram testados nas demais GPUs do driver.
- Durante o desenvolvimento, testar com `MESA_VK_VERSION_OVERRIDE`.
- **Não** incluir a BXE nem a BXM da K3 em `pvr_device_is_conformant()`: conformidade depende de
  submissão aprovada pela Khronos. A lista já tem uma BXM-4-64, mas é a variante `36.52.104.182`.
  Até lá, as duas precisam de `PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1`.

### ME-15. Opcionais (nível B)

Valem para as duas GPUs. Cada **[confirmar]** precisa de resposta em cada uma.

| Grupo | Features | Tamanho | Observação |
|---|---|---|---|
| Rápidas | `shaderInt64`, `inheritedQueries`, 8/16 bits em UBO e push constant | P | O lowering de int64 já está ligado |
| Texturas | `textureCompressionASTC_LDR` | P | O device info indica `has_astc`; faltam as tabelas de formato |
| Texturas | `samplerFilterMinmax`, `shaderResourceMinLod` | M | **[confirmar]** suporte na TPU |
| Descritores | `descriptorIndexing` e as features `UpdateAfterBind` e `NonUniform` | G | A mais útil para aplicativos reais |
| Draw | `drawIndirectCount` | M | BXE sem `VDM_DRAWINDIRECT`; na BXM a spec não diz. Usar pré-passo de compute nas duas |
| Camadas | `shaderOutputLayer`, depois `multiViewport` e `shaderOutputViewportIndex` | M | O Mesa já escreve o índice de camada nos clears |
| Vertex | `vertexPipelineStoresAndAtomics` | M | Cuidado com reexecução após falta de memória |
| Raster | `fillModeNonSolid`, `depthBounds`, linhas suaves e tracejadas | M | **[confirmar]** o que o ISP suporta |
| Blend | `dualSrcBlend` | M | Blending feito em shader |
| Float | `shaderFloat16` | M | Começar emulada em 32 bits |
| Float | `shaderFloat64` | G | Emulação completa, lenta |
| Atomics | `shaderBufferInt64Atomics`, `shaderSharedInt64Atomics` | G | **[confirmar]** atomics de 64 bits |
| Storage | `shaderStorageImageMultisample` | M | Calcular o endereço da amostra |
| Queries | `pipelineStatisticsQuery` | M | Contadores de hardware ainda não mapeados |
| Memória | `hostImageCopy` | M | Twiddle e detwiddle na CPU |
| Memória | `sparseBinding`, `sparseResidency*` | G | Depende de KM-4 |
| BDA | `bufferDeviceAddressCaptureReplay` | P | Reservar endereço fixo na userspace |
| Estágios | `geometryShader` | G | O stream do VDM prevê o estágio; **[confirmar]** nas duas, senão emular em compute |

## 7. Nível C: não anunciar

| Feature | Motivo |
|---|---|
| `tessellationShader` | Ausente na BXE (`docsClean/BXE-2-32/memory-model.md`). A spec da BXM não a menciona **[confirmar]**. Só com emulação em compute |
| `protectedMemory`, `pipelineProtectedAccess` | Exigem caminho de memória segura que kernel e firmware não oferecem. São opcionais na 1.4 |
| `textureCompressionBC`, ASTC HDR | Sem indicação de suporte no device info **[confirmar]** |
| MSAA de 8 ou mais amostras | `max_multisample` é 4 nas duas |

## 8. Ordem de execução

| Marco | Entrega | Firmware | Linux | Mesa |
|---|---|---|---|---|
| **M0** | Paridade e linha de base do CTS nas duas placas | FW-0, FW-5 | KM-1 | ME-11.1 |
| **M1** | Vulkan 1.3 | FW-1, FW-3 | KM-2 | ME-2, ME-3, ME-12, ME-13 |
| **M2** | Vulkan 1.4 funcional | FW-4, FW-2 (*) | KM-3 (*) | ME-1, ME-4 a ME-11, ME-14 |
| **M3** | CTS limpo | Correções | Correções | Correções |
| **M4** | Opcionais | FW-6, FW-7 | KM-4, KM-5, KM-6 | ME-15 |

(*) Só se D1 escolher o caminho B.

**Cada marco fecha por GPU.** Desenvolver numa placa e validar na outra antes de encerrar a
tarefa. Se só uma travar, a outra pode avançar e anunciar a versão dela.

| Tipo de trabalho | Placa para começar | Motivo |
|---|---|---|
| Limites, registradores, compilador | BXE | Menos recursos, então os problemas aparecem antes |
| Attachments, tile buffers, transferências | BXM | Mais tiles em voo |
| Firmware compartilhado (`src/*.c`) | BXE | Mais histórico para comparar |

Dependências principais:

```text
ME-11.1 ──► D1 ──► caminho A: ME-11
              └──► caminho B: Q45 ──► FW-2 ──► KM-3 ──► ME-11

FW-0 ──► todo o resto na BXM
FW-1 ──► ME-12         o teste de FW-1 decide se ME-12 existe
KM-6 ──► KM-3          só se o clock da K3 passar a variar
FW-3 ──► KM-2 ──► ME-13
FW-4 ◄── ME-1, ME-2, ME-9, ME-10
ME-1 ──► spilling, se faltar registrador
KM-4 ──► FW-7 e sparse no Mesa
```

**M0 vem antes de tudo.** Ainda não há execução completa do CTS em nenhuma das duas placas
(`docs/acceptance-tests/mesa-cts.rst`), e o Mesa só tem listas de falhas para AXE-1-16M e
BXS-4-64. Sem essa base não dá para distinguir regressão de falha antiga.

## 9. Validação

Tudo abaixo roda **nas duas placas**, com a mesma versão de Mesa e de kernel.

1. **Por tarefa:** o grupo do CTS indicado e um teste novo no `testGpuFwVulkan` quando a
   feature toca firmware ou kernel.
2. **Por série:** `testGpuFwVulkan all` sem regressão. A referência é 49 pass,
   0 fail, 2 skip e 0 resets em cada placa.
   Rodar também o `testGpuFwLinuxPvr` se o kernel mudar.
3. **Por marco:** CTS `vk-main` completo com `deqp-runner`, dividido com `--fraction`, e
   `-fails.txt`, `-flakes.txt` e `-skips.txt` separados para `bxe-2-32` e `bxm-4-64`. As duas
   placas podem rodar em paralelo, porque são independentes.
4. **Comparação entre GPUs, primeiro passo ao falhar:**

   | BXE | BXM | Suspeito inicial |
   |---|---|---|
   | falha | falha | Mesa, kernel ou firmware compartilhado |
   | falha | passa | Limite de recursos da BXE ou `src/bvnc/36.29.52.182/` |
   | passa | falha | `src/bvnc/36.56.104.183/` ou caminho do Mesa próprio da BXM |

5. **Comparação com o fabricante:** repetir com o firmware original da mesma GPU como oráculo. Se os
   dois falham igual, o problema tende a estar no Mesa ou no kernel. A comparação usa só
   resultados, conforme as regras de clean-room.
6. **Registro:** os experimentos são numerados por GPU em `docs/logRefs/`: a partir de `E069` na BXE
   e de `E002` na BXM.

Conferir sempre o BVNC antes de instalar: `src/Makefile` e `tools/deploy.sh` assumem a BXE quando
`BVNC` não é informado, e o `deploy.sh` instala o device tree da K1 ao copiar o kernel.

**Nível A concluído em uma GPU** quando nela `apiVersion` é 1.4 sem override, `dEQP-VK.info.*` e
`dEQP-VK.api.info.*` passam e o `vk-main` termina sem falhas nem resets inesperados.

## 10. Riscos

| Risco | Efeito | Mitigação |
|---|---|---|
| Falta de registradores sem spilling | Shaders do CTS não compilam | Medir em M0; implementar spilling junto com ME-1 |
| `timer_80ns` curto ou parado | Obriga a criar ABI de timestamp | ME-11.1 logo em M0 |
| Payload de timestamp não documentado | FW-2 fica bloqueado | Abrir a Q45 cedo. Último recurso: definir um formato próprio, incompatível com o firmware do fabricante |
| ABI nova só no nosso kernel | Fork permanente | Preferir o caminho A; discutir UAPI upstream antes de fixar |
| `pvr` muda rápido no upstream | Conflitos nos patches | Séries pequenas; verificar o que já foi feito antes de cada tarefa |
| CTS demora muitas horas, em duas placas | Ciclo lento | Subconjunto por tarefa, completo só por marco, placas em paralelo |
| BXM com pouco tempo de uso | Defeitos novos aparecem tarde | FW-0 antes das features |
| Correção para uma GPU quebra a outra | Regressão silenciosa | Validar nas duas; diferenças só em `src/bvnc/` ou no device info |
| Firmware de uma GPU com código da outra | Diagnóstico errado, como em E001 | Separar `build/obj/` por BVNC (FW-0) |
| Clock da K3 desconhecido ou variável | Timestamps e desempenho inconsistentes | Medir em KM-6; preferir o caminho A de D1 |
| O `pvr` recusa código gerado por LLM | Séries não entram upstream | Decidir a autoria antes de ME-1 (seção 6) |

## 11. Primeiros passos

1. Fazer commit de E067, E068 e E001, para as duas GPUs partirem de uma base registrada.
2. Separar `build/obj/` por BVNC e rodar `hwr`, `prio` e `stress` na BXM (FW-0).
3. Rodar o CTS `vk-main` com a pilha atual nas duas placas e criar as listas de cada uma (M0).
4. Fazer o experimento do `timer_80ns` nas duas (ME-11.1) e fechar D1.
5. Se D1 apontar para o firmware, enviar a Q45.
6. Decidir a autoria das séries do Mesa (seção 6).
7. Começar ME-2 e FW-1 em paralelo, já que não tocam os mesmos arquivos.
