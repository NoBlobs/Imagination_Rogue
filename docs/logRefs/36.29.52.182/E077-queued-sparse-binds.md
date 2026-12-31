<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E077 — Sparse binds in the order of the queue, and the Vulkan suites with the current Mesa

**Question.** Does Mesa work with `DRM_IOCTL_PVR_VM_BIND`, and still with a kernel that does not have it? What do the
Vulkan suites say about the K1 with all of the patches, which had only run on the K3?

## Set-up

2026-12-25, K1 (BXE-2-32), Linux `7.4.0-00022-gc83ecaf35c99`. Our firmware with the changes of E074 to E076, and the forced
context store off (Q44). Two kernel modules: UAPI 1.3.0, with `linux-patches/patches-vk1.4/05-vm-bind`, and 1.2.0, without it.
Since then the version stays 1.2.0 with `VM_BIND` too, and Mesa tries the ioctl instead of reading the version (see the end).
Mesa `f725b21` with all of the patches (`--exp all`), `EXP-queue-sparse-binds` included.

## Observation

| Test | Module 1.3.0 (binds in the kernel) | Module 1.2.0 (the CPU waits) |
|---|---|---|
| `testGpuFwVulkan sparse` | pass | pass |
| `mmu-busy`: 96 maps and unmaps and 12 sparse binds during 12 long jobs | pass | pass |
| `mmu-xfer`: 120 submissions of 108 copies, 640 maps and unmaps, 30 blocks bound again 80 times | pass | pass |
| `vk1.4-options`, the `sparse-*` tests | pass | pass |
| `testGpuFwVulkan -k all` | **62 pass, 0 fail, 0 skip** | not run |
| `vk1.4-test` | all pass | not run |
| `testGpuFwLinuxPvr -k all` | 25 pass, 0 fail, 18 skip | not run |

No warning, page fault or reset in the kernel log of the Vulkan runs.

`partial-render` and `pb-contexts` pass now. They failed in E074 to E076 only because those runs used an older Mesa, without
`patches-vk1.4/28-partial-render`.

The other tests of `vk1.4-options` pass, except two groups:

- `poly-bresenham`: 23 of 14548 pixels, the same as on the K3 when all of the tests run in one process. The test was wrong, see `patches/mesa-patches/patches-vk1.4/README.md`;
- `sg-frag-*` and `sg-sample-*`: see [E078](E078-fine-derivatives.md).

## Conclusion

Both paths work on the BXE-2-32. `VM_BIND` itself (order, errors, several contexts, a GPU reset while binds wait) is tested by
`vm-bind`, `bind-race` and `bind-gate` of `testGpuFwLinuxPvr`.

## Open

- The K3.
- Lockdep: the kernel of the board does not have it.

## Later the same day: the version stays 1.2

`VM_BIND` no longer changes the version of the UAPI. Mesa makes an empty call once: a kernel without the ioctl returns `EINVAL`, and
then the CPU waits as before. With the final firmware, driver and Mesa, `testGpuFwVulkan` passes 88 of 88 tests, and `vm-bind`,
`bind-race` and `bind-gate` pass ([E085](E085-innocent-render-and-unbind.md)). The path without `VM_BIND` did not run again on a board
with the final build.

**Clean-room note.** Only our own firmware was run for this record.
