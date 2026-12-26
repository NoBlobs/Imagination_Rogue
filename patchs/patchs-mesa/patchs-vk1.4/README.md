<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Vulkan 1.4 in Mesa `pvr`

What these patches add to Mesa `f725b21c8d5`, how it works, and how it was tested. State on 2026-12-26. They apply after
`../patchs-bug-fix`.

**Everything that Vulkan 1.4 requires is implemented** on the BXE-2-32 (SpacemiT K1) and the BXM-4-64 (SpacemiT K3), and so are
the optional features that looked possible on this hardware. All of it passes our tests on both boards, but
for the exception in "Summary". Timestamps need the firmware and
the kernel patches of this repository (see "Timestamps").

**Of the CTS, only a sample ran, on the BXE-2-32** (`docs/acceptance-tests/mesa-cts.rst`). Until all of it runs on both boards the features are off and Mesa reports 1.2, unless `--exp all` is used.

## Summary

| Test | BXE-2-32 (K1) | BXM-4-64 (K3) |
|---|---|---|
| `testGpuFwVulkan all`, everything on | 64 pass, 0 fail, 0 skip (64 tests) | 61 pass, 0 fail (version 0.4, 61 tests) |
| `testGpuFwVulkan all`, numbered patches only (version 0.3) | 49 pass, 2 skip | 49 pass, 2 skip |
| `vk1.4-test`, everything on | 32 pass, 0 fail | 28 pass, 0 fail |
| `vk1.4-options` | all pass | all pass, but `sparse-image` fails sometimes (see "Known issues"), with and without robustness. `poly-bresenham` has not run there with the new rule |
| zink, everything on | OpenGL 3.3, OpenGL ES 3.1 | OpenGL 3.3, OpenGL ES 3.1 |

`poly-bresenham` failed before on both, because the test was wrong: it asked for the same pixels as the lines of the hardware. Vulkan
lets a pixel be one unit away, and lets triangles without an area be discarded. With that rule, `SEED=1` to `20` pass on the
BXE-2-32: 6 to 76 of about 14500 pixels are not the same, and none is more than one unit away. The first, third and fourth rows include `../patchs-performance`. For the K1 they are from
2026-12-26, with the newest patches, up to `36-robust-buffer-access2`, and the `../EXP-*` folders. **The K3 has not run
those yet**, nor the tests that were added with them.

What is wrong, or has a cost (see also "Known issues"):

- **Transform feedback:** if the vertex shader assembles the primitives, each draw is done twice while it is active, one
  to capture and one to rasterize.
- **Lines, and polygons as lines or points:** the vertex shader assembles them, so each vertex runs several times. Long
  stippled strips, and long draws with primitive restart, need a small render before them.
- **Viewports:** the hardware reads only one, so the shaders emulate the 16.

Old bugs of the driver that were fixed on the way: `flat` inputs were wrong when a triangle was clipped, the first
instance of an indirect draw was random if its address was not aligned to 8 bytes, and the image was wrong when a render
ran out of parameter memory (see `28-partial-render`).

## What these patches add

Compared with Mesa `f725b21c8d5`, with `--exp all`. In each version, **1.x** is what that version *requires*, and
**1.x-opt** is what it only *allows*. A feature that starts as optional and is required later is only in the version
that requires it: `shaderInt16` is from 1.0, and 1.4 requires it. The versions and requirements are the ones of
Mesa's `vk.xml`. "Folder" is the number of the folder in this directory; "only turned on" means that the driver could
already do it, and the tests confirmed it. There is no list for 1.0, 1.1 and 1.2, because Mesa already had all of the features that they require.

### 1.0-opt

| Feature | What it is | Folder |
|---|---|---|
| `shaderInt64` | 64-bit integers | `14` |
| `inheritedQueries` | Occlusion queries that go on in secondary command buffers | `14` |
| `textureCompressionASTC_LDR` | ASTC formats | `15` |
| `vertexPipelineStoresAndAtomics` | Stores and atomics in the vertex shader | only turned on |
| `multiViewport` | 16 viewports and scissors | `18` |
| `dualSrcBlend` | Blending with two colours of the shader | `19` |
| `shaderStorageImageMultisample` | Storage images with 2 and 4 samples | `19` |
| `shaderResourceMinLod` | Minimum LOD in the texture instruction | `20` |
| `variableMultisampleRate` | Pipelines with different sample counts in a subpass without attachments | `20` |
| `sparseBinding`, `sparseResidencyBuffer` | Memory bound by a queue, and buffers without all of their memory | `13` |
| `sparseResidencyImage2D`, `sparseResidencyImage3D`, `sparseResidency2Samples`, `sparseResidency4Samples` | Images without all of their memory | `21` |
| `sparseResidencyAliased` | The same memory in several places | `21` |
| `fillModeNonSolid` | Polygons as lines and points | `22` |

### 1.1-opt

| Feature | What it is | Folder |
|---|---|---|
| `uniformAndStorageBuffer16BitAccess`, `storagePushConstant16`, `storageInputOutput16` | 16-bit types in uniform buffers, push constants and between the stages | `14` |

### 1.2-opt

| Feature | What it is | Folder |
|---|---|---|
| `shaderFloat16` | 16-bit floats, calculated in 32 bits | `14` |
| `uniformAndStorageBuffer8BitAccess`, `storagePushConstant8` | 8-bit types in uniform buffers and push constants | `14` |
| `bufferDeviceAddressCaptureReplay` | Asks for the same address again | `15` |
| `descriptorIndexing` | All of the next ones, as `VK_EXT_descriptor_indexing` asks | `16` |
| `shaderUniformBufferArrayNonUniformIndexing`, `shaderSampledImageArrayNonUniformIndexing`, `shaderStorageBufferArrayNonUniformIndexing`, `shaderStorageImageArrayNonUniformIndexing`, `shaderInputAttachmentArrayNonUniformIndexing`, `shaderUniformTexelBufferArrayNonUniformIndexing`, `shaderStorageTexelBufferArrayNonUniformIndexing` | Index that is different in each invocation | `16` |
| `descriptorBindingUniformBufferUpdateAfterBind`, `descriptorBindingSampledImageUpdateAfterBind`, `descriptorBindingStorageImageUpdateAfterBind`, `descriptorBindingStorageBufferUpdateAfterBind`, `descriptorBindingUniformTexelBufferUpdateAfterBind`, `descriptorBindingStorageTexelBufferUpdateAfterBind`, `descriptorBindingUpdateUnusedWhilePending` | Update of sets that are already bound | `16` |
| `descriptorBindingPartiallyBound`, `descriptorBindingVariableDescriptorCount`, `runtimeDescriptorArray` | Sets that are not full, and arrays without a fixed size | `16` |
| `drawIndirectCount` | Number of draws read from a buffer | `17` |
| `shaderOutputViewportIndex`, `shaderOutputLayer` | Viewport and layer selected by the vertex shader | `18` |
| `samplerFilterMinmax` | Minimum and maximum instead of the average | `20` |
| `vulkanMemoryModelAvailabilityVisibilityChains` | Availability and visibility in several steps | only turned on |

