<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E099: `robustBufferAccess2`

2026-12-26. The same setup as in [E095](E095-geometry-and-layer-preemption.md), with `ctx_switch=0xC`. The change is only in Mesa.

## Question

`robustBufferAccess` allows any value of the buffer for an access out of its bounds. `robustBufferAccess2` asks for exactly zero. Can the driver do that?

## Result

**Yes.**

| Access out of bounds | How |
|---|---|
| Uniform and storage buffers | the shader checks each component. If the whole vector is inside, which is one comparison, it is still one access |
| Vertex attributes | the hardware checks the bounds when it fetches the attribute. The fetch that replaces it now reads zeros |
| Texel buffers | zero, with an alpha of one if the format has no alpha |

| Test | Result |
|---|---|
| `robust` and `robust2` of testGpuFwVulkan | pass |
| Vulkan CTS, `dEQP-VK.robustness.*`, one case of each 40 | all of the 711 supported ones pass, 1750 are not supported |
| Vulkan CTS, one case of each 320 | all of the 1996 supported ones pass, 32 more than without the feature |
| `vk1.4-test`, `vk1.4-options` and `perf-test` of the Mesa patches | no failure, also with `ctx_switch=0xE` |

## What the CTS found

The first run had 15 failures, all of them loads from texel buffers. We gave an alpha of zero where the format has none. The shader doesn't know the format, but the descriptor has it: the
swizzle says if alpha is one. All 15 pass now.

Two bugs that were there before were found on the way, in `vkCmdBindVertexBuffers2()`:

- a null buffer, which `nullDescriptor` allows, crashed the driver;
- a size smaller than the rest of the buffer was not respected.

## Limit

The bounds check of the vertex fetch wraps if the index times the stride is 2^40 or more. It was so before.
