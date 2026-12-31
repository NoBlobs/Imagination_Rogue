<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E070 — Faults and hangs of each data master, as the application sees them

**Question.** Does every GPU failure reach the host with the right context, data master and address?
Does other work survive?

## Set-up

2026-12-23, K1 (BXE-2-32), firmware of E071 (build C). Kernel 7.4 with and without
`patches-vk1.4/01-context-state`, which marks lost contexts. `testGpuFwVulkan` group `hwr`, with the
context state read by an `LD_PRELOAD` shim, and the `hwr` tests of `testGpuFwLinuxPvr`.

`hwr-fault` and `hwr-3d-fault` used an index that wrapped to a mapped address, so they never
faulted. A local copy uses `0x10000000`.

## Observation

| Failure | Detected after | Reset reason | Context state |
|---|---|---|---|
| endless compute shader | 30 s | guilty overrunning | lost, guilty |
| endless fragment shader | 30 s | guilty overrunning | lost, guilty |
| invalid access in compute | at once | guilty lockup, right address | lost, guilty, page fault |
| invalid access in fragment | at once | guilty lockup, right address | lost, guilty, page fault |
| all-zero compute, geometry or fragment job | at once | guilty lockup, address 0 | – |
| all-zero transfer job | **30 s** | guilty overrunning | – |

- After each one, new devices render and compute correctly.
- The other data masters that run at the reset lose their job and are reported as innocent. The
  specification asks for this (`hardware-recovery.md`, answer to Q42, item 3). `hwr-matrix` therefore
  fails: its innocent replay loses a job.
- `null-threads` (4 threads, 25 all-zero compute jobs each on one context) never ends: it stops after
  91 to 99 resets, 9 times in 9, and also with build A of E071 (5 in 5). The GPU still works for the
  next process. It passes on the BXM-4-64.
- Without the kernel patch `hwr-pm`, `deps` and `ctx-faulty` pass (42 resets in `deps`). With it,
  the three fail because they expect a context to accept jobs after it lost one. The patch refuses
  them with `EIO` on purpose.

## Conclusion

Page faults are complete. A hang without a page fault is only found by the 30 s deadline: the
firmware has no check for lack of progress, and the BXE-2-32 specification does not describe one.
Asked in Q45.

## Open

- `null-threads`: whether the firmware, the kernel or the test loses the last jobs is not known.
- A page fault in a geometry shader and in a transfer job has no test.
- BXM-4-64: the endless shaders and the two page faults give the same result (E003 of that GPU).
