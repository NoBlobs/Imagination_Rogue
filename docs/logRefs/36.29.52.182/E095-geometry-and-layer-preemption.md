<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E095: preemption of geometry and of renders with several layers

2026-12-26. BXE-2-32 (SpacemiT K1, Banana Pi BPI-F3), our firmware v1.2, Linux `7.4.0-00022-gc83ecaf35c99` with `patches/linux-patches`, Mesa `f725b21c8d5` with
all of the patches (`--exp all`). GPU at 819.2 MHz.

## Question

[E058](E058-spec-769e2ba-ta-store.md) saw that a geometry always ended before its store. Was that the hardware, or only one long draw call? And can a render stop
between or inside its layers?

## Result

**Geometry can be stored, between draw calls.** An urgent job waits for the draw call that runs, not for the whole geometry:

| Urgent render next to a long geometry | Worst wait |
|---|---|
| `prio-ta-draws`, 4 million triangles in many draw calls, without preemption of geometry | 805 ms |
| `prio-ta-draws`, with it, 12 of 12 runs pass | **7.6 to 9.9 ms** |
| `prio-ta`, one draw call with the same triangles | 905 ms: it can't be stored |

E058 used one draw call, so it never saw a store.

**A render with several layers can be stored too**, inside a layer. `prio-layers` waits for 22 to 23 ms at worst, 2 of 2 runs, with `ctx_switch=0xC` and `0xE`.

`prio-ta-draws` and `prio-layers` are new tests of testGpuFwVulkan. The CPU checks all of the pixels of the job that was stopped; the geometry test has a depth buffer, so a triangle that is lost
in the middle also shows.

## The errors

At first the resumed geometry lost its triangles, or the GPU hung. There were three errors, one behind the other.

| Where | Error | What happened |
|---|---|---|
| Firmware | A resumed kick must set bit 19 of `TE_PSG` (`0x0C28`, `enable_context_state_restore` in the public `cr.xml`) | the tiling engine started again with its reset state, so the triangles before the store were lost |
| Mesa | The program that stores the shared registers has the conditions of the compute data master since `a45a3bf34ef`. The vertex data master never sets them | nothing was stored, and the shader went on with zeros |
| Firmware | After a partial render, the newest state of the free lists is only in the registers of the parameter manager. The bookkeeping said that it was the one in memory | a geometry of another context replaced it, and a later load took the list from before the partial render, which was almost full: hundreds of partial renders that free nothing, then a hang |

The last one is older than the preemption of geometry. Without preemption it needs two contexts, one of them out of parameter memory at that moment.

For the layers, the state of the resumed layer (`CR_ISP_RENDER`, `0x0298`, `0x01C8`) must be cleared before the next layer starts.

## The default

Geometry stays off by default (`ctx_switch=0xC`). With it on, all of the 93 tests of testGpuFwVulkan pass: 64 of `all`, and the other 29 with recovery, priorities and benchmarks. The suite of the driver (111 of 111, [E097](E097-clock-follows-the-load.md)) and the sample of the CTS (1996 of 1996) pass too. It needs
`patches-bug-fix/13-geometry-context-store` in Mesa. With another Mesa, a geometry that is stored goes on with shared registers of zero. The BXM-4-64 has not run any of this.
