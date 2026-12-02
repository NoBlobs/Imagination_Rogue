# 02 – NULL deref quando um sinal aponta para um syncobj inexistente

**Arquivo:** `drivers/gpu/drm/imagination/pvr_sync.c`
**Fixes:** `eaf01ee5ba28` ("drm/imagination: Implement job submission and scheduling"), v6.8
**Origem:** `verificar/linux-bugfixs/0002-drm-imagination-fix-null-deref-signalling-missing-syncobj.patch`
(testGpuFwLinuxPvr, antigo linuxfwtest, teste `syncobj`, caso "signal of a missing syncobj")

## O bug

`pvr_sync_signal_array_add()` libera a entrada que estava montando com
`pvr_sync_signal_free()` em dois caminhos de erro:

- `drm_syncobj_find()` não acha o handle;
- `dma_fence_chain_alloc()` falha (antes da busca).

Nos dois, `sig_sync->syncobj` é `NULL`. `pvr_sync_signal_free()` passa esse
ponteiro direto para `drm_syncobj_put()`, que não aceita NULL porque faz
`kref_put(&obj->refcount, …)`.

## Como disparar

Um `DRM_IOCTL_PVR_SUBMIT_JOBS` com uma sync op
`DRM_PVR_SYNC_OP_FLAG_SIGNAL` cujo handle não é um syncobj do processo.
Sem privilégio. Resultado na BPI-F3:

```
Unable to handle kernel access to user memory without uaccess routines at virtual address 0000000000000000
epc : pvr_sync_signal_free.part.0+0x14/0xa6 [powervr]
ra : pvr_sync_signal_array_collect_ops+0x178/0x1d8 [powervr]
```

## A correção

```c
	if (sig_sync->syncobj)
		drm_syncobj_put(sig_sync->syncobj);
```

Os outros dois puts da função (`dma_fence_chain_free`, `dma_fence_put`) já
aceitam NULL.
