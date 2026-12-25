# 09 – The hard reset gives up when the GPU hangs

**File:** `pvr_power.c`

## The bug

When the firmware does not answer, or asks for it, the driver makes a hard reset: it powers the GPU off
and loads the firmware again. It starts with `pvr_fw_stop()`, which waits up to one second for the GPU to
be idle. A GPU that hangs never is, so `pvr_power_reset()` gives up and the device is lost until the
module is loaded again:

```
powervr: *ERROR* FW stalled, trying hard reset
powervr: *ERROR* GPU device lost
```

The normal build of our firmware recovers from a hang by itself, so this needs a firmware that stalls or
fails while the GPU hangs.

## The fix

If the GPU does not become idle, put it in reset and go on. Nothing of its state is needed. This is what
`pvr_power_shutdown()` of patch 05 does, so they share the code now.

## Verification

K1 (BXE-2-32), with a test build of the firmware that asks for a GPU restart instead of recovering
(`TEST_FW_GPU_RESTART_ON_HWR` of testGpuFwLinuxPvr):

| `null-threads` | Hard resets | Devices lost |
|---|---|---|
| Before | 1 | 1 |
| After, 5 runs | 5 | 0, all pass |

`fw-stall`, `dev-reload`, `dev-unbind`, `hwr-storm`, `hwr-matrix` and `ctx-lost` pass with the normal
firmware. **Not tested:** the BXM-4-64.
