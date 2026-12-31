# 07 – Pages are freed before the MMU flush of another thread ends

**Files:** `pvr_mmu.c`, `pvr_device.h`, `pvr_drv.c`

## The problem

The caches of the GPU's MMU are flushed in two steps: whoever changes the page tables sets flags in
`mmu_flush_cache_flags`, and `pvr_mmu_flush_exec()` takes the flags, sends the command and waits for
it. If it finds no flags, it returns at once.

With two threads, that is too early:

| Thread A | Thread B |
|---|---|
| unmaps pages, sets the flags | |
| | takes the flags for a job of its own and sends the flush |
| finds no flags, returns | waits |
| frees the pages and page tables | |
| | the flush ends |

Until the flush ends, a job that still runs can write to the freed pages. This needs a process that
ends while its job runs, for example one that hangs: closing the file unmaps everything
(`pvr_destroy_contexts_for_file()`). The free firmware makes the time longer on the BXM-4-64, because
it lets the running jobs finish before the flush, for at most 100 ms.

In the same way, a job can be put in the queue of the firmware before the flush of its own pages.

## The change

A mutex is held from taking the flags until the flush has completed. Who finds no flags after getting
it knows that its changes were flushed. If the flush fails, the flags are set again and the mutex is
released before the reset of the GPU, because the reset waits for work that may unmap memory too.

## Verification

- The bug was found by reading the code, after a kernel panic on the K3
  ([E006](../../../../docs/logRefs/36.56.104.183/E006-transfers-beside-other-clients.md)). It is **not
  proven** to be the cause.
- Model on a PC, with the real function, 8 threads and 12000 unmaps, where a flush takes 200 us:

| | Unmaps that returned before their flush | The same, if one flush in 50 fails |
|---|---|---|
| Before | 233 | 177 |
| After | 0 | 0 |

- It compiles in a 7.4 tree (riscv64, GCC 14), and the patches of `../../05-patches-new-features-UAPI1.2` apply after it.
- On the K1 (2026-12-25), `testGpuFwVulkan xfer-crowd kill-busy` and all of `testGpuFwLinuxPvr` pass with it, without a warning.
  The race itself was never seen there.
- **Not run on the K3**, where the panic was, nor with `CONFIG_PROVE_LOCKING`.
