<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E009: why compute jobs hung at a barrier, and copies of compressed images

2026-12-26. BXM-4-64 (SpacemiT K3, 1228.8 MHz) and BXE-2-32 (SpacemiT K1, 819.2 MHz), firmware v1.2, Linux `7.4.0-00022-gc83ecaf35c99` with `patches/linux-patches`, Mesa `f725b21c8d5` with all of the
patches (`--exp all`). The three CTS cases are the ones that [E008](E008-gpu-clock.md) left open.

## Question

Why does a compute job that loads from an image and uses shared memory hang? And why do two `host_image_copy` cases fail?

## Result

- **All of them were errors of Mesa.** The firmware, the clock and the voltage had nothing to do with them.
- **The hang is a deadlock of registers.** A task gets its registers when it starts and keeps them while it waits at a barrier. If the tasks that wait use so many that another one of their work-group can't start,
  nobody ever goes on. **The BXE-2-32 has it too**, but needs more registers: the case of the CTS uses 18, which is only too many on the BXM-4-64.
- **The `host_image_copy` cases are about `vkCmdCopyBufferToImage`**, not about the copies made by the CPU: images of compressed blocks with more than one layer, or linear.
- Fixed in `patches/mesa-patches/patches-bug-fix`: `14-spilled-virtual-registers`, `15-barrier-registers` and `16-block-copies`.

## The hang

A work-group has a task for each 32 invocations. The shader of the CTS has work-groups of 256, so eight tasks, and one barrier. With a barrier that writes who arrives and who leaves:

- seven of the eight tasks had arrived, and nothing else was active in the GPU;
- the eighth had not started, though there was free space;
- when one of the seven was made to leave, the eighth started.

An instance that is lost in the barrier itself was ruled out: one more wakeup at the end wakes every task that arrived.

### How many tasks fit

Tasks that run at the same time, without a barrier, for each number of registers (temps):

| Temps | 16 | 24 | 32 | 40 | 48 | 64 | 96 | 128 | 160 | 192 | 248 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| BXM-4-64 | 32 | 29 | 24 | 19 | 16 | 14 | 8 | 6 | 5 | 4 | 3 |
| BXE-2-32 | 16 | 16 | 12 | 9 | 8 | 6 | 4 | 3 | 2 | 2 | 1 |

It is close to three temps for each line of the unified store (`unified_store_depth`: 256 and 128), divided by the temps of a task.

### What hangs

One work-group at a time, tasks × temps:

| GPU | Run | Hang |
|---|---|---|
| BXM-4-64 | 8 × 104, 4 × 224, 2 × 248 | 8 × 112 |
| BXE-2-32 | 8 × 48, 4 × 96, 3 × 128, 2 × 192 | 8 × 52, 4 × 112, 3 × 136, 2 × 216 |

Mesa allowed 8 × 192 on the BXM-4-64 and 8 × 64 on the BXE-2-32: its limit came from the attribute space of the store.

Several work-groups at the same time:

| Work-group | BXM-4-64 | BXE-2-32 |
|---|---|---|
| 256 | 16 temps run, 20 hang | 32 run, 36 hang |
| 128 to 224 | some hang from 20 to 40 temps | none hung |
| 64 and 96 | none hung, up to 192 and 96 | none hung |

A lower clock only changes how often the tasks meet in the bad order, which is why E008 saw fewer hangs at 307.2 MHz.

### The correction

- One work-group never uses more than `3 × unified_store_depth / tasks` temps. The rest goes to memory.
- The compiler first tries with 16 temps on the BXM-4-64 and 24 on the BXE-2-32, which always run. If that isn't enough, only one work-group runs at a time.
- A fence separates two shaders with barriers in the same job if one of them runs one work-group at a time.

The third one was found last. Without it, the first two still left a hang: "one work-group at a time" only holds between the work-groups of one shader, and a small one of another dispatch can take the place of the last
task. All of the suites passed; it only appeared on the BXE-2-32 at 307.2 MHz. Dispatches of these shaders in turns, each mix alone, 25 rounds of 80:

| Mix (work-group × values at the barrier), BXE-2-32, 307.2 MHz | Without the fence | With it |
|---|---|---|
| 256 × 64 and 128 × 16 | hangs in round 2 | runs, 9.7 s |
| 256 × 96, 256 × 4 and 128 × 12 | hangs in round 2 | runs, 10.1 s |
| 256 × 64, 64 × 40, 256 × 40 and 128 × 16 | hangs in rounds 3 and 5 | runs, 120 rounds |
| 7 other mixes | run | run, the same time |

The BXM-4-64 passed 11 mixes without the fence. It has it too, and the time doesn't change.

One work-group at a time costs 18 to 25 % in a shader that does little more than the barrier. Work-groups of up to 32 invocations have one task, and nothing changes for them.

With fewer registers more values go to memory, and there the compiler aborted with `Failed to get best spill node`: values that come from an `if`, or change in a loop, could not. They can now.

## The copies

| Error | Effect |
|---|---|
| The size of a layer in the buffer was in texels and not in blocks, in both directions | A page fault, or data of the wrong place |
| The stride of a linear image was divided by the width of the block twice | `vkQueueSubmit()` returned `VK_ERROR_FORMAT_NOT_SUPPORTED` |

E008 only saw two cases because it ran a sample. Of the 816 cases of `image.host_image_copy.simple.*` with compressed formats, 172 are supported, and 96 of them failed.

## Tests with the corrections

| Test | BXM-4-64, 1228.8 MHz | BXE-2-32, 819.2 MHz |
|---|---|---|
| The 160 cases of the family that hung (80 supported) | 80 pass (32 before) | 80 pass |
| `host_image_copy.simple.*`, compressed formats | 172 pass (76 before) | 172 pass |
| A sample of 12265 cases of copies, compressed textures and `host_image_copy` | 4460 pass, 0 fail | 4460 pass, 0 fail |
| `vk-default`, one of each 320 | 1997 pass, 0 fail | 1997 pass, 0 fail |
| The same, from case 160 | 1996 pass, 0 fail | 1996 pass, 0 fail |
| testGpuFwVulkan, `all`, recovery and priority | 81 of 81 | 81 of 81 |
| testGpuFwLinuxPvr, `all` and recovery | 60 pass, 3 need a test patch of the kernel | the same |
| `vk1.4-test`, `vk1.4-options` | 34 and 115, all pass | 34 and 115, all pass |
| `perf-test spill`, `masked`, `link`, `centroid` | pass | pass |
| `vk1.4-test` in a loop beside three processes of the family that hung | no hang | no hang |

In that loop the test `timestamps` failed once on the BXE-2-32: it expects the time of a shader to be near the one that it measured alone, and here other programs share the GPU. Its checks of the values passed.

No reset of the GPU, but for the tests that cause them. The BXM-4-64 also passes at 307.2 MHz: the family that hung, the compressed formats of `host_image_copy`, `vk1.4-test` and testGpuFwVulkan `all`.

`vk1.4-test` has two new tests, `barrier-regs` and `block-copy`. With the Mesa from before, `barrier-regs` hangs the BXM-4-64 and aborts on the BXE-2-32, and `block-copy` loses the device on both.
`barrier-regs` also mixes shaders, with the ones that hung the BXE-2-32.

## Open

- Why a task waits though there is free space, seen with only the other seven of its work-group in the GPU. The limits above were measured, not derived.

**Clean-room note.** Only our own firmware was run for this record, and the limits come from measurements.
