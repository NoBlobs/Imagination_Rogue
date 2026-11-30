<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E063 — `rec-parallel` reads zeros; MMU invalidation now waits for completion

**Question.** The test-tooling session reported a regression: `testGpuFwLinuxPvr -R mf.lfwt
rec-parallel` (4 replays of one recording in 4 processes) fails intermittently. One to
three processes read zeros where the recording has GPU output, always in BO 45 (`GPU VA
0x80000bc000`, 260 KiB, records 1127, 1153 and 1173). There is no job error and no timeout,
and one replay alone matches.

## Is it a regression? No

| Firmware | `rec-parallel` failures |
|---|---|
| Today's (`18c46294…`, FW 0002 fix) | 1/5, then 9/20 |
| Same, with the context cleanup back to a no-op (behaviour before FW 0002) | 5/20 |
| Yesterday's commit `0e12f10` (E051–E057) | 4/20 |

The failure is older than this week's changes. Yesterday's 3/3 passes were luck.

## Firmware hypotheses tested and ruled out

The trace (groups MAIN and BIF only, so the ring does not overflow) of a failing run shows:
- **all 16 compute jobs** (4 per process) kicked and finished, including the failing
  process's;
- each process's compute ran on **its own page catalogue**, always in the same BIF slot
  (the failing process: slot 7, PC `0x84eda000`).

A/B builds, 25 runs each:

| Build | Failures |
|---|---|
| Wait for `CR_BIF_CTRL_INVAL` to complete (below) | 11/30 |
| Full SLC flush and invalidate after every task | 7/25 |
| Reprogram `CAT_BASE` and invalidate the MMU at every activation | 10/25 |
| `--serialize` (the tool waits for each submission) | 11/25 |

None changes the rate. With Mesa, 4 `testGpuFwVulkan` processes running the same kind of work
(`multiframe pre-cdm xfer sync`, 25 repeats each) pass **400/400**.

**Conclusion:** the GPU runs the work in the right address space, and the firmware's
caching and ordering do not affect the failure. The likely cause is outside the
firmware: the kernel (for example CPU cache coherency of mapped BOs on this non-coherent
RISC-V SoC, or the VM handling with many VMs at once; one replay holds 8, four replays 32)
or the replay itself. It was reported back to the test-tooling team.

## Fix kept: wait for the MMU invalidation (`src/mmu.c`, `src/kick.c`)

The spec writes `BCAST[ROGUE_CR_BIF_CTRL_INVAL]` and polls the bits back to 0
(`kick-geometry-ta.md`, `partial-render-spm.md`). The firmware did that only in
`pm_mmu_inval()`. The `MMUCACHE` command, a new page catalogue in a BIF slot, and the
post-HWR rebuild wrote the register without waiting, so a kick could start on stale
translations.

The new `bif_inval()` writes broadcast, polls, and traces `DBG_2 0xE0630001` on timeout.
It is used in all three places. It does not change `rec-parallel`, but it is what the
spec requires.

The build has no warnings. Firmware `0d85683b…`.
