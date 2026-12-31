# 0001 – drm/imagination: BXE-2-32 MC1 as experimental

**Origin:** ours (the same driver change as commit `00c08d3af3f6` of the `NoBlobs/linux` fork, redone
on v7.4-rc4).
**Depends on:** nothing in the code; it is only useful with patches 0003–0006 and 0009.

## Why it is needed

`powervr` reads the BVNC from the GPU registers in the probe and only goes on if the core is in the
table of `pvr_gpu_support_level()`. In v7.4-rc4 the table has AXE-1-16M, BXM-4-64 and BXS-4-64. The
BXE-2-32 of the K1 (36.29.52.182) falls in `PVR_GPU_UNKNOWN` and the probe fails with `-ENODEV`, even
though the `spacemit,k1-gpu` compatible is already documented in the binding.

## What changes

`drivers/gpu/drm/imagination/pvr_device.c`:

```c
case PVR_PACKED_BVNC(36, 29, 52, 182):
	return PVR_GPU_EXPERIMENTAL;
```

`drivers/gpu/drm/imagination/pvr_drv.c`:

- `MODULE_FIRMWARE("powervr/rogue_36.29.52.182_v1.fw")`, so that `initramfs`/`dracut` know that they
  must include the firmware;
- the BXE-2-32 MC1 is added to the list of cores in the documentation comment of the driver, marked as
  experimental.

## Why experimental and not supported

`PVR_GPU_EXPERIMENTAL` only binds with `exp_hw_support=1`. It is the level that upstream uses for cores
without Vulkan conformance in Mesa, which is the situation of the BXE-2-32 today: the firmware is the
free one of this project and a Mesa without our patches still needs `PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1`. Promoting it to
`PVR_GPU_SUPPORTED` can wait until both are ready.

## Use

```bash
sudo install -D -m 0644 rogue_36.29.52.182_v1.fw \
    /lib/firmware/updates/powervr/rogue_36.29.52.182_v1.fw
sudo modprobe powervr exp_hw_support=1
```

## Not in this patch

The other changes to `drm/imagination` are not needed for the GPU to probe and run, so they are in
separate folders: the `DRM_PVR_DEV_QUERY_FW_INFO_GET` query in `../00-patches-community-pvr/`, the
[`ctx_switch`](../03-patches-new-features/) and [`hcs_deadline_ms`](../08-patches-experimental/01-hcs-deadline-ms/) parameters, and the fixes in
`../02-patches-bugs-fix/`.
