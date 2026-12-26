<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E093: recovery from errors of the parameter manager

2026-12-26. BXE-2-32 (SpacemiT K1, Banana Pi BPI-F3), our firmware v1.2, Linux `7.4.0-00022-gc83ecaf35c99` with `patchs/patchs-linux`, Mesa `f725b21c8d5` with
all of the patches (`--exp all`).

## Question

When the parameter manager (PM) didn't answer, the firmware wrote a line to the trace and went on. The job hung, and the lockup check reset the GPU later. The answer to Q57 says which errors must
reset it at once. Does that work?

## What changed

- `pm_poll()` waits for a register of the PM for at most 78125 ticks of `CR_TIMER` (65 ms at 307.2 MHz, 24 ms at 819.2 MHz), and twice as long for `PM_3D_MEM_FREE`. A page fault ends the wait early.
- If the value doesn't come, nothing else is started, and `pm_error_recover()` resets the GPU. Each data master that runs is reported as innocent (reason 2), as in the reference.
- A page fault of the PM (requester `0x30`) is blamed on a context only if one data master runs. If more run, all are innocent.
- After a reset, the events that came with the lost jobs are not handled.
- The host's log of recoveries has the register, the mask and the last value.

One item of the answer isn't needed: the reference also resets if a flush of the firmware's own cache fails. Our firmware uses the memory of the host without a cache.

## Result

The build knob `EXP_PM_ERR` causes an error only in the renders of 96x80, so other renders are not touched.

| Error | Alone | Next to `multiframe` | Reported reason |
|---|---|---|---|
| 1: a poll for a value that never comes | 3 of 3 end with `VK_ERROR_DEVICE_LOST`, after 0.24 s for the whole test | the error 5 of 5 times, the neighbour 6 of 6 passes | 2 (innocent) for the geometry and for its fragment |
| 2: an MLIST address that isn't mapped | 3 of 3, after 0.18 to 0.20 s | the same | 1 (guilty) for the geometry, with the fault address; 2 for its fragment |

After each error, a normal render (`pre-ta`) passes, and `stress` passes at the end. The free lists are rebuilt each time.

In the trace of the first error, the reset starts 0.2 ms after the limit of the poll, and the free lists are ready 1.6 ms later.

## Tests

@@T093@@

## Not tested

- The BXM-4-64: the firmware builds, but did not run there.
- A page fault of the PM while more than one data master runs: it did not happen in these runs.
- A real error of the PM. None was ever seen; both were caused by the test.
