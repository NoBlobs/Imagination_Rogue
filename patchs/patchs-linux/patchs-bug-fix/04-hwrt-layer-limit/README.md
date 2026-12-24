# 04 – `CREATE_HWRT_DATASET` has no layer limit

**File:** `drivers/gpu/drm/imagination/pvr_hwrt.c`
**Fixes:** `6eedddab733b` ("drm/imagination: Implement free list and HWRT create and destroy
ioctls"), v6.8
**Origin:** `0004-drm-imagination-bound-hwrt-dataset-layers.patch` of testGpuFwLinuxPvr (formerly
linuxfwtest), tests `rt-limits` and `hwrt-layers`. It is the "FW 0003" report, which
[E062](../../../../docs/logRefs/36.29.52.182/E062-fw0002-cleanup-types.md) showed to be a bug of the
kernel and not of the firmware.

## The bugs

1. **No limit.** `args->layers` (u32) is used without a check. With more than one layer,
   `hwrt_init_fw_structure()` creates two firmware objects (SRTC and RAA) of `layers * sizeof(u32)`
   bytes each, and the pages are allocated before they are mapped in the firmware address space. With
   `layers = UINT32_MAX` the first object alone asks for 16 GiB: memory runs out and the machine
   stops responding, with no oops on the console. Only a power cycle brings it back. With 2^24 layers
   the creation fails with `-ENOSPC`, but only after allocating about 70 MiB.
2. **Truncation and leak.** `hwrt->max_rts` is a `u16` assigned from the `u32` `args->layers`. The
   creation tests `args->layers > 1`, but the destruction (`hwrt_data_fini_fw_structure()`) tests
   `hwrt->max_rts > 1`. With 65536 layers (`max_rts` = 0), the two objects are created and never
   freed.

Both can be triggered by any process that opens the render node.

## The fix

```c
#define PVR_HWRT_MAX_LAYERS 2048
...
	if (!args->layers || args->layers > PVR_HWRT_MAX_LAYERS)
		return -EINVAL;
```

at the start of `hwrt_init_kernel_structure()`, before any allocation.

- **0 layers:** refused, because it makes no sense and would take the `max_rts` = 0 path.
- **2048:** the maximum texture array depth of these cores, which is also the value that Mesa
  advertises (`maxImageArrayLayers`) and the size of the RTC bitmap used by the firmware. It fits
  easily in a `u16`, so the mismatch between creation and destruction goes away too.

## For upstream

Mesa returns 2048 for the whole Rogue architecture (`rogue_get_render_size_max_z()` in
`src/imagination/include/hwdef/rogue_hw_utils.h`), so one constant is enough for every core that the
driver supports today (AXE, BXE, BXM, BXS). If the driver ever gains another architecture, the limit
should come from the device info.
