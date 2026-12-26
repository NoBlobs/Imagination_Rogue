<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Steps to finish the firmware

Only what is left. The roadmap of November 2026 had ten phases: rendering, partial renders, recovery, power, render-target arrays, preemption and the tools. All of them are done, except the
release. Its text is in the history of this file (commit `5a58d50`), and the results are in the [experiments](logRefs/README.md), which use its phase numbers.

The current state is in [`firmware/status-and-experiments.rst`](firmware/status-and-experiments.rst), and the questions about the GPU in [`questions.md`](questions.md).

## 1. BXM-4-64 (K3)

Needs the board. It has not run the firmware, the kernel and the Mesa patches since 2026-12-25: for the newest ones we only know that the firmware builds.

1. **Run both suites and the CTS sample**, first with `ctx_switch=0`, then with the default (`0xC`), which never ran there.
2. **Check what was changed without the board:** the owner of a page catalogue slot (Q51), the state of the parameter manager over a power-off (Q47), the sample positions (Q52), the two buffers of
   a compute context (Q58) and the errors of the parameter manager (Q57).
3. **Find a hang without a page fault early.** `BVNC_PROGRESS_CHECK` is off there, so it takes 30 s. The BXE-2-32 needs 0.1 to 0.4 s ([E074](logRefs/36.29.52.182/E074-progress-check.md)).
4. **Keep the commands that wait over a warm boot.** `BVNC_KEEP_CTX` is off there ([E086](logRefs/36.29.52.182/E086-gpu-restart.md)).
5. **Remove `drain_tasks()`** of `src/mmu.c`, if the page faults of [E004](logRefs/36.56.104.183/E004-mmucache-during-a-job.md) are gone without it (Q48).
6. **Run what was added on 2026-12-26** ([E095 to E099](logRefs/36.29.52.182/README.md)): the preemption of renders with several layers, which is on by default, the preemption of geometry
   (`ctx_switch=0xE`), `hcs_deadline_ms`, the performance counters and `robustBufferAccess2`.
7. **Find its clock frequencies.** Without a table of them in the device tree, `powervr.dvfs` leaves the clock fixed.
8. The values that its specification does not have (Q46).

**Done when:** both suites pass as on the BXE-2-32. Then the `EXP-*` patches of Mesa can become the default.

## 2. Validation

On the BXE-2-32, all that can run there passes: 93 of 93 tests of testGpuFwVulkan, 112 of 113 of testGpuFwLinuxPvr (the board can't wake up from `sys-suspend`) and the 1996 supported cases of a
sample of the CTS ([acceptance tests](acceptance-tests/index.rst)). Left:

1. **More of the CTS.** One case of each 320 ran, and one of each 40 of `dEQP-VK.robustness.*`. With six processes at once the first sample takes 4 minutes at 819.2 MHz, so the complete list should
   take about a day (estimated).
2. **IGT GPU Tools.** Never ran.
3. **A boot with `powervr.dvfs=` in the command line of GRUB.** It was only tried with a simulated command line.
4. **Release:** tag a version. There is none yet.

## 3. Missing: features that the hardware has

Features that would need emulation in the shaders (geometry and tessellation shaders, `float64`, 64-bit atomics) are left out on purpose. What is missing only on the BXM-4-64 is in section 1.

The list that was here is done: the clock, the performance counters, `robustBufferAccess2` and the preemption of renders with several layers ([E095 to E099](logRefs/36.29.52.182/README.md)).
What is known to be left is small:

- **Preemption of transfers:** urgent work waits for the end of the copy that runs.
- **Preemption inside one draw call:** the GPU stores a geometry only between two draw calls, so urgent work waits for the end of a long one (0.9 s in `prio-ta`). `hcs_deadline_ms` can stop it, but its
  job is lost.
- **`robustImageAccess2`** in Mesa: not reported. `robustImageAccess` is.
- **Counters of the texture and shader blocks:** nobody knows what their values count, so they are off ([E098](logRefs/36.29.52.182/E098-performance-counters.md)).
- **Voltage that follows the clock:** the K1 feeds the GPU from the supply of the core, which has other users, so the voltage stays the same.

## 4. Implemented, but off: needs more investigation

What each one needs before the decision to turn it on by default. Where it says "Nothing", it is off on purpose.

| Part | Feature | How to turn it on | What to find out |
|---|---|---|---|
| Firmware | Preemption of geometry | `powervr.ctx_switch=0xE` | If it works on the BXM-4-64. On the BXE-2-32 both suites (without `fuzz-stream` and `soak`, which did not run with it) and the sample of the CTS pass, and an urgent job waits for 9 ms and not 800 ms ([E095](logRefs/36.29.52.182/E095-geometry-and-layer-preemption.md)). It needs our Mesa: with another one, a geometry that is stored loses its shared registers |
| Firmware | Forcing a preemption that takes too long | `powervr.hcs_deadline_ms` | Nothing on the BXE-2-32 ([E096](logRefs/36.29.52.182/E096-forced-context-switch.md)). It should stay off, because the job that is stopped is lost |
| Linux | Clock that follows the load | `powervr.dvfs=linux` or `powervr.dvfs=firmware`, with `dvfs_min_mhz` and `dvfs_max_mhz` as limits | How much power it saves. Both modes pass the tests on the BXE-2-32 ([E097](logRefs/36.29.52.182/E097-clock-follows-the-load.md)) |
| Linux | Performance counters | `tools/pvr-perf.py` | Nothing: they are a tool, and stay off when nobody reads them ([E098](logRefs/36.29.52.182/E098-performance-counters.md)) |
| Linux | The two GPUs | `exp_hw_support=1` | If the driver is ready to stop calling them experimental: the BXM-4-64 and more of the CTS |
| Mesa | The 20 `EXP-*` patches, with Vulkan 1.3 and 1.4 | `apply-patchs.py --exp all` | If they pass on the BXM-4-64. Without them the driver reports Vulkan 1.2 |
| Mesa | Compressed attachments, one of the 20 | also `PVR_DEBUG=fbc` | If it helps where the memory is the limit: the first test had no gain. A render area not aligned to 16 can lose pixels ([E080](logRefs/36.29.52.182/E080-framebuffer-compression.md)) |

**Memory for depth and stencil on demand** (`ZSBUFFER_BACKING`, [E052](logRefs/36.29.52.182/E052-zsbuffer-on-demand.md)) is on in the firmware, but Mesa and the kernel never ask for it. Only the commands
that testGpuFwLinuxPvr sends by hand ran.
