# 02 – Memory that is cached on the CPU

**Files:** `pvr_drv.h`, `pvr_gem.c`, `pvr_gem.h`, `include/uapi/drm/pvr_drm.h`.

## The problem

The driver maps every object write-combined on these boards, because the GPU does not see the CPU caches.
Each load of the CPU then goes to the main memory, so reading back what the GPU wrote is slow. Vulkan has
`VK_MEMORY_PROPERTY_HOST_CACHED_BIT` for that.

## The change

`DRM_PVR_BO_CPU_CACHED`, a flag of `DRM_IOCTL_PVR_CREATE_BO`, maps the object cached. The kernel cleans the
caches once, when it creates the object. After that, userspace cleans and invalidates what it uses, with
the instructions of Zicbom, which does not need a system call.

The flag needs `DRM_PVR_BO_ALLOW_CPU_USERSPACE_ACCESS`. The object cannot be exported, because the importer
would not know that it has to do the same.

## Verification

Only on the K3 (kernel 7.4.0, 2026-12-24), with `mesa-patches/patches-performance/test/perf-test cached`:

| Test | Result |
|---|---|
| The CPU writes and the GPU reads, and the other way round, 4 MiB | right |
| Reading 4 MiB from the CPU | 7.2 GB/s, write-combined 0.48 GB/s |

**The parts that the CPU and the GPU use at the same time must be 256 bytes apart on the K3**, not the
64 bytes of its cache lines. When `memset()` writes the first line of 256 bytes, the CPU (X100) can write
the other three back later, over what the GPU has written in the meantime. It was seen with 64 and 128 bytes
between them, never with 256. Mesa reports that as `nonCoherentAtomSize`.

Not tested: the K1.
