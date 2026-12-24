# 02 – NULL dereference when a signal names a missing syncobj

**File:** `drivers/gpu/drm/imagination/pvr_sync.c`
**Fixes:** `eaf01ee5ba28` ("drm/imagination: Implement job submission and scheduling"), v6.8
**Origin:** `0002-drm-imagination-fix-null-deref-signalling-missing-syncobj.patch` of
testGpuFwLinuxPvr (formerly linuxfwtest), test `syncobj`, case "signal of a missing syncobj"

## The bug

`pvr_sync_signal_array_add()` frees the entry it was building with `pvr_sync_signal_free()` on two
error paths:

- `drm_syncobj_find()` does not find the handle;
- `dma_fence_chain_alloc()` fails (before the lookup).

On both, `sig_sync->syncobj` is `NULL`. `pvr_sync_signal_free()` passes that pointer straight to
`drm_syncobj_put()`, which does not accept NULL because it does `kref_put(&obj->refcount, …)`.

## How to trigger it

A `DRM_IOCTL_PVR_SUBMIT_JOBS` with a `DRM_PVR_SYNC_OP_FLAG_SIGNAL` sync op whose handle is not a
syncobj of the process. No privilege is needed. Result on the BPI-F3:

```
Unable to handle kernel access to user memory without uaccess routines at virtual address 0000000000000000
epc : pvr_sync_signal_free.part.0+0x14/0xa6 [powervr]
ra : pvr_sync_signal_array_collect_ops+0x178/0x1d8 [powervr]
```

## The fix

```c
	if (sig_sync->syncobj)
		drm_syncobj_put(sig_sync->syncobj);
```

The other two puts of the function (`dma_fence_chain_free`, `dma_fence_put`) already accept NULL.
