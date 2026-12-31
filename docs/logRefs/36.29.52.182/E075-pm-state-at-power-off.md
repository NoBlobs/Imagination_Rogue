<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E075 — A render survives a power-off after its geometry (Q47)

**Question.** Is the failure of [E071](E071-power-off-after-geometry.md) solved if the firmware saves the state of the
parameter manager when the host powers the GPU off, as the answer to Q47 says?

## Set-up

2026-12-25, K1 (BXE-2-32), Linux 7.4. The kernel that was installed does **not** have the workaround
`patches-bug-fix/06-power-between-geometry-and-fragment`, so the GPU is really powered off. The test is `rec-gap` of
`testGpuFwLinuxPvr`, with a recording of `testGpuFwVulkan multiframe`: it submits each geometry alone, waits 150 ms,
and then submits the fragment.

`pm_power_off_save()` in `src/pm.c` runs at `POW_OFF_REQ`, before the units are stopped. For each context of the
parameter manager that is loaded and was changed, the oldest first, it saves the stack pointers and the catalogue bases
in the HWRTData, stores the free lists, and marks the context empty. The next kick then loads everything again.

**One difference from the specification.** The bases go to the `*_last_cat_base` fields, not to `*_cat_base`. Our loader
reads the former, and the first kick of a render must find the zeros that the host wrote.

## Observation

| Test | Before | After |
|---|---|---|
| `rec-gap`, GPU off in 8 of 8 pauses | FAIL: 256 of 512 pages wrong, page fault at address 0 | pass: 0 of 512 wrong |
| `rec-pm`, 16 suspends before submissions | pass | pass |
| `rec-gap` with the kernel workaround, GPU off in 0 pauses | – | pass |

## Conclusion

Fixed on the BXE-2-32, in the firmware alone. The workaround in the kernel is not needed there any more. It stays, because
the BXM-4-64 was not tested, and an older firmware needs it.

## Open

- **Not run on the K3.** Until `rec-gap` passes there without patch 06, the patch stays.
- A render that ran out of memory, or a layered one, with a power-off in the middle was not tested.

**Clean-room note.** Only our own firmware was run for this record.
