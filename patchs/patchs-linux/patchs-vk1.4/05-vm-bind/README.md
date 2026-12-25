# 05 – Mapping memory in the order of a queue

**Files:** `pvr_vm.c`, `pvr_vm.h`, `pvr_mmu.c`, `pvr_mmu.h`, `pvr_sync.c`, `pvr_sync.h`, `pvr_queue.c`, `pvr_job.c`,
`pvr_drv.c`, `pvr_drv.h`, `pvr_device.h`, and the callers of the VM code; `include/uapi/drm/pvr_drm.h`.

## The problem

Vulkan's `vkQueueBindSparse` changes mappings after the semaphores that it waits for, and before those that it signals.
`DRM_IOCTL_PVR_VM_MAP` takes effect at once, so Mesa has to wait for the semaphores on the CPU.

The old code also had a bug: when an object was unmapped, its pages could be freed before the MMU caches were
flushed, and a map over an existing mapping never flushed them.

## The change

1. **`0001`** prepares the VM code. The page tables are reserved before the lock is taken, nothing is allocated after that, and
   what a mapping held is only released after the flush. The behaviour of `VM_MAP` and `VM_UNMAP` stays the same.
2. **`0002`** adds **`DRM_IOCTL_PVR_VM_BIND` (0x0f)**. The version stays **1.2.0**. A call has a list of map and unmap operations and a list of sync
   objects to wait for and to signal. It is one job of a `drm_sched` queue:
   - each VM context has one queue, so its calls run in order; different VM contexts do not wait for each other;
   - page tables are reserved in the ioctl, so an error of the arguments or of memory is returned at once, and nothing is queued;
   - the MMU caches are flushed before the fence is signalled;
   - a map replaces what is mapped there. An unmap may cover part of a mapping, or nothing;
   - with no operations, the call only orders the sync objects. This is also how a program finds out if the kernel has the
     ioctl, because the first modules that say 1.2.0 don't: the call gives `EINVAL` there;
   - when the VM context or the file is closed, the calls that still wait are cancelled and their fences get an error;
   - if a job fails, the VM context refuses the next calls with `EIO`.

`VM_MAP` and `VM_UNMAP` are not ordered with the queued calls. Do not use both on the same addresses while a call waits.

The interface between the kernel and the firmware (FWIF 1.2) does not change.

## Verification

On the K1 (kernel 7.4.0-rc4, 2026-12-25), with our firmware and `testGpuFwLinuxPvr`:

| Test | What it does | Result |
|---|---|---|
| `vm-bind` | 16 calls with wrong arguments, the content of 48 pages, 200 binds and jobs in a chain | pass |
| `bind-race` | 8 threads, 4000 calls, 50 files closed with 20 queued calls each | pass |
| `bind-gate` | binds behind a job that hangs: applied after the reset; another VM is not blocked; VM, file and process gone while calls wait | pass |
| `all` | the other tests of the suite | 25 pass, 0 fail, 18 skip |

No warning in the kernel log. `checkpatch --strict` and a build with `W=1` find nothing.

## Not tested

- The K3.
- Lockdep: the kernel of the board has no `CONFIG_PROVE_LOCKING`.
- GPUs with a META or RISC-V firmware processor: their code was only compiled.
