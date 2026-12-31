<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Experiments on the BXM-4-64 (`36.56.104.183`, SpacemiT K3)

| Id | Date | Question | Result |
|---|---|---|---|
| [E001](E001-pds-0630-write-order.md) | 2026-12-23 | Why 38 tests fail with 72 resets | `0x0630 = 1` is written too early in the unit initialisation; moved after the other PDS registers, 49 pass / 0 fail / 2 skip (with E067 of the BXE-2-32). Fixed in `bvnc.h` |
| [E002](E002-pds-0630-depends-on-0720.md) | 2026-12-23 | Which register `0x0630` depends on | `0x0720`: it must be written before `0x0630 = 1` |
| [E003](E003-parity-with-the-bxe.md) | 2026-12-23 | Does this GPU pass what the BXE-2-32 passes? | Yes, long series included. A partial render needs 12M triangles here and gives the same black image |
| [E004](E004-mmucache-during-a-job.md) | 2026-12-24 | Why the sparse image test sometimes faults at address 0 | `MMUCACHE` invalidates the MMU caches while a job runs, and the fault comes right after it (one trace). Asked in Q48 |
| [E005](E005-optional-paths.md) | 2026-12-24 | Do pixel merging, multisampling in the tiles and the other optional paths work, and are they faster? | Yes, with the same images. No change in the firmware. Not run on the BXE-2-32 yet |
| [E006](E006-transfers-beside-other-clients.md) | 2026-12-24 | Why transfers fail beside other clients | Two causes. Sample positions of a multisampled render stayed in `0x0FA0`: fixed in `kick.c`. A transfer hangs when it gets the page catalogue slot that the last job used: solved with the sequence of Q51 (`xfer-crowd` with 12 devices passes, E007) |
| [E007](E007-preemption-and-the-start-of-a-transfer.md) | 2026-12-26 | Do preemption and everything else written since 2026-12-25 work here? | Yes, after one correction: a transfer started with the `ISP_RENDER` of the job before it. The early detection of hangs is on, and the wait before an MMU invalidation (E004) is gone. Two errors in the specification (Q62) |
| [E008](E008-gpu-clock.md) | 2026-12-26 | Does everything pass at 1000 and 1228.8 MHz? What does the CTS say? | Our suites pass at both clocks with 0.91 V. The CTS samples found a hang of compute jobs with an image and shared memory, at 307.2 MHz too, and two Mesa errors: all three fixed in E009 |
| [E009](E009-barriers-and-registers.md) | 2026-12-26 | Why compute jobs hung at a barrier, and why two copies of the CTS failed | Mesa, not the firmware: the tasks that wait at a barrier could use so many registers that the last one of their work-group never started. The BXE-2-32 has it too, from 36 registers. Fixed, with the copies of compressed images with layers or linear |
| [E010](E010-display-and-desktops.md) | 2026-12-29 | Do games, compositors and desktops work on the display of the K3? | Yes, after fixes in Mesa, Linux and the firmware: fourteen patches of Mesa, one of `powervr`, and the power domains and the USB of the K3. 0 A.D. is still very slow, cause unknown |
| [E011](E011-register-copies.md) | 2026-12-29 | Why did arithmetic and loop shaders spend time in `mbyp` copies, and how much faster are they without them? | NIR out-of-SSA virtual register copies plus a dead no-op check in `pco_ra.c`. Fixed in `patches-performance/16-register-copies`: `mad 64` 264.9 -> 104.9 ms, `present-heavy` 6.8 -> 8.5 fps, 3000 random shaders and all suites pass |
| [E012](E012-full-vulkan-cts.md) | 2026-12-30 | Full Vulkan CTS (`vk-default`, 3,214,543 cases) | 695,175 Pass (99.94% of executed), 2,518,932 NotSupported, 436 non-Pass (299 Fail, 72 Crash, 30 DeviceLost, 26 Timeout, 9 QW), 44 resets; 403 shared with BXE-2-32 |
| [E013](E013-cts-failures-recheck.md) | 2026-12-30 | Re-check of all 531 `E012`/`E102` failures on Mesa `58359c2` without vs. with `EXP-*` | No exp: 150 Pass, 9 QW, 200 NS, 65 Fail, 107 Timeout, 0 Crash. With exp: 169 Pass (+22 fragment subgroups), 103 Fail (+40 render-to-single-sampled), 0 Crash |

The raw data is in [data/](data/).
