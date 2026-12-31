<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E080 — Compressed color attachments

**Question.** With the layout from the answer to Q50 (`docsClean/BXE-2-32/framebuffer-compression.md`), are the images right when
Mesa compresses color attachments, and is anything faster?

## Set-up

2026-12-25, K1 (BXE-2-32), our firmware as in E077, Mesa `f725b21` with all of the patches, with and without `PVR_DEBUG=fbc`
(`mesa-patches/EXP-framebuffer-compression`). Two tests of `vk1.4-options`:

- `fb-comp` compares an image that can be compressed with an equal one that can also be copied, which is not compressed. 13 formats,
  6 sizes, and for each one: draw everything, draw over a part with the rest loaded, only load, only clear, draw again.
- `fb-time` measures 1024x1024 `R8G8B8A8_UNORM`, best of 6: a draw to the image, and a draw that samples it.

## Observation

`fb-comp`: 0 wrong of 390 comparisons, without and with `PVR_DEBUG=fbc`. With it, 60 of the images are compressed (12 formats, 5 sizes; the image of 17x8 is too small).

| `fb-time` | Written, compressed | Written, not compressed | Read, compressed | Read, not compressed |
|---|---|---|---|---|
| One colour | 16.69 ms | 16.70 ms | 27.22 ms | 27.33 ms |
| Gradient | 23.40 ms | 23.45 ms | 27.27 ms | 27.32 ms |
| Noise | 32.72 ms | 32.71 ms | 27.38 ms | 27.34 ms |

The first version of `fb-comp` drew outside the render area, which Vulkan does not allow, and had 120 differences. The other image
hides them, because the PBE cuts it at the area. A compressed image is written in whole blocks of 16x16.

`vk1.4-options` and `testGpuFwVulkan -k all` (62 pass) have the same results with `PVR_DEBUG=fbc` as without it.

## Conclusion

The layout is right for the images that Mesa compresses. This test shows no gain: the memory does not limit it. The document had
measured slower reads of real content, with a compute shader. That does not happen here with a sampled image.

It stays off by default. It could help where the memory is the limit, for example with several large attachments or
with the display running. That was not measured.

## Open

- The K3.
- A render area that is not aligned to 16, with an attachment that is not loaded, loses the pixels around it in the same block.
- Several layers, levels and samples, and depth.

**Clean-room note.** Only our own firmware was run for this record.
