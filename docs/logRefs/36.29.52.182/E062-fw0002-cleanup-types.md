<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E062 — FW 0002: KCCB CLEANUP types numbered from 1; FW 0003 is the kernel's

**Question.** Two reports from `verificar/docs/firmware-bugs/`:
- **0002:** the firmware numbers `rogue_fwif_cleanup_type` from 1, the kernel from 0;
- **0003:** `rt-limits` freezes the board, probably at `UINT32_MAX` HWRT layers.

## FW 0002

**Confirmed.** The public `enum rogue_fwif_cleanup_type` has no explicit values
(`FWCOMMONCONTEXT` 0, `HWRTDATA` 1, `FREELIST` 2, `ZSBUFFER` 3). `src/include/fwif.h`
started at 1, so every cleanup was taken for the type that follows it:

| Kernel sends | Firmware took it as | Effect |
|---|---|---|
| 0, context | no case | answered "done" and **kept the context in the scheduler table**: its freed client CCB kept being visited |
| 1, HWRT data | context | looked up as a context; the HWRT busy check never ran |
| 2, free list | HWRT data | the busy check ran with the wrong type. It also reached the E061 `pm_resource_freed()`, which is why the E061 fix worked |

The other enums of `fwif.h` (power state, power request, forced idle) match the kernel.

### Fix

- **The enum** starts at 0 (`src/include/fwif.h`).
- **Context cleanup** (`sched_cleanup()`). It still answers busy while a task runs or
  commands are queued (`hardware-recovery.md` "Cleanup"). But the mainline host does
  not retry a context cleanup: `pvr_queue_destroy()` ignores the result and frees the
  memory. The firmware therefore stops using the context at once:
  - a context with only queued commands is removed from the table now (answer: busy);
  - a running one is marked `freed`. It is no longer scheduled, and its entry is
    released when its task ends, without touching its memory (`sched_dm_done()`);
  - pending context-switch yields are cancelled.

  This is an assumption for the mainline host.

The build has no warnings; `check-trace-args` and `fw-preflight` pass. Firmware
`18c46294…`.

### Results (board, `linuxfwtest -R mf.lfwt`)

The recording was made on the clean-room firmware (`verificar` `steps-plan.md` 0.3).

| Test | Result |
|---|---|
| `fd-close` | PASS (69 checks, 30 fds) |
| `null-cdm` | PASS |
| `null-destroy` | PASS: 8 jobs queued, then the context and the fd destroyed. It used to fail through FW 0001 |
| `ctx-faulty` | PASS |
| `rec-close` | PASS: fd closed at 284 of 568, then 0/1648 pages bad |
| `rec-destroy` | PASS: contexts destroyed at 284 of 568, then 0/1648 pages bad |
| `rec-sweep` | PASS: 34 interruptions, 0/1648 pages bad |
| `null-tq` (FW 0001 check) | PASS |
| `testGpuFwVulkan -k all` / `stress` | 48 pass / 2 skip, 20/20 |

No `Job timeout` and no kernel warning. The 13 context resets come from the tests' own
faulting jobs.

## FW 0003

Not a firmware bug. The report itself points to the kernel: `CREATE_HWRT_DATASET` does not
bound `layers`, so `layers = UINT32_MAX` asks the kernel for 2 × 16 GiB.
- Creating and destroying a dataset involves the firmware only through the (now correctly
  numbered) HWRT cleanup.
- The firmware's loops over `rta_max_rts` run only at a kick, over arrays the kernel sizes
  from the same value.

The freezing case was not run: only a power cycle brings the board back. The fix belongs
in the kernel (a bound on `layers`, for example the 2048 layers of the RTC bitmap).
