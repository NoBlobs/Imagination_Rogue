<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E001 — `0x0630` must be written after the other PDS registers

**Question.** The BXM-4-64 firmware passes 11 tests and fails 38 of `testGpuFwVulkan all`, with 72
resets. Which part of the code is wrong?

## Set-up

2026-12-23, K3 Pico-ITX, Linux 7.4, Mesa `f725b21` with the local patches, firmware built from
`84a24f8`. Every variant was built in its own scratch copy with a clean `build/` and its own build
number, checked in the kernel log.

The lead came from a mistake: `build/obj/` is shared by both BVNCs (see E066 of the BXE-2-32), so
a K3 build made after a K1 build contained the K1 code. That code gave 48 pass / 1 fail
(`texture2`) on the K3. The fault was therefore in the BXM-specific code.

## Observation

Swapping one function at a time for the BXE version, only `bvnc_units_init()` made `xfer` pass (and
`texture2` fail, because it lacks the BXM's own TPU registers `0x17C8`..`0x187C`). Inside it, the
values made no difference. The order of `BVNC_INIT_PRE_POLL` did:

| Change to the unchanged source | `xfer` | `texture2` |
|---|---|---|
| none | FAIL, 2 resets | PASS |
| `0x0608 = 1` moved to the end of the table | FAIL, 2 resets | PASS |
| `0x0648 = 1` moved to the end | FAIL, 2 resets | PASS |
| **`0x0630 = 1` moved to the end** | **PASS** | **PASS** |

Also tried alone, without effect: the `0x4050` / `0x06D8` overalloc writes (open point 3 of
`bvnc.h`), the TPU filter mode (4), the reset pulse (5), the SLC bypass, the MMU invalidation, the
core indices and the order of the table after the polls.

The full battery ran with `0x0630`, `0x0648` and `0x0608` moved, in that order, to the end of the
table, plus the change of E067 (BXE-2-32) in the shared code: **49 pass, 0 fail, 2 skip, 0 resets**.
`bigpb-layers` at 5M triangles passes too.

## Conclusion

`0x0630 = 1` acts on values written before it. The specification lists the registers in address
order (`docsClean/BXM-4-64/boot-gpu-init.md` 3.2) and does not say that the order matters.
`{ 0x0630, 0x01 }` is now the last entry of
`BVNC_INIT_PRE_POLL` in `src/bvnc/36.56.104.183/bvnc.h`. With only that line moved, plus E067 of the
BXE-2-32, `testGpuFwVulkan all` gives 49 pass, 0 fail, 2 skip and 0 resets, twice.

## Open

- Which of the later registers (`0x0640`..`0x0720`, `0x18C0`..`0x18E0`) it depends on. Answered in
  E002: `0x0720`.

**Clean-room note.** Found by comparing our own two implementations on the GPU.
