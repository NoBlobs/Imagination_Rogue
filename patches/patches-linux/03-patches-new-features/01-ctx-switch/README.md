# 01 – Fragment preemption by BVNC

In `pvr_fw.c`, `fw_osdata_init()` sets `fw_os_config_flags` from the full GPU ID.

| GPU | BVNC | Enabled data masters |
|---|---|---|
| K1 BXE-2-32 MC1 | 36.29.52.182 | Fragment |
| K3 BXM-4-64 MC1 | 36.56.104.183 | Fragment |
| Other GPUs | All other IDs | None |

The firmware can interrupt fragment work between tiles for a higher-priority render.
See [K1 fragment tests](../../../../docs/logRefs/36.29.52.182/E090-fragment-preemption-suites.md)
and [K3 preemption tests](../../../../docs/logRefs/36.56.104.183/E007-preemption-and-the-start-of-a-transfer.md).

Compute and geometry remain disabled because their context stores need additional Mesa support.
See [E092](../../../../docs/logRefs/36.29.52.182/E092-compute-preemption.md) and
[E095](../../../../docs/logRefs/36.29.52.182/E095-geometry-and-layer-preemption.md).

## Boot-time override

Use lowercase names. Join individual engines with underscores in any order.
An explicit selection applies to every PowerVR device.

| Kernel command line | Requested preemption |
|---|---|
| `powervr.ctx_switch=auto` (default) | Select by BVNC |
| `powervr.ctx_switch=none` | Disabled |
| `powervr.ctx_switch=all` | Request TDM, geometry, fragment and compute |
| `powervr.ctx_switch=fragment` | Fragment only |
| `powervr.ctx_switch=geometry_compute` | Geometry and compute |
| `powervr.ctx_switch=geometry_fragment_compute` | All except TDM |

The engine names are `tdm`, `geometry`, `fragment` and `compute`. Use `auto`, `none` and `all` alone. Numeric masks, unknown names and empty components cause a warning and fall back to the BVNC default. Replace old numeric boot options before testing.

Firmware support determines which requests take effect. Compute can cause device loss and geometry can corrupt rendering without matching Mesa context-store fixes.

For a modular driver, use `modprobe powervr ctx_switch=fragment` at load time. Read `/sys/module/powervr/parameters/ctx_switch` to check the requested string. Reboot or reload the module to change it.

## Historical experiments

The tables below record the former numeric interface.

### Result on the BPI-F3 (E060, free firmware, default build)

| Parameters | `testGpuFwVulkan -k all` | `stress` | latency of the `prio-3d` probe (average / worst) | Resets |
|---|---|---|---|---|
| none | 48 / 0 / 2 | 20/20 | 152 / 1437 ms | 0 |
| `ctx_switch=0x6` | 48 / 0 / 2 | 20/20 | **65 / 106 ms** | 0 |

With `0x6` (geometry + fragment) the firmware preempts the 3D without a test build, and nothing
regresses.
