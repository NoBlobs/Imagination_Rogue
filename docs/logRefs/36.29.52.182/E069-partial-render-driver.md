<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E069 — Partial renders still give a black image on the K1

**Question.** E068 left two cases open: `bigpb` at 5M triangles, and a partial render of a layered
render. Do they pass with the current firmware?

## Set-up

2026-12-23, K1 (BXE-2-32), Linux 7.4, Mesa `f725b21` with the local patches, firmware of E071
(build C). A new test, `bigpb-rta`, draws layers 1 to 3 before the grid of layer 0, so that a partial render is a
layered one, and clears half of each layer again afterwards. It is in a local copy of
`testGpuFwVulkan` and not published.

## Observation

| Test | Partial renders | Result |
|---|---|---|
| `bigpb-rta` 1M, 4M | none | pass |
| `bigpb-rta` 5M, 6M | yes | FAIL: layer 0 all wrong |
| `bigpb` 1M | none | pass |
| `bigpb` 5M | yes | FAIL: all wrong |

No resets. "None" and "yes" come from `Partial render:1` in the trace. The trace buffer keeps old
entries, so the module must be loaded again before a run that follows a partial render.

## Conclusion

On the BXE-2-32 every render in these tests that takes a partial render loses its image. These runs
do not tell whether the cause is in the firmware or in Mesa.

## Open

- The cause, and on which side it is: not looked at. Found in Mesa, see E073.
- The BXM-4-64 fails in the same way, but only from 12M triangles on (E003 of that GPU).