### 1.3

| Feature | What it is | Folder |
|---|---|---|
| `bufferDeviceAddress` | Pointers to buffers in the shaders | `01` |
| `robustImageAccess` | Image accesses outside of the image are safe | `02` |
| `pipelineCreationCacheControl` | The application can refuse to wait for the compiler | `02` |

Without a feature bit: pipeline creation feedback (`VK_EXT_pipeline_creation_feedback`), `02`.

### 1.3-opt

None.

### 1.4

| Feature | What it is | Folder |
|---|---|---|
| `variablePointers`, `variablePointersStorageBuffer` | Pointers that are only known when the shader runs | `03` |
| `pipelineRobustness` | Robustness chosen for each pipeline | `04` |
| `maintenance6` | Status of each bind, draws without an index buffer | `05` |
| `shaderInt8`, `shaderInt16` | 8 and 16-bit integers | `09` |
| `storageBuffer8BitAccess`, `storageBuffer16BitAccess` | 8 and 16-bit types in storage buffers | `09` |
| `dynamicRenderingLocalRead` | Reads the attachments inside of dynamic rendering | `11` |

Without a feature bit:

| What | Before | Now | Folder |
|---|---|---|---|
| `maxColorAttachments`, `maxFragmentOutputAttachments` | 4 | 8 | `10` |
| `maxPushConstantsSize` | 128 | 256 | `08` |
| `maxUniformBufferRange` | 16 KiB | 64 KiB | `08` |
| `maxBoundDescriptorSets` | 4 | 7 | `08` |
| `maxPerStageDescriptorUniformBuffers` | 13 | 15 | `08` |
| `maxComputeWorkGroupInvocations` | 128 | 256 | `08` |
| `timestampComputeAndGraphics` | no | yes, with our firmware and kernel | `12` |
| Queue family that only does transfers | no | yes | `07` |

### 1.4-opt

| Feature | What it is | Folder |
|---|---|---|
| `hostImageCopy` | Image copies made by the CPU. 1.4 asks for this or for the queue family for transfers | `15` |
| `rectangularLines`, `smoothLines` | Lines that are rectangles, also with smooth edges | `22` |
| `stippledRectangularLines`, `stippledBresenhamLines`, `stippledSmoothLines` | The same lines, and Bresenham lines, with a stipple pattern | `22` |

### Subgroups

Not feature bits, but properties. Vulkan 1.4 does not require them, the Roadmap 2022 profile does.

| What | Before | Now | Folder |
|---|---|---|---|
| `subgroupSupportedStages` | compute | compute and fragment | `30` |
| `subgroupSupportedOperations` | no quad operations | with quad operations | `30` |

### Not a feature

- `VK_ERROR_DEVICE_LOST` after a GPU reset (`06`).
- `flat` inputs of clipped triangles, and the first instance of indirect draws at an address that is not aligned (`22`).
- The image of a render that runs out of parameter memory (`28`).
- The alpha that the blending uses, if the shader leaves another component of the color undefined (`29`).
- Atomics and stores past the end of a texel buffer no longer change other memory (`02`).
- Four compiler bugs with pointers and coherent accesses (`01`).

## What these patches do not add

The lists below are of these patches alone. [`../patchs-performance`](../patchs-performance/README.md) adds some of it: most of the
`VK_EXT_extended_dynamic_state3` list, `extendedDynamicState2LogicOp`, `EXT_vertex_input_dynamic_state`, `EXT_depth_clip_control`,
`EXT_multi_draw`, `EXT_rasterization_order_attachment_access`, `EXT_graphics_pipeline_library` with `KHR_pipeline_library`, and
`EXT_multisampled_render_to_single_sampled`.

### Features of Vulkan 1.x that are still off

All of them are optional. The reasons come from the code and from the descriptions of the hardware, not from tests.

| Version | Feature | Why |
|---|---|---|
| 1.0-opt | `geometryShader`, `tessellationShader`, `shaderTessellationAndGeometryPointSize` | No confirmed support in the hardware. Only with compute shaders, large and slow |
| 1.0-opt | `shaderFloat64` | No support found in the hardware. Only by emulation, slow |
| 1.0-opt | `textureCompressionBC` | Mesa has the codes of the formats, but nothing says that these GPUs have them (Q60) |
| 1.0-opt | `depthBounds` | No field for it was found (Q61) |
| 1.0-opt | `pipelineStatisticsQuery` | The counters are not known (Q59) |
| 1.0-opt | `shaderResourceResidency` | No way was found to know in a shader that a part has no memory |
| 1.0-opt | `sparseResidency8Samples`, `sparseResidency16Samples` | **Not possible:** the maximum is 4 samples |
| 1.1-opt | `multiviewGeometryShader`, `multiviewTessellationShader` | Need the shaders above |
| 1.1-opt | `protectedMemory` | **Not possible now:** the kernel and the firmware have no protected memory |
| 1.2-opt | `shaderBufferInt64Atomics`, `shaderSharedInt64Atomics` | Only 32-bit atomics were found. Maybe with a lock |
| 1.2-opt | `bufferDeviceAddressMultiDevice` | **Not possible:** there is only one GPU |
| 1.3-opt | `textureCompressionASTC_HDR` | The GPUs have ASTC, but nothing says that they have HDR |
| 1.4-opt | `pipelineProtectedAccess` | Needs `protectedMemory` |

