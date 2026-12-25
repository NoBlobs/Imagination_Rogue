<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E076 — Slot changes, `MMUCACHE` and sample positions as specified (Q48, Q51, Q52)

**Question.** Does the firmware still pass everything on the BXE-2-32 with the sequences of the answers to Q48, Q51 and Q52?
None of the three bugs was ever seen on this GPU, so this record can only show that nothing broke.

## Set-up

2026-12-25, K1 (BXE-2-32), Linux 7.4. The changes:

- **Q51, `src/kick.c`:** before a slot gets another page catalogue, `BCAST[0x12A0] = 0x0C` and the pulse on `0x1348`, and
  only then the new base. A slot is reused without that only if the base read back from its register is the right one.
  The slot that was released longest ago is taken. If all are in use, the kick waits.
- **Q48, `src/mmu.c`, `seq.c`:** `KCCB_CMD_MMUCACHE` uses the same function, `mmu_inval_seq()`, with the bits of the
  command, and reports a poll that fails. It does not wait for the running jobs on this GPU, as before.
- **Q52, `src/frag.c`, `src/kick.c`:** a render writes only `0x0FA8`, with the normal or the flipped value according to the
  flag of the command. A transfer writes it only with several samples. Nothing writes `0x0FA0` after the initialisation.

## Observation

| Test | Before | After |
|---|---|---|
| `ctx-table`: 80 contexts in 10 address spaces, 7 slots | pass | pass |
| `xfer-msaa`: copies beside 34 runs of `msaa` | pass | pass |
| `msaa`, `overlap`, `contexts` (10 devices), `prio-mix`, `churn`, `stress` | pass | pass |
| `testGpuFwVulkan -k all` | 56 pass, 2 fail, 4 skip | 56 pass, 2 fail, 4 skip |
| `testGpuFwLinuxPvr all` | 23 pass, 18 skip | 23 pass, 18 skip |

The two failures are the same before and after (see [E074](E074-progress-check.md)).

Replays of a recording of `multiframe` (512 pages compared), only with the new firmware:

| Test | Result |
|---|---|
| `rec-vmchurn`: a map and unmap, so an `MMUCACHE`, before each submission | pass |
| `rec-scenario`: 20 random mixes of up to 3 processes, most with these maps and unmaps, some killed | pass |
| `rec-parallel` with 6 processes; `rec-replay`, `-serial`, `-low`, `-split`, `-merge`, `-shrink`, `-trace`, `-close`, `-kill`, `-destroy` | pass |

`rec-flood` skips the waits that the application had recorded, so jobs lose memory that was unmapped. It gives page faults with
both firmwares (25 in 5 replays with the installed kernel module), and the replay after them is right.

## Conclusion

No regression on the BXE-2-32.

## Open

**Everything that matters here is still to be tested on the K3**, where the bugs are:

- **Q51:** the transfers that hang with more than 7 contexts ([E006](../36.56.104.183/E006-transfers-beside-other-clients.md)).
- **Q48:** the answer says that the firmware does not wait for the running jobs. `drain_tasks()` still waits on the BXM-4-64,
  and may only be removed when `EXP="-DBVNC_MMU_INVAL_WAIT_US=0"` passes there without a page fault
  ([E004](../36.56.104.183/E004-mmucache-during-a-job.md)). The slot change may have been the real cause of that fault.
- **Q52:** the neighbouring texels read by a copy after a multisampled render.

**Clean-room note.** Only our own firmware was run for this record.
