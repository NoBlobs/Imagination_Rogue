# 03 – drm/imagination: BXE-2-32 MC1 como experimental

**Origem:** nosso (mesma mudança de driver do commit `00c08d3af3f6` do fork
`NoBlobs/linux`, refeita sobre o v7.4-rc4).
**Depende de:** nada no código; só é útil com as pastas 01, 02 e 04.

## Por que é necessária

O `powervr` lê o BVNC dos registradores da GPU no probe e só segue se o
núcleo estiver na tabela de `pvr_gpu_support_level()`. No v7.4-rc4 a tabela
tem AXE-1-16M, BXM-4-64 e BXS-4-64. A BXE-2-32 da K1 (36.29.52.182) cai em
`PVR_GPU_UNKNOWN` e o probe falha com `-ENODEV`, mesmo com o compatible
`spacemit,k1-gpu` já documentado no binding.

## O que muda

`drivers/gpu/drm/imagination/pvr_device.c`:

```c
case PVR_PACKED_BVNC(36, 29, 52, 182):
	return PVR_GPU_EXPERIMENTAL;
```

`drivers/gpu/drm/imagination/pvr_drv.c`:

- `MODULE_FIRMWARE("powervr/rogue_36.29.52.182_v1.fw")`, para o
  `initramfs`/`dracut` saberem que precisam levar o firmware;
- a BXE-2-32 MC1 entra na lista de núcleos do comentário de documentação do
  driver, marcada como experimental.

## Por que experimental e não suportada

`PVR_GPU_EXPERIMENTAL` só faz bind com `exp_hw_support=1`. É o nível que o
upstream usa para núcleos sem firmware público da Imagination e sem
conformidade Vulkan no Mesa, que é a situação da BXE-2-32 hoje: o firmware
é o aberto deste projeto e o Mesa ainda precisa de
`PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1`. Promover para `PVR_GPU_SUPPORTED`
fica para quando os dois estiverem prontos.

## Uso

```bash
sudo install -D -m 0644 rogue_36.29.52.182_v1.fw \
    /lib/firmware/updates/powervr/rogue_36.29.52.182_v1.fw
sudo modprobe powervr exp_hw_support=1
```

## Fora deste patch

As outras mudanças do fork em `drm/imagination` (consulta
`DRM_PVR_DEV_QUERY_FW_INFO_GET`, parâmetros `ctx_switch`/`hcs_deadline_ms`,
limite de layers no HWRT, correções em `pvr_job.c`/`pvr_sync.c`, o
`pm_request_idle` no IRQ) não são necessárias para a GPU fazer probe e
rodar, por isso ficaram de fora. Cada uma deve virar um patch separado se
for para upstream.