The driver does not report `VK_EXT_ycbcr_2plane_444_formats` either, which is optional in 1.3.

What works only in part:

- `dynamicRenderingLocalRead` only reads colour attachments with one sample. 1.4 allows this.
- `residencyStandard*BlockShape`, `residencyAlignedMipSize` and `residencyNonResidentStrict` are off.

### Extensions

The driver has these extensions, but not these features of them:

- `VK_EXT_robustness2`: `robustImageAccess2`. `robustBufferAccess2` is in `36`, which only ran on the BXE-2-32
- `VK_EXT_extended_dynamic_state3`: `TessellationDomainOrigin`, `DepthClampEnable`, `PolygonMode`, `LogicOpEnable`, `ColorBlendEnable`, `ColorBlendEquation`, `ColorWriteMask`, `RasterizationStream`, `ConservativeRasterizationMode`, `ExtraPrimitiveOverestimationSize`, `DepthClipEnable`, `SampleLocationsEnable`, `ColorBlendAdvanced`, `ProvokingVertexMode`, `LineRasterizationMode`, `LineStippleEnable`, `DepthClipNegativeOneToOne`, `ViewportWScalingEnable`, `ViewportSwizzle`, `CoverageToColorEnable`, `CoverageToColorLocation`, `CoverageModulationMode`, `CoverageModulationTableEnable`, `CoverageModulationTable`, `CoverageReductionMode`, `RepresentativeFragmentTestEnable`, `ShadingRateImageEnable`
- Others: `shaderFmaFloat16`, `shaderFmaFloat64`, `extendedDynamicState2LogicOp`, `extendedDynamicState2PatchControlPoints`, `memoryMapRangePlaced`, `transformFeedbackPreservesProvokingVertex`, `workgroupMemoryExplicitLayout8BitAccess`, `workgroupMemoryExplicitLayout16BitAccess`

The driver does not have these 121 `KHR` and `EXT` device extensions of `vk.xml`. They were not studied one by one.
Extensions that are now in a version of Vulkan, or that another one replaced, are not in the list.

<details>
<summary>List</summary>

- **Ray tracing:** `KHR_acceleration_structure`, `KHR_ray_tracing_pipeline`, `KHR_ray_query`, `KHR_deferred_host_operations`, `KHR_ray_tracing_maintenance1`, `KHR_ray_tracing_position_fetch`, `EXT_ray_tracing_invocation_reorder`, `KHR_opacity_micromap`
- **Video:** `KHR_video_queue`, `KHR_video_decode_queue`, `KHR_video_encode_h264`, `KHR_video_encode_h265`, `KHR_video_decode_h264`, `KHR_video_decode_h265`, `KHR_video_encode_queue`, `KHR_video_decode_av1`, `KHR_video_encode_av1`, `KHR_video_decode_vp9`, `KHR_video_maintenance1`, `KHR_video_encode_intra_refresh`, `KHR_video_encode_quantization_map`, `KHR_video_maintenance2`, `KHR_video_encode_feedback2`
- **Shaders:** `EXT_shader_stencil_export`, `KHR_shader_bfloat16`, `KHR_shader_clock`, `KHR_shader_constant_data`, `KHR_shader_abort`, `EXT_shader_image_atomic_int64`, `KHR_shader_quad_control`, `EXT_fragment_shader_interlock`, `EXT_shader_atomic_float`, `EXT_shader_atomic_float2`, `EXT_shader_split_barrier`, `KHR_fragment_shader_barycentric`, `EXT_mesh_shader`, `EXT_shader_tile_image`, `KHR_shader_maximal_reconvergence`, `EXT_shader_module_identifier`, `EXT_shader_object`, `KHR_cooperative_matrix`, `KHR_compute_shader_derivatives`, `EXT_shader_float8`, `EXT_shader_64bit_indexing`, `EXT_shader_long_vector`, `EXT_shader_uniform_buffer_unsized_array`, `EXT_cooperative_matrix_maintenance1`, `EXT_shader_subgroup_partitioned`, `EXT_shader_ocp_microscaling_types`, `EXT_cooperative_vector`, `EXT_shader_early_and_late_fragment_tests`
- **Rendering:** `EXT_depth_range_unrestricted`, `EXT_conditional_rendering`, `EXT_discard_rectangles`, `EXT_conservative_rasterization`, `EXT_sample_locations`, `EXT_blend_operation_advanced`, `EXT_post_depth_coverage`, `EXT_fragment_density_map`, `KHR_fragment_shading_rate`, `EXT_depth_bias_control`, `EXT_fragment_density_map2`, `EXT_attachment_feedback_loop_layout`, `EXT_vertex_input_dynamic_state`, `EXT_depth_clip_control`, `EXT_multisampled_render_to_single_sampled`, `EXT_primitives_generated_query`, `EXT_multi_draw`, `EXT_subpass_merge_feedback`, `EXT_rasterization_order_attachment_access`, `EXT_legacy_dithering`, `EXT_legacy_vertex_attributes`, `EXT_dynamic_rendering_unused_attachments`, `EXT_attachment_feedback_loop_dynamic_state`, `EXT_multisampled_render_to_swapchain`, `EXT_fragment_density_map_offset`, `EXT_custom_resolve`, `EXT_primitive_restart_index`, `EXT_vertex_address_binding_unrestricted`
- **Images, buffers, memory and descriptors:** `EXT_astc_decode_mode`, `KHR_shared_presentable_image`, `EXT_descriptor_heap`, `EXT_filter_cubic`, `EXT_external_memory_host`, `EXT_memory_priority`, `EXT_ycbcr_image_arrays`, `EXT_texture_compression_astc_3d`, `KHR_device_address_commands`, `EXT_image_compression_control`, `EXT_rgba10x6_formats`, `EXT_image_view_min_lod`, `EXT_pageable_device_local_memory`, `EXT_image_compression_control_swapchain`, `EXT_mutable_descriptor_type`, `KHR_copy_memory_indirect`, `EXT_memory_decompression`, `EXT_image_tiling_control`
- **Presentation:** `KHR_display_swapchain`, `EXT_hdr_metadata`, `EXT_present_timing`, `EXT_frame_boundary`, `KHR_present_mode_fifo_latest_ready`
- **Others:** `KHR_performance_query`, `EXT_validation_cache`, `EXT_pci_bus_info`, `KHR_pipeline_library`, `EXT_graphics_pipeline_library`, `EXT_pipeline_properties`, `EXT_nested_command_buffer`, `KHR_pipeline_binary`, `KHR_calibrated_timestamps`, `EXT_device_generated_commands`, `KHR_device_fault`, `KHR_maintenance8`, `KHR_maintenance9`, `KHR_maintenance10`, `KHR_pipeline_library_group_handles`, `KHR_maintenance11`, `KHR_extended_flags`, `EXT_external_semaphore_drm_syncobj`, `KHR_maintenance12`

