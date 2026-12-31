<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E078 — Fragment subgroups on the K1: the fine derivatives were coarse

**Question.** The first run of `mesa-patches/patches-vk1.4/30-fragment-subgroups` on a board gave wrong quad operations and
masks with more invocations than the image. Is it the hardware, the firmware or Mesa?

## Set-up

2026-12-25, K1 (BXE-2-32), our firmware as in E077, Mesa `f725b21` with all of the patches. `vk1.4-options`, tests `sg-frag-*`
and `sg-sample-*`. For the derivatives, a fragment shader that writes `dFdxFine()` and `dFdyFine()` of integers below 65536 for
each pixel of a 64x64 image, compared with the difference of the two fragments. It was only for this record.

## Observation

**Quad operations.** 1728 of the 4096 pixels have the wrong `dFdxFine()`, all of them in the second row of a quad:

| Fragment of the quad (0,0) | `dFdxFine(n)` | Expected |
|---|---|---|
| 0 and 1 (first row) | -34383 | -34383 |
| 2 and 3 (second row) | **-34383** | 31153 |

`dFdyFine()` is wrong in the second column in the same way. So the fine derivative gives what the coarse one gives. In Mesa,
`O_FDSXF` and `O_FDSYF` have two encodings. The short one, for a source without negation or absolute value, had the numbers of
the coarse operations (`dsx`, `dsy`).

**Masks.** For a draw that covers the image, `subgroupBallot(true)` has bits of invocations that write nothing. In all of the 24
subgroups that were printed, they belong to quads where another invocation does write, for example 1 of 4 written and the
other 3 only in the mask. The reductions count them with the right values.

## Conclusion

- The derivatives are a bug of Mesa, for any shader that uses `dFdxFine()` or `dFdyFine()`, not only for the subgroups. Fixed by
  `patches-bug-fix/04-fine-derivatives`.
- The extra invocations are helper invocations: quads that a triangle covers in part. The image has no edge of a triangle, but
  one triangle is much larger than it, so the hardware probably divides it. That division was not observed directly. Vulkan
  allows helper invocations in the subgroup operations. The test was wrong, and now accepts them only in a quad that
  has a written invocation.

## With the fix

`dFdxFine()` and `dFdyFine()` are right in all of the 4096 pixels. All of the `sg-frag-*` tests pass, also inside an `if` and a loop, with
the four fragments of each quad in consecutive numbers. The compute tests `sg-comp-*` pass as before.

With sample shading, 13 masks still looked wrong. The test numbered a subgroup by the position of its first invocation. If that
one is a helper, its position belongs to an invocation of another subgroup, so two subgroups had the same number. The
test now ignores the helpers for the number, and all of the `sg-sample-*` pass: 54 fragment tests in total.

**Clean-room note.** Only our own firmware was run for this record.
