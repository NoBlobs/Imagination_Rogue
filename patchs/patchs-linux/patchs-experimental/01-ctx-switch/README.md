# 01 – `ctx_switch` parameter

**File:** `drivers/gpu/drm/imagination/pvr_fw.c` (`fw_osdata_init()`)
**Experiment:** [E060](../../../../docs/logRefs/36.29.52.182/E060-kernel-ctx-switch-param.md)

## What it does

Mainline leaves `rogue_fwif_osdata.fw_os_config_flags` at 0, so the firmware never turns on the
context switch (preemption) on any data master. This patch creates the `ctx_switch` parameter
(default `0xC`, fragment and compute) and writes its value to that field, masked with `ROGUE_FWIF_INICFG_OS_CTXSWITCH_DM_ALL`:

| Bit | Data master | Macro |
|---|---|---|
| `0x1` | TDM (transfer) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_TDM_EN` |
| `0x2` | geometry (TA) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_GEOM_EN` |
| `0x4` | fragment (3D) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_FRAG_EN` |
| `0x8` | compute (CDM) | `ROGUE_FWIF_INICFG_OS_CTXSWITCH_CDM_EN` |

The macros and the field already exist in v7.4; only something to write to it was missing.

## The default

It was 0 until 2026-12-26. It is `0xC` since both of our suites and the CTS sample pass with it on the BXE-2-32
([E092](../../../../docs/logRefs/36.29.52.182/E092-compute-preemption.md)). Both suites also pass on the BXM-4-64
([E007](../../../../docs/logRefs/36.56.104.183/E007-preemption-and-the-start-of-a-transfer.md)).

- Compute needs `patchs-bug-fix/12-compute-context-store` in Mesa. Without it, use `ctx_switch=0x4`, or the first store loses the device.
- Geometry (`0x2`) is off. `ctx_switch=0xE` turns it on, and works on the BXE-2-32 ([E095](../../../../docs/logRefs/36.29.52.182/E095-geometry-and-layer-preemption.md)). It needs
  `patchs-bug-fix/13-geometry-context-store` in Mesa. Without it, a geometry that is stored goes on with shared registers of zero.
- `ctx_switch=0` gives the behaviour of mainline.

## Result on the BPI-F3 (E060, free firmware, default build)

| Parameters | `testGpuFwVulkan -k all` | `stress` | latency of the `prio-3d` probe (average / worst) | Resets |
|---|---|---|---|---|
| none | 48 / 0 / 2 | 20/20 | 152 / 1437 ms | 0 |
| `ctx_switch=0x6` | 48 / 0 / 2 | 20/20 | **65 / 106 ms** | 0 |

With `0x6` (geometry + fragment) the firmware preempts the 3D without a test build, and nothing
regresses.