</details>

## Known issues

### Of these patches

- **Long strips cost a render.** With a stippled line strip, or primitive restart, each of the assembled lines and polygons
  needs what comes before it. For more than 128 vertices, and for all of the indirect draws, a render before the draw
  writes that to a table (`24-long-strips`), so the current render is split. Without the table the time grows with the
  square of the length: during a transform feedback, with multiview, in secondary command buffers without attachments,
  after 64 Ki vertices of an indirect draw, and after 1 Mi vertices of a direct one (for stippled strips, the sum of all
  of the instances).
- **Stores in the vertex shader are repeated** with the new lines and polygon modes, because each vertex runs several
  times. Vulkan allows it.
- **Wide lines with `BRESENHAM`:** the ones of the hardware, for line topologies, are parallelograms. The lines of polygons
  follow the algorithm, so the ends of the two can differ. Away from the ends of wide lines, at most 76 of 14963 pixels
  of 160 triangles are not the ones of the hardware, and they are one unit away, as Vulkan allows. Some are whole edges of wide lines; why
  the rounding differs there is not known.
- **Indirect draws without an index buffer** are cut at 1048576 indices. All of their vertices are the same, so only a
  point that is drawn more times than that can show it.
- **Sparse resources map all of their size**, even without memory: a buffer of 1 GiB takes 81 ms to create on the BXE and
  53 ms on the BXM.
- **Not tested:** the complete CTS. A sample ran on the BXE-2-32.

### Not caused by these patches

They are in the firmware or in the kernel driver. The questions about the GPU are in [questions.md](../../../docs/questions.md).

- **Power-off between a geometry and its fragment** loses the render, on both GPUs
  ([E071](../../../docs/logRefs/36.29.52.182/E071-power-off-after-geometry.md), Q47). Mesa submits both together, so its
  applications do not take this path. Fixed in the firmware on the BXE
  ([E075](../../../docs/logRefs/36.29.52.182/E075-pm-state-at-power-off.md)), not tested on the BXM.
- **Page faults at address 0 on the BXM**, if the kernel changes the page tables while a job runs. `sparse-image` of
  `vk1.4-options` failed because of this in about one of ten runs. The other tests did not fail
  ([E004](../../../docs/logRefs/36.56.104.183/E004-mmucache-during-a-job.md), Q48).
- **Transfers that hang on the BXM** when more processes use the GPU than it has page catalogue slots (7). The firmware has the
  sequence of the answer to Q51, which did not run on the BXM yet ([E006](../../../docs/logRefs/36.56.104.183/E006-transfers-beside-other-clients.md), Q51).
- **A hang without a page fault** is only detected after 30 s on the BXM. On the BXE it takes 0.1 s to 0.4 s
  ([E070](../../../docs/logRefs/36.29.52.182/E070-faults-and-hangs.md), Q45).

## Build and run

The `meson setup` line is in [`../README.md`](../README.md), "Build for the board". On the board:

```bash
sudo modprobe powervr exp_hw_support=1
export VK_ICD_FILENAMES=$HOME/mesa-dev/share/vulkan/icd.d/powervr_mesa_icd.riscv64.json
export PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1
testGpuFwVulkan all
vk1.4-test                  # see "Testing on a board"
vk1.4-options
```

`MESA_VK_VERSION_OVERRIDE=1.4` reports 1.4 without `../EXP-report-vulkan-1.4`.

To change a patch, commit in `./mesa` and export the commits again:

```bash
cd patchs/patchs-mesa
./apply-patchs.py          # recreates the branch pvr-bxe-2-32 in ./mesa from all the patches
mkdir -p patchs-vk1.4/NN-name
git -C mesa format-patch -o ../patchs-vk1.4/NN-name <last commit before the series>
./apply-patchs.py          # must reproduce the branch
```

The script applies every `patchs-*/NN-*` folder in order and refuses to run if a commit is in no patch. `--force` discards
that commit.

## Status

