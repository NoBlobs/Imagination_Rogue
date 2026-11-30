<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E061 — FW 0001: geometry stuck after a 3D lockup recovery (stale PM slots)

**Question.** `testGpuFwLinuxPvr` bug report
`docs/firmware-bugs/0001-geometry-stuck-after-3d-lockup-recovery.md`. On a freshly booted
board, `linuxfwtest -k -R mf.lfwt null-cdm null-tq` fails 2 of 2 runs. After the two 3D
lockup recoveries of `null-tq`, every render hangs: the firmware keeps visiting the
`GEOM` command header and never kicks it.

## Cause (trace captured with snapshots every 0.25 s)

```text
Begin hardware reset (HWR Counter=2)                          ← first null-tq lockup
Requesting reconstruction for freelist 0xc00c6000 (ID=-559038752)   ← 0xDEADBEE0
Requesting reconstruction for freelist 0xc004b000 (ID=0)
Reconstruction of freelist ID=1588444896 failed               ← 0x5EADBEE0
Reconstruction of freelist ID=0 complete
...
Holding Scheduling on DM 2 for OSid 0 due to pending freelist reconstruction
```

1. **Stale PM slots.** The PM slot tracking (`pm_slots[]`, Q38) still pointed to the
   HWRTData and free lists of `null-cdm`'s clean replay after that process ended and the
   host freed them (KCCB `CLEANUP`). At the next HWR, `pm_hwr_reconstruct()` collected
   them, reading freed memory. The host poisons freed firmware objects, so the ID read was
   `0xDEADBEE0`.
2. **The ID compare.** That ID has bit 31 set, the
   `ROGUE_FWIF_FREELISTS_RECONSTRUCTION_FAILED_FLAG` bit. The host echoed it back, and
   `pm_reconstruct_update()` cleared the flag from the reply's ID before comparing it
   with the stored ID, which still had the bit. The two never matched, so the
   reconstruction stayed pending forever. The E054 hold then kept DM 2 and DM 3 from
   running, which is the reported hang.

The variants that do not hang fit this. Without `-R` there is no render work, so the
slots never point to freed lists. When the GPU powers off in between, `pm_invalidate()`
clears the slots.

## Fix

- **`pm_resource_freed()`** (`src/pm.c`), called by `sched_cleanup()` when a
  `CLEANUP_HWRTDATA` or `CLEANUP_FREELIST` is answered "not busy": every PM slot loaded
  from that HWRTData or holding that free list is forgotten, and so is the SPM state of
  that HWRTData. A destroyed resource is no longer stored back, synchronised or
  reconstructed.
- **`pm_reconstruct_update()`** compares the IDs with the failure flag cleared on both
  sides.

The build has no warnings; `check-trace-args` and `fw-preflight` pass. Firmware
`cb1fbf86…`.

## Results (board)

| Run | Result |
|---|---|
| Old firmware (`88231630…`), fresh boot | `null-tq` **FAIL** (122 s), `Holding Scheduling on DM 2` with no completion, then `Job timeout` |
| Fixed firmware, fresh boot, 2 runs | `null-cdm` PASS, `null-tq` **PASS** (61 s; the two 30 s lockups are the test), rc 0. No freed free list requested, no `Job timeout`, no kernel warning |
| `testGpuFwVulkan -k all` afterwards | **48 pass / 0 fail / 2 skip** |
| `stress` | **20/20** |

A first rerun without a reboot (driver unloaded while hung) logged a kernel
`workqueue: cannot queue … on wq` warning. That came from unloading the old, hung driver,
which left a stale delayed work. It does not occur after a fresh boot.
