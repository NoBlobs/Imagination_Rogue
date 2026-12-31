# 0012 – riscv: dts: GPU of the K1 at 819.2 MHz

**Origin:** ours.
**Depends on:** K1 GPU node in 01-patches-enable/0009.

## The patch

Two properties in the `gpu@cac00000` node of `k1.dtsi`:

```dts
assigned-clocks = <&syscon_apmu CLK_GPU>;
assigned-clock-rates = <819200000>;
```

Without them nothing sets the rate, and the GPU stays at the 307.2 MHz that it has after reset. The clock
framework applies them when `powervr` probes.

## Why 819.2 MHz

| Rate | Core at 0.95 V | Core at 1.05 V |
|---|---|---|
| 307.2 MHz (reset) | pass | pass |
| **819.2 MHz** (`pll1_d3_819p2`) | pass | pass |
| 1 GHz | not tested | **corrupts data** |

At 1.10 V, 1 GHz has no errors ([E094](../../../docs/logRefs/36.29.52.182/E094-1ghz-core-voltage.md)), but that is above the limit of the documents of the K1.

Long jobs are about 2.6 times as fast as at 307.2 MHz. The tests are in
[E091](../../../docs/logRefs/36.29.52.182/E091-gpu-clock-suites.md) and the first ones in
[E046](../../../docs/logRefs/36.29.52.182/E046-gpu-clock.md).

## Booted

On 2026-12-26, on the BPI-F3, with the device tree of this patch: 307.2 MHz before `powervr` probes, 819.2 MHz after it, and also after the GPU was powered off and on again.
`prio-3d`, `prio-cdm-shared`, `prio-mix`, `stress`, `xfer` and `bench-hw` of testGpuFwVulkan pass.

## Fixed clock

This is the clock while `powervr.dvfs` is off, the default. [`../06-patches-performance-FWIF1.2/01-dvfs`](../06-patches-performance-FWIF1.2/README.md) can change it with the load. An idle GPU is powered off. The device tree has no supply for the GPU,
because it shares the supply of the CPU ([E094](../../../docs/logRefs/36.29.52.182/E094-1ghz-core-voltage.md)), which the kernel keeps at 0.95 V or more.

## Not tested

- Other boards with the K1. The node is common to all of them.
- The change of the CPU speed, and so of the voltage, while the GPU works. Each voltage was tested on its own.

To go back to 307.2 MHz, delete the two properties, or override the rate in the `.dts` of the board.
