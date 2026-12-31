<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E079 — 16-bit floats with F16SOP

**Question.** Does `F16SOP`, as the answer to Q49 describes it (`docsClean/BXE-2-32/f16sop.md`), work in the compiler of Mesa, and
does it make 16-bit floats faster?

## Set-up

2026-12-25, K1 (BXE-2-32), our firmware as in E077, Mesa `f725b21` with all of the patches, with and without
`mesa-patches/EXP-native-float16`. The patch puts two additions, products, sums of products, minimums or maximums of 16 bits in one
instruction, and keeps the values in the two halves of a register. A new test, `half-ops` of `vk1.4-options`, compares 16
shapes of expressions with the CPU: the results have to be exact.

## Observation

| Test | 32-bit operations | `F16SOP` |
|---|---|---|
| `half-ops`, 32768 values | 0 wrong | 0 wrong |
| `small-types`, `io16` of `vk1.4-options` | pass | pass |
| `perf-test half`, the loop with 32 bits | 400.9 ms | 400.9 ms |
| `perf-test half`, the loop with 16 bits | 401.1 ms | **240.0 ms** |

The first build had wrong results when both halves of a register were read. It was a mistake of the patch, not of the
document: `unpck` takes a mask of the element, not its number.

## Conclusion

The encoding of the document is right for the full form with sums, minimum, maximum, negation, absolute value and saturation. The
loop with 16 bits takes 40 % less time than before.

## Open

- The K3.
- `ffma` and shaders that ask for 16-bit denormals still use 32 bits. The form with four products and additions (`MAD`, 14 bytes) isn't
  used, nor are the short forms.

**Clean-room note.** Only our own firmware was run for this record.
