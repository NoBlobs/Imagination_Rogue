<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Optional paths of Vulkan that make programs faster

> Historical notes. The [Phase A inventory](../plan.md#patch-inventory)
> maps the series numbers used below to the current directories.

What Vulkan only allows, and what these GPUs can do faster with it. State on 2026-12-25, on top of
[`../patches-vk1.4`](../03-patches-new-features/README.md).

On the BXM-4-64 (K3) since the first version, and on the BXE-2-32 (K1) since 2026-12-25. `10-fast-linking` only ran on the K1. Everything that an
application can see, or that changes how the GPU works, is in the `EXP-*` folders and off by default. Of the CTS, only a sample ran on the K1, see
[`docs/acceptance-tests/mesa-cts.rst`](../../../docs/acceptance-tests/mesa-cts.rst).

## Folders

| Folder | What it does | Turned on by |
|---|---|---|
| `01-pipeline-cache` | Compiled shaders are looked up in the `VkPipelineCache` and in the cache on the disk | always on |
| `02-cached-memory` | A memory type that is cached on the CPU. Needs `patches-linux/patches-vk1.4/04-cached-memory` | `EXP-enable-cached-memory` |
| `03-multi-draw` | `VK_EXT_multi_draw`. Also a fix of `gl_BaseVertex` in consecutive draws | `EXP-enable-multi-draw` |
| `04-ordered-attachments` | `VK_EXT_rasterization_order_attachment_access`, for colour: the shader reads the pixel that is in the tile | `EXP-enable-multi-draw` |
| `05-dynamic-states` | The rest of `VK_EXT_extended_dynamic_state3` that the hardware can do, the logic operation, `VK_EXT_vertex_input_dynamic_state`, `VK_EXT_depth_clip_control`. States that change a shader compile a variant when they are used | `EXP-enable-dynamic-states` |
| `06-first-instance` | Bug fix, see below | always on |
| `07-graphics-pipeline-library` | `VK_EXT_graphics_pipeline_library` | `EXP-enable-graphics-pipeline-library` |
| `08-render-fixes` | Three bug fixes, see below | always on |
| `09-render-to-single-sampled` | `VK_EXT_multisampled_render_to_single_sampled`: the samples stay in the tiles, and only the resolved image is written | `EXP-enable-render-to-single-sampled` |
| `10-fast-linking` | The libraries of pipelines are linked without compiling, see below. Also a bug fix of the compiler | `EXP-enable-graphics-pipeline-library-fast-linking`, after the one of `07` |
| `11-fully-dynamic-states` | Two bug fixes of `05`, see below. OpenGL needs them | always on |
| `12-hidden-fragments` | Objects that can't discard are opaque, so the hardware doesn't shade what is hidden. Also a bug fix, see below | always on |
| `13-render-setup` | The end-of-tile programs and the datasets of the render targets are kept, and not made again for every render | always on |
| `14-combined-samplers` | Shaders don't copy the state of the samplers for `VK_EXT_4444_formats`, unless the image and the sampler are separate | always on |
| `15-submit-without-waiting` | `vkQueueSubmit()` doesn't wait for the previous submit. Needs `patches-linux/patches-bug-fix/11-close-with-running-jobs` | always on |
| `16-register-copies` | The compiler reads and writes virtual registers directly inside a block instead of copying through SSA temporaries, and drops no-op `mbyp` copies after register allocation | always on |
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

With `12` to `15` (2026-12-29, 1 GHz, 1920x1080). The first two are OpenGL with Zink, and have `12` and `14` together:

| What | Before | Now |
|---|---|---|
| One quad with a texture | 51 ms | 12.8 ms |
| Eleven quads with a texture, one over the other | 449 ms | 12.9 ms |
| `vkQueuePresentKHR()` in `present-swap` | 23.2 ms | 0.08 ms |
| `vkQueuePresentKHR()` in `present-heavy` | 125 ms | 0.18 ms |

The last two free the CPU. The frames per second of these tests are the same, because the GPU is the limit.

With `16-register-copies` (2026-12-29, 1 GHz, 1920x1080, best wall time; see
[E011](../../../docs/logRefs/36.56.104.183/E011-register-copies.md)):

| What | Before | Now |
|---|---|---|
| `const 1` | 6.96 ms | 6.97 ms |
| `mad 8` | 25.3 ms | 18.1 ms |
| `mad 16` | 38.0 ms | 21.5 ms |
| `mad 64` (loop) | 264.9 ms | 104.9 ms |
| `mad1 64` (loop) | 136.5 ms | 77.0 ms |
| `tex 1` | 12.7 ms | 12.1 ms |
| `tex 4` | 23.6 ms | 21.7 ms |
| `tex 8` | 38.4 ms | 34.6 ms |

`present-heavy` went from 6.8 to 8.5 frames/s.

## Measured on the K1

The same tests, with everything on. "Before" is the same driver without the path, in the same run.

| What | Before | Now |
|---|---|---|
| Creating a compute pipeline again | 3.93 ms | 0.03 ms |
| Creating a graphics pipeline again | 4.41 ms | 0.16 ms |
| CPU reads of memory that the GPU wrote | 52 MB/s | 4289 MB/s |
| 2 million vertices with 8 attributes | 165 ms | 108 ms |
| A loop with 16-bit floats (`EXP-native-float16`) | 401 ms | 240 ms |

With `16-register-copies` on the K1 (2026-12-29, 819.2 MHz, 1920x1080 headless Vulkan, best wall time; see
[E011](../../../docs/logRefs/36.56.104.183/E011-register-copies.md)):

| What | Before | Now |
|---|---|---|
| `const 1` | 12.13 ms | 12.09 ms |
| `mad 8` (unrolled in pure Vulkan) | 25.73 ms | 25.72 ms |
| `mad 16` (unrolled in pure Vulkan) | 36.96 ms | 36.94 ms |
| `mad 64` (loop) | 479.8 ms | 240.1 ms |
| `mad1 64` (loop) | 299.0 ms | 196.6 ms |
| `tex 1` | 17.88 ms | 17.83 ms |
| `tex 4` | 26.07 ms | 26.00 ms |
| `tex 8` | 38.17 ms | 38.13 ms |

Full suites on the K1 with all patches (`--exp all`, Linux 7.4, free firmware v1.2, 2026-12-29):
`testGpuFwVulkan -k -L 120 all` passes 64 of 64 (0 fail, 0 skip), `vk1.4-test` 34 of 34, `vk1.4-options`
115 of 115, and `perf-test` 121 of 121, with 0 GPU resets.

## Limits

- **Graphics pipeline libraries link by compiling**, unless `10-fast-linking` is turned on. Without it `graphicsPipelineLibraryFastLinking` is
  false, which is the truth, so zink and DXVK do not use the extension, and the pipeline cache is what helps them.
- **Attributes are only grouped without robust vertex fetch.** With it, each attribute has its own limit. Programs that turn
  `robustBufferAccess` on, which DXVK and zink often do, gain nothing.
- **Cached memory isn't coherent.** The CPU has to flush and invalidate. On the CPU of the K3, a `memset()` that writes the first line of 256 bytes
  can write the other three back later, over what the GPU wrote meanwhile, so `nonCoherentAtomSize` is at least 256.
- **Ordered reads** are only for colour, not for depth and stencil.
- **16-bit arithmetic** (Q49) is in `../EXP-native-float16`, and **framebuffer compression** (Q50) in `../EXP-framebuffer-compression`. Both only ran
  on the K1. See [`../patches-vk1.4`](../03-patches-new-features/README.md).

## Fast linking

It ran on the BXE-2-32, and not yet on the BXM-4-64.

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
without compiling anything. On the BXE board: **0.42 ms** to link (1.4 ms at worst), **14.3 ms** to compile, 187 of 200 without compiling
anything, and all of the 200 images are the same, also with `SEED=2` to `8`. Shader 14 showed two bugs of the compiler, which are fixed, see
[E083](../../../docs/logRefs/36.29.52.182/E083-spilled-registers.md).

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
- **Sample mask, alpha to coverage and alpha to one** (`12`, `0001`): a draw that only changed one of them used the previous one.
- **`gl_BaseVertex`** (`03`, `0001`): wrong in consecutive draws that only change the base vertex.
- **No-op copies after register allocation** (`16`, `0001`): the check at the end of `pco_ra.c` still tested for SSA variables and virtual registers after they had already become hardware registers, so it never dropped `mbyp r0, r0`.

These two are in our own `05-dynamic-states`, and only show with pipelines whose states are nearly all dynamic, as Zink makes them:

- **Blending** (`11`, `0001`): if all of the blend state was dynamic, blending and the color masks did nothing.
- **Transform feedback** (`11`, `0002`): it captured nothing, and its queries were not written.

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
| `pcache` | Pipeline cache | no crash | pass | pass |
| `cached` | Cached memory, flush and invalidate | no crash | pass | pass |
| `multi`, `order` | Many draws, ordered reads | no crash | pass | pass |
| `dynamic`, `range` | Each dynamic state against a pipeline without it, depth range | no crash | pass | pass |
| `libs` | Pipelines made of libraries against whole ones | no crash | pass | pass |
| `link` | Random shaders, attribute formats, blending, samples and depth: linked against compiled whole, and how long each one takes. `SEED=n` makes other pipelines | no crash | not run | pass, also with `SEED=2` to `8` |
| `centroid` | The same render with 4 samples, 400 times, gives the same pixels. For `../patches-bug-fix/11-centroid` | not run | not run | pass |
| the others with `SPLIT=1`, `3` and `5` | The same results, with linked pipelines | no crash | not run | pass |
| `msrtss`, `levels` | 20 groups of renders against explicit multisampling and a resolve; depth of each level | no crash | pass | pass |
| `attributes` | 64 random layouts with and without grouping | no crash | pass | pass |
| `merge` | Images and number of fragment shader runs with and without merging | no crash | pass, identical | runs, images not compared with the other driver |
| `masked` | Two attachments, one or none of them written: the masked ones keep what they had, whole and linked. Needs `patches-bug-fix/05-masked-attachments` | not run | not run | pass |
| `spill` | More values than registers, in compute and fragment shaders, against the CPU. Takes 40 s to compile | not run | not run | pass, also with 2 and 4 samples |
| `half` | 16-bit against 32-bit floats | no crash | pass | pass |

`test/gl-test.c` draws with OpenGL, which runs on Zink, and checks the pixels ([E101](../../../docs/logRefs/36.29.52.182/E101-opengl-with-zink.md)).
It needs a Mesa with Zink and EGL, like the one of the distribution, and no window:

```bash
make -C test gl-test
export VK_DRIVER_FILES=$HOME/mesa-dev/share/vulkan/icd.d/powervr_mesa_icd.riscv64.json
test/gl-test          # OpenGL: 15 pass, 2 skip on both boards
test/gl-test es       # OpenGL ES: 17 pass on both boards
test/gl-test caps     # the version, and what the next ones need
```

With everything on, on the K3 (2026-12-26): `testGpuFwVulkan` passes 93 of 93, `vk1.4-test` 32 of 32, and all results of `vk1.4-options` (115) and of `perf-test` (121) are pass
([E007](../../../docs/logRefs/36.56.104.183/E007-preemption-and-the-start-of-a-transfer.md)).
