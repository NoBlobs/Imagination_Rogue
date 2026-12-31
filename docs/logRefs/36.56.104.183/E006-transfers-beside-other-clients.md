<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E006 — Transfers that fail when other clients use the GPU

**Question.** On the K3, transfers (TQ_3D) that pass alone fail while other processes use the GPU. Why? Two different
problems were found: one is solved, the other has a change that did not run on the board yet.

## Set-up

2026-12-24, K3 (BXM-4-64), Linux 7.4, FWIF 1.2. The clients are recordings of `testGpuFwLinuxPvr` that are replayed in several
processes at the same time, and tests of `testGpuFwVulkan` in a loop beside another one. Only our own firmware was run.

## A. Wrong texels beside a multisampled render (solved)

`xfer` in a loop, with a neighbour that renders with 4 samples (`msaa`):

| Firmware | pass | fail |
|---|---|---|
| Before | 0 | 192 |
| Before, with the previous Mesa | 0 | 183 |
| Control: the experimental build without a change | 0 | 165 |
| Also writes `0x0FA8 = 0x88` | 0 | 162 |
| Also writes `0x0FA0 = 0x88`, first run | 84 | 1 |
| Also writes `0x0FA0 = 0x88`, second run | 377 | 1 |
| **Final, `0x0FA0 = 0x88` for transfers with one sample** | **144** | **0** |

- The copy reads the texel of the next row. Beside eight other tests, and alone, nothing fails.
- A render writes the positions of its samples to `0x0FA0`. The transfer did not write the register, so it sampled at the
  positions of the last render, from any process. The unit initialisation leaves `0x88` there, the centre.
- The two failures of the first versions had no reset in the kernel log. They are not explained.
- `sizes` beside `msaa`, which also failed, gives 6 pass, 0 fail with the final firmware.
- With the final firmware, `testGpuFwVulkan all` gives 61 pass, 0 fail.
- `docsClean` does not list this write for transfers. The BXE-2-32 has the same code and the same initial value, but the change
  was only compiled for it.

## B. A transfer hangs when the page catalogue slots are reused (changed, not tested)

Eight replays of `multiframe`: a transfer hangs for 30 s, the GPU is reset, and another process loses the output
of a transfer that had finished. The firmware of the commits `1883554` and `1b75b87` does the same, so it is not new.

One failure was captured with the trace of the firmware, with eight processes. Two of them failed: one transfer hung, and
another process lost the output of a transfer. A page catalogue was put in a slot 32 times:

| The slot was last used | Changes | Processes that got it |
|---|---|---|
| by the job right before | 3 | only the two that failed; the last change is the job that hung |
| earlier, or never | 29 | all eight, and no failure right after |

If the job uses translations of the last owner, both symptoms follow: it hangs, or it writes into the memory of another process.

The GPU has 7 slots, and 8 clients do not fit. With only 2 slots, almost every change is of the first kind. Four replays of
`xfer`:

| Slots for contexts | Replays | Wrong | Resets |
|---|---|---|---|
| 7 | 232 | 0 | 0 |
| 2 | 8 | 3 | 1 |

What does not solve it:

| Change | Slots | Replays | Wrong | Resets |
|---|---|---|---|---|
| None | 7 | 24 | 6 | 1 |
| No slot change while another job runs | 7 | 40 | 8 | 1 |
| The order of `data-masters.md`: `0x12A0 = 0x1C`, poll, then the base | 7 | 80 | 11 | 1 |
| The same | 2 | 4 | 1 | 1 |

The rows with 7 slots are eight replays of `multiframe`, the last one is four of `xfer`.

Three more candidates, with 2 slots, have no result: the order of `data-masters.md` with no other job running, a flush of the
caches of all data masters, and no data master pointing to the slot while it changes. The kernel of the K3 panicked during this
series (`Fatal exception in interrupt`). The rest of the message was lost, so neither the build nor the cause is known.

### The change

Our firmware took the slots in turn, so it could take the one that was just used. `data-masters.md` asks for the least recently
used one. `src/kick.c` now does that, and also avoids the slots that a data master still selects in `0x1240`. The functions were
run on a PC with random jobs of 1 to 40 contexts, 200000 steps each: no change was in a slot of a running job or in one that is
still selected. **Not run on a board yet.**

### The kernel panic

A write through old translations can also reach pages that went back to the kernel. Reading the driver for this showed a bug of
its own: `pvr_mmu_flush_exec()` returns at once when another thread has just taken the flush flags, so the pages are freed before
the flush. With the real function in a model with 8 threads, 233 of 12000 unmaps returned too early, and none with the fix
([`07-mmu-flush-race`](../../../patches/patches-linux/patches-bug-fix/07-mmu-flush-race/README.md)). Neither is proven to be the
cause of the panic.

## Conclusion

A is a missing register write and is fixed in `src/kick.c`. For B, the reuse of the slot that was just used is the likely
trigger: it is one trace, but it fits the failures with 2 slots. The change avoids it. Why the sequence of the specification does
not make it safe is asked in Q51.

## Open

- B on the board: with the change, 2 slots and 7 slots must give no wrong replay and no reset.
- The three candidates without a result. They are only needed if the change is not enough.
- The kernel panic. The console must be recorded in the next tests.
- `xfer-msaa` and `xfer-crowd`, new tests of `testGpuFwVulkan` for A and B, only ran on an Intel GPU.

**Clean-room note.** Only our own firmware was run for this record.
