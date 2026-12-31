<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E103: Vulkan CTS failure re-check (`58359c2`, without vs. with experimental patches)

2026-12-30. BXE-2-32 (`36.29.52.182`, SpacemiT K1, Banana Pi BPI-F3, 819.2 MHz), Linux 7.4 with `patches/linux-patches` (including `07-k1-display`), free firmware v1.2, Mesa `58359c2` with the reorganized `patches/mesa-patches` series.

## Question

How many of the 531 unique CTS cases that failed in the first full run ([E102](E102-full-vulkan-cts.md) on BXE-2-32: 498 cases; [E012](../36.56.104.183/E012-full-vulkan-cts.md) on BXM-4-64: 436 cases) pass now after the bug fixes, new native features, and rebase to Mesa `58359c2` — both without and with `patches-experimental/EXP-*`?

## Method

Ran the exact union of all 531 non-Pass cases from `E012` and `E102` using 4 parallel `deqp-vk` workers (20 s per-case timeout on heavy `ssbo.phys.layout.3_level_*` shaders, 12 s per-case timeout on `create_sparse_binding*`), in two rounds:
- **Round A (no experimental):** 132 standard patches on `58359c2` (684.5 s).
- **Round B (with experimental):** 132 standard patches + `patches-experimental/EXP-*` on `58359c2` (689.2 s).

## Results

| Configuration | Pass | QualityWarning | NotSupported | Fail | Timeout | Crash |
|---|---:|---:|---:|---:|---:|---:|
| Original ([E102](E102-full-vulkan-cts.md), 498 cases) | 0 | 9 | 0 | 298 | 120 | 70 (+1 DeviceLost) |
| **Round A (no exp, 531 cases)** | **147** | **9** | **200** | **60** | **115** | **0** |
| **Round B (with exp, 531 cases)** | **167** | **9** | **138** | **102** | **115** | **0** |

## Round A -> Round B differences

- **`EXP-enable-fragment-subgroups`:** +22 `NotSupported` -> `Pass`, 0 new failures (`dEQP-VK.subgroups.vote.*fragment`). Promoted to `patches-new-features/57-enable-fragment-subgroups`.
- **`EXP-enable-render-to-single-sampled`:** +40 `NotSupported` -> `Fail`, 0 `Pass` (`20 pipeline.monolithic` + `20 pipeline.fast_linked_library`). Kept in `patches-experimental/`.
- **`EXP-queue-sparse-binds`:** 0 regressions; all 26 `create_sparse_binding*` still timed out within 12 s. Promoted to `patches-new-features-1.2/01-queue-sparse-binds` (matches `linux-patches/patches-vk1.4/05-vm-bind`).
- **`EXP-group-vertex-attributes`:** already included in the standard series; removed.
- **Other deltas:** 1 `dEQP-VK.api.info` `Fail` -> `Pass`; 3 flaky `Pass` -> `Fail` (`2 transform_feedback.simple` + `1 pipeline.pipeline_library`).

See also the paired BXM-4-64 run in [E013](../36.56.104.183/E013-cts-failures-recheck.md).

## Raw logs

- [data/E103/summary.txt](data/E103/summary.txt)
- [data/E103/fails-no-exp.txt](data/E103/fails-no-exp.txt)
- [data/E103/fails-with-exp.txt](data/E103/fails-with-exp.txt)
- [data/E103/roundA-no-exp.json](data/E103/roundA-no-exp.json)
- [data/E103/roundB-with-exp.json](data/E103/roundB-with-exp.json)
