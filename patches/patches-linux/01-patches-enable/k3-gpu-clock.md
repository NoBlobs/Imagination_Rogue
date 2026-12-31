# 0010–0011 – riscv: dts: GPU of the K3 at 1 GHz

**Origin:** ours.
**Depends on:** K3 GPU node in 01-patches-enable/0008.

## The patches

0010 sets `CLK_SET_RATE_UNGATE` on `gpu_clk`, so the kernel opens the gate of the clock while it changes the
rate. On a K3 just powered on:

| Change to 1 GHz before the first load of `powervr` | Result |
|---|---|
| Gate closed, as `assigned-clock-rates` does | The register shows the new rate, but the load hangs |
| Gate open (from a test module) | The driver loads |

After `powervr` was loaded once and its power domain is off, the change stays pending until the next power on, and
the load works.

0011 adds two properties in the `gpu@cac00000` node of `k3.dtsi`:

```dts
assigned-clocks = <&syscon_apmu CLK_APMU_GPU>;
assigned-clock-rates = <1000000000>;
```

Without them nothing sets the rate, and the GPU stays at the 307.2 MHz that it has after reset. The clock
framework applies them when `powervr` probes. The rate is PLL2 / 3, and PLL2 already runs at 3 GHz, so no other clock changes.

## Why 1 GHz

It is the clock that SpacemiT announces for this GPU. The
[device tree of its kernel](https://github.com/spacemit-com/linux-6.18/blob/k3-br-v1.0.y/arch/riscv/boot/dts/spacemit/k3.dtsi) has it too, and 1228.8 MHz as the highest one.

| Rate | Result, with the rail of the X100 cores at 0.91 V |
|---|---|
| 307.2 MHz (reset) | pass |
| **1000 MHz** (`pll2_d3`) | pass: our suites |
| 1228.8 MHz (`pll1_d2`) | pass: our suites, and two samples of the CTS |

Long jobs are about 3.2 times as fast as at 307.2 MHz. See
[E008](../../../docs/logRefs/36.56.104.183/E008-gpu-clock.md) and [E009](../../../docs/logRefs/36.56.104.183/E009-barriers-and-registers.md).

## Booted

On 2026-12-26, on the K3 Pico-ITX, with both patches: 307.2 MHz before `powervr` probes, 1 GHz after it, and also
after the GPU was powered off and on, and after the driver was loaded again. The first load works in three boots
out of three (warm restarts; the register of the clock starts with the same value as after a power on).

| Test at 1 GHz | Result |
|---|---|
| testGpuFwVulkan | 64 of 64, and 17 of 17 of `prio` and `hwr` |
| testGpuFwLinuxPvr | 60 pass, 3 skipped (they need the test-only kernel patch) |
| vk1.4-test, vk1.4-options, perf-test | 34, 115 and 18 pass |
| vk1.4-test beside three processes of the CTS, 60 s | no failure |

## What to know

- The kernel of SpacemiT asks for 0.95 V at this rate, and lowers the clock at 65, 75 and 85 °C. Ours does neither: it has no temperature sensor for the K3 yet.
- `powervr.dvfs` does nothing on the K3, because there is no table of operating points yet.
- To go back to 307.2 MHz, delete the two properties, or override the rate in the `.dts` of the board.
