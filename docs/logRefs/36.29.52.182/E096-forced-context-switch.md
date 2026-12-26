<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E096: forcing a preemption that takes too long

2026-12-26. The same setup as in [E095](E095-geometry-and-layer-preemption.md).

## Question

A long draw call, workgroup or tile can't be stored until it ends, so an urgent job waits. `hcs_deadline_ms` of the runtime configuration sets a limit. The reference ignores it (Q44), and a test
build that used it left the geometry hanging ([E060](E060-kernel-ctx-switch-param.md)), until the reset sequence was corrected ([E081](E081-forced-store.md)). Can the normal build have it?

## Result

**Yes, but it costs the job that is stopped, and sometimes one more.** The firmware takes the deadline from the driver (`powervr.hcs_deadline_ms`, 0 = never, the default). If a store takes longer, the
firmware resets the GPU as in a hang. The interrupted job is lost and its context gets the reset reason 5 (hard context switch). The urgent job then runs.

| Test | Deadline | Result |
|---|---|---|
| `prio-ta`, one draw call of 0.9 s | 20 ms | the long job loses its device, 2 of 2, as asked. The next `prio-ta-draws` passes |
| `prio-3d`, `prio-layers`, `prio-cdm` | 1 ms | the same |
| `prio-cdm-shared`, short workgroups | 1 ms | passes: the stores are faster than the deadline |
| `bigpb`, after all of them | 1 ms | passes |

The next geometry never hung, as in E081. `EXP_HCS_MS`, which set the deadline in test builds, is gone.

## The cost

- **The interrupted job can't go on.** Its state is in the GPU, which is reset. Vulkan reports a lost device.
- **A render whose geometry is done, but not its fragments, is lost too**, even of another context. The reset loses its pages (Q42). Its context gets the reset reason 2 (innocent lockup).

So this is a way to protect a display from a job that never yields, not a normal preemption. Keep it off otherwise.