| Folder | What it does | PC, both GPUs | BXE board | BXM board | CTS |
|---|---|---|---|---|---|
| `01-buffer-device-address` | Four compiler bugs, see below | pass | pass | pass | not run |
| `02-vulkan-1.3-features` | Robustness of images, pipeline creation control and feedback, contents of the robustness buffer | pass | pass | pass | not run |
| `03-variable-pointers` | Pointers to storage buffers that are only known when the shader runs | pass | pass | pass | not run |
| `04-pipeline-robustness` | Robustness chosen for each pipeline and stage | pass | pass | pass | not run |
| `05-maintenance6` | Status of each bind, draws without an index buffer | pass | pass | pass | not run |
| `06-lost-contexts` | `VK_ERROR_DEVICE_LOST` after a GPU reset. Needs a kernel with powervr UAPI 1.2.0; with an older one the driver works as before | pass | pass | pass | not run |
| `07-transfer-queue` | Second queue family, transfer only | pass | pass | pass | not run |
| `08-limits` | Limits of 1.4 | pass | pass | pass | not run |
| `09-small-integers` | 8 and 16-bit integers and their access in buffers | pass | pass | pass | not run |
| `10-color-attachments` | 8 colour attachments | pass | pass | pass | not run |
| `11-local-read` | `dynamicRenderingLocalRead` | pass | pass | pass | not run |
| `12-timestamps` | Timestamp queries. Needs our firmware and a kernel with powervr UAPI 1.2.0; without them the driver reports no timestamps | pass | pass | pass | not run |
| `13-sparse` | Sparse binding, optional in Vulkan 1.4, see "Sparse binding" | no crash, see below | pass | pass | not run |
| `14-small-types-and-queries` | 64-bit integers, 16-bit floats, 8 and 16 bits in uniform buffers, push constants and between the stages, inherited queries | no crash | pass | pass | not run |
| `15-astc-and-host-copy` | ASTC formats, copies made by the CPU, buffer addresses that can be asked for again | no crash | pass | pass | not run |
| `16-descriptor-indexing` | Descriptor indexing | no crash | pass | pass | not run |
| `17-draw-indirect-count` | Number of indirect draws read from a buffer | no crash | pass | pass | not run |
| `18-viewports-and-layers` | 16 viewports, and viewport and layer selected by the vertex shader | no crash | pass | pass | not run |
| `19-blend-and-multisample` | Dual source blending, storage images with several samples | no crash | pass | pass | not run |
| `20-samples-and-samplers` | Different sample counts without attachments, minimum and maximum filters, minimum LOD | no crash | pass | pass | not run |
| `21-sparse-images` | Images that are partially resident, also with 2 and 4 samples, and resources that share memory | no crash | pass | pass | not run |
| `22-lines-and-polygons` | Rectangular, smooth and stippled lines, polygons as lines and points. Also two fixes: the first instance of indirect draws, and `flat` inputs of clipped triangles | no crash | pass | pass | not run |
| `23-capture-assembled-primitives` | Transform feedback with the lines and polygons of `22-*` | no crash | pass | pass | not run |
| `24-long-strips` | Long stippled strips and long draws with primitive restart in linear time | no crash | pass | pass | not run |
| `25-bresenham-polygons` | Polygons as Bresenham lines | no crash | pass | pass | not run |
| `26-null-index-buffer` | Indirect draws without an index buffer do not read after the end of the zeros | no crash | pass | pass | not run |
| `27-xfb-16bit-outputs` | Transform feedback of 16-bit outputs | no crash | pass | pass | not run |
| `28-partial-render` | Bug of the driver: renders that run out of parameter memory lost what was in the tiles, see below | no crash | pass | pass | not run |
| `29-nir-validation` | What a debug build rejected in `14`, `20` and `27`, and the blending of colors with an undefined component | pass | pass | pass | not run |
| `30-fragment-subgroups` | Subgroup operations in fragment shaders, and quad operations. Needs `patchs-bug-fix/04-fine-derivatives` | pass, see "Subgroups" | pass | not run | not run |
| `31-byte-count-draws` | Bug of the driver: `vkCmdDrawIndirectByteCountEXT()` lost what was drawn before in the render, and crashed in a secondary command buffer. Found by the CTS | not run | pass | not run | pass, one case |
| `32-null-descriptors` | Loads of a null texel buffer without a format returned (0, 0, 0, 1), and not zero. Found by the CTS | not run | pass | not run | pass, 64 cases |
| `33-index-buffer-bounds` | Draws read indices after the end of the index buffer, which could fault the GPU. Found by the CTS | not run | pass | not run | pass, 3 cases |
| `34-4444-formats` | `A4R4G4B4` and `A4B4G4R4` with the hardware format of `B4G4R4A4`. Opaque black borders have a place of their own in the table (`docs/logRefs/36.29.52.182/E089-4444-formats.md`) | not run | pass | not run | pass, 880 cases |
| `35-vertex-buffer-bounds` | Bugs of the driver: a null vertex buffer crashed with `nullDescriptor`, and the size of `vkCmdBindVertexBuffers2()` was not respected | not run | pass | not run | pass |
| `36-robust-buffer-access2` | Buffers out of bounds read exactly zero, component by component (`docs/logRefs/36.29.52.182/E099-robust-buffer-access2.md`) | not run | pass | not run | pass, the sample of `robustness` |
| `../EXP-enable-4444-formats` | Turns on `VK_EXT_4444_formats` | not run | pass | not run | pass, 880 cases |
| `../EXP-enable-buffer-device-address` | Turns on `bufferDeviceAddress` | pass | pass | pass | not run |
| `../EXP-enable-fragment-subgroups` | Reports the fragment stage and the quad operations of `30` | pass, see "Subgroups" | pass | not run | not run |
| `../EXP-enable-optional-features` | Turns on the features of `14-*` to `20-*` and `22-*` | no crash | pass | pass | not run |
| `../EXP-enable-robust-buffer-access2` | Turns on `robustBufferAccess2` | not run | pass | not run | pass, the sample of `robustness` |
| `../EXP-enable-sparse` | Turns on `sparseBinding`, and partial residency of buffers and images | no crash, see below | pass | pass | not run |
| `../EXP-enable-vulkan-1.3-features` | Turns on `robustImageAccess`, `pipelineCreationCacheControl` and `VK_EXT_pipeline_creation_feedback` | pass | pass | pass | not run |
| `../EXP-enable-vulkan-1.4-features` | Turns on the features of `03`, `04`, `05`, `09` and `11` | pass | pass | pass | not run |
| `../EXP-queue-sparse-binds` | Sparse binds in the kernel, in the order of the queue, if it has `DRM_IOCTL_PVR_VM_BIND` | not run | pass | not run | not run |
| `../EXP-native-float16` | 16-bit floats with `F16SOP`, two operations in one instruction, see below | not run | pass | not run | not run |
| `../EXP-framebuffer-compression` | `PVR_DEBUG=fbc` compresses color attachments, see below. Without it nothing changes | not run | pass, no gain in time | not run | not run |
| `../EXP-report-vulkan-1.4` | Reports 1.4, only for the BVNC of these two GPUs. Needs the other `EXP-*`, except the ones for sparse and for the optional features | pass | pass | pass | not run |

The `EXP-*` folders keep the features off until they are proven. When a series passes the CTS on both
boards, move its patch to the end of the numbered folder. Until then, test in a separate clone: after
`--exp`, a normal run on the same tree refuses to continue, because the enable commits are in no
numbered patch.

```bash
git clone --shared mesa /tmp/mesa-exp
./apply-patchs.py --tree /tmp/mesa-exp --exp all
```

Use `--exp all`. The ones for sparse, for the optional features and for Vulkan 1.4 change lines that are next
to each other, so they do not apply alone.

