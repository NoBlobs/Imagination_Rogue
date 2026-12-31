<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E073 — Partial renders lose the image because of Mesa

**Question.** Why does a render that takes a partial render lose its image (E069)? Is it the firmware or Mesa?

## Set-up

2026-12-24, K1 (BXE-2-32) and K3 (BXM-4-64), Linux 7.4, the firmware of E072, tests over the serial console. Mesa
`f725b21` with the local patches, before and after `patches/patches-mesa/patches-vk1.4/28-partial-render`. The firmware is
the same in both cases.

The lead is in the driver. After a partial render the firmware uses the background program `pds_pr_bgnd` of the fragment
command (`docsClean/BXE-2-32/partial-render-spm.md`, "Multi-PR kick state"), which has to load what the partial render
stored. `pvr_load_op_state_data_create_and_upload()` filled it with a second copy of the load operations. For an
attachment that is cleared, this clears the tile again. The driver already had the right program, which reads the scratch
buffer, but only used it for renders that are split by a barrier.

## Observation

| Test | Mesa before | Mesa after |
|---|---|---|
| K1, `bigpb` 5M | FAIL: 1048576 of 1048576 pixels wrong | pass, 2 frames |
| K3, `bigpb` 12M | FAIL: 1048576 of 1048576 pixels wrong | pass, 2 frames |
| K1, `partial` of `vk1.4-options`, 3M large triangles, cleared image | FAIL | pass |
| K3, the same with 7M | FAIL | pass |

`partial` also passes on both with the patch when the image is loaded, with 4 samples, and with two images. It checks
tiles that have nothing after the partial render too. No resets.

## Conclusion

The cause is in Mesa. The firmware does the partial render, the reload and the final render correctly in these tests.

## Open

- `bigpb-rta` of E069, a layered partial render, was not run again.
- Depth and stencil after a partial render are only tested by `bigpb`, which has a depth buffer.
