<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E005 — The optional paths of Vulkan with this firmware

**Question.** Does the firmware run the jobs of the paths that Mesa did not use before (multisampling that stays in the tiles, pixel
merging, attributes in one DMA, attachment reads in order), and are they faster?

## Set-up

2026-12-24, K3 (BXM-4-64), Linux 7.4 with the kernel patches of this repository (UAPI 1.2), the firmware with FWIF 1.2, Mesa `f725b21` with all of the
patches of `patches/mesa-patches` (`--exp all`). Tests: `patches-performance/test/perf-test`, `patches-vk1.4/test`, and `testGpuFwVulkan`.

## Observation

- **Pixel merging** (bit 15 of the fragment flags clear, so `0x06D0` = 0x1F or 0x3F instead of 0x7F): the images and the number of
  fragment shader runs are the same with and without it, in 14 of 14 cases. Small triangles with a long shader take 114.4 ms instead of 154.5 with 1 sample,
  and 468 instead of 519 with 4.
- **Multisampled render to single sampled:** 20 groups of 96 renders are identical to explicit multisampling with a resolve.
- **Attributes in one DMA:** 64 random layouts are identical; 2 million vertices with 8 attributes take 105 ms instead of 161.
- `testGpuFwVulkan all`: 61 pass, 0 fail, no reset. `vk1.4-test`: all pass. `vk1.4-options`: all pass but `poly-bresenham`, which fails in the same
  way with the driver from before these patches.
- Floats of 16 bits take the same time as the ones of 32 (199.8 and 200.2 ms), because the compiler does not know the 16-bit instructions (Q49).

## Conclusion

The firmware needs no change for them. All of the gains are in the driver. On the BXE-2-32 this was not run yet: the K1 stopped responding, also on its serial
console, while it compiled the kernel module with its 8 cores, before the GPU driver was loaded. The cause is a bug in the RAM
training firmware of that board, so the tests go on only on the K3.