The numbered patches change behaviour even with the features off:

- the queue family for transfers, the new limits, the 8 colour attachments and, if the firmware and the
  kernel support them, the timestamps are always reported;
- a GPU reset is now reported to the application, if the kernel supports it;
- shaders that use the Vulkan memory model now bypass the cache for coherent accesses;
- with `robustBufferAccess`, every texel buffer access is bounds-checked, which costs some speed;
- the default values for vertex attributes out of bounds are now in the right place. The test did not
  reach them: with one vertex buffer that is too small, both drivers read the first vertex again,
  which the specification allows.

### `bufferDeviceAddress`

Mesa commit `3aacc324bc07` (2026-01-15) turned the feature off because it "is causing crashes in
multiple CTS tests". The tests it took off the BXS-4-64 list are all `dEQP-VK.ssbo.phys.layout.*`,
mainly row-major matrices inside arrays.

**A bug that fits was found and fixed** (`0003-pco-reindex-after-copying-the-sources-of-vecs.patch`). A
shader that writes a value of such an array and later writes the same value to another place had a
page fault, always, on both GPUs. The fault address was `0x8042f40000`, and `0x42f40000` is 122.0, a
value that the shader was storing: the register allocator had put the data over the address. The bug
is in Mesa main and is not limited to pointers. Only the CTS can tell if this was the whole reason.

Reading the generated code showed three other bugs, now fixed:

- fragment shader helper invocations wrote to memory through pointers;
- loops that wait for another invocation to write to memory were deleted;
- `coherent` was ignored in shaders that declare the Vulkan memory model. This one affects normal
  storage buffers too. It was seen in the generated code only: the message passing test passes with
  the old driver as well.

### Rest of 1.3

- **`robustImageAccess`:** storage images and texel fetches are compared with the image size in the
  shader. Before, image atomics had no check at all.
- **Texel buffers:** atomics and stores past the end changed memory outside the buffer even with
  `robustBufferAccess` (128 words in the test, on both boards). They are now checked like the images.
- **Creation control:** with these patches alone the driver never looks pipelines up in the cache, so
  `FAIL_ON_PIPELINE_COMPILE_REQUIRED` always answers `VK_PIPELINE_COMPILE_REQUIRED`. `../patchs-performance/01-pipeline-cache`
  changes that.
- **4444 formats:** the border colour table (`vulkan/pvr_arch_border.c`) has one entry for each hardware format,
  and the swizzle comes after it. Opaque black is another value for the formats with the alpha in the high bits, so
  `34-4444-formats` puts it in the place of opaque black for integers, which no format of four bits uses.
- **Border colors of ASTC:** the GPU reads them as four 16-bit UNORM values, also for the sRGB formats, measured on the
  BXE-2-32 (`docs/logRefs/36.29.52.182/E082-cts-sample.md`). ETC2 has 8 bits.

### Rest of 1.4

- **Variable pointers:** only for storage buffers and shared memory, as 1.4 asks. A pointer is a buffer
  index and an offset, so a select between two buffers works.
- **`maintenance6`:** a draw without an index buffer reads index 0. An indirect one reads from a buffer
  of zeros of 256 KiB, so its index range has that limit.
- **Lost contexts:** the driver asks the kernel after a wait and after a submission that fails.
- **8 and 16-bit integers:** the arithmetic is done in 32 bits. Stores use the size field of the
  instruction and do not touch the neighbours. In shared and scratch memory each small component takes
  32 bits.
- **Colour attachments:** the driver already handled 8 and only reported 4. What does not fit in the
  output registers goes to tile buffers.
- **Local read:** colour attachments with one sample. Depth, stencil and multisampled attachments are
  reported as not supported, which 1.4 allows. Outputs move to their attachment after alpha to coverage,
  because that uses the alpha of location 0.
- **Version:** `--exp all` reports 1.4 only if the firmware and the kernel have timestamps, which 1.4 requires, and 1.3
  if they do not. Both cases were tested on the two boards. It is for tests only.

### Timestamps

The shaders cannot read a timer: the special register `timer_80ns` (`pco/pco_isa.py`) and the one after it
are always 0 on both GPUs. The firmware can, so it writes the timestamps
([E072](../../../docs/logRefs/36.29.52.182/E072-timestamps.md)):

- `vkCmdWriteTimestamp2` adds a compute job that does nothing and has the address of the query. The
  firmware writes the time when that job ends. The job waits for all the work before it, and the work
  after it waits for the job, so that a pair of timestamps measures what is between them. This also means
  that timestamps make the GPU do less at the same time.
- Inside of a render, they are written when the render ends, because the tiles are only processed then.
- The unit is the nanosecond and the clock is `CLOCK_MONOTONIC_RAW`, so the time goes on after a power-off.
- The queue family for transfers has no timestamps, which Vulkan allows.

They need the three parts together: the firmware of this repository,
`patchs-linux/patchs-vk1.4/02-wait-for-fw-boot` and `03-job-timestamp`. If one is missing,
`timestampValidBits` is 0.

### Sparse binding

Vulkan 1.4 does not require it. The `sparse` test of `testGpuFwVulkan` does. No change of the kernel is needed: the
`VM_MAP` ioctl of powervr already replaces what is mapped in a range.

- **Buffers and images** can be partially resident, and two resources can use the same memory.
- **Image blocks:** in the layout of the hardware, the texels in the same 64 KiB are always a rectangle or a
  box. Half of the formats have it in the other direction than the standard blocks, so
  `residencyStandard2DBlockShape` and the rest are off. The levels that are smaller than a block are the mip
  tail. The hardware aligns layers to 4 KiB only, so the offsets of opaque binds are not the ones in memory.
- `shaderResourceResidency` is off: no way was found to know in a shader that a part has no memory.
- The block is 64 KiB. A resource can start at any block of the memory.
- All the address space of the resource is always mapped. Where there is no memory, the driver maps one
  buffer of 2 MiB that all the sparse resources of the device share. So an access to a part without
  memory does not fault, but it reads undefined values: `residencyNonResidentStrict` is off.
- That costs page tables and time for the whole size, even if no memory is bound: a buffer of 1 GiB takes
  81 ms to create on the BXE and 53 ms on the BXM.
