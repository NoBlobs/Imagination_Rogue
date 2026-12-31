<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E072 — Timestamps for Vulkan

**Question.** Vulkan 1.4 requires timestamp queries. Which clock can give them, and does its time go on
after a power-off?

## Set-up

2026-12-24, K1 (BXE-2-32) and K3 (BXM-4-64), Linux 7.4 with the module of
`patches-linux/patches-vk1.4` (UAPI 1.2.0, called 1.3.0 on that day), Mesa `f725b21` with the local patches, over the serial console.
Test: `patches/patches-mesa/patches-vk1.4/test`, `timestamps` and `DRIFT=50`.

## Observation

**Shaders.** The special registers `timer_80ns` (160) and 161 are always 0 on both GPUs. The generated
code was checked and does read them.

**Firmware.** `ROGUE_CR_TIMER` works, but restarts at each power-off. With the time of the host written to
`time_corr[]` after each boot, 6 rounds of 10 timestamps with the GPU off between some of them give:

| | K1 | K3 |
|---|---|---|
| Timestamps out of order | 0 | 0 |
| Timestamps outside of the time seen by the CPU | 0 | 0 |
| GPU off between the rounds | 1.0 s | 1.0 s |
| Shader of about 0.28 s, by timestamps | 283.6 ms | 269.5 ms |
| The same, by the CPU | 281.3 ms | 269.5 ms |

**Drift.** With jobs without a pause for 50 s, the shortest time between a timestamp and the CPU seeing
the end of its job stays within 599.0 to 603.4 µs (K1) and 403.2 to 406.2 µs (K3), without a trend. The two
clocks do not drift apart in a way that this can measure.

**Found on the way.** The mainline driver did not wait for the firmware after a runtime resume, so the
time of the host was written before the boot and replaced by the firmware
(`patches-linux/patches-vk1.4/02-wait-for-fw-boot`).

## Conclusion

The firmware writes the timestamps: `POST_TIMESTAMP`, `stats_os_ns()` and `gpu_write_timestamp()`. The
payload of the command is our own, because no public source describes it, and a flag in the `.fw` header
tells the kernel that it can be used.

`testGpuFwVulkan all` has the same result as before on both GPUs (50 pass, 0 fail, 1 skip with all the
features of Vulkan 1.4), with 0 resets.

## Open

- A clock change while the GPU is on was not tested: the mainline driver never sends one.
- Addresses that are read-only or protected for the parameter manager are refused in the code, but this
  was not tested.
