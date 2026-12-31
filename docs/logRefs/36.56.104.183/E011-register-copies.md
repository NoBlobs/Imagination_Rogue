<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E011: redundant register copies in the PCO compiler

2026-12-29. BXM-4-64 (SpacemiT K3 Pico-ITX, 1 GHz), DisplayPort at 1920x1080, Linux 7.4 with `patches/patches-linux`, Mesa `f725b21c8d5` with
all of the patches (`--exp all`).

## Question

Why did arithmetic and loop shaders spend so much time in `mbyp` copies, and how much faster are they without them?

## Cause

Two separate things in `src/imagination/pco/`:

1. When NIR leaves SSA, it creates registers for values that come from branches or change in loops. PCO reads and writes each virtual register
   with a separate `mbyp`, and `pco_opt` only propagates `mov` between SSA values. As a result, each `fmad` in a loop had two `mbyp` copies
   around it.
2. At the end of `pco_ra.c`, the check that removes no-op `mbyp` instructions still tested `pco_ref_is_ssa()` and `pco_ref_is_vreg()` after
   register allocation had already turned the operands into hardware registers. It never matched anything, leaving `mbyp r0, r0` in the shader.

## Fix

Added as two patches in `patches/patches-mesa/patches-performance/16-register-copies`:

- `0001-pco-drop-no-op-copies-after-register-allocation.patch`: checks `pco_ref_is_temp()` / `pco_ref_is_vtxin()` and skips atomic
  instructions.
- `0002-pco-avoid-copies-around-virtual-registers.patch`: adds `pco_opt_vregs()`, run right after the first `pco_opt()` and before dead-code
  elimination and control-flow lowering. Within a basic block, it replaces reads from a copy of a virtual register with the virtual register
  itself when it has not been written since (skipping `VEC`, `COMP` and `MOV`), and lets a single-use hardware instruction with one
  destination and no DRC write the virtual register directly when it is not accessed in between.

## Measurements

1920x1080, best wall time:

| Case | Before | After |
|---|---|---|
| `const 1` | 6.96 ms | 6.97 ms |
| `mad 8` | 25.3 ms | 18.1 ms |
| `mad 16` | 38.0 ms | 21.5 ms |
| `mad 64` (loop) | 264.9 ms | 104.9 ms |
| `mad1 64` (loop) | 136.5 ms | 77.0 ms |
| `tex 1` | 12.7 ms | 12.1 ms |
| `tex 4` | 23.6 ms | 21.7 ms |
| `tex 8` | 38.4 ms | 34.6 ms |

`present-heavy` went from 6.8 to 8.5 frames/s.

The `mbyp` instructions that remain in `mad` come from comparisons; in `tex`, they also pack the vector for `smp`.

On the **BXE-2-32** (SpacemiT K1, Banana Pi BPI-F3, 819.2 MHz, Linux 7.4, free firmware v1.2, headless Vulkan at 1920x1080, best wall time):

| Case | Before | After |
|---|---|---|
| `const 1` | 12.13 ms | 12.09 ms |
| `mad 8` (unrolled in pure Vulkan) | 25.73 ms | 25.72 ms |
| `mad 16` (unrolled in pure Vulkan) | 36.96 ms | 36.94 ms |
| `mad 64` (loop) | 479.8 ms | 240.1 ms |
| `mad1 64` (loop) | 299.0 ms | 196.6 ms |
| `tex 1` | 17.88 ms | 17.83 ms |
| `tex 4` | 26.07 ms | 26.00 ms |
| `tex 8` | 38.17 ms | 38.13 ms |

In pure Vulkan without Zink's dynamic-state branches, `mad 8` and `mad 16` unroll completely into SSA, so `16-register-copies` only acts on
the kept loops (`mad 64` is 2.00x faster, `mad1 64` is 1.52x faster).

## Verification

BXM-4-64 (K3):

| Suite | Result |
|---|---|
| `testGpuFwVulkan` | 67 of 67, plus `kill-busy` |
| `testGpuFwOpengl`, OpenGL | 55 pass, 1 skip |
| `testGpuFwOpengl`, OpenGL ES | 54 pass, 2 skip |
| Display (Wayland and X11) | 14 of 14 |
| `vk1.4-options` | 115 pass, 0 fail (old and new) |
| `perf-test` | 121 pass, 0 fail (old and new) |
| 3000 random shaders (`fz3`) | 3000/3000 identical between old and new compiler; 2999/3000 identical to `llvmpipe` on the CPU (shader 698 uses float `mod()` and gives the same hash in both old and new) |

BXE-2-32 (K1, headless Vulkan):

| Suite | Result |
|---|---|
| `testGpuFwVulkan -k -L 120 all` | 64 pass, 0 fail, 0 skip |
| `vk1.4-test` | 34 pass, 0 fail |
| `vk1.4-options` | 115 pass, 0 fail |
| `perf-test` | 121 pass, 0 fail |

No GPU reset in any of these tests on either board.

Note: `xfb-prim` in `vk1.4-options` failed intermittently in both compilers when several test suites ran concurrently, and passed 3/3 alone
and in the sequential `vk1.4-options` run (115/115) in both compilers. It is unrelated to this change.

## Open

- Cycles per pixel were not measured again.
- Effect on 0 A.D. has not been measured yet.
- Per-pixel cost of dynamic state checks (blend, logic op, colour mask, alpha to coverage, sample mask) and texture code size remain open.
