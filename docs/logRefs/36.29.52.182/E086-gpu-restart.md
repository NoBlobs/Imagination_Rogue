<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E086: a GPU restart when the recovery fails

2026-12-25. BXE-2-32, Linux `7.4.0-00022-gc83ecaf35c99` with `powervr` and the patches of this repository. Implements the answer to Q55, and
closes what [E085](E085-innocent-render-and-unbind.md) left open.

## Question

With a test firmware that asks for a GPU restart (`REQUEST_GPU_RESTART`) at each recovery, `hwr-storm` does not end. Why?

## The firmware forgot who waited

The restart is a power-off and a warm boot. Our warm boot started with no contexts, and the host does not kick them again, so the jobs that
waited never ran. The answer to Q55 confirms it: the firmware must run them by itself.

**Changes:**

- A recovery tries the reset up to 3 times. It fails if the MMU, the SLC or the units don't answer in time (`bvnc_hwr_reset()`).
- After 3 failures the recovery ends as usual, but nothing new starts (`FW_FAULT`). When no data master is busy, the firmware asks for the
  restart, once (`RESTART_REQUESTED`).
- A warm boot keeps the contexts that still have commands, and runs them (`sched_init()`, `BVNC_KEEP_CTX`).

A client command that the firmware does not know is still skipped, and a broken header only stops its context. The reference asks for a
restart after an unknown command, and after an error of the parameter manager.

## The driver waited for itself

With this, `hwr-storm` passes, but `hwr-pm` stopped the driver, and only a reset of the board helped. It is a bug of the mainline driver:

1. The GPU was idle, and its runtime suspend started. It disables the interrupt, which waits for the interrupt handler.
2. The handler was processing the request of the restart, which first resumes the GPU. That waits for the suspend.

The growth and the reconstruction of free lists take the same path. Fixed in `patches-bug-fix/10-irq-handler-waits-for-suspend`.

## Result

The test firmware counts every reset as failed (patch `0003` of `testGpuFwLinuxPvr`), so each recovery ends in a restart.

| | Before | After |
|---|---|---|
| `hwr-storm` | does not end | pass |
| `hwr-pm` | the driver stops | pass, 11 of 11 runs |
| the other 17 tests of the group `hwr` that don't need a recording | not all of them were run | pass |
| `rec-hang`, with the recordings of `hwr-fault` and `hwr-lockup` | not run | pass |

The trace of the firmware shows the restarts: 11 recoveries in a short `hwr-storm`, and 12 forced power-offs. The normal firmware has 1, at the
end. In `hwr-matrix` a warm boot found a context with commands left, and ran it.

The normal firmware never had a failed reset in `hwr-storm` and `hwr-matrix`, so the restart is only for a GPU that does not come back.

## The suites, with the normal firmware

Firmware sha256 `12e83f0e659013db…`, the kernel with the patches 08 to 10, Mesa with `--exp all`:

| Suite | Result |
|---|---|
| `testGpuFwVulkan`, every test | 88 of 88 pass |
| `testGpuFwLinuxPvr`, every test, `fuzz-stream` 40 times and `soak` for 600 s | 112 of 113 pass; `sys-suspend` cannot run, the board has no wake alarm |
| Vulkan CTS, one case of each 320 | 1941 of 1941 supported cases pass |

They were run again with the overlap rules and with preemption, see [E090](E090-fragment-preemption-suites.md). The recoveries that always fail pass there too.
The kernel log has no warning.

## Not tested

- A reset that really fails. The test firmware only pretends.
- The BXM-4-64. There `BVNC_KEEP_CTX` is off, because Q55 was answered for the BXE-2-32.
- `CONFIG_PROVE_LOCKING`, which the kernel of the board does not have.
