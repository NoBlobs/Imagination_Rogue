# 05 – The firmware memory is freed while the firmware still runs

**Files:** `pvr_drv.c`, `pvr_power.c`, `pvr_power.h`, `pvr_device.h`
**Fixes:** `cc1aeedb98ad` ("drm/imagination: Implement firmware infrastructure and META FW support")

## The bug

`pvr_remove()` calls `pm_runtime_suspend()` to stop the firmware, ignores the result and frees the
memory shared with it. The suspend is refused, and the firmware keeps running, when:

- something holds a runtime PM reference, for example `on` in `power/control`;
- an earlier runtime PM call left an error;
- the device is lost: `pvr_power_device_suspend()` then fails in `drm_dev_enter()`;
- the firmware does not become idle in time.

## Symptom

The kernel is corrupted some time later, anywhere. On the K3 it was an oops in `__zap_vma_range()`,
about a second after an unload, and the board hung. One user page table was full of a 96-byte
pattern: the interrupt frame of our firmware (`int_common` in `vectors.S`), with `EPC` and `$25` in
`irq_dispatch` and `0xdeadbee0`, the content of the kernel's fault page, in the registers. The
firmware was running without its page tables, and its stack, which stays mapped, was a page that the
kernel had already given away.

Why the suspend failed that time is not known: 28 more unloads after a GPU fault, 14 on each board,
all suspended. With `on` in `power/control` it fails every time (`-EAGAIN`), and the firmware data is
seen changing afterwards.

## The fix

`pvr_power_shutdown()` only returns with the GPU off. It suspends as before; if that was refused, it
disables runtime PM, stops the watchdog (which reads registers), asks the firmware to stop, and if
that fails asserts the soft reset. Runtime PM stays disabled until the DRM device is unplugged.

## Verification

K1 (BXE-2-32) and K3 (BXM-4-64), a checksum of the 21 firmware objects taken right after the shutdown
and again 0.7 s later, with a render before each unload:

| Case | Unloads per board | Objects changed |
|---|---|---|
| GPU suspended normally | 2 | 0 |
| `on` in `power/control` | 3 | 0 |
| the same, with the firmware treated as not answering (soft reset) | 3 | 0 |

`testGpuFwVulkan all` afterwards: 49 pass, 0 fail, 2 skip on both. Not tested: a device that is really
lost, and a driver unbound while an application uses it.
