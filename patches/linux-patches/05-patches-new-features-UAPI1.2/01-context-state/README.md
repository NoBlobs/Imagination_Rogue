# 01 – Report lost contexts

**Files:** `pvr_ccb.c`, `pvr_context.c`, `pvr_drv.c`, `pvr_queue.c`, `include/uapi/drm/pvr_drm.h`

## The problem

When the GPU is reset, the firmware discards the job that was running, but still executes its
`UPDATE` and tells the kernel with a `CONTEXT_RESET_NOTIFICATION`. The driver only printed it: the
fence of the discarded job signalled as a success, and the application took the wrong result as
good.

## The change

1. **Notification:** marks the context as lost (`LOST`), says whether it was its own fault
   (`GUILTY`) and, for a page fault, keeps the address (`PAGE_FAULT`). Only the guilty context sees
   the address.
2. **Fences:** those of the jobs of a lost context signal with `-EIO`. The notification is written
   before the `UPDATE`, so the fences are only signalled once the firmware CCB is empty.
3. **New jobs:** refused with `-EIO`, through the path that already existed for faulty contexts.
4. **`DRM_IOCTL_PVR_GET_CONTEXT_STATE` (0x0e):** returns the flags and the address. Version 1.2.0.

The error in the fence does not reach Vulkan by itself: `drm_syncobj` does not pass it on to a
wait. Mesa has to call the ioctl after a wait, or when a submission fails with `-EIO`.

## Verification

Free firmware, the ioctl queried before the context is destroyed. K1 (BXE-2-32):

| Test | Fence | Flags | Address |
|---|---|---|---|
| `hwr-lockup` (endless compute shader) | −5 | `LOST\|GUILTY` | 0 |
| `hwr-frag` (endless fragment shader) | not observed | `LOST\|GUILTY` | 0 |
| `hwr-fault` (invalid access in compute) | −5 | `LOST\|GUILTY\|PAGE_FAULT` | same as in the log |
| `hwr-3d-fault` (invalid access in fragment) | not observed | `LOST\|GUILTY\|PAGE_FAULT` | same as in the log |

K3 (BXM-4-64): the four tests give the same flags, and the same address as the log for the two page
faults. The fences were not observed.

The tests `hwr-pm`, `deps`, `ctx-faulty` and `hwr-recon` of `testGpuFwLinuxPvr` pass without this
patch and **failed with it** in this run: they expected a context to accept jobs after it lost
one, and now it returns `EIO`. They have since been changed to ask the driver and to go on with a
new context; the changed tests have not run on a board.

An invalid handle returns `EINVAL`. No kernel warnings. `checkpatch.pl --strict` and `make W=1` are
clean.
