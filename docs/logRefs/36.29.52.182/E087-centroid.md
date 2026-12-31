<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E087: the same render gives other pixels, sometimes

2026-12-25. BXE-2-32, our firmware v1.2 (sha256 `12e83f0e659013db…`), Mesa `f725b21c8d5` with all of the patches.

## Question

`perf-test link` failed once: 15 pixels of one pipeline of 200 were different. It passes when it runs again. The firmware of
[E085](E085-innocent-render-and-unbind.md) fails too, 1 time in 3, always in the same pipeline. What changes?

## Result: the `centroid` inputs

The pipeline was drawn many times, and each image was compared with the first one:

| What was changed | Renders that differ |
|---|---|
| nothing | 5 to 99 % |
| the GPU is never powered off | the same |
| one attachment of 32 bits, without blending or depth test | the same: only the values of the `centroid` input change |
| the input is `noperspective`, but not `centroid` | none |
| only one triangle | 0 or 1 of 99 |

The position where the GPU calculates the input, relative to the centre of the pixel, was measured with the derivatives:

- With one triangle it is always right: the centre if all of the samples are covered, and the first covered sample if not.
- With triangles that overlap, and rarely with one, a sample of a pixel that is covered whole sometimes gets its own position and not the centre.

Mesa always runs the fragment shader once for each sample when there are several (`SAMPLE_RATE_FULL`), so each instance has one sample.
Which of the two positions the hardware takes seems to depend on how the pixels are grouped in tasks: it also changes with the number of registers of
the shader, and with the merging of pixels. That is **a guess**; the rule of the hardware is not known.

Each position alone is valid for Vulkan. But the same commands must give the same image, and `centroid` and
`interpolateAtCentroid()` must agree.

## Fix

`patches-bug-fix/11-centroid`, in the compiler: a `centroid` input is calculated at the sample of the instance, which is always covered.

The new test `perf-test centroid` draws the same 400 times:

| Mesa | `centroid` |
|---|---|
| before | 8 of 8 runs fail, with 2 to 5 images that differ in each |
| after | 8 of 8 runs pass |

`perf-test link` passes 13 of 13 times with the fix (6 with the seed that failed, and the seeds 2 to 8): 0 of 200 pipelines differ.

The fix also repairs cases of the Vulkan CTS. `pipeline.monolithic.multisample_interpolation.*`, `draw.renderpass.linear_interpolation.*` and
`glsl.linkage.varying.interpolation.*`, 271 cases, of which 172 are not supported:

| Mesa | Pass | Fail |
|---|---|---|
| before | 92 | 7, all of them `centroid_interpolation_consistency` with 4 samples |
| after | 99 | 0 |

**Not tested:** the BXM-4-64. Mesa uses the same mode there.
