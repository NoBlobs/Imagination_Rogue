# Kernel patches for Vulkan 1.4

Changes to the `powervr` driver that a Vulkan 1.4 driver needs, one folder per change. Unlike
`../patchs-bug-fix`, they **change the UAPI**.

| Folder | What it does | Changes the UAPI |
|---|---|---|
| [01-context-state](01-context-state/README.md) | tells userspace that a context lost work, and why | yes |
| [02-wait-for-fw-boot](02-wait-for-fw-boot/README.md) | waits for the firmware on every boot, not only on the first one | no |
| [03-job-timestamp](03-job-timestamp/README.md) | the firmware writes the time when a job ends | yes |
| [04-cached-memory](04-cached-memory/README.md) | lets userspace ask for memory that is cached on the CPU | yes |
| [05-vm-bind](05-vm-bind/README.md) | maps and unmaps memory in the order of sync objects, without a wait on the CPU | yes |

They apply last, after `../patchs-community-pvr`, which brings UAPI 1.1.0. All of them together are
**UAPI 1.2.0**: one more than the version of the manufacturer, and it stays there for now, also when something is added.
The ioctl numbers, the new fields, the flag and this version are **local**: none of this was accepted upstream, and all of it may
change. Until 2026-12-25 some of the patches had the versions 1.3 and 1.4, so a module built before that day can say 1.2 without
the timestamps, the cached memory or `VM_BIND`: build the kernel, Mesa and the firmware from the same revision of this repository.

The interface between the kernel and the firmware (FWIF) has its own version, which is also 1.2 here: 1.1
and the `POST_TIMESTAMP` command of `03-job-timestamp`.

The patches carry the author's `Signed-off-by`.