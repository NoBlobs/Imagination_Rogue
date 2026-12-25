<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Optional paths of Vulkan that make programs faster

What Vulkan only allows, and what these GPUs can do faster with it. State on 2026-12-25, on top of
[`../patchs-vk1.4`](../patchs-vk1.4/README.md).

**So far only on the BXM-4-64 (K3), and `10-fast-linking` on no board yet.** On the BXE-2-32 (K1) only the compiler and the command streams ran, without a GPU:
that board is out of the tests for now, because of a bug in its RAM training firmware. So
everything that an application can see, or that changes how the GPU works, is in the `EXP-*` folders and off by default. The CTS was
not run.

## Folders

| Folder | What it does | Turned on by |
|---|---|---|
| `01-pipeline-cache` | Compiled shaders are looked up in the `VkPipelineCache` and in the cache on the disk | always on |
| `02-cached-memory` | A memory type that is cached on the CPU. Needs `patchs-linux/patchs-vk1.4/04-cached-memory` | `EXP-enable-cached-memory` |
| `03-multi-draw` | `VK_EXT_multi_draw`. Also a fix of `gl_BaseVertex` in consecutive draws | `EXP-enable-multi-draw` |
| `04-ordered-attachments` | `VK_EXT_rasterization_order_attachment_access`, for colour: the shader reads the pixel that is in the tile | `EXP-enable-multi-draw` |
| `05-dynamic-states` | The rest of `VK_EXT_extended_dynamic_state3` that the hardware can do, the logic operation, `VK_EXT_vertex_input_dynamic_state`, `VK_EXT_depth_clip_control`. States that change a shader compile a variant when they are used | `EXP-enable-dynamic-states` |
| `06-first-instance` | Bug fix, see below | always on |
| `07-graphics-pipeline-library` | `VK_EXT_graphics_pipeline_library` | `EXP-enable-graphics-pipeline-library` |
| `08-render-fixes` | Three bug fixes, see below | always on |
| `09-render-to-single-sampled` | `VK_EXT_multisampled_render_to_single_sampled`: the samples stay in the tiles, and only the resolved image is written | `EXP-enable-render-to-single-sampled` |
| `10-fast-linking` | The libraries of pipelines are linked without compiling, see below. Also a bug fix of the compiler | `EXP-enable-graphics-pipeline-library-fast-linking`, after the one of `07` |
| — | Vertex attributes that follow each other are fetched with one DMA | `EXP-group-vertex-attributes` |
| — | The rasterizer packs pixels of neighbouring triangles in the same task (the firmware already had the switch) | `EXP-enable-pixel-merging` |

## Measured on the K3

Time of our own small tests, best of several runs. They show the path alone, not the gain of a game.

| What | Before | Now |
|---|---|---|
| Creating a compute pipeline again | 2.62 ms | 0.01 ms |
| Creating a graphics pipeline again | 1.93 ms | 0.06 ms |
| CPU reads of memory that the GPU wrote | 473 MB/s | 7367 MB/s |
| 2 million vertices with 8 attributes | 161 ms | 105 ms |
| Small triangles, one colour, 1 sample / 4 samples | 15.4 / 38.0 ms | 14.8 / 30.5 ms |
| Small triangles, blending, 1 sample / 4 samples | 60.6 / 182.5 ms | 56.8 / 141.8 ms |
| Small triangles, long shader, 1 sample / 4 samples | 154.5 / 519 ms | 114.4 / 468 ms |

## Limits

- **Graphics pipeline libraries link by compiling**, unless `10-fast-linking` is turned on. Without it `graphicsPipelineLibraryFastLinking` is
  false, which is the truth, so zink and DXVK do not use the extension, and the pipeline cache is what helps them.
- **Attributes are only grouped without robust vertex fetch.** With it, each attribute has its own limit. Programs that turn
  `robustBufferAccess` on, which DXVK and zink often do, gain nothing.
- **Cached memory isn't coherent.** The CPU has to flush and invalidate. On the CPU of the K3, a `memset()` that writes the first line of 256 bytes
  can write the other three back later, over what the GPU wrote meanwhile, so `nonCoherentAtomSize` is at least 256.
- **Ordered reads** are only for colour, not for depth and stencil.
- **Not done:** 16-bit arithmetic (Q49) and framebuffer compression (Q50). What is missing, and the experiments that can find it, are in
  [`docs/questions.md`](../../../docs/questions.md). `shaderFloat16` works, but is as slow as 32 bits: 199.8 ms against 200.2 ms
  (`perf-test half`).

## Fast linking

**Not run on a board yet.** Everything here comes from the PC, where the driver runs without a GPU.

A program that finds out in the middle of a frame which shaders go together has to wait for the compiler, and the frame is late. With
`graphicsPipelineLibraryFastLinking` it compiles each half when it loads, and only joins them when it draws. For that, each shader is compiled in
parts that don't need to know the other ones:

| Part | Compiled when | What it does |
|---|---|---|
| Attribute prolog | The vertex input library is created | Converts one attribute, in the registers where the hardware leaves it. All of the pipelines share them |
| Vertex shader | Its library is created | Reads attributes that are already converted. The numbers of its output registers are written in the binary when the pipeline is linked, because their order depends on the interpolation in the fragment shader |
| Fragment shader | Its library is created, without and with the depth clamp if the other libraries decide it | Leaves the colours in the first temporary registers |
| Epilog | The fragment output library is created | Blends and writes the attachments |

To link is to put the binaries one after the other: a part has no end instruction, so the next one runs after it.

On the PC, for 200 random pipelines (`perf-test link`): **0.08 ms** to link, **3.9 ms** to compile the whole pipeline. 179 of the 200 were linked
without compiling anything. The boards are slower, so the times there will be other ones.

What it costs, and what still compiles when it links:

- **The GPU can be a bit slower.** The compiler doesn't see both shaders, so outputs that the fragment shader doesn't read stay, and there are a
  few more moves. A program is expected to compile the optimized pipeline later, in the background, with
  `VK_PIPELINE_CREATE_LINK_TIME_OPTIMIZATION_BIT_EXT`, which compiles it whole. How much slower was not measured.
- **An epilog for fewer outputs.** If the fragment shader doesn't write all of the attachments that the pipeline can change, or it discards
  after early tests, its epilog is compiled when the first pipeline needs it, and stays in the library.
- **Compiled whole, as before:** lines, polygon modes and the other things that need the primitive, transform feedback, multiview,
  the viewport index, input attachments and reads of the framebuffer, inputs with 64 bits, and dynamic states that change a shader.

Whole shaders didn't change: 16263 of them have the same instructions, for each GPU, as with the driver from before.

## Bugs of the driver that were found on the way

They are in Mesa main, and don't need any of the features above.

- **First instance** (`06`): a draw with a first instance of zero, after one that was not zero, kept the program of the previous one.
- **Dynamic states** (`05`, `0004`): some states were not emitted again when only a dynamic state changed.
- **Dynamic rendering, then a render pass** (`08`, `0001`): the driver still had the old dynamic render, and crashed.
- **Second resolve of the depth** in a render pass (`08`, `0002`): it was refused by an assertion.
- **Depth of a level of an image** (`08`, `0003`): renders to a level that isn't the first wrote to the memory of the first one.
- **Vectors in shaders that spill registers** (`10`, `0001`): a source that isn't a temporary register, like a constant of the pipeline, was read
  from the wrong register, and the number of registers could be too small. Found by reading the code; no program that shows it is known.
- **`gl_BaseVertex`** (`03`, `0001`): wrong in consecutive draws that only change the base vertex.

## Tests

`test/perf-test.c` compares each path with the same image or the same values made the old way. No test needs the CTS.

```bash
make -C test
test/perf-test                    # all of them
test/perf-test multi libs merge   # only these
LINKS=60 test/perf-test link      # fast linking with 60 random pipelines; VERBOSE=1 lists the ones that compile or that differ
SPLIT=1 test/perf-test            # the pipelines of all of the tests are linked from libraries; 1 to 5 are the ways to split them
MSFORMAT=0 test/perf-test msrtss  # one of the four formats; VERBOSE=1 lists each difference
MERGEFILE=/tmp/m test/perf-test merge   # first with one driver, which writes the images, then with the other, which compares
```

| Test | What it covers | PC, both GPUs | BXM board | BXE board |
|---|---|---|---|---|
| `pcache` | Pipeline cache | no crash | pass | not run |
| `cached` | Cached memory, flush and invalidate | no crash | pass | not run |
| `multi`, `order` | Many draws, ordered reads | no crash | pass | not run |
| `dynamic`, `range` | Each dynamic state against a pipeline without it, depth range | no crash | pass | not run |
| `libs` | Pipelines made of libraries against whole ones | no crash | pass | not run |
| `link` | Random shaders, attribute formats, blending, samples and depth: linked against compiled whole, and how long each one takes | no crash | not run | not run |
| the others with `SPLIT=1`, `3` and `5` | The same results, with linked pipelines | no crash | not run | not run |
| `msrtss`, `levels` | 20 groups of renders against explicit multisampling and a resolve; depth of each level | no crash | pass | not run |
| `attributes` | 64 random layouts with and without grouping | no crash | pass | not run |
| `merge` | Images and number of fragment shader runs with and without merging | no crash | pass, identical | not run |
| `half` | 16-bit against 32-bit floats | no crash | pass | not run |

With everything on, on the K3: `testGpuFwVulkan all` gives 61 pass, 0 fail; `vk1.4-test` passes. In `vk1.4-options` one test
fails, `poly-bresenham`, with 23 of 14548 pixels. It isn't from these patches: the driver without them gives the same 23. The
triangles are random and depend on the tests that ran before; when it runs alone it passes, with both drivers.