- The CPU does the binds, in `pvr_driver_queue_submit()`, after it waits for the semaphores. The common code
  of Mesa has a thread for a wait that would block, so `vkQueueBindSparse` returns at once.
- With `EXP-queue-sparse-binds` and a kernel with `patchs-linux/patchs-vk1.4/05-vm-bind`, the kernel does
  the binds after the semaphores that they wait for, and the CPU does not wait.
- Freeing memory that is still bound is safe: the mapping keeps it until the resource is destroyed or the
  block is bound again.

On a PC without a GPU, `vk1.4-test` stops at its first bind, because `drm-shim` does not have the
synchronization ioctls that it needs. The binds were tested only on the boards.

### Optional features

What the hardware does not do is done in the shaders. Where that has a cost or a limit:

- **Descriptor indexing:** sets that can be updated after they are bound, and sets with a variable count, stay in
  memory, and the shader loads their descriptors. The texture state must be in registers that all the invocations
  of a group share, so different textures in a group are used one after the other, in a loop.
- **Viewports:** the hardware reads only one. The vertex shader transforms the position to a viewport that contains
  all of them, and the fragment shader removes what is outside of the scissor or of the depth range.
- **Minimum and maximum filters:** the shader reads each texel. Only if the application enables the feature, but then
  every texture instruction with a sampler that is not known has the extra code.
- **Lines and polygons:** the hardware fills triangles, and its lines are parallelograms or Bresenham lines. For the
  rest, the draw becomes a list of triangles without vertex buffers. The vertex shader finds the primitive, reads
  the indices and attributes from memory, and runs the code of the application for all of its vertices. Known limits:
  - each vertex of the application runs several times, so stores of the vertex shader are repeated;
  - with a stippled line strip, or with primitive restart, each line needs what comes before it. For long draws, a pipeline
    with the same vertex shader, one invocation for each instance and no rasterization writes the start and the length of
    the strip for each vertex, in a render before the draw. The times are in "Testing on a board";
  - the transform feedback captures the original primitives with a second pipeline, without rasterization
    (`23-capture-assembled-primitives`), so each draw is done twice while it is active;
  - for polygons with `BRESENHAM`, the fragment shader selects the pixels of the line, from triangles that are a bit larger.
- **Render out of parameter memory:** the firmware renders what there is, and goes on after that. The driver gave it the
  load operations again as the program that restores the tiles, so what was there was cleared. Now a partial render always
  stores the tiles to the scratch buffer and loads them from there
  ([E073](../../../docs/logRefs/36.29.52.182/E073-partial-render-mesa.md)).

What is still off is in "What these patches do not add".

### 16-bit floats

`14-small-types-and-queries` calculates them in 32 bits and rounds after each operation. `../EXP-native-float16` uses `F16SOP`, which does two
operations of 16 bits in the time of one of 32. Each result is rounded once in both cases, so the results are the same.

- On the BXE-2-32 the loop of `perf-test half` takes 240 ms instead of 401 ms ([E079](../../../docs/logRefs/36.29.52.182/E079-native-float16.md)).
- Additions, products, their sums, minimum, maximum, negation, absolute value and saturation are done like this. `ffma`, divisions, functions
  and comparisons use 32 bits.
- Shaders that ask to keep 16-bit denormals, or to round towards zero, use 32 bits for everything.

### Framebuffer compression

With `PVR_DEBUG=fbc`, `../EXP-framebuffer-compression` lets the PBE compress color attachments without losses. The memory does not get smaller.

- Only 2D images with one level, layer and sample, up to 32 bits per texel, at least 16x16, optimal tiling, and usage as color
  attachment and sampled (and input attachment) only.
- **Off by default, for two reasons.** It is not faster in the test that was written for it (`fb-time`), see
  [E080](../../../docs/logRefs/36.29.52.182/E080-framebuffer-compression.md). And a render area that does not start and end at multiples of 16
  loses the pixels around it in the same block, if the attachment is not loaded (`VK_ATTACHMENT_LOAD_OP_CLEAR` or `DONT_CARE`).
- Resolves that use the transfer hardware do not write the format: do not resolve into such an image.

### Subgroups

In compute shaders the invocations of a subgroup exchange values in the shared memory. Fragment shaders have none, so
`30-fragment-subgroups` uses two other things that the compiler already had:

- **The link register** is common to the 32 instances of a task, and only the first active instance that runs `setl`
  writes it. A loop selects the active instances one by one, and each gives its value to all of the others. The register
  holds 31 bits, so a value of 32 bits goes in two halves.
- **The fine derivatives** give the difference between two fragments of the quad. The quad operations use them to
  calculate the value of the other fragment, also in two halves, because floats are exact for integers of 16 bits.

In compute shaders the quad operations are shuffles.

- **Cost:** the time of `subgroupAdd()`, a ballot or a shuffle grows with the number of active invocations.
  `subgroupBroadcast()`, `subgroupBroadcastFirst()`, `subgroupElect()`, the votes and the quad operations have no loop.
- **Helper invocations** take part in the operations, which Vulkan allows.

On the BXE-2-32 the `sg-*` tests of `test/vk1.4-options` confirm what the code assumes
([E078](../../../docs/logRefs/36.29.52.182/E078-fine-derivatives.md)): `setl` and `savl` work in fragment shaders as they do in compute
shaders, the fine derivatives are exact for integers up to 65535, and the four fragments of a quad have consecutive numbers. It needs
`patchs-bug-fix/04-fine-derivatives`: without it, the quad operations are wrong. **Not tested on the BXM-4-64.**

With zink from the same Mesa and `--exp all`, both boards report OpenGL 3.3 (core and compatibility) and OpenGL ES 3.1.
OpenGL 4.0 needs tessellation.

### Testing on a board

2026-12-24, with version 0.3 of `testGpuFwVulkan`. Linux `7.4.0-00022-gc83ecaf35c99`, firmware built from commit
`1883554` of this repository, one run of each:

| Driver | `testGpuFwVulkan all`, BXE and BXM | `test/vk1.4-test`, BXE and BXM |
|---|---|---|
| Before this work (`patchs-bug-fix` only) | 49 pass, 0 fail, 2 skip, 0 resets | texel buffers fail, new features skipped |
| Numbered patches | 49 pass, 0 fail, 2 skip, 0 resets | all pass, new features skipped |
| Numbered patches and `--exp all` | 51 pass, 0 fail, 0 skip, 0 resets | all 28 pass, 0 resets |

