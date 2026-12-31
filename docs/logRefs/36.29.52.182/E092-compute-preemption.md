<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E092: preemption of compute

2026-12-26. BXE-2-32 (SpacemiT K1, Banana Pi BPI-F3), our firmware v1.2, Linux `7.4.0-00022-gc83ecaf35c99` with `patches/linux-patches`, Mesa `f725b21c8d5` with
all of the patches (`--exp all`).

## Question

The store of a compute context ends in a page fault at `0xd0` ([E057](E057-spec-19b96b7-preemption-tests.md)). The answer to Q58 says that Mesa causes it, with two errors.
Does the store work here without them?

## Result

**Yes.** With `patches-bug-fix/12-compute-context-store` in Mesa and `ctx_switch=0x8` or `0xC`, a compute job is stored, an urgent one runs, and the first one goes on with the right results.

| Urgent dispatch next to a long job, 307.2 MHz | Alone | Without preemption, worst | With it, mean | With it, worst |
|---|---|---|---|---|
| `prio-cdm-shared`: thousands of short workgroups, shared memory, barriers | 1.6 ms | 1445 ms | 2.4 ms | 2.8 ms |
| `prio-cdm`: long workgroups | 1.8 ms | 1575 ms | 97 ms | 232 ms |

The hardware waits for the workgroups that run, so a job with few and long workgroups gains less. A store takes about 0.5 ms.

`prio-cdm-shared` is a new test of testGpuFwVulkan. Its long job uses push constants, so it has shared registers that the store must keep, and the CPU checks all of its results.

## The errors in Mesa

The first two are those of Q58. The others are not in the answer, because they came later, with the conversion of the PDS programs to `pdsc` (Mesa `a45a3bf34ef`).

| Error | What happened |
|---|---|
| The address of the buffer had its halves swapped | page fault at `0xd0` |
| The loop of the store shader took a whole block when less was left | endless loop, writes past the buffer |
| The offset of the code of the store and of the resume was set before the upload, which made it zero | no program to run |
| The software fence between the clusters was on for every GPU. Only those without ERN 45493 and with Morton order in compute need it, and these two don't | the terminate program waited for a counter that nobody zeroes: the store never ended |
| Without the fence, the terminate program had no data segment, but its last instruction needs a valid one | the same |

With only the first two corrected, `prio-cdm` and `prio-cdm-shared` lost the device in 3 of 3 runs each.

A first version of the patch zeroed the counter in the resume and in each fence kernel, and kept the fence. `prio-cdm-shared` passed, but `prio-mix` lost the device: the first store
of a context came before any fence kernel.

## The firmware

A compute context has two buffers for its registers, A and B, each with its own programs. The firmware stores to the one that the last resume didn't read, and remembers it in a bit of
the state of the context. A host that gives no B gets A always.

## Tests

The final firmware (sha256 `86a010c618d2301d…`), with preemption of fragments and compute (`ctx_switch=0xC`) and the GPU at 819.2 MHz:

- testGpuFwVulkan: **90 of 90** pass, 63 of them in `all`.
- testGpuFwLinuxPvr: **112 of 113** pass; `sys-suspend` can't run on this board. `soak` did 8918 rounds in 600 s with 106623 checks. `fuzz-stream` passes 40 of 40 runs, `pm-load` 25 of 25.
- The recoveries of testGpuFwLinuxPvr also pass with the test firmware whose GPU resets always fail, which end in a GPU restart.
- No warning in the kernel log.

testGpuFwVulkan got the clock from a test module, testGpuFwLinuxPvr from the device tree ([E091](E091-gpu-clock-suites.md)).

With `--require-preempt`, `prio-3d` passes 3 of 3 (worst wait 90 to 93 ms) and `prio-cdm-shared` 3 of 3 (1.9 to 2.2 ms). The three programs of Mesa for Vulkan 1.4 pass too (`vk1.4-test`,
`vk1.4-options`, `perf-test`).

The sample of the conformance tests (CTS), 10046 cases with the same settings: 1964 pass, 8082 are not supported, none fails. All of the 99 supported cases of interpolation pass too.

## The default

After these tests, our kernel patch turns fragments and compute on by default (`ctx_switch=0xC`). With that driver, loaded without the parameter: `all` passes
63 of 63, `prio-3d` and `prio-cdm-shared` pass 3 of 3 each with `--require-preempt`, and `prio-mix` passes. With `ctx_switch=0`, `prio-3d` waits for 1.4 s at worst again, so the parameter still
turns it off. No warning in the kernel log.

## Not tested

- The BXM-4-64: the firmware builds, but did not run there.
- GPUs that need the software fence (GX6250, GX6650, BXM-8-256, AXM-8-256): the program for them is as before.
- A Mesa without the patch still faults at the first store. The kernel can't tell which Mesa runs, so such a system needs `ctx_switch=0x4` or `0`.
