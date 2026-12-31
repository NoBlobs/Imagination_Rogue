<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E082: a sample of the Vulkan CTS

2026-12-25. BXE-2-32, our firmware v2, Linux `7.4.0-00022-gc83ecaf35c99` with `powervr` and the patches of this repository, Mesa
`f725b21c8d5` with all of the patches (`--exp all`). VK-GL-CTS 1.4.7.2, `deqp-vk` cross-compiled with `DEQP_TARGET=vulkan_headless`,
run by `tools/cts-run.py`.

## Question

The CTS never ran with this firmware. What does it find?

The complete list is too long for the board, so this is a sample: one case of each 320 of `vk-default` (one of each 40, then
`--step 8`), spread over all of the groups. **It is not a conformance run.**

## Bugs of run 1

All of them are in Mesa, none in the firmware. The first run was stopped after 3199 cases, with 46 crashes and 3 failures. The causes:

| Cases | Cause | Fixed in |
|---|---|---|
| 45 crashes, `pipeline.fast_linked_library.stencil.nocolor.*` | Ours: linking a pipeline without color attachments read a blend state that doesn't exist | `patches-performance/10-fast-linking`, `0003` |
| 1 crash, `draw.dynamic_rendering.partial_secondary_cmd_buff.*.draw_indirect_byte_count.*` | Mesa main: the barrier event before the draw ended the render without keeping it, and in a secondary command buffer it was executed as if it was a render | `patches-vk1.4/31-byte-count-draws` |
| 3 failures, `image.host_image_copy.dispatch_*.linear.*` | Mesa main: `textureSize()` gave half of the size of linear images, so the shader read one texel of each two. The texture state of an image with a stride has the number of levels (1) in the bits where the other images have the base level | `patches-bug-fix/06-linear-image-size` |

With the fixes, all of the 49 cases pass.

`perf-test link` found one more, which is also in Mesa main: with early fragment tests and write masks of zero for all of the
attachments, the driver draws the object as opaque. The hardware then doesn't shade what is behind it, and the pixels lose what they
had. Now these shaders are treated as the ones that read the framebuffer (`patches-bug-fix/05-masked-attachments`, `perf-test masked`).
If at least one attachment is written, the epilog already reads the old values, so that case was right before.

## Results

| Run | Cases | Pass | Not supported | Fail | Crash |
|---|---|---|---|---|---|
| 1, before the fixes, stopped | 3199 | 772 | 2378 | 3 | 46 |
| 2, with the fixes, stopped at the start | 770 | 214 | 556 | 0 | 0 |
| 3, after E083, the whole sample | 10046 | 1932 | 8105 | 4, and 3 GPU resets | 2 |

Run 2 stopped for the regression tests, and then for E083. Run 3 is the whole sample.

## The 9 cases of run 3

All of them fail again alone, so none is random.

| Cases | Cause | Fixed in |
|---|---|---|
| 2 resets, `write_image_fragment_*` with `r32g32b32a32_sfloat` | Ours, in the firmware: a false alarm of the progress check, see [E084](E084-progress-false-alarm.md) | `src/hwr.c` |
| 1 reset, `robustness.index_access.draw_indexed_pipeline_robustness_1_vert_frag` | Mesa main: the hardware reads any index that the draw asks for. The number of indices is now limited, by the CPU for direct draws and by the PDS program for indirect ones | `patches-vk1.4/33-index-buffer-bounds` |
| 2 crashes, `ssbo.phys.layout.*.row_major_mat4` and `mat3` | Mesa main: addresses are vectors of two words, which live as long as the whole shader (up to 402 registers, of 243) and could not be spilled, so the compiler aborted. If nothing else is left, a new vector is made before each use, and only its components live for long | `patches-bug-fix/10-spilled-vectors` |
| 2 fails, `robustness2.*.storage_texel_buffer.no_fmt_qual.null_descriptor.*` | Ours: the bounds check came before the check for null. A null buffer has a size of zero, so it gave the value for "out of bounds", which is (0, 0, 0, 1) without a format | `patches-vk1.4/32-null-descriptors` |
| 1 fail, `synchronization2.cross_instance.*.write_ssbo_compute_read_vertex_input.*` | Mesa main: `INDEX_INPUT`, `VERTEX_ATTRIBUTE_INPUT` and `PRE_RASTERIZATION_SHADERS` were not known, so semaphores and barriers with only these stages waited for nothing. 32 of the 70 supported cases around it failed, and all pass now | `patches-bug-fix/09-synchronization2-stages` |
| 1 fail, `sampler.view_type.2d_array.format.astc_12x12_srgb_block.*.all_mode_clamp_to_border_custom_0011` | Ours: see below | `patches-vk1.4/15-astc-and-host-copy` |

### Border color of ASTC textures

Every ASTC case with a border color that isn't zero failed. The driver stored the color as four bytes. A probe wrote the entry of the
table in other ways, and the pixels tell how the GPU reads it:

| Color | Stored | Pixel of the border |
|---|---|---|
| (0, 0, 0, 1) | 8-bit UNORM: `00 00 00 ff` | (0, 254, 0, 0) of 255 |
| (1, 0, 0, 0) | 8-bit UNORM: `ff 00 00 00` | (1, 0, 0, 0) of 255 |
| (1, 0, 0, 0) | 16-bit float: `00 3c 00 00 ...` | (60, 0, 0, 0) of 255 |

So the entry is at the right place, and the GPU reads **four 16-bit UNORM values**, also for the sRGB formats. ETC2 has 8 bits.

With the fixes, before `07-spilled-registers`: `testGpuFwVulkan all` 62 pass, 0 fail; `vk1.4-test` passes; `vk1.4-options` only has the known
23 pixels of `poly-bresenham`; `perf-test` passes but for `link` (E083), and passes with `SPLIT=1`, `3` and `5`.