`test/vk1.4-options` tests the optional features: all of its results are pass on both boards (41, and `formats-4444`, which only ran on the BXE), with and
without robustness (`NOROB=1`), except `sparse-image` on the BXM, see "Known issues". `ONLY=names` chooses the tests, because all of them together need more than one
minute on the BXE.

The last two lines are with the firmware of `src/` that has timestamps, and the kernel module that has
them (UAPI 1.2.0, called 1.3.0 on that day). `req-features` and `req-limits` find the 65 features that `vk.xml` requires without conditions in 1.0 to
1.4, and the limits. With the older firmware or kernel, `req-limits` fails because of
`timestampComputeAndGraphics`.

The time of a draw with a single strip, on the BXE and the BXM:

| Vertices | Stippled line strip, before | After | Triangle strip with restart, as lines, before | After |
|---|---|---|---|---|
| 1024 | 543, 455 ms | 16, 14 ms | 190, 161 ms | 19, 17 ms |
| 4096 | 8590, 7195 ms | 53, 48 ms | 2873, 2434 ms | 67, 62 ms |
| 16384 | not run | 200, 187 ms | reset | 258, 240 ms |
| 262144 | not run | 3.2, 3.0 s | not run | 4.1, 3.8 s |

`vk1.4-test` has other modes, chosen with environment variables:

| Mode | Result on both boards |
|---|---|
| `PIPEROB=1`: robustness off in the device, on in the pipelines | same as without it |
| `PIPEROB=2`: on in the device, off in the pipelines | `texel-buffer` and `vertex-attr` fail, as they must |
| `DRIFT=50`: timestamps against the clock of the CPU, for 50 s | no drift that can be measured |
| `LOST=1`: page fault, with a kernel with UAPI 1.2.0 | the wait, the next submission and `vkDeviceWaitIdle` give `VK_ERROR_DEVICE_LOST` |

`testGpuFwVulkan` uses few of the new features, so `test/vk1.4-test.c` does: it runs shaders and checks
the memory they wrote. Build it, and `vk1.4-options`, with `make -C patchs-vk1.4/test`.

**Fixed in `22-lines-and-polygons`:** `flat` inputs of the fragment shader had a wrong value when the triangle was
clipped. The compiler lost the interpolation of the vertex shader outputs, so the hardware interpolated them.

### Testing on a PC, without a GPU

Build Mesa for x86-64 with `-Dtools=drm-shim -Dbuildtype=debugoptimized -Db_ndebug=false`, preload the
powervr `drm-shim` library and choose the GPU with `PVR_SHIM_DEVICE_BVNC=36.29.52.182` or
`36.56.104.183`. Creating a pipeline then runs the whole compiler, with the NIR validation, and
`PCO_DEBUG_PRINT=cs,nir` prints the result. It finds compiler crashes and wrong code. It does not
execute shaders, so it says nothing about the GPU.

Results, for each GPU, with all the patches: 49 of 49 shaders with pointers and coherent accesses, and 62 of 62 with
images and texel buffers, in three robustness settings. In the generated code all 77 image and texel
buffer accesses are inside a bounds check with robustness on, and none with it off.

The driver with all the patches (`--exp all`) also cross-compiles for riscv64 with GCC 14. With
`-Dmesa-clc=system -Dprecomp-compiler=system`, put `mesa_clc`, `vtn_bindgen2`, `pco_clc` and
`pdsc_precomp` from the x86-64 build of the same tree in `PATH`.

## What is missing

- **The CTS.** There is no complete run on these GPUs, not even without these patches, so the failures of the driver from before come
  first (`ci/deqp-pvr-vk.toml` of Mesa, `docs/acceptance-tests/mesa-cts.rst`). The groups for each folder are below. The first one to
  run is `ssbo.phys.layout.*`: its failures are why Mesa turned `bufferDeviceAddress` off.
- **The newer tests on the BXE-2-32**, see "Summary".
- **Subgroups in fragment shaders, and quad operations** (`30-fragment-subgroups`) have not run on the BXM-4-64, see "Subgroups".

| Folder | CTS groups (`dEQP-VK.`) |
|---|---|
| `01` | `ssbo.phys.layout.*`, `binding_model.buffer_device_address.*`, `memory_model.*` |
| `02` | `robustness.*`, `pipeline.*.creation_*` |
| `03` | `spirv_assembly.*.variable_pointers.*` |
| `04`, `05` | `robustness.pipeline_robustness.*` |
| `06` | none: the `hwr` group of `testGpuFwVulkan` |
| `07` | `api.copy_and_blit.*` |
| `08` | `api.info.*`, `binding_model.*` |
| `09` | `spirv_assembly.*.8bit_storage.*`, `*.16bit_storage.*` |
| `10` | the groups with several attachments |
| `11` | `dynamic_rendering.*local_read*` |
| `12` | `pipeline.*.timestamp.*` |
| `13`, `21` | `sparse_resources.*`, `api.buffer.*` |
| `14` to `20`, `22` to `27` | `descriptor_indexing.*`, `rasterization.*`, `texture.filtering_minmax.*`, `draw.*`, `image.host_image_copy.*`, `pipeline.*.multisample.*` |
| `../EXP-report-vulkan-1.4` | `info.*` |

## Notes for who changes the code

- **8 and 16-bit stores.** Never read, change and write back the whole word: two invocations that
  write neighbouring bytes would lose data. Lower the arithmetic to 32 bits
  (`nir_lower_bit_size`) and use the size field of the store instruction.
- **Registers.** The limits of 1.4 need more shared registers, and the BXE has fewer than the BXM.
- **Shaders that assemble primitives.** If one end of a line is behind the viewer, its four corners are not a
  rectangle, so the shader must clip the line before it makes them, see `pco/pco_nir_prim.c`.
- **`maxPerStageResources`** does not have to be 200: the specification asks for the smaller of 200 and the sum
  of the other limits per stage.
- **`pvr_device_is_conformant()`**: do not add these GPUs. That needs a Khronos submission.
