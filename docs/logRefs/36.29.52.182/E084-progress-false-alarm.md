<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E084: the progress check reset the GPU during valid work

2026-12-25. BXE-2-32, Linux `7.4.0-00022-gc83ecaf35c99` with `powervr` and the patches of this repository, Mesa `f725b21c8d5` with all
of the patches (`--exp all`).

## Question

Two cases of the CTS sample ([E082](E082-cts-sample.md)) end in a GPU reset, always:

- `synchronization.timeline_semaphore.device_host.write_image_fragment_read_image_compute_indirect.image_128x128_r32g32b32a32_sfloat`
- `synchronization2.signal_order.timeline_semaphore.write_image_fragment_read_copy_image.image_128x128_r32g32b32a32_sfloat`

Is the GPU stuck, or is the progress check of [E074](E074-progress-check.md) wrong?

## Experiment

1. Run both with a firmware without the check (`BVNC_PROGRESS_CHECK` 0).
2. Trace what the check reads: how often the state of a USC slot (`0x41D8 + 8*i`) differs from the previous read.

## Result

1. **Both pass without the check**, in about 12 s. The GPU was never stuck.
2. Nine slots were in use, and all of the other registers of the check stood still. The state of a slot differed in only about 50 of
   512 reads (10 %). The firmware read each slot four times per check. With a chance of 10 % per read, a check often sees no change,
   and the reset comes after four of these in a row.

So the long fragment job was making progress, but the check took too few samples to see it.

## Change

`src/hwr.c`: the check reads the slots in whole rounds, up to 32 (`USC_STATE_READS`), and stops after the round that shows a change. A
healthy job normally ends the loop after a few rounds. Only a GPU that stands still pays for all of them: about one tick of
`CR_TIMER` per read, so 300 ticks of the 31250 between two checks for nine slots.

Firmware sha256 `a7bdf6f299538e03c21ddbd99cfe7f6853cdf518e060b4acac40e206d470196b`:

| Test | Before | After |
|---|---|---|
| the two cases of the CTS, 3 times each | GPU reset | 6 of 6 pass |
| `testGpuFwLinuxPvr null-tq null-cdm` (real hangs) | found | found |
| `testGpuFwLinuxPvr hwr-storm queue-deep ctx-lost` | pass | pass |

## Open

- The check is still off on the BXM-4-64 (`BVNC_PROGRESS_CHECK` 0), where neither version has run.
- The chance of a false alarm is much lower, not zero: it depends on how often the state changes, which was only measured for this
  shader.
