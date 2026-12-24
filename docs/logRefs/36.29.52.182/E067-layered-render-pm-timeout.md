<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E067 — The layered render that never returns all its pages

**Question.** `bigpb-layers` fails at 4M triangles with current Mesa (19456 wrong pixels, frame 1,
layer 0, no reset). E066 left open why its frame 0 render never raises `PM_3D_MEM_FREE`. Are the
two related?

## Set-up

2026-12-23, BPI-F3 8 GB, Linux `7.4.0-00022-gc83ecaf35c99`, Mesa `f725b21` with the local patches,
firmware built from `84a24f8`, `init_fw_trace_mask=0x80007ffe`. The change below was built in a
scratch copy (clean `build/`), next to a control build of the unchanged source.

## Observation

Unchanged firmware, global free list at its maximum of 65536 pages:

| Moment | Allocated pages | MMU pages |
|---|---|---|
| Frame 0, geometry stored | 65204 | 124 |
| Frame 0, render finished (`0xE0410D01`: no `PM_3D_MEM_FREE` in 20 ms) | **86** | **124** |
| Frame 1, geometry | out of memory, then a partial render | |

Frame 0 fits with 208 pages to spare. Frame 1 needs the same, but 210 were never returned, so it
runs out and takes a partial render, which loses pixels. `bigpb` (one layer) returns everything (0 / 0).

With the "PM 3D timeout" sequence of `docsClean/BXE-2-32/observed-sequences.md` run when the wait
in `frag_done()` ends without the event (final renders only):

| Test | Unchanged | With the sequence |
|---|---|---|
| `bigpb-layers` 4M, Mesa `f725b21` | FAIL, 1 partial render | PASS 3/3 (one of them in `all`), 0 partial renders |
| `testGpuFwVulkan all` | 46 pass, 1 fail (`bigpb-layers`), 2 skip; stopped by a 75 s limit with 2 tests left | **49 pass, 0 fail, 2 skip**, 0 resets |

The event then came in every such render (trace `0xE07808E8`: bit 19 = seen, `0x8E8` = 2280 us of
polling).

## Conclusion

The failure is in our firmware: the sequence was specified but not implemented (`docs/steps.md`,
"The PM 3D timeout sequence"). The Mesa commit `5461852c06a` only uses a few more pages, enough to
cross the limit.

The sequence is now `pm_3d_timeout()` in `src/frag.c`, called by `frag_done()` when a final render
ends without the event. Partial renders and stored 3D contexts do not run it: they need their
pages later (a stored context never reaches `frag_done()`).

Final check with the code in `src/` (clean builds, one directory per GPU, same day):

| Board | `testGpuFwVulkan all` | Others |
|---|---|---|
| K1 (BXE-2-32) | 49 pass, 0 fail, 2 skip, 0 resets | `bigpb-layers` 4M: 3 more runs pass, 0 partial renders |
| K3 (BXM-4-64) | 49 pass, 0 fail, 2 skip, 0 resets (2 runs) | `bigpb-layers` 5M passes |

## Open

- **Solved in [E068](E068-layered-render-page-leak.md).** Layered renders still lost about 24 pages per
  frame, on both GPUs, and on the K1 `bigpb-layers -f 12` at 4M triangles failed at frame 9. The next
  layer was launched before the PM had returned the pages of the previous one. That is also why the
  event was missed here: with E068 it always comes, and the sequence above is only a safety net.
- `bigpb` at 5M triangles still fails after a partial render (all pixels zero, no reset).

**Clean-room note.** The sequence comes from `docsClean`; the observations are our own firmware's trace.
