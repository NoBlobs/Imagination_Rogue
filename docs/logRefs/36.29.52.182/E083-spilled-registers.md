<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E083: shaders with more values than registers

2026-12-25. BXE-2-32, our firmware v2, Mesa `f725b21c8d5` with all of the patches. Tests: `perf-test link` (`SEED=n`) and `perf-test spill`.

## Question

`perf-test link` passed alone, and failed when all of the tests ran before it. The random pipelines depended on what ran before. Now the
test has its own seed, and `SEED=2` to `8` make other pipelines. Of the first 8 seeds, only 1 and 3 passed: 4, 6 and 7 had one pipeline
with another image, and 2, 5 and 8 didn't finish. Seeds 2 and 5 lost the device; 8 was not looked at. In all of the cases that were
looked at it was the pipeline with fragment shader 14, which keeps 320 values.

## Wrong values: fixed

The compiler puts the values that don't fit in the registers in memory (it *spills* them). It loaded all of them to the same register, so an
instruction that uses two of them got the second one twice. The image depended on which values were chosen, so the shader compiled
whole and the linked one were different. This is a bug of Mesa main.

`patches-bug-fix/07-spilled-registers` gives each load and each store its own variable. With it, seeds 1, 3 and 4 pass. The new test `spill` compares with the CPU, but it passes with the old driver too, so it doesn't show this bug.

## Hang with several samples: too many registers

The fragment shader of `spill` was right with 1 sample (35 ms), and with 4 samples its job never ended.

- It happens with the pipeline compiled whole and with one attachment, with and without `07-spilled-registers`.
- **It is not a false alarm of the progress check (E074).** With `BVNC_PROGRESS_CHECK=0` the job was still running after 20 s. With
  the check, the job is lost and the next ones run.
- **It doesn't need spilling.** Shaders that keep 30 to 240 values were made. With 4 samples, 180 values (95 registers, none in memory)
  run and 210 (110 registers) hang. With 1 sample all of them run.

So only the number of registers that the task asks for matters. To find the limit, a driver for this test asked for more of them than a
small shader (20 registers) uses. 64x64 pixels, the numbers are the registers of one sample:

| Samples | Runs | Hangs | Most registers of all of the samples |
|---|---|---|---|
| 1 | 248 (the most that the instruction can ask for) | - | - |
| 2 | 96, 112, 160, 192 | 196, 200, 204, 208, 212 ... 248 | 384 |
| 4 | 64, 96 | 100, 104, 108, 112 ... 248 | 384 |
| 4, `sampleShadingEnable` | 96 | 100, 104, 108, 112 | 384 |

The limit is the same with a color attachment four times as large (`R32G32B32A32_UINT`), so it isn't shared with the output registers.

**Cause:** a fragment task takes the registers of all of the samples at once. If they don't fit in the part of the unified store that it can
use, the hardware never starts the task. Mesa allowed 248 for any number of samples. It is a bug of Mesa main, not of the firmware: `0x4050`,
the register of the extra temporaries, has the value of the specification (`0x2000`).

384 is three times the depth of the unified store of this GPU (128). That the limit grows with the depth is **a guess**; the BXM-4-64 has 256
and wasn't measured.

**Later (answer to Q53):** without the merging of pixels the limit is 768, set by `BCAST[0x0658]`. Our Mesa turns the merging on
(`EXP-enable-pixel-merging`), and that halves it. Measured with the same firmware: without merging, 4 x 192 runs and 4 x 196 hangs.

A Mesa with the limit of 768, which turned the merging off for the shaders that need it, gave the right images, but it is slower:

| `spill`, 4 samples | up to 384, the rest in memory | up to 768, without merging |
|---|---|---|
| 180 values (95 registers) | 45 ms | 46–50 ms |
| 210 values (110 registers) | 68 ms | 341–355 ms |
| 240 values | 83 ms | 423 ms |
| 320 values | 110 ms | 1305 ms |

So 384 stays.

**Fix:** `patches-bug-fix/08-multisample-registers`. The limit of a fragment shader is 384 divided by the samples of the pipeline, and what doesn't
fit goes to memory. If the samples aren't known (dynamic state, or a library that is linked later) it uses the most that the GPU has, 4.

With the fix, 210, 240 and 320 values are right with 4 samples (`spill`: 110 ms in the GPU, 35 ms with 1 sample), and `link` passes with all of
the seeds from 1 to 8, 200 pipelines each. Seeds 2 and 5 were the ones that lost the device, 6 and 7 the ones with another image.

The preamble of a shader keeps the old limit, because it doesn't run for each sample. The shaders of the driver itself aren't limited; none
of them is known to use so many.

## Kernel panic

After the test with `BVNC_PROGRESS_CHECK=0` the module was unloaded with that job still in the GPU, and loaded again. The kernel gave a
warning in `pvr_driver_exit()`, and panicked soon after ("Fatal exception in interrupt"). The cause was not investigated. Don't unload the
module with a job that hangs; the normal firmware ends such jobs. The files written in the minutes before the panic were full of zeros after it:
run `sync` after a build, and check the files before trusting them.

## Compile time

The allocation starts again for each value that is spilled: the compute shader of `spill` takes 40 s to compile on the board, with and
without the patch. With `08-multisample-registers`
more values go to memory if the number of samples isn't known: `SEED=3 perf-test link`, which compiles the shader with 320 values many times,
takes 84 s, and 50 s without it. Shaders with up to 96 registers don't change.
