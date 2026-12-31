<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E003 — Does the BXM-4-64 pass what the BXE-2-32 passes?

**Question.** The changes of E070 and E071 of the BXE-2-32 are in shared code, and the long series
had never run on this GPU. Are the results the same?

## Set-up

2026-12-23, K3 Pico-ITX, Linux 7.4 with all the patches of `patches/linux-patches`, Mesa `f725b21`
with the local patches, firmware of E071 (build C). `bigpb-rta` is the local test of E069.

## Observation

| Test | Result | Resets |
|---|---|---|
| `testGpuFwVulkan all` | 49 pass, 0 fail, 2 skip | 0 |
| power-off between a geometry and its fragment (E071): `multiframe` ×3, `bigpb` ×2 | **FAIL**, as on the BXE-2-32 | 1 each |
| `stress` ×5 | pass | 0 |
| `null-threads` ×9 | pass (it never ends on the BXE-2-32, E070) | 100 each |
| `testGpuFwLinuxPvr` `rec-parallel` ×100, `rec-pm` ×3, `pm-idle`, `leaks` | pass | 0 |
| `testGpuFwLinuxPvr` groups `uapi`, `stream`, `life` | 23 pass | 0 |
| 14 more `rec-*` tests | pass | 0 |
| `hwr-fault`, `hwr-3d-fault` | guilty lockup, right address; new devices work | 1 each |
| `hwr-matrix` | an innocent job running at the reset is lost, as on the BXE-2-32 (E070) | – |
| `bigpb`, `bigpb-rta` 5M, ×20 each | pass, **no partial render** | 0 |
| `bigpb` 8M | pass, no partial render | 0 |
| `bigpb` 12M, `bigpb-rta` 12M | **FAIL: all wrong**, with a partial render | 0 |

## Conclusion

Same results as the BXE-2-32, except `null-threads`. The black image after a partial render (E069 of
that GPU) and the loss of a render over a power-off (E071) are the same.
This GPU only needs more triangles to run out of parameter memory, so its passes at 5M, here and in
E001, say nothing about partial renders.

## Open

- The cause of the black image (E069 of the BXE-2-32). Found in Mesa, see E073 of that GPU.
- The questions of Q46 and Q47.
