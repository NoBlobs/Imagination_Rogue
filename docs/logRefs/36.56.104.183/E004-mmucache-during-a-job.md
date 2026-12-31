<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E004 — A page fault at address 0 when `MMUCACHE` arrives during a job

**Question.** The test of sparse images fails sometimes on the K3 with a page fault at address 0 in a fragment job, and
not on the K1. Why?

## Set-up

2026-12-24, K3 (BXM-4-64) and K1 (BXE-2-32), Linux 7.4, the firmware with timestamps (E072 of the BXE-2-32), Mesa
`f725b21` with the local patches, `ONLY=sparse-image` of `patches/mesa-patches/patches-vk1.4/test/vk1.4-options`. Each run is
a new process. The trace is with `init_fw_trace_mask=0x80007ffe`.

## Observation

| Test | K1 | K3 |
|---|---|---|
| The three sparse tests, 12 runs | 0 failures | 1 failure |
| The same with Mesa from before `23-*` to `29-*` | 0 failures in 16 runs | 1 failure in 25 runs |
| Images that are not sparse: 204 copies in a submission, 300 submissions | 0 failures in 5 runs | 0 failures in 6 runs |

- Every failure with a known step (6) is in the same image: 256×256, 6 layers, 9 levels, which has the most copies in
  a submission. In the one with a trace, it is the copy after the memory of the blocks was bound again.
- The trace of that failure, with the time in ticks of the trace:

```
[19258] : KCCB Slot 106: Return value 1
[19282] : KCCB Slot 107: Cmd=0x2abc0066, OSid=0         (MMUCACHE)
[19326] : KCCB Slot 107: Return value 1
[19363] : BIF0 page fault detected (Core 0 MMU Status: 0x0000000000001041 Req Status: 0x0013260000000000)
[19422] : DM3 ready for HWR
```

- A transfer runs on DM 3 at that time: the host adds the 102 jobs of the submission one at a time, and changes its page
  tables between two of them. The fault comes 37 ticks after the command ends.
- The poll of the invalidation succeeds. The host sees one context reset, and the hardware recovery works.

## Conclusion

The likely cause is the invalidation of the MMU caches while a job runs. It is one trace, so this is not proven. The
firmware does the sequence of `docsClean/BXM-4-64/kernel-ccb.md` for `MMUCACHE`, which does not say what to do with the
jobs that run. Mesa and the sparse images only make it more frequent: any application that maps memory during a job
sends the same command.

## Open

- Whether the command has to wait for the running jobs, or stop their requests: asked in Q48. Waiting without a limit is not
  possible, because the host resets the GPU if the command takes more than 1 s.
- Why the BXE-2-32 does not fail.
