<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E008: the GPU at 1000 and 1228.8 MHz, and the first CTS samples

2026-12-26. BXM-4-64 (SpacemiT K3, K3 Pico-ITX), firmware v1.2 (sha256 `fc0a07f69da96f4b…`), Linux `7.4.0-00022-gc83ecaf35c99` with `patches/linux-patches`, Mesa `f725b21c8d5` with
all of the patches (`--exp all`), `ctx_switch=0xC`.

## Question

Every test ran at 307.2 MHz until now ([E007](E007-preemption-and-the-start-of-a-transfer.md)). Does everything pass at the higher clocks? If not, does a higher voltage of the CPU rail help?

## Result

- **All of our suites pass at 1228.8 MHz, the highest clock, with the CPU rail at its default of 0.91 V.** testGpuFwVulkan also passes at 1000 MHz.
- **The CTS found a hang of compute jobs that load from an image and use shared memory.** It is not a limit of the clock: it also happens at 307.2 MHz, and 0.95 and 1.00 V don't change it. The
  BXE-2-32 passes the same cases.
- Two more CTS cases fail on both GPUs at 307.2 MHz: `host_image_copy` with ASTC and EAC formats, in Mesa.
- **Later the same day:** all three were errors of Mesa, and are fixed ([E009](E009-barriers-and-registers.md)).

## How the clock and the voltage were set

`gpu_clk` has only two sources above 819.2 MHz: PLL2 / 3 (1000 MHz) and PLL1 / 2 (1228.8 MHz). A module of the test set the rate before `powervr` was loaded, and the rate was read before and
after each suite. The time of a compute job agrees: 1710 ms at 307.2 MHz and 428 ms at 1228.8 MHz, 4.0 times.

The rail of the X100 cores is output 1 (page 1) of the AU4562 at address `0x75` of I2C8, 5 mV for each step of `VOUT_COMMAND`, as in the U-Boot of SpacemiT. The boot loader leaves 0.91 V, and
mainline doesn't change it. Which rail feeds the GPU is not known: the device tree of the manufacturer gives it none.

## Suites, with 0.91 V

| Test | 1000 MHz | 1228.8 MHz |
|---|---|---|
| testGpuFwVulkan | 93 of 93 | 93 of 93, and `all` two more times |
| testGpuFwLinuxPvr | not run | 112 of 113; `sys-suspend` cannot run |
| recoveries that end in a restart of the GPU | not run | pass |
| `vk1.4-test`, `vk1.4-options`, `perf-test` | not run | 32, 115 and 121, all pass |
| `soak`, 300 s | not run | 11413 rounds, no leak |

No kernel warning. The sensor of the voltage regulator went from 50 to 56 °C.

| Benchmark, median | 307.2 MHz | 1000 MHz | 1228.8 MHz |
|---|---|---|---|
| Compute, 524M LCG steps | 1710.3 ms | 525.5 ms | 427.8 ms |
| Fragment, 210M LCG steps | 680.5 ms | 216.6 ms | 178.2 ms |
| Geometry, 1M triangles | 167.5 ms | 58.9 ms | 49.9 ms |
| Copies, 128 MiB | 121.3 ms | 45.6 ms | 39.6 ms |
| Dispatch of a tiny job | 0.64 ms | 0.34 ms | 0.32 ms |

## CTS

VK-GL-CTS 1.4.7.2, `tools/cts-run.py`, six processes, 1228.8 MHz and 0.91 V:

| Sample | Pass | Not supported | Fail or lost device |
|---|---|---|---|
| `vk-default`, one of each 320 | 1997 | 8049 | 0 |
| `robustness`, one of each 40 | 1035 | 1427 | 0 |
| `vk-default`, one of each 320, from case 160 | 1994 | 8048 | **3** |

One of the 1994 is a case that `tools/cts-run.py` ran twice after a lost device, and it left out another one, that is not supported. This is fixed in the tool, and the sample has 1996 supported cases.

The three cases, each one alone, 8 times at each clock:

| Case | K3, 1228.8 MHz | K3, 307.2 MHz | K1, 307.2 MHz |
|---|---|---|---|
| `image.host_image_copy.simple.astc_6x6_srgb_block.optimal.general_general.1_4` | page fault, 8 of 8 | page fault, 8 of 8 | lost device, 3 of 3 |
| `image.host_image_copy.simple.eac_r11_snorm_block.linear.transfer_src_transfer_dst.1_1` | `VK_ERROR_FORMAT_NOT_SUPPORTED`, 8 of 8 | the same, 8 of 8 | fails, 3 of 3 |
| `memory_model.write_after_read.ext.u32.noncoherent.fence_fence.atomicwrite.queuefamily.payload_local.image.guard_nonlocal.workgroup.comp` | **hang, 8 of 8** | pass, 8 of 8 | pass, 3 of 3 |

## The hang

The compute job stops, and the progress check of the firmware reports it. It is right to do so: with `BVNC_PROGRESS_CHECK=0` the job doesn't end in 30 s either.

| Change, `memory_model` case above | Hangs |
|---|---|
| 1228.8 MHz with 0.91, 0.95 and 1.00 V | 6 of 6 with each |
| 1000, 819.2 and 614.4 MHz, 0.91 V | 6 of 6 with each |
| 409.6 MHz | 1 of 6 |
| 307.2 MHz | 0 of 8 |
| 1228.8 MHz, `ctx_switch=0` | 4 of 4 |
| 1228.8 MHz, progress check with a period of 26 ms at every clock | still hangs |

The whole family, the 160 cases `memory_model.*.ext.*.payload_local.image.guard_nonlocal.workgroup.comp`; 80 are not supported:

| GPU and clock | Pass | Hang |
|---|---|---|
| K3, 1228.8 MHz | 32 | **48** |
| K3, 307.2 MHz, stopped after 131 cases | 45 | **26** |
| K1, 819.2 MHz | 80 | 0 |
| K1, 307.2 MHz | 80 | 0 |

So a lower clock only makes it rarer. The three supported cases with a buffer instead of the image that were tried pass. The cause is in [E009](E009-barriers-and-registers.md): Mesa, and not only on this GPU.

## 1 GHz from the device tree

`assigned-clock-rates` changes the rate before `powervr` powers the GPU up, with the gate of the clock closed.
On a board just powered on, the first load of `powervr` then hangs a CPU: it doesn't answer to an NMI, and RCU reports a stall.
The register (`0xd42828cc`) shows the new rate and no pending change, so it doesn't show the error.

| Before the first load, on a board just powered on | Load |
|---|---|
| 1 GHz set with the gate closed (twice) | hangs |
| 1 GHz set with the gate open | works |
| Device tree with 1 GHz, `CLK_SET_RATE_UNGATE` on `gpu_clk` (three boots) | works |

After the GPU was used once and its power domain is off, a change stays pending (bit 15) until the domain is on again, and then works.
The patches are in `patches-enable-k3-bxm_4_64/08-k3-gpu-clock`, with the results of the suites.

`systemctl reboot` stops at "Restarting system" on this K3 (twice, once with each device tree) until the power is cycled.
With `warm` in `/sys/kernel/reboot/mode` it restarts.

## Open

- The hang and the two `host_image_copy` cases: done in [E009](E009-barriers-and-registers.md).
- More than 1228.8 MHz needs another rate of PLL2, which also feeds the CCI-550 and the Ethernet. Not tried.

**Clean-room note.** Only our own firmware was run for this record.
