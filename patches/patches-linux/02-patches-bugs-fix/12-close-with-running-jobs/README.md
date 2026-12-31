# 12 – The memory of a closed file is unmapped while the GPU still uses it

**Files:** `pvr_context.c`, `pvr_queue.c`, `pvr_queue.h`, `pvr_cccb.c`, `pvr_cccb.h`, `pvr_rogue_fwif_shared.h`,
`pvr_rogue_fwif_shared_check.h`

## The bug

When a program closed the device, or was killed, the driver unmapped its memory at once, also if the GPU was still running
its jobs or had more of them in the queue. Each one faulted, and each fault is a GPU reset, which disturbs the other programs. A
program with several contexts lost its memory with the first one.

It got much more visible when `patches-mesa/05-patches-performance/14-submit-without-waiting` let programs have more than one submit
in the queue.

## The fix

- **The memory waits for the GPU.** All of the contexts of the file must be idle before anything is unmapped. A work item waits, so
  the program doesn't. Hung jobs are reset long before the limit of 60 seconds.
- **The jobs of a killed program are cancelled.** If a signal killed the process, the jobs that have not started become null commands,
  which the firmware completes at once. The newest go first, so that no job runs after one that it needs was cancelled. A program
  that exits on its own may count on its jobs, so they run.
- **The firmware says what has started**, in `rogue_fwif_cccb_ctl::started`. This was `read_offset2`, which no Rogue uses. With a
  firmware that doesn't say it, such as the one of the manufacturer, the job at the read offset is left alone, because it may be running.

A job that has already started is not stopped: that would need a GPU reset.

## Verification

K3 (BXM-4-64), 2026-12-29, `kill-busy` of testGpuFwVulkan and testGpuFwOpengl, which kills processes that have long compute jobs in
the queue:

| | Before | After |
|---|---|---|
| GPU resets | 361 | 0 |
| GPU busy after 20 processes are killed, firmware without `started` | – | 39.5 s |
| The same, firmware with `started` | – | 4.6 s |

With it, testGpuFwVulkan passes 67 of 67. See [E010](../../../../docs/logRefs/36.56.104.183/E010-display-and-desktops.md). **Not tested:** the K1, and the
firmware of the manufacturer.
