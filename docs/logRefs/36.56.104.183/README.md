<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Experiments on the BXM-4-64 (`36.56.104.183`, SpacemiT K3)

| Id | Date | Question | Result |
|---|---|---|---|
| [E001](E001-pds-0630-write-order.md) | 2026-12-23 | Why 38 tests fail with 72 resets | `0x0630 = 1` is written too early in the unit initialisation; moved after the other PDS registers, 49 pass / 0 fail / 2 skip (with E067 of the BXE-2-32). Fixed in `bvnc.h` |
| [E002](E002-pds-0630-depends-on-0720.md) | 2026-12-23 | Which register `0x0630` depends on | `0x0720`: it must be written before `0x0630 = 1` |
| [E003](E003-parity-with-the-bxe.md) | 2026-12-23 | Does this GPU pass what the BXE-2-32 passes? | Yes, long series included. A partial render needs 12M triangles here and gives the same black image |
| [E004](E004-mmucache-during-a-job.md) | 2026-12-24 | Why the sparse image test sometimes faults at address 0 | `MMUCACHE` invalidates the MMU caches while a job runs, and the fault comes right after it (one trace). Asked in Q48 |
| [E005](E005-optional-paths.md) | 2026-12-24 | Do pixel merging, multisampling in the tiles and the other optional paths work, and are they faster? | Yes, with the same images. No change in the firmware. Not run on the BXE-2-32 yet |
| [E006](E006-transfers-beside-other-clients.md) | 2026-12-24 | Why transfers fail beside other clients | Two causes. Sample positions of a multisampled render stayed in `0x0FA0`: fixed in `kick.c`. A transfer hangs when it gets the page catalogue slot that the last job used: slots are now chosen by least recent use, not run on the board yet; asked in Q51 |
