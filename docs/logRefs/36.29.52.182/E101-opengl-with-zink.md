<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E101: OpenGL with Zink

2026-12-26. BXE-2-32 (SpacemiT K1, 8 GB, GPU at 819.2 MHz) and BXM-4-64 (SpacemiT K3, GPU at 1 GHz), our firmware v1.2, Linux
`7.4.0-00022-gc83ecaf35c99` with `patches/patches-linux`. The Vulkan driver is Mesa `f725b21c8d5` with all of the patches (`--exp all`). Zink and EGL are
the ones of Arch Linux, Mesa 26.3.1. The test is [`gl-test`](../../../patches/patches-mesa/patches-performance/test/gl-test.c), without a window.

## Question

Until now only the version that Zink reports was known. Does it draw the right pixels, and does Mesa choose Zink by itself?

## Result

**Yes, after two fixes.** Mesa chooses Zink when the kernel driver is `powervr`, without `MESA_LOADER_DRIVER_OVERRIDE`. With
`patches-vk1.4/37-start-without-variable` no variable is needed. Without that patch and without the variable, no Vulkan device is found.

| Driver | BXE-2-32, OpenGL | BXE-2-32, ES | BXM-4-64, OpenGL | BXM-4-64, ES |
|---|---|---|---|---|
| Before | 9 pass, 6 fail | 11 pass, 6 fail | not run | not run |
| With `patches-performance/11-fully-dynamic-states` | 15 pass, 2 skip | 17 pass | 15 pass, 2 skip | 17 pass |

The software renderer of Mesa passes all of them, so the test is right. The two skips are compute shaders in OpenGL and geometry shaders, which are missing.

## The two bugs

Both were in our `patches-performance/05-dynamic-states`, which compiles the shaders in the first draw if a dynamic state changes them. Zink makes nearly all states dynamic.

- **Blending and color masks did nothing.** If all of the blend state is dynamic, the runtime of Mesa doesn't fill `vk_graphics_pipeline_state::cb`. The code took that
  for a pipeline without blending.
- **Transform feedback captured nothing.** `vkCmdBeginTransformFeedbackEXT` comes before the draw, when there are no shaders yet, so it found nothing to capture. The
  query of the primitives had whatever was in the memory.

The Vulkan tests pass as before on both boards: testGpuFwVulkan `all` 64 of 64, `vk1.4-test` 32 and `vk1.4-options` 115 results. There was no reset and no message of the kernel.

## What Zink reports

| Patches | OpenGL | OpenGL ES |
|---|---|---|
| The numbered ones only (on a PC, with `drm-shim`) | 3.2 | 3.1 |
| `--exp all` | 3.3 | 3.1 |

OpenGL 3.2 has geometry shaders. Mesa doesn't check them, so an application that uses them fails although the version is reported.

What is missing for the next versions, with `--exp all`:

| Version | Missing |
|---|---|
| 4.0 | Tessellation and geometry shaders, texel buffers with three 32-bit components |
| 4.1, 4.2 | Textures of 16384 pixels; the limit is 8192 |
| 4.3 | Compute shaders with 1024 invocations in a group; the limit is 256 |
| 4.4 | Vertex attributes of 10 and 11-bit floats |
| 4.5, 4.6 | Nothing else |
| ES 3.2 | Tessellation and geometry shaders, arrays of cube maps (Mesa turns them off without geometry shaders), `OES_primitive_bounding_box`, and the same texel buffers |

## Not tested

A window or a screen, the conformance tests of OpenGL, the speed, and the Zink of Mesa `f725b21c8d5` on a board.
