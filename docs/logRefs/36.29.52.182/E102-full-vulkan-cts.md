<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E102: full Vulkan CTS (`vk-default`)

2026-12-30. BXE-2-32 (`36.29.52.182`, SpacemiT K1, Banana Pi BPI-F3, 819.2 MHz), Linux 7.4 with `patches/patches-linux` (including `07-k1-display`), free firmware v1.2, Mesa `f725b21c8d5` with all patches (`--exp all`, including `16-register-copies`).

## Question

What is the full Vulkan CTS (`vk-default`, 3,214,543 cases) pass rate on the BXE-2-32, and which failure families remain to investigate?

## Method

Ran the complete `mustpass/main/vk-default` list via `cts-run.py` split across 6 shards (`--step 6 --first 0..5 --stall 180`). Running 6 workers concurrently triggered a hard board hang around 90.6% during `synchronization.*`; testing each suspect shard (`w5`, `w0`, `w2`) individually passed without hangs or GPU resets, and resuming the remaining ~9% with 3 concurrent workers completed 100% cleanly with 0 GPU resets.

## Results

| Status | Count |
|---|---:|
| **Pass** | **695,107** (99.93% of executed) |
| NotSupported | 2,518,938 |
| Fail | 298 |
| Timeout | 120 |
| Crash | 70 |
| QualityWarning | 9 |
| DeviceLost | 1 |
| **Total** | **3,214,543** (100.00%) |

## Failure families

403 of the 498 non-Pass cases are shared identically with the BXM-4-64 ([E012](../36.56.104.183/E012-full-vulkan-cts.md)):

| Count | Status | Family |
|---:|---|---|
| 60 | Fail | `dEQP-VK.api.copy_and_blit.core.use_after_copy.*` |
| 57 | Fail | `dEQP-VK.renderpasses.dynamic_rendering.*` (`35 primary_cmd_buff` + `22 graphics_pipeline_library`) |
| 52 | Fail | `dEQP-VK.pipeline.*.multisample` (`26 fast_linked` + `20 monolithic` + `6 pipeline_library`) |
| 50 + 1 | Fail / DeviceLost | `dEQP-VK.subgroups.vote.*` (`46 frag_helper` + `2 graphics` + `2 ext_shader_subgroup_vote` + `1 DeviceLost`) |
| 43 + 6 + 1 | Crash / Fail / QW | `dEQP-VK.pipeline.pipeline_library.graphics_library` |
| 32 | Fail | `dEQP-VK.robustness.bind_index_buffer2` (16) + `dEQP-VK.robustness.index_access.*` (16) |
| 27 | Crash | `dEQP-VK.transform_feedback.simple*.backward_dependency*` + `draw_indirect_counter_resubmit` |
| 26 | Timeout | `dEQP-VK.api.buffer_memory_requirements.create_sparse_binding*` (24 shared + 2 K1-only) |
| 20 | Fail | `dEQP-VK.draw.renderpass.multi_draw` |
| 12 | Fail | `dEQP-VK.spirv_assembly.instruction.{graphics,compute}` (`8 + 4`) |
| 4 | Fail | `dEQP-VK.glsl.builtin.precision_fp16_storage16b` |
| 2 | Fail | `dEQP-VK.api.info.vulkan1p{3,4}_limits_validation` |
| 2 | Fail | `dEQP-VK.texture.multisample.invalid_sample_index` |
| 8 | QualityWarning | `creation_feedback` (4), `alloc_callback_fail` (2), `early_fragment` (2) |

### BXE-2-32-only differences (95 cases)
- `88 Timeout` in `dEQP-VK.ssbo.phys.layout.*` (2 shared + 88 K1-only due to `--stall 180` on slower CPU/GPU)
- `4 Timeout` in `dEQP-VK.pipeline.*.blend`
- `2 Timeout` in `dEQP-VK.api.buffer_memory_requirements.create_sparse_binding_sparse_residency_sparse_aliased`
- `1 Fail` in `dEQP-VK.pipeline.fast_linked_library.empty_fs`

## Raw logs

- [data/E102/summary.txt](data/E102/summary.txt)
- [data/E102/fails.txt](data/E102/fails.txt)
- [data/E102/dmesg.txt](data/E102/dmesg.txt)
