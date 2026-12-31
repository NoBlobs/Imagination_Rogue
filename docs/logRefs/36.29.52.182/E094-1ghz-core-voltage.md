<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E094: the GPU at 1 GHz with the core at 1.10 V

2026-12-26. BXE-2-32 (SpacemiT K1, Banana Pi BPI-F3), our firmware v1.2 (sha256 `86a010c618d2301d…`), Linux `7.4.0-00022-gc83ecaf35c99` with `patches/linux-patches`, Mesa
`f725b21c8d5` with all of the patches (`--exp all`), `ctx_switch=0xC`.

## Question

At 1 GHz the GPU gets single bits wrong with the core at 1.05 V ([E091](E091-gpu-clock-suites.md)). Does a higher voltage help? And does the GPU use the supply of the CPU?

## Result

- **1 GHz with 1.10 V: no error.** All of the 90 tests of testGpuFwVulkan pass.
- **1 GHz with 1.05 V: wrong bits again**, with the same firmware and Mesa, minutes later.
- Only the voltage of `buck1`, the supply of the CPU, was changed. So **the GPU works from the same supply**. Before, this was only a deduction from the documents.

| CPU at 1.6 GHz, GPU at 1 GHz | 1.05 V | 1.10 V |
|---|---|---|
| `xfer` | **92 of 100** | 400 of 400 |
| `image-copy` | **97 of 100** | 400 of 400 |
| `all` | not run | 63 of 63 |
| the 27 tests that are not in `all` | not run | 27 of 27 |

The errors at 1.05 V are 1 to 64 wrong pixels in an image, or the bit `0x8` of one word, as in E091. The kernel log had no warning, and the eMMC had no error.

1.16 V was the next step if 1.10 V failed. It was not used.

## How

Test device trees, each with its own entry in GRUB, so that a power cycle goes back to the normal voltage. All of the OPPs of the CPU, and the minimum and the maximum of `buck1`, had the same
value. The script read the voltage and the clock before the tests, and the voltage every 5 s. A test module set the clock.

## This is not a setting to use

- 1.10 V is above the limit of the K1 datasheet and of the user manual (1.035 V absolute maximum) and of the design guide (1.05 V).
- SpacemiT itself uses more, but for the CPU of the M1 at 1.8 GHz, as a turbo mode: 1.05, 1.10 or 1.16 V, depending on a value measured on each chip
  ([table](https://github.com/spacemit-com/linux-6.6/blob/k1-bl-v2.2.y/arch/riscv/boot/dts/spacemit/k1-x_opp_table.dtsi)). The K1 stays at 1.6 GHz and 1.05 V.
- In the [schematic of the Milk-V Jupiter](https://github.com/milkv-jupiter/jupiter-files/blob/main/hardware/v1_0/jupiter-sch-v1_0.pdf) (page 9), `buck1` and `buck2` are one supply. It feeds the core
  and also the 0.9 V pins of the DDR, PLL, USB, HDMI, PCIe, CSI, eMMC and DSI. If the Banana Pi is the same, they all get the higher voltage.

The device tree of our patches stays at 819.2 MHz, which passes with 0.95 V.

## Not tested

- testGpuFwLinuxPvr and the conformance tests (CTS) at 1 GHz.
- The temperature: the driver of the sensor is not in this kernel.
- Long use, and the wear of the chip.
- Voltages between 1.05 and 1.10 V, and other boards. Another chip may need more, or less.
- The schematic of the Banana Pi.
