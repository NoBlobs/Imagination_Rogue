<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E074 — A hang without a page fault is found in 0.1 s (Q45)

**Question.** Does the progress check of `docsClean/BXE-2-32/hardware-recovery.md` find hangs long before the
deadline, without stopping work that is only slow?

## Set-up

2026-12-25, K1 (BXE-2-32), Linux 7.4, tests over the serial console. **Before** is the firmware of `7496ce6`; **after**
adds this change and those of E075 and E076.

`progress_check()` in `src/hwr.c` samples each running data master every 31250 ticks of `CR_TIMER`: the registers
of the specification, the USC slots it occupies, and the state of each of those slots, read 4 times in a row. A
kick starts with a budget of 4 checks (16 for compute), a check with progress sets it to 3 (15), and one without
takes 1 away. At 0 it is a lockup, unless another data master was moving: then it gets one more check.

The reset reasons are now those of the specification: 1 or 2 for a lockup, 3 or 4 for the deadline. If several data
masters were running at a lockup, all are reported as innocent.

## Observation

| Test of `testGpuFwLinuxPvr` | Before | After |
|---|---|---|
| `null-tq`: an all-zero transfer, which hangs | ends after 30001.8 ms, reason 3 | ends after 105.8 ms, reason 1 |
| `queue-deep`: 24 jobs behind such a transfer | not run | all end after 0.1 s |
| `hwr-storm`: 100 guilty jobs in a row, 3 pairs at once | not run | pass |
| `null-cdm`, `null-destroy`, `hwr-pm`, `deps`, `hwr-recon`, `null-threads` | not run | pass |
| `ctx-lost`: which contexts are lost, and which is guilty | needs UAPI 1.2 | pass |

The four checks of the hang take 104 ms at 307.2 MHz, so 105.8 ms is the expected time.

No false alarm in these tests (the CTS later found one, fixed in [E084](E084-progress-false-alarm.md)): `testGpuFwVulkan -k all` gives the same result before and after, 56 pass, 2 fail, 4 skip, and
`testGpuFwLinuxPvr all` 23 pass, 0 fail, 18 skip. The two failures (`partial-render` and `pb-contexts`) are the same
with both firmwares, see "Open".

`hwr-matrix` runs a guilty job of each type beside an innocent replay. It takes 4 s instead of 64 s. With both firmwares it loses
the innocent render when the guilty job is a transfer. The geometry of that render was finished and its fragment was waiting, and the
free lists are rebuilt after the reset, so the specification discards the fragment (Q42). This is the known result of E070.

## Conclusion

The check works on the BXE-2-32, and is on by default there (`BVNC_PROGRESS_CHECK` in `bvnc.h`). It is off on the
BXM-4-64, whose specification describes another check.

## Open

- **Not run on the K3.**
- `partial-render` and `pb-contexts` lose the image of renders that run out of parameter memory. The Mesa on the board
  was built before `patches-vk1.4/28-partial-render`, which fixes that (E073).
- A compute job in which nothing moves (0.4 s in the specification) was not tested.
- `hwr-matrix`: the fragment that is discarded signals its fence without an error, and its context is not reported as innocent.

**Clean-room note.** Only our own firmware was run for this record.
