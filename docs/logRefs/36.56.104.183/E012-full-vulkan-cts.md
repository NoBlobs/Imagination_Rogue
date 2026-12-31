<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E012: full Vulkan CTS (`vk-default`)

2026-12-30. BXM-4-64 (`36.56.104.183`, SpacemiT K3 Pico-ITX, 1 GHz), Linux 7.4 with `patches/patches-linux`, free firmware v1.2, Mesa `f725b21c8d5` with all patches (`--exp all`, including `16-register-copies`).

## Question

What is the full Vulkan CTS (`vk-default`, 3,214,543 cases) pass rate on the BXM-4-64, and which failure families remain to investigate?

## Method

Ran the complete `mustpass/main/vk-default` list via `cts-run.py` split across 6 concurrent shards (`--step 6 --first 0..5 --stall 180`). Total wall time after resume: 10,794 s (~3h), with 44 recovered GPU resets in `dmesg`.

## Results

| Status | Count |
|---|---:|
| **Pass** | **695,175** (99.94% of executed) |
| NotSupported | 2,518,932 |
| Fail | 299 |
| Crash | 72 |
| DeviceLost | 30 |
| Timeout | 26 |
| QualityWarning | 9 |
| **Total** | **3,214,543** (100.00%) |

## Failure families

403 of the 436 non-Pass cases are shared identically with the BXE-2-32 ([E102](../36.29.52.182/E102-full-vulkan-cts.md)):

| Count | Status | Family |
|---:|---|---|
| 60 | Fail | `dEQP-VK.api.copy_and_blit.core.use_after_copy.*` |
| 57 | Fail | `dEQP-VK.renderpasses.dynamic_rendering.*` (`35 primary_cmd_buff` + `22 graphics_pipeline_library`) |
| 52 | Fail | `dEQP-VK.pipeline.*.multisample` (`26 fast_linked` + `20 monolithic` + `6 pipeline_library`) |
| 50 + 1 | Fail / DeviceLost | `dEQP-VK.subgroups.vote.*` (`46 frag_helper` + `2 graphics` + `2 ext_shader_subgroup_vote` + `1 DeviceLost`) |
| 43 + 6 + 1 | Crash / Fail / QW | `dEQP-VK.pipeline.pipeline_library.graphics_library` |
| 32 | Fail | `dEQP-VK.robustness.bind_index_buffer2` (16) + `dEQP-VK.robustness.index_access.*` (16) |
| 27 | Crash | `dEQP-VK.transform_feedback.simple*.backward_dependency*` + `draw_indirect_counter_resubmit` |
| 24 | Timeout | `dEQP-VK.api.buffer_memory_requirements.create_sparse_binding*` |
| 20 | Fail | `dEQP-VK.draw.renderpass.multi_draw` |
| 12 | Fail | `dEQP-VK.spirv_assembly.instruction.{graphics,compute}` (`8 + 4`) |
| 4 | Fail | `dEQP-VK.glsl.builtin.precision_fp16_storage16b` |
| 2 | Timeout | `dEQP-VK.ssbo.phys.layout.*` |
| 2 | Fail | `dEQP-VK.api.info.vulkan1p{3,4}_limits_validation` |
| 2 | Fail | `dEQP-VK.texture.multisample.invalid_sample_index` |
| 8 | QualityWarning | `creation_feedback` (4), `alloc_callback_fail` (2), `early_fragment` (2) |

### BXM-4-64-only differences (33 cases)
- `29 DeviceLost` scattered across `image.atomic_operations`, `glsl.operator`, `glsl.derivate`, `synchronization2`, etc. (collateral from the 44 GPU resets under 6 concurrent workers)
- `2 Crash` (`synchronization.signal_order.timeline_semaphore`, `memory.pipeline_barrier.graphics`)
- `1 Timeout` (`pipeline.fast_linked_library.blend`)
- `1 Fail` (`pipeline.pipeline_library.empty_fs`)

## Raw logs

- [data/E012/summary.txt](data/E012/summary.txt)
- [data/E012/fails.txt](data/E012/fails.txt)
- [data/E012/dmesg.txt](data/E012/dmesg.txt)
