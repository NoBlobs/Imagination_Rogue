<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E010: games, compositors and desktops on the display of the K3

2026-12-29. BXM-4-64 (SpacemiT K3 Pico-ITX, 1 GHz), DisplayPort at 1920x1080, Linux 7.4 with `patches/patches-linux`, Mesa `f725b21c8d5` with
all of the patches (`--exp all`) and OpenGL on Zink.

## Question

Do real programs work on the display, and what do they show that the test suites don't?

## Result

- **They work:** `vkcube`, `vkmark`, `cage`, LXDE on Xorg (glamor on Zink), LXQt on Wayland (`labwc` with Vulkan) and 0 A.D.
- **Each one found defects**, which are fixed, see below.
- **0 A.D. is still very slow**, and the cause is not known: about 5 frames per second in the menu with Vulkan, and 1 in a match with OpenGL. The
  CPU is not the limit, and there are no GPU resets.

## What was wrong

| Seen in | Cause | Fixed in |
|---|---|---|
| `cage`: page faults in the first frames | wlroots signals its semaphores with a stage mask of 0, and Mesa signalled before the work | `patches-mesa/patches-bug-fix/20` |
| 0 A.D. in a window | No storage images that are linear or BGRA; buffer copies to addresses that aren't aligned | `17`, `18`, `19` |
| Xorg: everything slow | Vertices converted on the CPU; every fragment waited for the shader; programs and datasets made again for every render | `21`, `patches-performance/12` to `14` |
| Vulkan on the display: small stutters | `vkQueueSubmit()` waited for the previous frame, and page flips for the next call of the program | `patches-performance/15`, `patches-bug-fix/22` |
| Programs that are killed: up to 361 GPU resets | The kernel unmapped the memory of jobs that were still in the queue | `patches-linux/patches-bug-fix/11`, `src/sched.c` |
| The monitor loses the image | The power domains of the display were not in the device tree | `patches-enable-k3-bxm_4_64/11` |
| No keyboard and no mouse | The USB of the K3 is not in the defconfig | `patches-enable-k3-bxm_4_64/12` |

A fault of 0 A.D. itself was also found: with Vulkan, textures without alpha are never converted from RGB to RGBA when the GPU has no BC
formats, and look corrupted.

The measurements of the Mesa patches are in
[`patches-performance`](../../../patches/patches-mesa/patches-performance/README.md), and those of the kernel in
[`11-close-with-running-jobs`](../../../patches/patches-linux/patches-bug-fix/11-close-with-running-jobs/README.md).

## The change in the firmware

The driver cancels a job by turning it into a null command. It must not do that to one that is already running, and could not know: the read offset
only moves when a job is done. The firmware now writes the offset of the job in `cccb_ctl.started` before it reads the type, and the driver reads it after
it writes the type, so one of the two always sees the other. After killing 20 processes, the GPU was busy for 39.5 s before, and for 4.6 s now.

## Test suites with everything

| Suite | Result |
|---|---|
| testGpuFwVulkan | 67 of 67, and `kill-busy` |
| testGpuFwOpengl, OpenGL | 55 pass, 1 skip |
| testGpuFwOpengl, OpenGL ES | 54 pass, 2 skip |
| On the screen, in Wayland and in X11 | 14 of 14 |

No GPU reset in any of them.

## Open

- **`bigpb` in OpenGL** (4 million triangles) reset the GPU once in a complete run with an earlier version, and never again in more than 20 repetitions.
- The desktops and the game partly ran with a Mesa that didn't have `patches-performance/15` yet.
- **The K1 has not run any of this.** The firmware for the BXE-2-32 builds.
- 0 A.D. with Vulkan was only checked in the menu.
