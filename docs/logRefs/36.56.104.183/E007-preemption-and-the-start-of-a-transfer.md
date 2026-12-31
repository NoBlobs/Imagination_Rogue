<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E007: preemption, and what a transfer starts with

2026-12-26. BXM-4-64 (SpacemiT K3, K3 Pico-ITX), our firmware v1.2, Linux `7.4.0-00022-gc83ecaf35c99` with `patches/patches-linux`, Mesa `f725b21c8d5` with
all of the patches (`--exp all`). GPU at its default clock.

## Question

This GPU had not run the firmware, the kernel and the Mesa patches since 2026-12-25. Does what was written since then for the BXE-2-32 work here: preemption, the new sequences of the page
catalogue slots and of the parameter manager, the early detection of a hang, the counters?

## Result

**Yes, after one correction.** Without preemption everything passed at once. With it, `prio-3d`, `prio-ta` and `prio-layers` gave a wrong image: a transfer started with the state of the render
before it.

## A transfer started with the state of the last job

A render that is stored and resumed several times lost its image: 64256 of 65536 pixels had what the render before had left. Only the 5 tiles after the last stored position were right.

The render itself was complete. The **copy** that reads it back was not: it started at the tile where the render went on.

- To resume a render, the firmware sets bit 4 of `ISP_RENDER` (`0x0F08`) and the position (`0x1020`).
- The specification of this GPU starts a transfer with `0x0F00 = 1`, and writes `ISP_RENDER` **after** it. For a moment, the transfer runs with the value of the last job, here with the
  resume bit.
- The BXE-2-32 writes `ISP_RENDER` first (Q14), so it never had this.

| Start of a transfer | `prio-3d`, `prio-ta` | `prio-layers` |
|---|---|---|
| `0x0F00 = 1`, `ISP_RENDER` | wrong image | wrong image |
| `ISP_RENDER = 0`, `0x0F00 = 1`, `ISP_RENDER` | pass | page fault |
| **`ISP_RENDER`, `0x0F00 = 1`, `ISP_RENDER`** | **pass** | **pass** |

The second row shows that the first write must have the mode of the transfer. With 0 it starts as a render, and the ISP reads region headers. Those of the render before are not in
the address space of the transfer. With the order of the specification, a transfer after a normal render finds the 0 of that render there, so the error does not need preemption.

## Compute: the resume needs one write, not two

The specification loads the stored state with `0x0490 = 1`, waits for it, and then starts the compute with `0x0478 = 1`. The BXE-2-32 only has the first write.

| Resume | `prio-cdm` | `prio-cdm-shared` |
|---|---|---|
| **`0x0490 = 1`** | **6 of 6 pass** | **6 of 6 pass** |
| `0x0490 = 1`, poll, `0x0478 = 1` | 0 of 6: always 1856 of 4096 words wrong | 6 of 6 pass |

So `0x0490` starts the compute by itself. With the second write it probably starts again from the beginning, beside the one that goes on.

## No wait before an MMU cache invalidation

The firmware waited up to 100 ms for the running jobs, because of the page faults at address 0 of [E004](E004-mmucache-during-a-job.md). Q48 says that no wait is needed. Without it:

| `sparse-image` of `vk1.4-options` | Transfer started as before | As now |
|---|---|---|
| alone | 14 of 14 runs pass | 14 of 14 |
| 5 at once | 25 of 25 | 25 of 25 |
| 3 at once beside renders | 26 of 26 | 25 of 25 |
| 4 at once, 180 s, the final firmware with `ctx_switch=0xC` | not run | 67 of 67 |

It failed in 1 of 10 to 1 of 25 runs before, so the faults are gone. The first column shows that the start of the transfer is not what solved it; one of the other changes since 2026-12-24
did, and it is not known which.

The wait was removed (`drain_tasks()`). It also delayed urgent jobs: the worst wait of `prio-cdm-shared` with preemption went from 298 ms to 3 ms.

