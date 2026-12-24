# 01 – `ctx_switch` parameter

**File:** `drivers/gpu/drm/imagination/pvr_fw.c` (`fw_osdata_init()`)
**Experiment:** [E060](../../../../docs/logRefs/36.29.52.182/E060-kernel-ctx-switch-param.md)

## What it does

Mainline leaves `rogue_fwif_osdata.fw_os_config_flags` at 0, so the firmware never turns on the
context switch (preemption) on any data master. This patch creates the `ctx_switch` parameter
(default 0) and writes its value to that field, masked with `ROGUE_FWIF_INICFG_OS_CTXSWITCH_DM_ALL`:

| Bit | Data master | Macro |
|---|---|---|
| `0x1` | TDM (transfer) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_TDM_EN` |
| `0x2` | geometry (TA) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_GEOM_EN` |
| `0x4` | fragment (3D) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_FRAG_EN` |
| `0x8` | compute (CDM) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_CDM_EN` |

The macros and the field already exist in v7.4; only something to write to it was missing.

## Result on the BPI-F3 (E060, free firmware, default build)

| Parameters | `testGpuFwVulkan -k all` | `stress` | latency of the `prio-3d` probe (average / worst) | Resets |
|---|---|---|---|---|
| none | 48 / 0 / 2 | 20/20 | 152 / 1437 ms | 0 |
| `ctx_switch=0x6` | 48 / 0 / 2 | 20/20 | **65 / 106 ms** | 0 |

With `0x6` (geometry + fragment) the firmware preempts the 3D without a test build, and nothing
regresses.
