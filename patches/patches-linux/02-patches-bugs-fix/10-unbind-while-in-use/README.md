# 10 – The driver cannot be unbound while an application uses it

**Files:** `pvr_drv.c`, `pvr_device.c`, `pvr_queue.c`, `pvr_ccb.c`, `pvr_gem.c`, `pvr_mmu.c`, `pvr_vm.c`,
`pvr_vm_mips.c`, `pvr_context.c`, `pvr_fw.c`, `pvr_power.c`

The UAPI 1.2 series adds unplug protection when introducing GET_CONTEXT_STATE and VM_BIND.

## The bug

`pvr_remove()` stops the GPU and frees everything at once. The files that are open at that moment still
use it:

- closing the file frees contexts and memory through firmware objects, page tables, queues and locks that
  are gone;
- the jobs that the firmware had never end, and who waits for their fences waits forever;
- memory is unmapped from DMA after the driver was unbound, when the DMA setup of the device is gone.

It needs root, or a device that disappears.

## The fix

The removal has two parts now:

1. `pvr_remove()` unplugs the device first, which waits for the calls in progress. Then it stops the
   schedulers and the GPU, ends the jobs with an error, and unmaps all of the memory from DMA. For that,
   the driver keeps lists of what is mapped.
2. The memory that the files may still use is freed when the last reference on the DRM device is dropped.
   Contexts and VM contexts hold one, because the fences of their jobs can keep them for longer than the
   file. That last step can run in work of the driver, so it has a workqueue of the module.

`DRM_IOCTL_PVR_GET_CONTEXT_STATE` also fails now when the device is gone, as the other calls did.

## Verification

K1 (BXE-2-32), [E085](../../../../docs/logRefs/36.29.52.182/E085-innocent-render-and-unbind.md):

| Case | Before | After |
|---|---|---|
| `testGpuFwLinuxPvr dev-unbind`: unbind during a replay, close, bind, use | fail | 16 of 16 pass |
| unbind at another moment each time, with 3 Vulkan programs that are killed or go on, then bind and replay a recording | – | 46 of 46 pass, no kernel warning |

**Not tested:** the BXM-4-64, an imported `dma-buf` during the unbind, and `CONFIG_PROVE_LOCKING`.
