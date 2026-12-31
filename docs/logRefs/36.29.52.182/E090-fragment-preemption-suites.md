<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E090: all of the suites with preemption of the fragments

2026-12-25. BXE-2-32, our firmware v1.2 (sha256 `9d27b85e2fc5891f…`), Linux `7.4.0-00022-gc83ecaf35c99` with `patches/patches-linux`, Mesa
`f725b21c8d5` with all of the patches (`--exp all`). `powervr` loaded with `ctx_switch=0x4`: only fragment jobs can be preempted.

## Question

The preemption of [E056](E056-spec-05cfa90-csw-zs-hwr-discard.md) and [E060](E060-kernel-ctx-switch-param.md) was only tested with a firmware of November. Does everything still pass with it?

## Result: yes

| Suite | Result with `ctx_switch=0x4` |
|---|---|
| testGpuFwVulkan, every test | 89 of 89 pass |
| `vk1.4-test`, `vk1.4-options`, `perf-test` | no failure |
| testGpuFwLinuxPvr, every test | 112 of 113 pass; `sys-suspend` cannot run on this board |
| `pm-load` 25 times, `fuzz-stream` 40 times (800 seeds), `soak` for 600 s | pass |
| Vulkan CTS, one case of each 320 (10046) | all of the 1964 supported ones pass, 8082 are not supported |
| The tests of recoveries, with the test firmware whose recoveries all fail (`TEST_FW_GPU_RESTART_ON_HWR`) | 22 of 22 runs pass |

There was no warning in the kernel log.

## Does urgent work overtake?

`prio-3d`: a render of about 1.5 s with low priority, and 10 short renders with a higher one meanwhile.

| | Mean wait | Worst wait |
|---|---|---|
| without preemption | 151 ms | 1432 to 1435 ms |
| with `ctx_switch=0x4` | 42 to 56 ms | 90 to 102 ms |

The wait does not reach the 8 ms of an idle GPU, because the GPU finishes the tiles that it has started before it stores the render.

`--require-preempt` failed in 2 of the first 6 runs: its limit was 10 times the probe alone and 20 ms more, 100 ms here, and the worst waits were 101.7 and
101.6 ms. The limit had nothing to do with the job that is preempted. It is a quarter of that job now:

| `--require-preempt prio-3d`, new limit | Result |
|---|---|
| with `ctx_switch=0x4` | 10 of 10 pass |
| without preemption | 3 of 3 fail, as they must |

A user without privileges cannot ask for a high priority, but can ask for a low one, so this also works without root.

## What does not change

- **Compute and geometry** still wait for the job that runs, 1.4 s at worst: a compute store faults (E057), and a geometry always ends before it
  is stored (E058).
- **Time:** a small render takes 1.98 ms instead of 1.96 ms.

## State

Preemption stays **off by default** and experimental: the BXM-4-64 has not run it, and it needs the `ctx_switch` parameter of
`patches/patches-linux/patches-experimental`.
