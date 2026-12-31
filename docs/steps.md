<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Steps to finish the firmware

Only what is left. The roadmap of November 2026 had ten phases: rendering, partial renders, recovery, power, render-target arrays, preemption and the tools. All of them are done, except the
release. Its text is in the history of this file (commit `5a58d50`), and the results are in the [experiments](logRefs/README.md), which use its phase numbers.

The current state is in [`firmware/status-and-experiments.rst`](firmware/status-and-experiments.rst), and the questions about the GPU in [`questions.md`](questions.md).

## 1. BXM-4-64 (K3)

Both suites pass since 2026-12-26, also with preemption ([E007](logRefs/36.56.104.183/E007-preemption-and-the-start-of-a-transfer.md)). Left:

1. **Let its clock follow the load.** Our device tree sets 1 GHz, and our suites pass at 1228.8 MHz too. It has no table yet, so `powervr.dvfs` leaves the clock fixed. The
   [device tree of the manufacturer](https://github.com/spacemit-com/linux-6.18/blob/k3-br-v1.0.y/arch/riscv/boot/dts/spacemit/k3.dtsi) lists 409 to 1228 MHz. That kernel lowers the clock at 65, 75 and 85 °C, but ours has no
   temperature sensor for the K3 yet.
2. The values that its specification does not have (Q46), and the answer to Q62.

The samples of the CTS pass at 1228.8 MHz, since the errors of Mesa that they found are fixed ([E009](logRefs/36.56.104.183/E009-barriers-and-registers.md)), so the `EXP-*` patches of Mesa can become
the default after more of the CTS (section 2).

## 2. Validation

On the BXE-2-32, all that can run there passes: 93 of 93 tests of testGpuFwVulkan, 112 of 113 of testGpuFwLinuxPvr (the board can't wake up from `sys-suspend`) and the 1997 and 1996 supported cases of two
samples of the CTS ([acceptance tests](acceptance-tests/index.rst)). Left:

1. **More of the CTS.** Two cases of each 320 ran, and one of each 40 of `dEQP-VK.robustness.*`. With six processes at once the first sample takes 4 minutes at 819.2 MHz, so the complete list should
   take about a day (estimated).
2. **IGT GPU Tools.** Never ran.
3. **A boot with `powervr.dvfs=` in the command line of GRUB.** It was only tried with a simulated command line.
4. **Release:** tag a version. There is none yet.

## 3. Missing: features that the hardware has

Geometry and tessellation shaders, `float64` and 64-bit atomics are left out until we know if the hardware has them: [Q63 to Q72](questions.md) ask what it can do for OpenGL 4.6 and OpenGL ES 3.2. What is missing only on the BXM-4-64 is in section 1.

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
| Firmware | Preemption of geometry | `powervr.ctx_switch=0xE` | If the CTS passes with it on the BXM-4-64, where `testGpuFwVulkan` does ([E007](logRefs/36.56.104.183/E007-preemption-and-the-start-of-a-transfer.md)). On the BXE-2-32 both suites (without `fuzz-stream` and `soak`, which did not run with it) and the sample of the CTS pass, and an urgent job waits for 9 ms and not 800 ms ([E095](logRefs/36.29.52.182/E095-geometry-and-layer-preemption.md)). It needs our Mesa: with another one, a geometry that is stored loses its shared registers |
| Firmware | Forcing a preemption that takes too long | `powervr.hcs_deadline_ms` | Nothing on the BXE-2-32 ([E096](logRefs/36.29.52.182/E096-forced-context-switch.md)). It should stay off, because the job that is stopped is lost |
| Linux | Clock that follows the load | `powervr.dvfs=linux` or `powervr.dvfs=firmware`, with `dvfs_min_mhz` and `dvfs_max_mhz` as limits | How much power it saves. Both modes pass the tests on the BXE-2-32 ([E097](logRefs/36.29.52.182/E097-clock-follows-the-load.md)) |
| Linux | Performance counters | `tools/pvr-perf.py` | Nothing: they are a tool, and stay off when nobody reads them ([E098](logRefs/36.29.52.182/E098-performance-counters.md)) |
| Linux | The two GPUs | `exp_hw_support=1` | If the driver is ready to stop calling them experimental: more of the CTS |
| Mesa | The 20 `EXP-*` patches, with Vulkan 1.3 and 1.4 | `apply-patches.py --exp all` | If more of the CTS passes: both suites and the samples do, on both GPUs. Without them the driver reports Vulkan 1.2 |
| Mesa | Compressed attachments, one of the 20 | also `PVR_DEBUG=fbc` | If it helps where the memory is the limit: the first test had no gain. A render area not aligned to 16 can lose pixels ([E080](logRefs/36.29.52.182/E080-framebuffer-compression.md)) |

**Memory for depth and stencil on demand** (`ZSBUFFER_BACKING`, [E052](logRefs/36.29.52.182/E052-zsbuffer-on-demand.md)) is on in the firmware, but Mesa and the kernel never ask for it. Only the commands
that testGpuFwLinuxPvr sends by hand ran.
