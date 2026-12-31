<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E091: all of the suites at 819.2 MHz, and 1 GHz again

2026-12-25. BXE-2-32 (SpacemiT K1, Banana Pi BPI-F3), our firmware v1.2 (sha256 `9d27b85e2fc5891f…`), Linux `7.4.0-00022-gc83ecaf35c99` with
`patches/linux-patches`, Mesa `f725b21c8d5` with all of the patches (`--exp all`). `powervr` loaded with `ctx_switch=0x4`.

## Question

Our suites always ran at 307.2 MHz, because the mainline DT gives the GPU no rate. [E046](E046-gpu-clock.md) found 819.2 MHz stable and 1 GHz not, with a
firmware of November, few tests, and without a record of the voltage. Does everything pass at 819.2 MHz now? Is 1 GHz usable with the core at 1.05 V?

## Result

- **819.2 MHz: everything passes**, as at 307.2 MHz.
- **819.2 MHz with the core at 0.95 V: everything passes too.**
- **1 GHz: corrupts data, also with 1.05 V.** It is not usable on this board. With 1.10 V, above the limit of the documents, it has no error ([E094](E094-1ghz-core-voltage.md)).

| Suite | 307.2 MHz ([E090](E090-fragment-preemption-suites.md)) | 819.2 MHz |
|---|---|---|
| testGpuFwVulkan, every test | 89 of 89 | 89 of 89 |
| `--require-preempt prio-3d` | 10 of 10 | 3 of 3, worst wait 84 to 99 ms |
| `vk1.4-test`, `vk1.4-options`, `perf-test` | no failure | no failure |
| testGpuFwLinuxPvr | 112 of 113; `sys-suspend` cannot run | the same |
| `pm-load` 25 times, `fuzz-stream` 40 times, `soak` for 600 s | pass | pass |
| CTS, interpolation | 99 pass, 0 fail, 172 not supported | the same |
| Vulkan CTS, one case of each 320 (10046) | 1964 pass, 0 fail, 8082 not supported | the same |
| Recoveries with `TEST_FW_GPU_RESTART_ON_HWR` | 22 of 22 | 22 of 22 |

There was no warning in the kernel log.

## 819.2 MHz with the core at 0.95 V

A slower CPU lowers the voltage of the core. The CPU was limited to 1.2288 GHz, the highest speed with 0.95 V; `buck1` was at 0.95 V in all of the 649 samples.

- `xfer` and `image-copy`: 300 of 300 each.
- All of the suites of the table above have the same results, with one exception: in the CTS sample, 1963 cases pass and 1 reached the time limit of our script.
- That case is `dEQP-VK.ssbo.phys.layout.2_level_array.std140.row_major_mat4`. It builds a large shader, and the limit is 60 s. Without the limit it passes 3 of 3 times: 72.6 to 73.1 s
  with the CPU at 1.2288 GHz, 58.5 to 58.7 s at 1.6 GHz. Nearly all of it is time of the CPU, so this is **not an error of the GPU**.
- Long jobs take the same time as with 1.05 V. A small dispatch takes 0.55 ms instead of 0.51 ms, because of the CPU.

## 1 GHz

The same two tests that failed in E046, with the CPU at 1.6 GHz (`performance`) and `buck1` at 1.05 V in each of the samples, taken every 5 s:

| Clock | `xfer` | `image-copy` |
|---|---|---|
| 307.2 MHz | 100 of 100 | 100 of 100 |
| 819.2 MHz | 300 of 300 | 300 of 300 |
| 1 GHz | **95 of 100** | **90 of 100** |

- Each failure is **one bit that reads 0 and not 1**, in one pixel or value, without a fault and without a recovery.
- It is always bit 3 in `image-copy` (as in E046) and always bit 27 in `xfer`. The same places fail again: texel 147 in 6 of 10, pixel (138,10) in 2 of 5.
  This looks like a path of the chip that is too slow for 1 GHz, not like a bug of the firmware.
- The other suites did not run at 1 GHz: their results would say nothing about the firmware.

## The voltage

- No document found names a supply for the GPU alone. The K1 datasheet has one digital core supply, `VCC_M1`. In the reference schematic of the hardware design guide,
  BUCK1 and BUCK2 of the PMIC are joined to one supply of 0.9 V (`CORE_0V9`), with the feedback of BUCK1 only, and every other output is for something else. That the GPU uses it is
  a deduction here; [E094](E094-1ghz-core-voltage.md) confirms it with a test. The schematic of the Banana Pi itself was not checked.
- The public K1 User Manual fits this. `VCC_M1` is the only supply pin for digital logic of the core, and the GPU is a power domain behind a switch (`GPU_SLEEP1`, `GPU_SLEEP2`
  in `PMU_GPU_PWR_CTRL`), like the CPU cores and the VPU. It gives no voltage for the GPU alone, and no table of voltage by frequency. The power domain driver only moves these bits.
- The mainline kernel changes it with the CPU: 0.95 V up to 1.23 GHz, 1.05 V at 1.6 GHz.
- The documents do not agree on the limit: 1.05 V in the design guide, but 0.85 to 1.0 V recommended and 1.035 V absolute maximum in the datasheet and in
  the user manual. This experiment did not go
  above 1.05 V.
- The datasheet gives the GPU up to 819 MHz.

## Time

The same tests of testGpuFwVulkan, medians. The clock is 2.67 times faster.

| | 307.2 MHz | 819.2 MHz | Gain |
|---|---|---|---|
| Long compute | 3422 ms | 1284 ms | 2.67 |
| Long fragment work | 1352 ms | 508 ms | 2.66 |
| Copies, 128 MiB | 213 ms | 82 ms | 2.59 |
| Geometry, 1 M triangles | 225 ms | 88 ms | 2.55 |
| Small dispatch, from the submission to the fence | 0.81 ms | 0.51 ms | 1.57 |
| Small render, the same | 2.24 ms | 1.45 ms | 1.54 |
| Small copy, the same | 0.73 ms | 0.46 ms | 1.58 |

## Method

[gpuclk.c](data/E091/gpuclk.c) is a test module that sets the rate while `powervr` is not loaded. The driver reads the rate when it is loaded. It needs no other
DT and no restart, and a restart undoes it.

Before the first run, `gpu_clk` was enabled 7 times with no driver loaded, and the rate could not change. Our driver does not cause this: the count stayed the same in 4
cycles of load and unload. The module gave them back.

## Not tested

- A governor that changes the speed of the CPU, and so the voltage, **while** the GPU works. Both voltages were tested, each one fixed.
- The BXM-4-64, and other boards with the K1.
- The temperature: the driver of the sensor is not in this kernel.

## State

The board is back at 307.2 MHz. No patch sets another rate yet.

The raw data is in [data/E091/](data/E091/).
