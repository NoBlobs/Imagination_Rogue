<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E085: a blank render after the reset of another job, and three bugs of the kernel driver

2026-12-25. BXE-2-32, Linux `7.4.0-00022-gc83ecaf35c99` with `powervr` and the patches of this repository. Found while running all of
`testGpuFwLinuxPvr`.

## Question

`bind-gate`, `hwr-matrix` and `prio-latency` sometimes give a blank image for a render that has nothing to do with the job that
hangs, and its fence signals without an error. Who loses it?

## Result: the firmware discarded it without telling

1. A reset loses the state of the PM. The firmware asks the host to rebuild the free lists in use.
2. The host marks every HWRTData that uses them as `HWR`. That includes the render of an innocent whose geometry is done and
   whose fragment job waits behind the guilty job.
3. `hwrt_discard()` retires that fragment job without running it, as specified (Q42). The fence signals, and the image stays blank.

It failed in 4 of 4 rounds, with the firmware of [E084](E084-progress-false-alarm.md) and with older ones.

The pages of the geometry are lost, so the render cannot be saved. But the host must know. **Change** in `src/pm.c`:
`hwrt_discard()` sends a context reset notification with the reason "innocent lockup". The job then ends with an error, and Vulkan
returns `VK_ERROR_DEVICE_LOST`, as for the jobs that ran at the reset.

Firmware sha256 `907a3bdeac7b8aa4…`: `submit-inval`, `bind-gate`, `hwr-matrix` and `prio-latency` pass in 4 of 4 rounds, and the kernel
log has the notice.

## The kernel driver

**Unbind while in use.** `dev-unbind` failed: files that are open use what the removal frees. Fixed in
`patches-bug-fix/08-unbind-while-in-use`. The first version still had an oops in `arch_sync_dma_for_cpu()`: memory was unmapped from DMA
when the file was closed, after the unbind. Now the removal unmaps all of it.

**Hard reset of a GPU that hangs.** With a test build of the firmware that asks for a GPU restart instead of recovering, `null-threads`
lost the device. The hard reset waits for the GPU to be idle, and a GPU that hangs never is. Fixed in
`patches-bug-fix/09-hard-reset-of-a-hung-gpu`: 5 runs, 5 hard resets, no device lost.

**Hang of the board (test patch only).** The kernel patch `0001` of `testGpuFwLinuxPvr` freed a page after the GPU was off. The
flush of the MMU failed, and the driver reset a GPU without power, which stops the CPU. Only the tests that load the module again
with that patch were affected. Fixed in the patch.

## Tests

`testGpuFwLinuxPvr`, every test except `sys-suspend` (the board has no wake alarm):

| Tests | Driver | Result |
|---|---|---|
| all of the groups except `fuzz` | before the patches 08 and 09 | 111 of 112: only `dev-unbind` fails |
| the 105 tests that are not in `device`, `stress` or `fuzz` | with 08 | 104 pass; `pm-load` failed once, see below |
| `dev-unbind`, `dev-reload`, `fw-swap`, `fw-stall`, `rec-hang` (2 recordings) | with 08 | pass |
| **every test**, with `fuzz-stream` (40 runs, 800 seeds) and `soak` (600 s) | with 08 and 09 | **112 of 112 pass**, no kernel warning |

`testGpuFwVulkan` with the same firmware and driver: 88 of 88 pass, 62 of them in `all`.

`pm-load` failed because of the test. Its background replays do not wait for their jobs, so they unmap memory in use. The reset after
such a page fault took a job of the replay that is compared, which was told with `EIO`. Such a replay starts again now, as in
`prio-latency`. The driver did not change this: 25 runs with the
driver before patch 08 lost a replay in 17 of them, and 25 with the final one in 16. All 50 pass with the corrected test.

With the firmware that asks for a restart, the last part of `hwr-storm` does not end, also with patch 09: after two guilty data masters
at once, the jobs stay in the driver. The kernel log has no hard reset and no lost device there. The cause is not known. The normal
firmware asks for a restart only when its own recovery fails.

## Open

- `hwr-storm` with the firmware that asks for a restart: fixed in [E086](E086-gpu-restart.md).
- The reference does not tell the host in this case (Q54). We keep it as an improvement.
- Nothing of this ran on the BXM-4-64.
- The tests of the driver ran without `CONFIG_PROVE_LOCKING`.
