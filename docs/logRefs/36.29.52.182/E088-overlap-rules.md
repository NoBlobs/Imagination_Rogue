<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E088: jobs that ask to run alone

2026-12-25. BXE-2-32, Mesa `f725b21c8d5` with all of the patches. Firmware before: sha256 `12e83f0e659013db…`; after:
`9d27b85e2fc5891f…`.

## Question

Mesa marks some jobs that must not run at the same time as others, and the kernel hands the flags to the firmware:

| Job | Flag | What it asks |
|---|---|---|
| a dispatch whose shader has a workgroup barrier | `ROGUE_COMPUTE_FLAG_PREVENT_ALL_OVERLAP` | no other data master runs meanwhile |
| a render with many varyings | `ROGUE_FRAG_FLAGS_PREVENT_CDM_OVERLAP` | no compute runs meanwhile |

The firmware for the BXE-2-32 ignored both. Does that show?

## Test

The new test `alone` of testGpuFwVulkan. The fragment shaders of a render count in a buffer. A dispatch that is submitted next to it, with
no dependency, reads the counter when it starts and when it ends. If it changed, both ran at once.

| Dispatch | Firmware before | Firmware after |
|---|---|---|
| without a barrier (may overlap) | overlaps | 18 of 18 overlap |
| with a barrier (must be alone) | **65536 fragments were drawn during the dispatch: fail** | 18 of 18 run alone |

The dispatch between 8 renders starts after the first one, and does not wait for all of them.

No wrong result was ever seen because of the overlap, only that the request was not followed.

## Change

`overlap_admit()` in `src/sched.c`, for both GPUs, before each job starts:

- It keeps the job queued while one that runs excludes it. This works in both directions, and `DISABLE_DM_OVERLAP` of the host is
  followed too.
- A job that waits to be alone holds back the jobs of the same or of a lower priority that would make it wait longer. Without this,
  a busy GPU could hold it back for ever.
- A geometry that waits for memory does not count: the render that gives its pages back must be able to run.

The firmware for the BXM-4-64 had its own test, with two mistakes: it read the wrong bit for `PREVENT_ALL_OVERLAP`, and it let other jobs
start while such a dispatch was running. It uses the common one now.

## The suites

With this firmware, `testGpuFwVulkan` passes 89 of 89 tests. All of the suites were then run with preemption of the fragments too, and pass
([E090](E090-fragment-preemption-suites.md)). `alone` and `overlap` pass with and without it.

A small render takes 1.96 ms instead of 1.92 ms (`bench-throughput`). Dispatches and copies change by 1 % or less.

**Not tested:** the BXM-4-64, and `DISABLE_DM_OVERLAP`, which the kernel never sets.
