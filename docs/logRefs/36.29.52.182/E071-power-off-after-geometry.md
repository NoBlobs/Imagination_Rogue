<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E071 — The fragment fails if the GPU powered off after its geometry

**Question.** Does a render survive a power-off between its geometry and its fragment? The host can
do this when the fragment still waits for a fence.

## Set-up

2026-12-23, K1 (BXE-2-32) and K3 (BXM-4-64), Linux 7.4, Mesa `f725b21` with the local patches. No
existing test takes this path, because Mesa submits both jobs together. An `LD_PRELOAD` shim splits
each `SUBMIT_JOBS`, submits the geometry alone and sleeps 150 ms, with `autosuspend_delay_ms` at 20.
Tests: `multiframe` ×3 and `bigpb` at 200k triangles ×2. Three builds of this firmware:

- **A:** no change;
- **B:** `bvnc_pow_off()` of the BXE-2-32 flushes the whole SLC, the "final cache operations" of
  `power-management.md`. The BXM-4-64 already did it;
- **C** (current source): B, and `pm_select()` writes the select bits of both PM contexts instead of
  keeping context 0's bits as it found them.

## Observation

| Build | K1 | K3 |
|---|---|---|
| A | all fail: page fault at address 0 | all fail: page fault at address 0 |
| B | all fail: page fault at address 0 | all fail: page fault at address 0 |
| C | all fail: page fault at address 0 | all fail: `multiframe` hangs until the 30 s deadline, `bigpb` page fault |

Every failure is one reset, reported as guilty. Without the power-off (delay 10000) the split passes
with the three builds on both GPUs.

With C and the jobs submitted together, `testGpuFwVulkan all` gives 49 pass, 0 fail, 2 skip on both
GPUs, and `rec-pm` ×3 (power-off before every submission), `pm-idle`, `leaks` and `stress` ×3 pass,
all with 0 resets.

## Conclusion

**Not fixed.** Some state of the geometry is lost with the power, and neither change is enough. The
specification does not say what must survive. Asked in Q47.

## Open

- The answer to Q47.
- C is not shown to help by itself: on the K3 it only changes how `multiframe` fails.

**Clean-room note.** Only our own firmware was run for this record.
