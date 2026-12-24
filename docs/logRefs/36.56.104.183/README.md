<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Experiments on the BXM-4-64 (`36.56.104.183`, SpacemiT K3)

| Id | Date | Question | Result |
|---|---|---|---|
| [E001](E001-pds-0630-write-order.md) | 2026-12-23 | Why 38 tests fail with 72 resets | `0x0630 = 1` is written too early in the unit initialisation; moved after the other PDS registers, 49 pass / 0 fail / 2 skip (with E067 of the BXE-2-32). Fixed in `bvnc.h` |
