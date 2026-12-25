<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E089: the 4444 formats with the alpha in the high bits

2026-12-25. BXE-2-32, our firmware v1.2 (sha256 `9d27b85e2fc5891f…`), Mesa `f725b21c8d5` with all of the patches.

## Question

`VK_EXT_4444_formats` adds `A4R4G4B4` and `A4B4G4R4`. The hardware has one format with four components of four bits, which `B4G4R4A4`
uses. Can the new ones use it too?

## Result: yes

- **Textures and attachments:** the order of the components is a swizzle, which both units have.
- **Border colour:** the table has one entry for each format of the hardware, and the swizzle is applied after it. Transparent black and
  opaque white are the same in any order. Opaque black is not: the entry has its alpha in the low bits, and the new formats read it from
  the high bits.
- The table also has an opaque black for integers. No format has integers of four bits, so that place is free, and holds the opaque
  black of the new formats. The two indices only differ in one bit. The shader sets it when the image has one of these formats
  and the sampler has this border. Shaders only do this if the device enabled one of the two features.
- **Custom border colours** already were right: they are packed for the format that the application gives.

## Tests

`formats-4444` of `vk1.4-options`: 3 formats, with `B4G4R4A4` as the control; the 3 border colours; nearest and linear filters; combined
and separate samplers; `textureGather`; an image view with a swizzle; blits from and to RGBA8; clears by command and by a render. All of the
values are right, with and without robustness.

The Vulkan CTS:

| Cases | Pass | Not supported | Fail |
|---|---|---|---|
| all of the ones of our sample list (one of each 40) with one of the two formats in the name | 138 | 260 | 0 |
| `sampler.view_type.2d`, `blend.format` and `clear_color_*` of formats that begin with `a4` | 742 | 350 | 0 |

The ones that are not supported need other things: `VK_EXT_shader_object`, a queue only for compute, more array layers, or other formats.

**Not tested:** the BXM-4-64.
