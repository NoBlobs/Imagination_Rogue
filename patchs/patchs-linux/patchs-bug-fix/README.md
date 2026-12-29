# Patches: bug fixes for the `powervr` driver

Bugs in the mainline `drivers/gpu/drm/imagination` driver that we found while testing on the
SpacemiT K1 (BXE-2-32) and K3 (BXM-4-64). None is specific to these boards: they are all in the
common code of the driver and affect every supported PowerVR GPU (TI AM62, TH1520, K3...).

The first four were found by the ioctl test tool `linuxfwtest`, now published as
[testGpuFwLinuxPvr](https://github.com/NoBlobs/testGpuFwLinuxPvr) (test tools team). Here its
patches were reapplied on the mainline and got a valid author, `Fixes:` tags and messages wrapped at
72 columns. The code is identical.

| Folder | Bug | Severity | Who can trigger it | `Fixes:` |
|---|---|---|---|---|
| [01-job-cmd-double-free](01-job-cmd-double-free/README.md) | `job->cmd` freed twice when the command stream is invalid | corrupts the slab, oops/hang | any process with access to the render node | `eaf01ee5ba28` |
| [02-sync-null-syncobj](02-sync-null-syncobj/README.md) | `drm_syncobj_put(NULL)` when a signal names a syncobj that does not exist | oops (NULL dereference) | any process with access to the render node | `eaf01ee5ba28` |
| [03-runtime-idle-after-irq](03-runtime-idle-after-irq/README.md) | the GPU never enters runtime suspend after a KCCB command without a PM reference | power/heat, no crash | normal use (closing the fd, destroying a VM or context) | `cc1aeedb98ad` |
| [04-hwrt-layer-limit](04-hwrt-layer-limit/README.md) | `CREATE_HWRT_DATASET` accepts any number of layers | exhausts the RAM and hangs the machine; leaks objects | any process with access to the render node | `6eedddab733b` |
| [05-stop-gpu-before-free](05-stop-gpu-before-free/README.md) | the firmware memory is freed while the firmware still runs | corrupts kernel memory, oops/hang | root, by unloading the module or unbinding the driver | `cc1aeedb98ad` |
| [06-power-between-geometry-and-fragment](06-power-between-geometry-and-fragment/README.md) | the GPU is powered off after a geometry whose fragment is still waiting (workaround for the free firmware) | the render is lost, GPU reset | an application that submits the two jobs apart | – |
| [07-mmu-flush-race](07-mmu-flush-race/README.md) | pages are freed, or a job starts, before an MMU flush that another thread sends | can corrupt kernel memory | several processes, if one ends while its job still runs | not looked up |
| [08-unbind-while-in-use](08-unbind-while-in-use/README.md) | the removal of the driver frees what open files still use | oops, or programs that wait forever | root, by unbinding the driver; a device that disappears | not looked up |
| [09-hard-reset-of-a-hung-gpu](09-hard-reset-of-a-hung-gpu/README.md) | the hard reset gives up when the GPU hangs | the GPU is lost until the module is loaded again | a firmware that stalls while the GPU hangs | not looked up |
| [10-irq-handler-waits-for-suspend](10-irq-handler-waits-for-suspend/README.md) | the IRQ handler and a runtime suspend wait for each other | the driver stops until a reboot | a request of the firmware that arrives when a suspend starts | not looked up |
| [11-close-with-running-jobs](11-close-with-running-jobs/README.md) | the memory of a closed file is unmapped while the GPU still uses it | a GPU reset for each job in the queue; the jobs of killed programs delay the others | any process with access to the render node, by exiting | not looked up |

Bugs 01, 02 and 04 can be triggered by an unprivileged process. That is why these three carry
`Cc: stable@vger.kernel.org`.

## Applying

`../apply-patchs.py` applies them, together with the other folders, on v7.4 (branch `k1-gpu`).

Patches 01 to 04 do not depend on each other or on the enablement series. They also apply with
`git am` on a clean v7.4-rc4 and on top of `../patchs-enable-k1-bxe_2_32` or
`../patchs-enable-k3-bxm_4_64`. Patch 05 was only applied after them,
and 06 after 04 and 05. Patch 07 was applied after 06. Patches 08 to 10 come last, after
`../patchs-vk1.4`, because 08 also changes code of its `05-vm-bind`. Patch 11 was
written after `../patchs-performance`, and comes after it.

## Verification status

- The first four bugs were confirmed by reading the code of v7.4-rc4.
- The results quoted in the READMEs of 01 to 04 come from the reports of testGpuFwLinuxPvr on the
  BPI-F3.
- 01 to 05 run on the K1 and the K3 with Linux 7.4 (2026-12-23).
- 06: its cases (`geom-hold`, `rec-gap`) pass on the K1 (2026-12-25) and on the K3 (2026-12-26).
- 07: tested in a model on a PC. On the K1 it runs with all of the suites (2026-12-25), but the race was never seen there, nor on
  the K3 (2026-12-26), where it was suspected.
- 08, 09 and 10 were tested on the K1 (2026-12-25) and on the K3 (2026-12-26).
- 11 was tested on the K3 (2026-12-29), and **not yet on the K1**. It needs the firmware of the same date to cancel the
  first job of each queue, and works without it.

## Not here

Two other changes to the driver are **not** bug fixes:

- `DRM_PVR_DEV_QUERY_FW_INFO_GET` and UAPI 1.1.0: the version accepted upstream (`drm-misc-next`,
  `de30740dccd8`) is in `../patchs-community-pvr/`;
- the `ctx_switch` and `hcs_deadline_ms` parameters: in `../patchs-experimental/`.

## Before sending upstream

All of the patches carry the author's `Signed-off-by`. The messages of 01 to 04 name the tool by its
current name, with the public link (<https://github.com/NoBlobs/testGpuFwLinuxPvr>), and describe how
to reproduce each bug through the ioctl.
