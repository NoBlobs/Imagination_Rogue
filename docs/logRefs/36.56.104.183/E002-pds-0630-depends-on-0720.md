<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E002 — `0x0630` depends on `0x0720`

**Question.** E001 showed that `0x0630 = 1` must be written late. After which register?

## Set-up

2026-12-23, K3 Pico-ITX, Linux 7.4, Mesa `f725b21` with the local patches. Ten firmwares from the
same source, each with `{ 0x0630, 0x01 }` after a different entry of `BVNC_INIT_PRE_POLL`. Test:
`testGpuFwVulkan xfer`, once per firmware, the module reloaded in between.

## Observation

| `0x0630` written after | `xfer` | Resets |
|---|---|---|
| `0x0608` (specification order), `0x0640`, `0x0648`, `0x0658`, `0x0698`, `0x06C0` | fails | 1 each |
| `0x0720`, `0x18C0`, `0x18C8`, `0x18D0`, `0x18E0` (current source) | **PASS** | 0 |

## Conclusion

`0x0720 = 0x15` must be in place when `0x0630 = 1` is written. The other registers do not matter.
The source keeps `0x0630` last, which satisfies this.

**Clean-room note.** Only our own firmware was varied.
