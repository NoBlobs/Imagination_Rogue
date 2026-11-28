<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E060 — Kernel parameters to enable context switching; HCS during a TA store

**Question.** Let the host enable the firmware's context switch, as the original firmware's
`docsClean` baseline did, and test E056–E059 with the real flags instead of `EXP_CSW_FORCE`.

## Kernel change (Linux fork, branch `IMG-BXE-2-32`, `drivers/gpu/drm/imagination/pvr_fw.c`)

There are two `powervr` module parameters, both 0 by default, which keeps the mainline
behaviour:

| Parameter | Writes | Meaning |
|---|---|---|
| `ctx_switch` | `rogue_fwif_osdata.fw_os_config_flags` (masked with `ROGUE_FWIF_INICFG_OS_CTXSWITCH_DM_ALL`) | OR of `0x1` TDM, `0x2` geometry, `0x4` fragment, `0x8` compute |
| `hcs_deadline_ms` | `rogue_fwif_runtime_cfg.hcs_deadline_ms` | hard context switch deadline (0 = off, E059) |

Only `powervr.ko` was rebuilt (same `vermagic`, `7.4.0-rc1-img`) and installed on the
board. The original is kept at `~/powervr.ko.orig-7.4.0-rc1-img`. Example:

```bash
sudo modprobe powervr exp_hw_support=1 ctx_switch=0x6
```

## Results (default firmware build, `88231630…`)

| Parameters | `-k all` | `stress` | `prio-3d` probe latency (avg / worst) | `prio-ta` | Resets |
|---|---|---|---|---|---|
| (none) | 48 / 0 / 2 | 20/20 | 152 / 1437 ms | pass | 0 |
| `ctx_switch=0x6` | 48 / 0 / 2 | 20/20 | **65 / 106 ms** (22 stores and resumes in one run) | pass (the TA store completes at the TA's end) | 0 |
| `ctx_switch=0x6 hcs_deadline_ms=500` | 48 / 0 / 2 | 20/20 | 63 / 106 ms (stores take ~46 ms: no HCS) | **fail**: HCS on the TA, then the next TA hangs on `0x0C68` | 3 |

With the host's flags, 3D preemption works on the default firmware, with no test-only
build.

## HCS during a TA store (E059 issue), measured

`ctx_switch=0x2 hcs_deadline_ms=1`, with a temporary probe around the HWR soft reset:

| Point | `0x0468` | `0x0430` | `0x0C68` | `0x0438` |
|---|---|---|---|---|
| HCS fires, before the soft reset | 0 | **1** (done, no `NEED_RESUME`) | 0 | `0x22001004` |
| after the soft reset and units init | 0 | **1** | 0 | `0x22001004` |

- When HCS fires, `0x0430` already reads "store done" while the TA is still running. The
  TA store is only satisfied at the TA's end.
- The soft reset clears neither `0x0430` nor the store task registers. The next first
  geometry kick then never sees `0x0C68` return to 0.
- **Experiment:** the firmware saved the store registers (`0x0CC0`, `0x0438`–`0x0460`, all
  0 before the request) and restored them in the recovery. **It does not help**: `0x0C68`
  still hangs and `0x0430` stays 1. The latched state is inside the VDM/TA, outside these
  registers. Going further would mean guessing writes, so the experiment was removed →
  Q44 item 4, updated.

**Practical consequence:**
- With `hcs_deadline_ms` = 0, the kernel default, there is no problem.
- With a deadline, it must be longer than the longest TA, until Q44 is answered. The 3D
  and CDM stores are not affected.
