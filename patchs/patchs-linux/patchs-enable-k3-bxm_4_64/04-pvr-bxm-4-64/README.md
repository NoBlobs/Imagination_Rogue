# 04 – drm/imagination: BXM-4-64 MC1 36.56.104.183 como experimental

**Origem:** nosso.
**Depende de:** nada no código.

## Por que é necessária

BXM-4-64 é um nome de família, não uma configuração única. O `powervr` do
v7.4-rc4 conhece a BXM-4-64 **36.52.104.182** (T-Head TH1520). A da K3 é
**36.56.104.183**: mesmo branch/número de clusters, mas versão e config
diferentes (outro conjunto de features, quirks e outro firmware). O driver
classifica esse BVNC como `PVR_GPU_UNKNOWN`. Sem este patch ele até funciona
com `exp_hw_support=1`, mas mostra "Running on unknown hardware" e o
`MODULE_FIRMWARE` não lista o firmware certo.

## O que muda

`drivers/gpu/drm/imagination/pvr_device.c`:

```c
case PVR_PACKED_BVNC(36, 56, 104, 183):
	return PVR_GPU_EXPERIMENTAL;
```

`drivers/gpu/drm/imagination/pvr_drv.c`: a BXM-4-64 MC1 (36.56.104.183)
entra na lista do comentário de documentação do driver, e
`MODULE_FIRMWARE("powervr/rogue_36.56.104.183_v1.fw")` é declarado.

## De onde vem o BVNC

Não lemos esse valor de uma K3. Fontes:

- o port Android da BayLibre para a K3
  (<https://github.com/BayLibre/android_device_spacemit_k3>) usa o
  `DRM_POWERVR` upstream, cita a GPU como BXM-4-64 36.56.104.183 e traz
  `firmware/powervr/rogue_36.56.104.183_v1.fw`;
- a Imagination publica `rogue_36.56.104.183_v1.fw` em
  <https://gitlab.freedesktop.org/imagination/linux-firmware> (branch
  `powervr`). Ele foi pedido originalmente para o Allwinner A733 (issue #12);
- o Mesa tem device info para 36.56.104.183 (`1db1038a61a`,
  `src/imagination/common/device_info/bxm-4-64.h`).

O kernel vendor (`spacemit-com/linux-6.18`, branch `k3-br-v1.0.y`) usa o
driver proprietário (`compatible = "img,rgx"`), então não ajuda a confirmar.

**Conferir no primeiro boot:** o `dmesg` do `powervr` mostra o BVNC lido do
registrador `CORE_ID`. Se for outro, troque os quatro números neste patch e
o nome do firmware.

## Por que experimental

Mesmo critério da K1: o upstream usa `PVR_GPU_SUPPORTED` só para núcleos
com Vulkan conformante no Mesa. Promover depois que a K3 passar nos testes.
