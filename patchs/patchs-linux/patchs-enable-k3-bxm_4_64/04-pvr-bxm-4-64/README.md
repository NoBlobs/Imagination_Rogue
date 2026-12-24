# 04 – drm/imagination: BXM-4-64 MC1 36.56.104.183 as experimental

**Origin:** ours.
**Depends on:** `../../patchs-enable-k1-bxe_2_32/03-pvr-bxe-2-32`, only for the context of the patch.

## Why it is needed

BXM-4-64 is the name of a family, not of a single configuration. The `powervr` of v7.4-rc4 knows the
BXM-4-64 **36.52.104.182** (T-Head TH1520). The one of the K3 is **36.56.104.183**: same branch and
number of clusters, but a different version and config (another set of features and quirks, and another
firmware). The driver classifies this BVNC as `PVR_GPU_UNKNOWN`. Without this patch it does work with
`exp_hw_support=1`, but it prints "Running on unknown hardware" and `MODULE_FIRMWARE` does not list the
right firmware.

## What changes

`drivers/gpu/drm/imagination/pvr_device.c`:

```c
case PVR_PACKED_BVNC(36, 56, 104, 183):
	return PVR_GPU_EXPERIMENTAL;
```

`drivers/gpu/drm/imagination/pvr_drv.c`: the BXM-4-64 MC1 (36.56.104.183) is added to the list in the
documentation comment of the driver, and `MODULE_FIRMWARE("powervr/rogue_36.56.104.183_v1.fw")` is
declared.

## Where the BVNC comes from

**Confirmed on 2026-12-23:** it is the one that `powervr` reads from the `CORE_ID` register on a K3
Pico-ITX. When the patch was written we had no board, and the value came from:

- the BayLibre Android port for the K3 (<https://github.com/BayLibre/android_device_spacemit_k3>),
  which uses the upstream `DRM_POWERVR`, names the GPU as BXM-4-64 36.56.104.183 and ships
  `firmware/powervr/rogue_36.56.104.183_v1.fw`;
- Imagination, which publishes `rogue_36.56.104.183_v1.fw` in
  <https://gitlab.freedesktop.org/imagination/linux-firmware> (branch `powervr`). It was originally
  requested for the Allwinner A733 (issue #12);
- Mesa, which has device info for 36.56.104.183 (`1db1038a61a`,
  `src/imagination/common/device_info/bxm-4-64.h`).

The vendor kernel (`spacemit-com/linux-6.18`, branch `k3-br-v1.0.y`) uses the proprietary driver
(`compatible = "img,rgx"`), so it does not help to confirm it.

If the `dmesg` of another K3 shows a different BVNC, change the four numbers in this patch and the name
of the firmware.

## Why experimental

Same criterion as for the K1: upstream uses `PVR_GPU_SUPPORTED` only for cores with conformant Vulkan
in Mesa.
