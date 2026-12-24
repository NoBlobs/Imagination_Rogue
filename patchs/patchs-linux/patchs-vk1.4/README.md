# Kernel patches for Vulkan 1.4

Changes to the `powervr` driver that a Vulkan 1.4 driver needs, one folder per change. Unlike
`../patchs-bug-fix`, they **change the UAPI**.

| Folder | What it does | UAPI |
|---|---|---|
| [01-context-state](01-context-state/README.md) | tells userspace that a context lost work, and why | 1.2.0 |

They apply last, after `../patchs-community-pvr`, which brings UAPI 1.1.0. The ioctl number and
version 1.2.0 are **local**: none of this was accepted upstream, and both may change.

The patches carry the author's `Signed-off-by`.