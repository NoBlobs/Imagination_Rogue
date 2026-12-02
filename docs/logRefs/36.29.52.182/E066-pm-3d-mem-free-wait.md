<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E066 — How long to wait for `PM_3D_MEM_FREE`

**Question.** At the end of a render or a partial render, `frag_done()` waits for
`PM_3D_MEM_FREE` (`EVENT_STATUS` bit 8): the PM has returned the render's pages to the
free list. Geometry may only load the same free list after it ([kick-compute-and-3d]:
"the next geometry kick came only after `PM_3D_MEM_FREE` had been seen").
`EXP_MEM_FREE_US` (an experiment knob) bounds the wait. With 3 ms the firmware gave up before a partial render
at the free list maximum had returned its pages (trace `0xE0410D01`), and geometry
restarted while the PM was still writing the same free list. 50 ms fixed that, but how
long is the wait really, and what is the smallest safe bound?

## Method

A build with one temporary trace at the end of `frag_done()` (removed afterwards): the
poll count in µs, whether the event came, whether it was already seen at the interrupt,
whether it was a partial render, and `0x0388`. The poll steps 10 µs per `udelay(10)`, so
the count is the bound the firmware applies, slightly below wall time.

BPI-F3 16 GB, kernel `7.4.0-rc4-simpledrm-00016-gb41e95f868af`, Mesa upstream with the
three local patches, runtime-PM autosuspend 10 s, `EXP_MEM_FREE_US` = 50000:

1. `testGpuFwVulkan` 0.3, every test of `all`, one at a time, the trace read after each;
2. `bigpb` and `bigpb-layers`, 8 more runs each.

These two firmware builds turned out to link objects of the BXM-4-64 build: `build/obj/`
is shared by both BVNCs, and an incremental BXE build after a BXM one relinks the
BXM objects that did not change. The measurement was repeated with a clean BXE build
(`bigpb` and `bigpb-layers`, 4 runs each, the bound already at 20 ms); it gave the same
waits, and the table includes those runs.

## Results

| Case | Renders | Wait (µs) |
|---|---|---|
| Event already seen at the interrupt (small renders, all other tests) | most | 0 |
| Polled, small renders (`pre-ta`, `stress`, `soak`, `sizes`, `vertex`) | 37 | ≤ 60 |
| `bigpb` final render (4M triangles) | 26 | 2490–2600 |
| `bigpb-layers` partial render, free list at its maximum | 13 | 8480–8990 |
| `bigpb-layers` frame 0 render (layered) | 13 | **never** (timeout every run) |

`0x0388` read 1 in every case, including the timeouts.

So:
- the specification's 0.4–2.5 ms matches the non-partial renders;
- the longest wait is the partial render at the free list maximum, **about 9 ms**, and it
  is stable across runs (spread under 6 %);
- one render waits for an event that never comes. It costs the whole bound on every run:
  50 ms with the old value.

## Decision

**20000 µs** (20 ms): about twice the longest wait seen. A partial render
at the free list maximum is the largest page return the BXE can do, since the free list
cannot grow past its maximum. The never-arriving case costs 20 ms instead of 50 ms per
render.

The value is no longer an experiment: the knob became the constant
`PM_3D_MEM_FREE_TIMEOUT_US` in `src/frag.c`, whose comment carries this reasoning.

## Open

- Why the frame 0 render of `bigpb-layers` never raises `PM_3D_MEM_FREE`. It is a
  layered render (grid on layer 0, clears on layers 1–3); `0x0388` is 1. The plain `rta`
  test (6 layers) sees the event at the interrupt every time, so layering alone is not
  the cause.
- The freeze of `bigpb-layers` with the 50 ms autosuspend (a partial render right after
  a power-on) does not depend on this value.

[kick-compute-and-3d]: ../../../docsClean/BXE-2-32/kick-compute-and-3d.md
