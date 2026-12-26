<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Steps to finish the firmware

Only what is left. The roadmap of November 2026 had ten phases: rendering, partial renders, recovery, power, render-target arrays, preemption and the tools. All of them are done, except the
release. Its text is in the history of this file (commit `5a58d50`), and the results are in the [experiments](logRefs/README.md), which use its phase numbers.

The current state is in [`firmware/status-and-experiments.rst`](firmware/status-and-experiments.rst), and the questions about the GPU in [`questions.md`](questions.md).

## 1. BXM-4-64 (K3)

Needs the board. It has not run the firmware, the kernel and the Mesa patches of December 2026.

1. **Run both suites and the CTS sample**, first with `ctx_switch=0`, then with the default (`0xC`), which never ran there.
2. **Check what was changed without the board:** the owner of a page catalogue slot (Q51), the state of the parameter manager over a power-off (Q47), the sample positions (Q52), the two buffers of
   a compute context (Q58) and the errors of the parameter manager (Q57).
3. **Find a hang without a page fault early.** `BVNC_PROGRESS_CHECK` is off there, so it takes 30 s. The BXE-2-32 needs 0.1 to 0.4 s ([E074](logRefs/36.29.52.182/E074-progress-check.md)).
4. **Keep the commands that wait over a warm boot.** `BVNC_KEEP_CTX` is off there ([E086](logRefs/36.29.52.182/E086-gpu-restart.md)).
5. **Remove `drain_tasks()`** of `src/mmu.c`, if the page faults of [E004](logRefs/36.56.104.183/E004-mmucache-during-a-job.md) are gone without it (Q48).
6. The values that its specification does not have (Q46).

**Done when:** both suites pass as on the BXE-2-32. Then the `EXP-*` patches of Mesa can become the default.

## 2. Validation

1. **More of the CTS on the BXE-2-32.** One case of each 320 passes. One of each 40 takes about 1.2 h at 819.2 MHz, and the complete list about 2 days (estimated from the sample).
2. **Release:** tag a version. There is none yet.

## 3. Missing: features that the hardware has

Features that would need emulation in the shaders (geometry and tessellation shaders, `float64`, 64-bit atomics) are left out on purpose. What is missing only on the BXM-4-64 is in section 1.

### Clock chosen by the firmware (PDVFS) — to implement

- **Off until the driver turns it on with a command**, which also gives the **minimum and the maximum frequency**. The firmware never asks for a frequency outside them.
- The firmware measures its load and asks for a frequency with `FWCCB_CMD_CORE_CLK_RATE_CHANGE` (108). The driver sets the clock and confirms with `KCCB_CMD_CORECLKSPEEDCHANGE` (204).
- Today the firmware ignores `PDVFS_LIMIT_MAX_FREQ` (207) and `PDVFS_LIMIT_MIN_FREQ` (212), and the driver doesn't know the command 108. The interface may grow, but its version stays 1.2.

**Done when:** without the command nothing changes. With it, the clock follows the load inside the limits, and both suites pass on the BXE-2-32.

### Clock chosen by Linux (`devfreq`) — to implement

- **The frequency is fixed by default.** The clock follows the load only if the command line of the kernel asks for it (for example in GRUB, with a parameter of `powervr`).
- It needs a table of frequencies in the device tree, up to 819.2 MHz on the BXE-2-32, and the load of the GPU. The firmware already publishes its busy and idle times.
- The driver tells the firmware each new clock with `KCCB_CMD_CORECLKSPEEDCHANGE`, which the firmware handles.

**Done when:** without the parameter the clock stays fixed. With it, the clock follows the load, and both suites pass on the BXE-2-32.

### For both

- Only one of them can be on at a time.
- Find out if the clock can change while a job runs, or if the GPU must be idle (`POW_FORCED_IDLE_REQ`).
- The voltage doesn't change: the GPU shares the supply of the CPU ([E094](logRefs/36.29.52.182/E094-1ghz-core-voltage.md)).

### Others

- **Performance counters** (HWPerf): the commands of the host are accepted and ignored. Only useful for analysis tools.
- **`robustBufferAccess2`** in Mesa: off. Only if a program needs it.
- **Preemption of a render with several layers:** it waits for its end, because the specification doesn't say how to resume between layers.

## 4. Implemented, but off: needs more investigation

Each one needs more tests before the decision to turn it on by default.

| Part | Feature | How to turn it on | What to find out |
|---|---|---|---|
| Firmware | Preemption of geometry | `ctx_switch=0xE` | If it helps: in the tests, the geometry always ended before the store ([E058](logRefs/36.29.52.182/E058-spec-769e2ba-ta-store.md)). `prio-ta` must get better, and both suites must pass |
| Firmware | Forcing a preemption that takes too long | test build with `EXP_HCS_MS` | If it is safe: after one during a geometry store, the next geometry hung ([E060](logRefs/36.29.52.182/E060-kernel-ctx-switch-param.md)). The normal build ignores `hcs_deadline_ms`, like the reference (Q44) |
| Linux | The two GPUs | `exp_hw_support=1` | If the driver is ready to stop calling them experimental: the BXM-4-64 and more of the CTS |
| Mesa | The 19 `EXP-*` patches, with Vulkan 1.3 and 1.4 | `apply-patchs.py --exp all` | If they pass on the BXM-4-64. Without them the driver reports Vulkan 1.2 |
| Mesa | Compressed attachments, one of the 19 | also `PVR_DEBUG=fbc` | If it helps where the memory is the limit: the first test had no gain. A render area not aligned to 16 can lose pixels ([E080](logRefs/36.29.52.182/E080-framebuffer-compression.md)) |

**Memory for depth and stencil on demand** (`ZSBUFFER_BACKING`, [E052](logRefs/36.29.52.182/E052-zsbuffer-on-demand.md)) is on in the firmware, but Mesa and the kernel never ask for it. Only the commands
that testGpuFwLinuxPvr sends by hand ran.
