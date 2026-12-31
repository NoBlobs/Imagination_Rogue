<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E013: Vulkan CTS failure re-check (`58359c2`, without vs. with experimental patches)

2026-12-30. BXM-4-64 (`36.56.104.183`, SpacemiT K3 Pico-ITX, 1 GHz), Linux 7.4 with `patches/patches-linux`, free firmware v1.2, Mesa `58359c2` with the reorganized `patches/patches-mesa` series.

## Question

How many of the 531 unique CTS cases that failed in the first full run ([E012](E012-full-vulkan-cts.md) on BXM-4-64: 436 cases; [E102](../36.29.52.182/E102-full-vulkan-cts.md) on BXE-2-32: 498 cases) pass now after the bug fixes, new native features, and rebase to Mesa `58359c2` — both without and with `patches-experimental/EXP-*`?

## Method

Ran the exact union of all 531 non-Pass cases from `E012` and `E102` using 4 parallel `deqp-vk` workers (20 s per-case timeout on heavy `ssbo.phys.layout.3_level_*` shaders, 12 s per-case timeout on `create_sparse_binding*`), in two rounds:
- **Round A (no experimental):** 132 standard patches on `58359c2` (637.3 s).
- **Round B (with experimental):** 132 standard patches + `patches-experimental/EXP-*` on `58359c2` (657.9 s).

## Results

| Configuration | Pass | QualityWarning | NotSupported | Fail | Timeout | Crash |
|---|---:|---:|---:|---:|---:|---:|
| Original ([E012](E012-full-vulkan-cts.md), 436 cases) | 0 | 9 | 0 | 299 | 26 | 72 (+30 DeviceLost) |
| **Round A (no exp, 531 cases)** | **150** | **9** | **200** | **65** | **107** | **0** |
| **Round B (with exp, 531 cases)** | **169** | **9** | **138** | **103** | **112** | **0** |

## Remaining failures (Round A, no experimental)

| Count | Status | Family |
|---:|---|---|
| 20 | Fail | `dEQP-VK.draw.renderpass` |
| 13 | Fail | `dEQP-VK.pipeline.pipeline_library` |
| 12 | Fail | `dEQP-VK.robustness.index_access` |
| 9 | Fail | `dEQP-VK.renderpasses.dynamic_rendering` |
| 7 | Fail | `dEQP-VK.pipeline.fast_linked_library` |
| 3 | Fail | `dEQP-VK.transform_feedback.simple*` |
| 1 | Fail | `dEQP-VK.api.info` |
| 81 | Timeout | `dEQP-VK.ssbo.phys` (20 s compile timeout) |
| 26 | Timeout | `dEQP-VK.api.buffer_memory_requirements` (`create_sparse_binding*`) |

## Round A -> Round B differences

- **`EXP-enable-fragment-subgroups`:** +22 `NotSupported` -> `Pass`, 0 new failures (`dEQP-VK.subgroups.vote.*fragment`). Promoted to `patches-new-features/57-enable-fragment-subgroups`.
- **`EXP-enable-render-to-single-sampled`:** +40 `NotSupported` -> `Fail`, 0 `Pass` (`20 pipeline.monolithic` + `20 pipeline.fast_linked_library`). Kept in `patches-experimental/`.
- **`EXP-queue-sparse-binds`:** 0 regressions; promoted to `patches-new-features-1.2/01-queue-sparse-binds`.
- **`EXP-group-vertex-attributes`:** already included in the standard series; removed.
- **Other deltas:** 1 `dEQP-VK.api.info` + 3 `transform_feedback.simple*` `Fail` -> `Pass`; 2 `transform_feedback.simple_fast_gpl` `Pass` -> `Fail`; 5 borderline `ssbo.phys` `Pass` -> `Timeout` at 20 s.

See also the paired BXE-2-32 run in [E103](../36.29.52.182/E103-cts-failures-recheck.md).

## Raw logs

- [data/E013/summary.txt](data/E013/summary.txt)
- [data/E013/fails-no-exp.txt](data/E013/fails-no-exp.txt)
- [data/E013/fails-with-exp.txt](data/E013/fails-with-exp.txt)
- [data/E013/roundA-no-exp.json](data/E013/roundA-no-exp.json)
- [data/E013/roundB-with-exp.json](data/E013/roundB-with-exp.json)