## Early detection of a hang, and the restart of the GPU

With `BVNC_PROGRESS_CHECK`, `null-tq` ends after 115 ms and not after 30011 ms. The registers and the budget are those of the BXE-2-32. An endless loop makes progress, so it still takes 30 s, as
there. No false alarm in the suites below.

`BVNC_KEEP_CTX` keeps the commands that wait over a warm boot. The recovery tests pass with the test firmware whose recoveries all fail and end in a GPU restart. Both are on now.

## A power-off between a geometry and its fragment

With a driver without `patches-bug-fix/06-power-between-geometry-and-fragment`, `rec-gap` passes 5 of 5: the GPU was off in each of the 8 pauses, and all 512 pages are right. So the state that
the firmware saves (Q47) is enough here too. `geom-hold` fails with that driver, which shows that the patch was not in it.

## Preemption

Worst wait of an urgent job next to a long one, in ms, 3 runs of each. All of them pass.

| Test | `ctx_switch=0` | `0xC`, the default | `0xE`, geometry too |
|---|---|---|---|
| `prio-3d` | 1429 to 1433 | 289 to 291 | 284 to 294 |
| `prio-layers` | 1390 to 1394 | 53 to 76 | 58 to 70 |
| `prio-cdm-shared`, short workgroups | 996 to 2286 | 3.1 to 3.4 | 2.9 to 3.7 |
| `prio-cdm`, long workgroups | 1441 to 1445 | 776 to 785 | 779 to 783 |
| `prio-ta-draws`, many draw calls | 1303 to 1307 | 1293 to 1296 | 202 to 245 |
| `prio-ta`, one draw call | 1443 to 1444 | 847 to 850 | 850 to 851: it can't be stored |

`hcs_deadline_ms=20` works as on the BXE-2-32: the long job of `prio-ta` and of `prio-3d` loses its device with the reset reason 5, and the tests after them pass.

## The clock and the counters

`gpu_clk` is at 307.2 MHz: PLL1 / 4 (614.4 MHz), divided by 2. The driver doesn't change it. Its other sources go up to 1228.8 MHz; 1 GHz is PLL2 / 3. They were tried in [E008](E008-gpu-clock.md). The counters of the GPU agree: 219590862 cycles in the 720.7 ms of a geometry, 305 MHz.

`tools/pvr-perf.py` counts right: `bigpb` draws 4194304 triangles twice, and it shows 8388608 triangles and 25165824 invocations of the vertex shader.

## Tests

The final firmware (sha256 `fc0a07f69da96f4b…`) with `ctx_switch=0xC`, unless noted:

| Test | Result |
|---|---|
| testGpuFwVulkan, `all` | 64 of 64, also with `ctx_switch=0` and `0xE` |
| testGpuFwVulkan, recovery, priority, load and benchmarks | 29 of 29. `xfer-crowd` (12 devices) and `contexts-many` (20) pass, so the transfers that hung ([E006](E006-transfers-beside-other-clients.md)) are solved |
| testGpuFwLinuxPvr | 112 of 113; `sys-suspend` cannot run, the board has no wake alarm |
| `vk1.4-test`, `vk1.4-options`, `perf-test` | 32, 115 and 121 results, all pass. They include the subgroups in fragment shaders |

No reset without a test that asks for one.

## Not a bug

- **`kill-busy` looks as if it hangs.** Its first round takes 31 s at this clock: one compute job takes about 14 s, and `vkQueueSubmit` waits for the jobs before.
- **A process that is killed while its compute runs causes a page fault**, with and without preemption: the driver removes its memory at once, and the GPU still uses it. The GPU recovers. A
  job of another process that runs at that moment could be lost too ([E085](../36.29.52.182/E085-innocent-render-and-unbind.md)).

## Open

- The higher clocks and the CTS: done in [E008](E008-gpu-clock.md).
- The two differences to the specification are in Q62.

**Clean-room note.** Only our own firmware was run for this record.
