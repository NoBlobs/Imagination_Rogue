# 11 – The IRQ handler and a runtime suspend wait for each other

**Files:** `pvr_device.c`, `pvr_device.h`, `pvr_ccb.c`, `pvr_ccb.h`

## The bug

The IRQ thread handles the requests of the firmware. Three of them need the GPU to be on: a GPU restart, and the growth and the
reconstruction of a free list. They wait for a runtime suspend in progress, and the suspend waits for the IRQ
thread, in `disable_irq()`. Neither ends, and every program that uses the GPU, or closes it, waits with them:

```
kworker:    pvr_power_device_suspend -> disable_irq -> __synchronize_irq
irq/29-gpu: pvr_fwccb_process -> pvr_power_reset -> rpm_resume
```

The code is the same in mainline. It needs a request that arrives when the suspend has just started. With our normal
firmware it was never seen.

## The fix

While it handles the requests, the thread holds a reference that prevents a suspend. If one has already started, a work item
handles them after it. The IRQ path checks the firmware command queue with
`pvr_fwccb_is_empty()`, pairing an acquire load with the release store of the read offset.

## Verification

K1 (BXE-2-32), with a test build of the firmware that asks for a GPU restart after each recovery
(`TEST_FW_GPU_RESTART_ON_HWR` of testGpuFwLinuxPvr):

| `hwr-pm` | Result |
|---|---|
| Before | the driver stops, the board must be reset |
| After, 11 runs | all pass |

See [E086](../../../../docs/logRefs/36.29.52.182/E086-gpu-restart.md). **Not tested:** the BXM-4-64, and `CONFIG_PROVE_LOCKING`.
