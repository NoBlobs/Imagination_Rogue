<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E097: the clock follows the load

2026-12-26. BXE-2-32 (SpacemiT K1, Banana Pi BPI-F3), our firmware v1.2, Linux `7.4.0-00022-gc83ecaf35c99` with `patches/linux-patches`, and a device tree with the
operating points 307.2, 409.6, 491.52, 614.4 and 819.2 MHz.

## Question

Can the clock change while jobs run, or must the GPU be idle? Who should choose it?

## Result

**It can change while jobs run.** The driver sets the clock, writes a new time correlation and sends `CORECLKSPEEDCHANGE`. No idle request is needed. In one run of the suite with
Linux choosing, the clock changed 248 times, and all of the results were right.

Both ways exist now, and both are off by default:

| `powervr.dvfs=` | Who chooses | How |
|---|---|---|
| `fixed` (default) | nobody | the clock of the device tree |
| `linux` | devfreq, `simple_ondemand` | every 50 ms, from the busy time that the firmware publishes |
| `firmware` | the firmware, after the command `DVFS_CONTROL` with a minimum and a maximum | every 20 ms: at 90 % of load or more, the maximum; below 70 %, the clock that would give 80 % |

| Test | `linux` | `firmware` |
|---|---|---|
| Idle | 307.2 MHz | 307.2 MHz |
| `bigpb` | passes, 819.2 MHz while the GPU works | the same |
| testGpuFwVulkan `all`, with the counters on | 63 of 63, no reset | 63 of 63, no reset |
| testGpuFwVulkan, recovery, priorities and power-off, with `ctx_switch=0xE` | 21 of 21 | 21 of 21 |
| testGpuFwLinuxPvr, without `fuzz-stream` and `soak`, with `ctx_switch=0xE` | 111 of 111 | 111 of 111 |

The parameter works from the command line of the kernel: `modprobe` takes `powervr.dvfs=linux` from it. This was tried with another `/proc/cmdline` in a private mount, not with a new boot.

The limits work: with `dvfs_min_mhz=400 dvfs_max_mhz=620` the clock stays between 409.6 and 614.4 MHz. With limits that contain no operating point, or an unknown value of `dvfs`,
the driver says so and the clock stays fixed.

Without a table of frequencies in the device tree (the default boot of our board), both values give this and `bigpb` passes at 307.2 MHz:

```
No usable operating points for dvfs=linux (error -19)
The clock stays fixed at 307 MHz
```

The voltage never changes. The GPU has the supply of the core ([E094](E094-1ghz-core-voltage.md)), so a lower clock saves less than it could.

## An error in our test builds

The first records of the counters ([E098](E098-performance-counters.md)) had a wrong process number. The compiler on the PC is newer than the one of the kernel, and turned
`CONFIG_RISCV_USER_CFI` on by itself. That moves the fields of `task_struct`, and the module read others. The driver is right. **Build a module only with the configuration of the kernel that
loads it**, and compare the two files after `olddefconfig`.
