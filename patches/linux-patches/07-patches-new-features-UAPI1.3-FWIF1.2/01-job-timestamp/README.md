# 01 – Timestamps

**Files:** `pvr_drv.h`, `pvr_fw.c`, `pvr_job.c`, `pvr_job.h`, `pvr_queue.c`,
`pvr_rogue_fwif.h`, `include/uapi/drm/pvr_drm.h`. Uses the clock correlation added in folder 06.

## The problem

Vulkan 1.4 requires timestamp queries. The shaders of these GPUs read zero from the timer registers, and
the timer that works (`ROGUE_CR_TIMER`) is only visible to the firmware and restarts when the GPU is
powered off.

## The change

1. **UAPI 1.3.0:** `drm_pvr_job.timestamp_addr` is the address of a `struct drm_pvr_job_timestamp`, which
   the firmware writes when the job ends, before its fence. It must be aligned to 16 bytes. Zero means
   no timestamp. `DRM_PVR_FW_INFO_TIMESTAMPS`, in `DRM_PVR_DEV_QUERY_FW_INFO_GET`, says if it can be used.
2. **Command:** `ROGUE_FWIF_CCB_CMD_TYPE_POST_TIMESTAMP` goes between the job and its `UPDATE`.
3. **Clock (folder 06):** each time that the firmware boots, the driver writes an entry in `time_corr[]` with the time
   of `CLOCK_MONOTONIC_RAW` and the timer of the GPU. The firmware counts from it, in nanoseconds.

**The payload of the command is local.** The public headers name `POST_TIMESTAMP` but do not describe its
payload, so this patch and the firmware of this repository define one. The driver only sends it to a
FWIF 1.2 or later in the 1.x series with bit 31 of the flags of its `.fw` header, which `tools/mkfw.py` sets. With any other
firmware, `timestamp_addr` must be zero.

The firmware walks the page tables of the job's VM context, and does not write to an address that is not
mapped, is read-only or is protected for the parameter manager.

## Verification

K1 and K3, with Mesa's timestamp queries (`mesa-patches/11-patches-new-features-UAPI1.3-FWIF1.2/01-timestamps`), see
[E072](../../../../docs/logRefs/36.29.52.182/E072-timestamps.md):

| Test | Result |
|---|---|
| Order, and time between the submission and the end as seen by the CPU | right, also after power-offs |
| Address that is not aligned, or beyond the address space | `EINVAL` |
| Address that is not mapped | the job ends, nothing is written, no page fault |
| Old firmware with this kernel, and new firmware with UAPI 1.1.0 | no timestamps, the rest works |

Not tested: addresses that are read-only or protected, and a hard reset. `checkpatch.pl --strict` and
`make W=1` are clean.
