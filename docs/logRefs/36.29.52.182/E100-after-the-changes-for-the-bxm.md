<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E100: both suites after the changes for the BXM-4-64

2026-12-26. BXE-2-32 (SpacemiT K1, another board, with 8 GB), our firmware v1.2 (sha256 `191b9e90e9672cd3…`), Linux `7.4.0-00022-gc83ecaf35c99` with
`patches/linux-patches`, Mesa `f725b21c8d5` with all of the patches (`--exp all`). GPU at 307.2 MHz, the default. `ctx_switch=0xC`, the default, unless noted.

## Question

[E007 of the BXM-4-64](../36.56.104.183/E007-preemption-and-the-start-of-a-transfer.md) changed files that both firmwares share. Did it break this GPU?

## Result

**No. Everything passes.** In the binary only `sched_run` is different: it no longer checks `hold_kicks`, which was never set on this GPU.

| Test | Result |
|---|---|
| testGpuFwVulkan `all` | 64 of 64, also with `ctx_switch=0` and `0xE` |
| testGpuFwVulkan, recovery, priority, load and benchmarks | 29 of 29. `kill-busy` takes 457 s at this clock |
| testGpuFwLinuxPvr | 112 of 113; `sys-suspend` cannot run. `soak` 60 s: 2034 rounds, no leak. `fuzz-stream`: 20 replays |
| Recoveries with `TEST_FW_GPU_RESTART_ON_HWR` | 15 of 15 |
| `rec-gap` without `patches-bug-fix/06-power-between-geometry-and-fragment` | 5 of 5, the GPU off in every pause |
| `vk1.4-test`, `vk1.4-options`, `perf-test` | 32, 115 and 121 results, all pass |

There was no warning of the kernel, and no reset in `all` or in the priority tests.

Longest wait of the urgent job, in ms, one run each:

| Test | `ctx_switch=0` | `0xC` | `0xE` |
|---|---|---|---|
| `prio-3d` | 1431 | 107 | 93 |
| `prio-layers` | 1237 | 29 | 25 |
| `prio-ta-draws` | 1102 | 1129 | 103 |
| `prio-ta` (one draw call, which cannot stop) | 1453 | 1364 | 1365 |
| `prio-cdm` | 1446 | 232 | 232 |
| `prio-cdm-shared` | 1982 | 3 | 3 |

## An error in a test

`fw-stall` of testGpuFwLinuxPvr left `power/control` of the GPU at `on`. The setting belongs to the device, so it survives a reload of the module, and the GPU never powered off after that.
`suspend-after`, `pm-idle`, `hwr-pm` and `geom-hold` were then skipped. The test now restores the setting.

## Not tested

- 819.2 MHz with this binary. The older one passed there ([E095](E095-geometry-and-layer-preemption.md)).
- The CTS, with this binary.

**Clean-room note.** Only our own firmware was run for this record.
