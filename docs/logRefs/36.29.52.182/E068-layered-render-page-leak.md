<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E068 — Pages lost between the layers of a render

**Question.** After E067, layered renders still lose about 24 pages per frame on both GPUs. On the
K1 `bigpb-layers -f 12` at 4M triangles then fails at frame 9 (17664 wrong pixels, no reset). Which
step loses them?

## Set-up

2026-12-23, K1 (BXE-2-32) and K3 (BXM-4-64), Linux 7.4, Mesa `f725b21` with the local patches,
`init_fw_trace_mask=0x80007ffe`. Four builds of the same source, each with a trace at the end of
every layer (event, wait, live page count). `bigpb-layers` at 1M triangles, 4 frames.

The lead: `docsClean/BXM-4-64/kick-compute-and-3d.md` §2.2 waits for `PM_3D_MEM_FREE` **before** the
layer loop, so after every layer. `frag_rta_next()` launched the next layer at once, and only
`frag_done()` waited, after the last one.

## Observation

Pages still allocated in the global free list after each frame:

| Build | K1 | K3 |
|---|---|---|
| T: trace only | 24, 38, 60, 82 | 24, 38, 60, 82 |
| A: wait for the event after each layer | **0, 0, 0, 0** | **0, 0, 0, 0** |
| B: write `0x0388`, `0x0298`, `0x01C8` again per layer | 24, 38, 60, 82 | 24, 38, 60, 86 |
| C: A and B | 0, 0, 0, 0 | 0, 0, 0, 0 |

- The PM returns pages after **every** layer, also with `0x03E0` = 0. After layer 0 the count goes
  from 1680 to 54 on the K1 while the wait runs.
- The wait after a non-last layer is short: about 0.9 ms on the K1 and 0.2 to 0.4 ms on the K3.

## Conclusion

Launching a layer while the PM still returns the pages of the previous one makes it lose pages.
`frag_rta_next()` now waits (`pm_3d_mem_free_wait()`, shared with `frag_done()`).

This is also the cause of E067: with the wait, and with `pm_3d_timeout()` disabled, `bigpb-layers`
passes at 4M on the K1 (4 frames) with 0 pages left, and the event is never missed. The sequence
of E067 stays as the specified reaction to a missing event.

Check with the code in `src/`:

| Test | K1 | K3 |
|---|---|---|
| `bigpb-layers` 4M | 12 frames pass, 0 pages left | 40 frames pass; the last 13 (all the trace buffer keeps) have 0 pages left |
| `testGpuFwVulkan all` | 49 pass, 0 fail, 2 skip, 0 resets | the same, 2 runs |
| `rta -f 12` | pass | pass |

## Open

- Layered **partial** renders use the same loop and now wait too, but no test here takes one.
  See E069.
- `bigpb` at 5M triangles on the K1 (one layer) was not run again; see E067. Done in E069.

**Clean-room note.** The order comes from `docsClean`; the observations are our own firmware's trace.
