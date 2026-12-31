<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Questions to the spec maintainer (dirty team)

Gaps found while implementing from `docsClean/`. Each one is a functional question,
following the question flow in `docsClean/clean-room-process.md`. Until a question is
answered, the implementation uses the stated assumption.

## Questions, newest first

**State on 2026-12-26: Q63 to Q72 are open, for both GPUs: what the hardware can do for OpenGL 4.6 and OpenGL ES 3.2.** Before them, only Q46 is open (values missing for the BXM-4-64). Q57–Q61 were answered in `085e960`, in the
specification of the BXE-2-32: Q57 and Q58 are implemented and tested on the BXE-2-32 (E092, E093), Q59 gave the counters of E098, and Q60 and Q61 end without an implementation. Q44, Q45 and
Q47–Q52 were answered in `6007b5e`, and Q53–Q56 in `5003478`; they are implemented and tested on the BXE-2-32 (E074–E076, E083–E086). Both suites also pass with them on the BXM-4-64
([E007](logRefs/36.56.104.183/E007-preemption-and-the-start-of-a-transfer.md)), which found two errors in its specification (Q62).
- Every other question has been answered in `docsClean` or resolved by an experiment; each
  heading says where.
- With the Mesa and kernel fixes of E048, the firmware passes the whole testGpuFwVulkan battery
  (48 pass / 2 skip) and gives the manufacturer firmware's results on every test (E049).
- What is left to do is in [`steps.md`](steps.md). Of the answers here, two are implemented but no real program uses them: the on-demand `ZSBUFFER_BACKING` (Q23, Q30 item 4, Q41;
  E052, E056), and the store of the geometry (Q24, E058), which stops between draw calls and needs bit 19 of `TE_PSG` at the resume (E095).

Field names are those of the public `pvr_rogue_fwif*.h`. `CR[x]` is the primary-core bank and
`BCAST[x]` the broadcast bank, as in the spec.

### OpenGL 4.6 and OpenGL ES 3.2: what can the hardware do by itself?

Mesa runs OpenGL on Vulkan (Zink), and reaches **OpenGL 3.3 and OpenGL ES 3.1** on both GPUs ([E101](logRefs/36.29.52.182/E101-opengl-with-zink.md)). What the driver does not
have for the next versions can be emulated, but slowly. Q63 to Q72 ask which of it the hardware does, and how to program it. They are in the order of their importance.

| Question | About | Needed for |
|---|---|---|
| **Q63, Q64** | geometry shaders | OpenGL ES 3.2, and streams in OpenGL 4.0 |
| **Q65** | tessellation shaders | OpenGL ES 3.2, OpenGL 4.0 |
| **Q66** | what the firmware does for both | the same |
| **Q67** | work-groups of 1024 invocations, 32 KiB of shared memory | OpenGL 4.3 |
| **Q68** | images and render targets of 16384 pixels | OpenGL 4.1 |
| **Q69** | transform feedback: streams and overflow | OpenGL 4.0, OpenGL 4.6 |
| **Q70** | 64-bit floats | OpenGL 4.0 (Mesa can emulate them) |
| **Q71** | texel buffers of three 32-bit components, and more than 65536 elements | OpenGL ES 3.2, OpenGL 4.0 (the shader can do it) |
| **Q72** | viewports, lines and polygons without the shader | speed only |

If there is little time, the most useful answer is **item 1 of Q63, Q65, Q67 and Q68, for each GPU**: it decides what is written natively, what is emulated, and which version can be reached.
A "no" is as useful as a "yes". For each answer, please say if it was measured, is public, or is only likely.

**What does not need an answer:** the hardware has no BC textures (Q60), so BPTC of OpenGL 4.2 has to be decompressed by the driver. The counters of the pipeline statistics are in Q59. The advanced
blend modes and the vertex format `R11G11B10` can be done in the shader. Cube map arrays, sample shading, cull distances and anisotropic filtering are already in the driver.

#### Q63 — Do the GPUs have geometry shaders, and how is one started? (open, 2026-12-26)

The public files have signs of them, but they describe the whole Rogue family:

- both GPUs have the feature `GS_RTA_SUPPORT`. We only know its part about render-target arrays;
- `VDM_STATE0` (`csbgen/rogue/vdm.xml`) has `gs_enable` (bit 3) and `gs_present` (bit 23, "GS info present"). The words that `gs_present` announces are **not described**: only the words for the cut index
  and the vertex shader are (`VDM_STATE1` to `VDM_STATE5`);
- `PRIMITIVE_TOPOLOGY` has the topologies with adjacency, and `STATE_PPP_CTRL` has `gs_output_topology` (bits 13 and 14) and `pres_prim_id` (bit 12);
- the shader instruction `UVSW` has `emit`, `cut` and `emit_cut`, with a stream number of 2 bits (`pco_isa.py`).

1. **Does the BXE-2-32 have geometry shaders? Does the BXM-4-64?** If not, what does the hardware do with `gs_enable = 1`?
2. **The words of `gs_present`:** how many are they, where are they among the other words of `VDM_STATE`, and what is each field (addresses of the PDS data and code, sizes of the USC and PDS
   allocations, output size, maximum of vertices, instances for each task)?
3. **What changes in the words of the vertex shader** when a geometry shader follows it: `vs_output_size`, `cam_size`, `uvs_scratch_size_select`, `vs_max_instances`, and the `UVSW` instructions at its end?
4. **The path of the data:** where does the vertex shader put its outputs, and where does the geometry shader read them: the UVS, the unified store, the common store, or memory? Who copies them (the VDM, the
   PDS program with some `DOUT`, or the shader)? How is the space given back?
5. **The PDS program of the geometry shader:** what does it get in its registers at the start (vertex numbers or addresses, primitive ID, instance number), and what must it do besides the `DOUTU` that starts the shader?
6. **Primitives:** does the hardware put together the primitives of each topology, also with adjacency, strips, fans and primitive restart? In which order do the vertices arrive?
7. **Other state:** which fields of the PPP must be set (`gs_output_topology`, `OUTPUT_SEL`, `STATE_VARYING*`, the object type of the ISP, `flatshade_control`)? Is there anything outside of the control stream?

**Until then:** the driver has no geometry shaders. If the answer is no, they will be emulated with compute shaders before the draw.

#### Q64 — Geometry shaders: the shader itself and its limits (open, 2026-12-26; only if Q63 says yes)

1. **`emit` and `cut`:** where does the shader write a vertex before the `emit`, always at the same UVS addresses? Are the values kept after it? What is the difference between the forms with and without a stream
   number? How must the task end: `endtask`, `emit_endtask`, or one of them for every instance?
2. **Different counts:** the instances of a task emit different numbers of vertices, also none. Does the hardware keep the order of the primitives by itself? Must the shader say the count before, or at the end?
3. **Limits**, for each GPU, against the minimum of OpenGL 4.6 and OpenGL ES 3.2:

   | Limit | OpenGL 4.6 | OpenGL ES 3.2 |
   |---|---|---|
   | vertices for each invocation | 256 | 256 |
   | components of all of its vertices | 1024 | 1024 |
   | components of one input vertex | 64 | 64 |
   | components of one output vertex | 128 | 64 |
   | invocations for each primitive | 32 | 32 |

   Which of them are fields of the hardware, and which depend on the size of the UVS (`uvs_pba_entries`, `uvs_vtx_entries` and `uvs_banks` are 320, 288 and 4 on the BXE-2-32, and 160, 144 and 8 on the BXM-4-64)?
   The driver reports 64 components for a vertex on the BXM-4-64: is that its real limit?
4. **Several invocations for each primitive:** does the hardware have a count for it, or does the driver make a loop or an instanced draw?
5. **Primitive ID:** `generate_primitive_id` is in `VDM_STATE0`. How does the geometry shader read it, and how does it give one to the fragment shader? Does the fragment shader get the right one without a geometry shader?
6. **Layer and viewport:** can each primitive choose its own with `render_tgt_pres` and `vpt_tgt_pres`, and from which of its vertices is the value read?
7. **Memory:** can a geometry shader sample textures, read and write buffers and images, and use atomics, like a vertex shader?

#### Q65 — Do the GPUs have a tessellator, and how is it programmed? (open, 2026-12-26)

The specification of the BXE-2-32 lists `TESSELLATION` as absent. The one of the BXM-4-64 doesn't say. `VDM_STATE0` has `tess_enable` (bit 4), `hs_present` (bit 22) and `ds_present` (bit 24), again without a
description of their words. `INDEX_LIST0` has the topology `PATCH_LIST` and `patch_count` (5 bits, so up to 32), and the ISP has two object types for tessellated objects.

1. **Does the BXM-4-64 have it?** Is "absent" confirmed for the BXE-2-32, and does it cover all of it: the hull shader, the fixed part that makes the triangles, and the domain shader? Or can some of them still be used?
2. **If one of the GPUs has it:**
   1. the words of `hs_present` and `ds_present`, with each field, like item 2 of Q63;
   2. where the settings of the tessellator are: domain (triangles, quads, lines), spacing (equal, fractional even, fractional odd), winding, and points;
   3. where the hull shader writes the factors and the data of the patch and of its points, in which format, and how the domain shader reads them and its coordinates;
   4. how a barrier works in the hull shader, whose invocations read the outputs of each other;
   5. the limits: factor (64 is the minimum of OpenGL), points for each patch (32), and components of a point, of the patch and of both together;
   6. the buffers that the driver has to give, their sizes, and the registers for them. `kmd_stream.xml` has `pds_coeff_free_prog`, which only exists with `TESSELLATION`: what is it?
   7. the PDS programs of each part.
3. **If none has it:** is the topology `PATCH_LIST`, without `tess_enable`, still useful to give 1 to 32 vertices to one invocation (of the geometry shader of Q63, for example)? And how many triangles can one geometry
   shader emit at full speed? This decides if the emulation uses geometry shaders or compute shaders.

**Until then:** no tessellation. It would be emulated in compute shaders that write vertices and indices to memory.

#### Q66 — Geometry and tessellation shaders: what must the firmware do? (open, 2026-12-26; only if Q63 or Q65 says yes)

1. **Registers of a geometry kick:** does any register change when one of these shaders is used? For example the limit of tasks (its public description counts the vertex, hull and geometry shaders together, up to 39 for each USC), the
   partitions of the USC and UVS, the clock gating, or the coefficient registers that are kept for tessellation.
2. **The interface:** do these jobs need another field of the command (`rogue_fwif_cmd_geom`, its registers or its flags), or another heap or context register? Does the host have to say that a job uses them?
3. **Store and resume of a geometry:** is there more to save when the store comes between two draws of this kind (another store program, other words of the VDM snapshot, another task size)?
4. **Out of memory and partial renders:** one draw can make far more primitives than its vertices suggest. Can the PM stop in the middle of a geometry shader, and does it go on after a partial render?
5. **Hangs:** do the checks of progress and the register values after a reset cover these shaders?
6. **Completion:** is there another event, flush or cache invalidation before or after such a job?
7. **Errata** of these shaders on the two GPUs, with their workarounds.

**Assumption until answered:** nothing changes in the firmware, because the control stream has it all.

#### Q67 — Compute: work-groups of 1024 invocations and 32 KiB of shared memory (open, 2026-12-26)

OpenGL 4.3 needs work-groups of 1024 invocations, up to 1024 in x and in y, and 32 KiB of shared memory. The driver offers 256 invocations and 16 KiB. OpenGL ES only needs 128 and 16 KiB.

What we know: a group that waits at a barrier needs all of its tasks at the same time, and a task has up to 32 invocations. So 1024 needs **32 tasks**. We measured how many run at the same time
([E009](logRefs/36.56.104.183/E009-barriers-and-registers.md)): 32 on the BXM-4-64 and only **16 on the BXE-2-32**, with 16 temporaries each, though Mesa says that the BXE-2-32 has 32 slots (`usc_slots`).
The number falls with the temporaries, close to `3 × unified_store_depth / temps`.

1. **Where do the 16 tasks of the BXE-2-32 come from?** The number of slots for compute, a register that the firmware writes (the limit of compute tasks for each USC, the partitions, the overallocation), or the registers? Can it be 32?
   At which cost for vertices and fragments that run at the same time?
2. **Is there a limit for the invocations of one group** in the CDM, apart from the slots?
3. **Can a task that waits at a barrier give back its slot or its registers**, or be stored to memory, so that the others start? Is there a hardware barrier that does it?
4. **Other work:** can vertex or fragment tasks take the slots that the last task of a group needs, so that it never starts? Does the hardware reserve slots for compute?
5. **The size fields** `workgroup_size_x`, `_y` and `_z` of `KERNEL8` have 9 bits, for 1 to 512. Is there another way to give 1024, or must the driver change the shape of the group (512 × 2) and calculate the IDs?
6. **Shared memory:** the driver uses coefficient registers of the common store. `usc_common_size` of `KERNEL0` has units of 64 bytes and a maximum of 256, which is 16 KiB. Is that the limit of the hardware or only of the field? Can an
   instruction reach more than 4096 registers of 32 bits?
7. If 32 KiB don't fit, **is there other local memory** for a group, or is ordinary memory with the cache the only way?

**Until then:** 256 invocations and 16 KiB. The alternative is to split the shader at its barriers and keep the state in memory, which is slow.

#### Q68 — Images and render targets of 16384 pixels (open, 2026-12-26)

OpenGL 4.1 needs 16384 for textures, cube maps **and** render targets. The driver offers 8192, because both GPUs have the feature `SCREEN_SIZE8K` and Mesa says that the vertex positions are in 13.4 fixed point.

What the public files say: the width and height of a texture have 14 bits (16384), and so do the clip fields of the PBE. `PPP_SCREEN` (15 bits) and `TE_SCREEN` (9 bits, in units of 32 pixels) say "16Kx16K max screen size".

1. **Is 8192 really the maximum of a render** with these GPUs? Which block sets it: the format of the vertices in the parameter buffer, the PPP, the tiling engine, the region headers, or the ISP? What happens above it?
2. **The offset of the origin:** could a target of 16384 be drawn in two or four renders, each with its part moved to 0? Which registers move the origin for the PBE, the depth buffer and the pixel positions of the fragment shader?
   They would need to start at any multiple of a tile.
3. **`PPP` with 16.8:** `cr.xml` has a bit for "16.8 rather than 16.4". Does it change anything here, or only with the other parameter format?
4. **Can the texture unit read 16384 × 16384**, also cube maps, arrays and all of the levels? Are the filtering and the choice of the texel still exact at the end, with normalised coordinates?
5. **Can the PBE write it**, in the twiddled layout and in the linear one, when the job itself is not larger than 8192? The driver cuts large copies into parts of 8192.
6. **Framebuffer compression and depth buffers:** do they have a smaller maximum?
7. **Viewports:** how far outside of the target can a vertex be, before its position is wrong? The quirk `BRN70165`, which both GPUs have, is about this.

**Until then:** 8192 for everything. With a yes in items 4 and 5 only, Vulkan can offer textures of 16384 and smaller render targets, but OpenGL 4.1 still needs item 2.

#### Q69 — Transform feedback: streams, counts and overflow (open, 2026-12-26)

The driver captures the outputs of the vertex shader with the stream-out program of the PPP (`STATE_STREAM_OUT0` to `2`), for one stream and four buffers. OpenGL 4.0 needs four streams, which only a geometry shader can write.
OpenGL 4.6 needs a query that tells if a buffer overflowed, for each stream.

1. **Streams 1 to 3:** `STATE_STREAM_OUT0` has a size for each of them, "after the end" of the vertex. Do these GPUs use them? Is there one stream-out program for all of them, and how does it know the stream of a primitive?
2. **What does the program get** at its start: the number of the primitive, of its vertices, their addresses in the UVS?
3. **Order and strips:** does it run once for each primitive that the geometry shader emitted, with strips already split, in the order of the API?
4. **Rasterisation of one stream:** which field chooses the stream that is drawn, if it is not 0?
5. **Counts:** does the hardware count the primitives generated and written, for each stream? `TRANSFORM_FEEDBACK_QUERY_BITS` is 32 on both: what does this feature do, and where are the counters?
6. **Overflow:** when a primitive doesn't fit in one of its buffers, none of it may be written. Does the hardware check it, or only the program?
7. **Provoking vertex and adjacency:** is there anything special for them?

**Until then:** one stream. The driver can compare the counts of generated and written primitives for the overflow.

#### Q70 — 64-bit floats, integers and atomics (open, 2026-12-26)

OpenGL 4.0 needs `double` in shaders, and 4.1 as a vertex attribute. Mesa can calculate them with integers, which takes many instructions. Vulkan has optional 64-bit atomics.

`pco_isa.py` has integer operations with 64-bit results (`add6432`, `add64`, `madd64`), atomics of 32 bits, and nothing for 64-bit floats.

1. Does the USC of these GPUs have **any instruction for 64-bit floats**: add, multiply, fused multiply-add, compare, convert, or the start of a division or square root? If yes, their encoding, rounding, handling of small numbers, and speed.
2. If not, **are there instructions that make the emulation faster**: a 64-bit multiply or shift, a carry to the next instruction, the high half of a product, a normalisation, or the exact error of a 32-bit operation?
3. Are there **64-bit atomics** in memory or in the shared registers, at least add, exchange, and compare and exchange?
4. Is there a **compare and exchange of 32 bits in memory**? It is not in the list of atomics; shared memory has one, made with a test and a move.

**Until then:** the emulation of Mesa for `double`, and no 64-bit atomics.

#### Q71 — Texel buffers: three components, and the maximum size (open, 2026-12-26)

OpenGL 4.0 and OpenGL ES 3.2 need texel buffers with three components of 32 bits. The driver doesn't offer them. It reads a texel buffer as a 2D image, 8192 texels wide, with up to 65536 elements.

1. **`F32F32F32`, `U32U32U32` and `S32S32S32`** are in the list of texture formats (64 to 66). Do they work on both GPUs, with a line of texels that follow each other every 12 bytes? With which rules for the stride and the alignment?
2. **Is there a kind of texture for buffers**, with one dimension and an index of 32 bits? Both have `TPU_EXTENDED_INTEGER_LOOKUP`, which
   Mesa takes as integer coordinates, but only with a debug option: up to which value do they work, for each texture type?
3. **The maximum** of elements for one texture state, and the alignment of its first texel.
4. **Outside of the buffer:** can the texture unit return 0 by itself, or must the shader compare the index?

**Until then:** the shader can read the three components as a storage buffer.

#### Q72 — Viewports, lines and polygons: what the shader does today (open, 2026-12-26; only speed)

The driver has all of these, but the vertex shader does the work: it runs several times for each vertex, or the fragment shader tests the limits. If the hardware has them, they become faster.

1. **Sixteen viewports:** the PPP state has `view_port_count` (4 bits), and a vertex can have `vpt_tgt_pres`. In our tests the GPU always used the first one. Do these GPUs have more? If yes: how are the states of the others
   given, and does each have its own scissor?
2. **Polygons as lines or points:** the ISP has the object types `LINE_FILLED_TRIANGLE` and `POINT_FILLED_TRIANGLE`. Do they work? Which other fields do they need (edge flags, the width, the object type of the PPP)? How do depth bias and
   the flat inputs behave?
3. **Rectangular and smooth lines:** the lines of the hardware are parallelograms or Bresenham. Is there a third kind, and is there coverage for smooth edges?
4. **Stippled lines:** is there anything that counts the distance along a strip?
5. **Limit of the screen for a primitive:** `OES_primitive_bounding_box` of OpenGL ES 3.2 lets the application give the box of a patch. Can the tiling engine use it, or is it right to ignore it?

### After 2026-11-09: the PM, partial renders, render-target arrays and the testGpuFwVulkan battery

#### Q62 — BXM-4-64: the start of a transfer and the resume of a compute (resolved by experiment, [E007](logRefs/36.56.104.183/E007-preemption-and-the-start-of-a-transfer.md): two corrections for the specification)

Two sequences of the specification of the BXM-4-64 gave wrong results on the board. The firmware uses what is in the last column.

| Where | The specification | What works |
|---|---|---|
| `kick-compute-and-3d.md` section 3.1, step 13 | `BCAST[0x0F00] = 1`, then `BCAST[0x0F08] = isp_render` | `BCAST[0x0F08] = isp_render`, `BCAST[0x0F00] = 1`, `BCAST[0x0F08] = isp_render`. Without the first write, the transfer starts with the `0x0F08` of the last job: with its resume bit, or in the mode of a render |
| `scheduler.md` section 4 ("Resuming") | `0x0490 = 1`, poll until 0, then `0x0478 = 1` | only `0x0490 = 1`, as on the BXE-2-32. With `0x0478 = 1` the results are wrong |

1. Does another step, before the kick of a transfer, clear `0x0F08` or its bit 4?
2. After `0x0490 = 1`, is `0x0478 = 1` really written, or only in a normal kick?

Nothing waits for the answer.

#### Q61 — Does the GPU have a depth bounds test? (answered in `085e960`: no sign of it, so `depthBounds` stays off)

Vulkan has the optional feature `depthBounds`: a fragment is discarded if the depth that is **already in the depth buffer** at its position is outside of a range
`[min, max]`. No field for it is in the public files (`csbgen/rogue/ppp.xml`, `ipf.xml`, `cr.xml` of Mesa), so Mesa does not report it.

1. Does the ISP of the BXE-2-32 have this test?
2. If yes: where are the two limits and the enable bit (ISP control words of the PPP state, a register, or something else), and in which format are the limits?
3. If no: can a shader read the depth that is stored in the tile, for a test in the shader?
4. Is it different on the BXM-4-64?

**Result:** the feature stays off.

#### Q60 — Can the texture unit read BC (S3TC, RGTC, BPTC) textures? (answered in `085e960`: no, none of them, so `textureCompressionBC` stays off)

`csbgen/rogue/texstate.xml` of Mesa has codes for compressed formats named `UBC1` to `UBC7`, `SBC4`, `SBC5` and `SBC6` (44 to 53). Neither Mesa nor the
specification says whether these two GPUs have them. ASTC and ETC2 are in the same list, and work on the BXE-2-32.

1. Does the BXE-2-32 have them all, some of them, or none? Is there a feature bit, or a register that says it?
2. If a GPU does not have them, what does it return for such a format: zeros, something undefined, or a fault?
3. Do they need more than the format code, for example the layout of the blocks in memory, or another field of the texture state?
4. The same three for the BXM-4-64.

**Result:** `textureCompressionBC` stays off.

#### Q59 — Which counters give the pipeline statistics of Vulkan? (answered in `085e960`: some values are counted exactly, but not the input vertices nor the output of the clipper, so `pipelineStatisticsQuery` stays off)

`pipelineStatisticsQuery` needs **exact** counts for the draws and dispatches between two points of a command buffer: vertices and primitives of the input assembly, invocations of the
vertex, fragment and compute shaders, and primitives that enter and leave the clipper. The public headers have counters for performance (`ROGUE_CR_TA_PERF*`,
`ROGUE_CR_RASTERISATION_PERF*` and others), but not what each group and bit counts.

1. Does the hardware count any of these seven values exactly? With which block, group and bit?
2. Can the start and the end be **inside** a job, between two draws, like the visibility counters of the occlusion queries? Or only read by the firmware before and after a job?
3. Does a partial render, a stored and resumed render, or a second data master that runs at the same time change the counts?
4. Must the firmware set something up for them (clock gating, `*_PERF_CTRL_ENABLE`, the selection), and does this make the jobs slower?
5. Is it different on the BXM-4-64?

**Until then:** the feature stays off. Counting in the shaders with atomics would work for the invocations, but not for the clipper.

**Seen since:** the counter that the answer calls workgroups (`0x00100020` of the hub) counts the tasks of up to 32 invocations. The answer tried workgroups of 32; with 64 it gives
twice as many ([E098](logRefs/36.29.52.182/E098-performance-counters.md)).

#### Q58 — What does the store of a compute context need from the host? (answered in `085e960`: only two corrections in Mesa; our newer Mesa needed three more: [E092](logRefs/36.29.52.182/E092-compute-preemption.md))

`scheduler.md` ("Compute (DM 4): the store faults on this stack") says that a CDM store ends in a page fault at `0xd0`, also with the original firmware, and that it is not known if the
host causes it. Ours does the same ([E057](logRefs/36.29.52.182/E057-spec-19b96b7-preemption-tests.md)). The store and the resume of a fragment job work and pass all
of the tests ([E090](logRefs/36.29.52.182/E090-fragment-preemption-suites.md)), so compute is the only kind of work that could still gain from preemption: an urgent dispatch waits
for up to 1.4 s today.

What the public files already say: `cr.xml` of Mesa describes `CDM_CONTEXT_PDS0` and `PDS1` (the store program, and the sizes of its task), `CDM_TERMINATE_PDS` and `PDS1` (sent to
the PDS after the store program) and `CDM_CONTEXT_LOAD_PDS0` (the resume). The host gives them in `rogue_fwif_cdm_registers_cswitch`, two of them with a version B. The command has
`CDM_CONTEXT_STATE_BASE`, where the CDM writes its snapshot, and the `PDS1` of the resume.

1. **Which unit makes the access to `0xd0`**, and what should be there? The request status of the fault has the tag of the requester.
2. **What must the store program save?** The one of Mesa puts two addresses in the unified store and starts a shader that saves the shared registers. Is that all, or also the temporary and
   coefficient registers and the local memory of the workgroups?
3. **The program of the resume:** Mesa uses the same PDS code for the store and the resume, with another shader (`pvr_pds_compute_ctx_sr_program_create_and_upload()` ignores its parameter
   `is_loading_program`). Is that right, or does the resume need a program of its own? It cannot explain a store that faults, but it could break the resume.
4. **The sizes in `CDM_CONTEXT_PDS1`:** for the store, Mesa sets `unified_size`, `data_size`, `pds_seq_dep`, `target` and `fence`, and leaves `common_shared`, `common_size` and `temp_size` at 0. For
   the resume it sets `common_shared` and `common_size`. Are these right?
5. **The state buffer:** which size and alignment does the snapshot need? What do the versions A and B belong to: this buffer, the programs, or both? Who changes from one to the other, and when?
6. **When does the store happen?** Does the CDM wait for the workgroups that run to end? What happens to one that waits at a barrier?
7. **Has a compute store ever worked** with these GPUs in what you have seen? With which host, and what was different there?
8. Is it different on the BXM-4-64, apart from the core mask?

**Implemented:** the firmware changes between the state buffers A and B, and the corrections are in `patches-bug-fix/12-compute-context-store`. Preemption of compute needs this Mesa: with an
older one the store still faults.

#### Q57 — Which errors of the parameter manager end in a GPU restart, and how are they found? (answered in `085e960`: a poll that ends without its value, or a page fault of the PM; recovery at once: [E093](logRefs/36.29.52.182/E093-pm-errors.md))

The answer to Q55 says that `FW_FAULT` is also set outside of a recovery, by "an error of the parameter manager". The specification did not say
what that error is, so it was not implemented then. `ROGUE_CR_EVENT_STATUS` only has `PM_OUT_OF_MEMORY` and `PM_3D_MEM_FREE` for the PM, and both
are normal. The only public name with "PM" and "fault" is `ROGUE_CR_BIF_MMU_STATUS_PM_FAULT` (bit 28), a page fault of the PM.

1. **Which conditions** count as this error? For example: a poll that never ends (`PM_PAGE_MANAGEOP` and its ack, `0x1348`, `0x01B8`, the load or
   the store of a free list), a page fault of the PM, a free list that is inconsistent (stack pointer out of range, wrong number of pages), or a
   grow or a partial render that fails.
2. **How is each one found?** Which register, bit and expected value, at which moment (event, completion, kick, periodic check), and after how long?
3. **Is a recovery tried first?** Or does the firmware only set `FW_FAULT` and wait until no data master is busy?
4. **The job that hit it:** the geometry or fragment may never finish, so its data master stays busy, and the request of Q55 waits for idle data
   masters. How does it end: by the lockup check, with a reset? Which reset reason is the host told, and for which contexts?
5. **The free lists and the HWRTData** in use: are they rebuilt or marked (`HWR`) before the restart, after it, or not at all?
6. **Is there a safe way to cause one**, for a test? A register value or a wrong field in a structure of the host is enough.
7. Is any of it different on the BXM-4-64?

**Implemented:** `pm_poll()` and `pm_error_recover()`. One item of the answer has no use here: a flush of the firmware's own cache that fails, because our firmware
uses the memory of the host without a cache.

#### Q56 — Progress check: how many times is the state of a USC slot read? (answered in `5003478`: the state is compared with the previous check and between reads; how many reads is our choice, so [E084](logRefs/36.29.52.182/E084-progress-false-alarm.md) stays)

`hardware-recovery.md` ("Progress check") says that `0x41D8 + 8 * slot` "is read several times in a row, and a difference between two
reads is progress". With 4 reads of each slot, two valid jobs of the Vulkan CTS were taken for a hang and reset, because their slots
changed in only 10 % of the reads ([E084](logRefs/36.29.52.182/E084-progress-false-alarm.md)).

1. **How many reads** does the reference make, and is there a delay between them?
2. Is the state compared only between these reads, or also with the value of the previous check?

**Implemented:** rounds over all of the slots, up to 32, that end at the first change. Both jobs pass.

#### Q55 — `REQUEST_GPU_RESTART`: when is it sent, and what happens to the work that is left? (answered in `5003478`: only after 3 failed resets, when nothing runs; the warm boot runs what is left; implemented in [E086](logRefs/36.29.52.182/E086-gpu-restart.md))

`firmware-ccb.md` lists the command 109 and `hardware-recovery.md` the flag `RESTART_REQUESTED` (bit 7 of `hwr_state_flags`), but not
their use. Our firmware sends the command when the soft reset of a recovery fails, and goes on. The mainline host then asks for a
power-off and starts the firmware again without loading it (a warm boot).

With a test build that sends it before every recovery, jobs of two data masters that fault at once never end after the restart
([E085](logRefs/36.29.52.182/E085-innocent-render-and-unbind.md)). A possible cause, not proven: our warm boot forgets the contexts that
still have commands, and the host does not kick them again.

1. **When** does the reference send the command, and when does it set and clear `RESTART_REQUESTED`?
2. **After sending it**, does it finish the recovery, or stop scheduling and wait for the host?
3. **Jobs that ran or waited:** are they retired before the restart, with which reset reason, or run again after it?
4. **Warm boot:** does the reference keep the list of contexts with commands left, or build it again? From what?

#### Q54 — Is the host told when a waiting 3D is discarded after an HWR? (answered in `5003478`: no, the reference does not tell it; we do, as an improvement)

An HWR marks every HWRTData that uses the rebuilt free lists as `HWR`. A 3D command that only waited, of another context, is then
discarded and its fences are updated. The answer to Q42 describes this, but does not say if the host is told. Without a message, the application gets a blank image and no error.

**Does the reference send a `CONTEXT_RESET_NOTIFICATION` for the context of the discarded command? With which reason and flags?**

Implemented in `hwrt_discard()`: reason `INNOCENT_LOCKUP`, without a fault address
([E085](logRefs/36.29.52.182/E085-innocent-render-and-unbind.md)).

#### Q53 — Registers of a fragment task with several samples: what is the limit? (answered in `5003478`: 768 for all of the samples, set by `BCAST[0x0658]`; the merging of pixels, which our Mesa turns on, halves it: [E083](logRefs/36.29.52.182/E083-spilled-registers.md))

A fragment task that asks for too many temporaries (`DOUTU`, `temps`) with a sample rate of `FULL` never starts, and the GPU hangs. On the
BXE-2-32 the limit is exactly 384 registers for all of the samples: 2 x 192 and 4 x 96 run, 2 x 196 and 4 x 100 hang. With 1 sample, 248 run
([E083](logRefs/36.29.52.182/E083-spilled-registers.md)). The unified store has 1024 for each instance.

1. **The rule:** what are the other registers used for, and is the limit three times `unified_store_depth` (128) on every GPU?
2. **BXM-4-64** (depth of 256): is it 768? This firmware doesn't write `BCAST[0x4050]` there, because of Q46 item 2. Does it change the limit?
3. **Other tasks:** do vertex and compute tasks that run at the same time make it smaller?

**Implemented** in Mesa (`patches-bug-fix/08-multisample-registers`): 384, because merging with some values in memory is faster than 768 without it.
The BXM-4-64 uses the same limits, not measured there.

#### Q52 — Sample positions (`0x0FA0` and `0x0FA8`): which jobs write them, and with what? (answered in `6007b5e`: a render writes only `0x0FA8`, a transfer only with several samples; implemented in E076)

A copy that runs after a multisampled render, of any context, read the neighbouring texels, because `0x0FA0` still had the positions
of that render ([E006](logRefs/36.56.104.183/E006-transfers-beside-other-clients.md)). Our renders write
`hwrtdata_common.multi_sample_ctl` to `0x0FA0` and `flipped_multi_sample_ctl` to `0x0FA8`. The specifications say something else:

- `docsClean/BXM-4-64/kick-compute-and-3d.md`, step 7 of the render: only `BCAST[0x0FA8]`, with the normal or the flipped value "per flag";
- `docsClean/BXE-2-32/kick-compute-and-3d.md`: the 3D kick does not modify `0x0FA0` (answer to Q34), and `0x0FA8` gets the "ZS pair
  (from the render target state)";
- both write `0x0FA0 = 0x88` when the units are initialised, and neither lists it for `TQ_3D`.

1. **Render:** is `0x0FA0` written by any render, or does it keep `0x88`? Which flag chooses the value of `0x0FA8`?
2. **Transfer:** with one sample, is `0x0FA0` or `0x0FA8` written? The table of the BXE-2-32 writes `0x0FA8` only with several.
3. **Both GPUs:** is the answer the same?

**Assumption until answered:** a render writes both, and a transfer with one sample writes `0x0FA0 = 0x88`. No test fails because of this
on the BXM-4-64; on the BXE-2-32 the write of the transfer was only compiled.

**Answer (`6007b5e`, `kick-compute-and-3d.md`):** implemented in [E076](logRefs/36.29.52.182/E076-slots-mmucache-samples.md). Not run on the BXM-4-64.

#### Q51 — Reuse of a page catalogue slot on the BXM-4-64: what is missing? (answered in `6007b5e`: invalidate with `0x0C` and `0x1348` before writing the new base, and reuse the slot released longest ago; implemented in E076)

`docsClean/BXM-4-64/data-masters.md` section 3 gives the slow path of the activation: a barrier, `BCAST[0x12A0] = 0x1C`, a
poll until it reads 0, then the new base in `0x1208 + 8 * idx`.

Observed with our firmware ([E006](logRefs/36.56.104.183/E006-transfers-beside-other-clients.md)): with more contexts than slots, a
transfer sometimes hangs, for the 30 s of its deadline, and the GPU is reset. In the one trace, the processes that failed are the
ones that got a slot that the job right before had used. With 2 slots instead of 7 it happens much more often. It happens with the sequence above, and also with the
invalidation (`0xF`) after the new base.

1. **Other caches:** is something else flushed or invalidated when a slot changes owner (SLC, USC, PDS, TPU, MCU)? In which
   order?
2. **Bit 4 of `0x1C`:** the public definitions of `BIF_CTRL_INVAL` end at bit 3. What does it do?
3. **Jobs that run:** may a slot change while other data masters run? If not, what does the firmware wait for?
4. **`0x1240`:** may a data master that is idle still select the slot while its base changes? Does it keep translations or the
   base until the index changes?

**Assumption until answered:** a slot that a data master still selects is not reused. The SLC is flushed, the new base is written,
then `0x12A0 = 0xF` is polled until it reads 0.

**Answer (`6007b5e`, `data-masters.md`):** implemented in [E076](logRefs/36.29.52.182/E076-slots-mmucache-samples.md). The hang was only seen on the BXM-4-64, where it did not run yet.

#### Q50 — Framebuffer compression: how is a compressed surface laid out in memory? (answered in `6007b5e`: headers below the address and tiles of 256 bytes above it; used by `EXP-framebuffer-compression` on the BXE-2-32, E080)

Both GPUs have the block that compresses what the PBE writes and decompresses what the TPU reads (`FBCDC_ALGORITHM` 50,
`FBCDC_ARCHITECTURE` 7; the BXM-4-64 also has `TFBC` version 10). It isn't used: Mesa writes every surface uncompressed and
has no code for the rest. Its use would save memory bandwidth, which is what limits most of the frames of these GPUs, and
allow `VK_EXT_image_compression_control`.

Known, from the public definitions of Mesa (`csbgen/rogue/pbestate.xml`, `texstate.xml`, `cr.xml`): the bits that turn it on in the state words
of the PBE and of the texture, the block sizes (8x8, 16x4, 32x2), direct and indirect addressing, and the fields of
`CR_FB_CDC_ZLS` for depth. Not known:

- Where are the headers of the blocks: before the pixels, after them, or somewhere else? How many bytes per block, and with
  which alignment? To which of the two does the address in the state words point?
- What does the size of a surface become, in tiles of the compressor and in bytes, for each block size?
- Which formats, sample counts and memory layouts (linear, twiddled, mip levels, layers) can be compressed? Which block size goes
  with which layout?
- What has to be in the headers before the first use, and what do they hold after a fast clear?
- What does the firmware do for it? `fbcdc_state_table_base`, `fbcdc_large_state_table_base` and `tfbc_compression_control` are
  in its structures, the soft reset has bits for FBC and FBDC, and there are caches that may need an invalidation between the write
  and the read. Is something else needed when the surface is read by the CPU, by the display or by another context?
- On the BXM-4-64: `TFBC` or the older format, and who chooses?

**Assumption until then:** no surface is compressed, and `VK_EXT_image_compression_control` isn't advertised.

**What our own experiments can answer**, with nothing of the manufacturer, in this order. Each one runs with a buffer
that has an unmapped area before and after it, and four times the size of the uncompressed surface, filled with a pattern:

1. A clear to one colour of a 64x64 `R8G8B8A8_UNORM` surface with the compression bit of the PBE set, 8x8, direct. The bytes that are
   not the pattern any more show where the headers and the pixels go. Repeat with 16x4, and with 128x64 and 64x128.
2. The same with noise, which can't be compressed: the size of a block that failed to compress, and its header.
3. A texture that reads the surface back, with the matching mode in the texture state, compared with the uncompressed render.
4. Then formats, 2 and 4 samples, mip levels and layers, one at a time.
5. Only when 1 to 4 are exact on both boards: the size of the images, a barrier that decompresses, and the time of the benchmarks.

**Answer (`6007b5e`, `framebuffer-compression.md`):** confirmed for color attachments in
[E080](logRefs/36.29.52.182/E080-framebuffer-compression.md), with no gain in time. Not run on the BXM-4-64.

#### Q49 — The instructions for floats of 16 bits (`F16SOP`): how are they encoded? (answered in `6007b5e`: `F16SOP`, main ALU phase 0; used by `EXP-native-float16` on the BXE-2-32, E079)

Both GPUs have an ALU operation that works on halves of registers (`USC_F16SOP_U8` in the device information of Mesa). The compiler
of Mesa knows that it exists (`sngl_op` = `f16sop`, 0b0100, in `src/imagination/pco/pco_isa.py`), but the description of the instruction is only
a `TODO`. So `shaderFloat16` is advertised, and is correct, but each operation is made with 32 bits and rounded to 16 with
a second instruction. On the BXM-4-64 the same loop takes 199.8 ms with 16 bits and 200.2 ms with 32 (`perf-test half`).

Known, from the same file: iteration of varyings (`DITR*`), texture samples (`SMP*`) and `PCK` (`f16f16`) can already write
two halves to one register. Not known:

- The fields of the instruction after `sngl_op`: the operations (is it a sum of products, `a*b + c*d`? with which other forms?), how many results it
  gives at once, and which bits choose the operations.
- How a source chooses the low or the high half of a register, and its negation and absolute value.
- Which half is written, and whether the other one is kept.
- The rounding, the denormals, and what it does with infinities and NaN.
- In which phase of an instruction group it can be, with what else beside it, and its latency.
- What the `U8` in the name of the feature adds.

**Assumption until then:** none: no encoding was guessed, and nothing in the compiler changed.

**If there is no answer:** the bits could be found by trying them on a board, one instruction group at a time, with known
inputs and with the results compared with 32 bits. An encoding that the hardware doesn't accept may hang the GPU, so it has to be done with
the hang detection on, on a board that can be restarted, and not on the machine that someone works on. The compiler then needs registers of 16 bits
(`pco_ref` has only 32), a pass that pairs operations, and `perf-test half` to show that it is worth it.

**Answer (`6007b5e`, `f16sop.md`):** confirmed for the full form with sums in [E079](logRefs/36.29.52.182/E079-native-float16.md): the loop takes 240 ms
instead of 401 ms on the BXE-2-32. Not run on the BXM-4-64.

#### Q48 — `MMUCACHE` while a job runs on the BXM-4-64: what has to be done first? (answered in `6007b5e`: no wait and no pause; the BXM-4-64 still waits until it is tested, E076)

`docsClean/BXM-4-64/kernel-ccb.md` gives the order of the invalidations of `KCCB_CMD_MMUCACHE`: `BCAST[0x3818] = 0x10`,
`BCAST[0x12A0] = flags & 0xF`, then `0x1348`. It does not say anything about the data masters that are running, and the
mainline host sends the command at any time, when it changes its page tables.

Observed with our firmware ([E004](logRefs/36.56.104.183/E004-mmucache-during-a-job.md)): the command arrives while DM 3 runs a
transfer, all of the polls succeed, and a page fault at address 0 follows at once (`MMU Status 0x1041`,
`Req Status 0x0013260000000000`). It happens in about one of ten runs of a test, and never on the BXE-2-32.

- Does the firmware wait for the running jobs, or pause them or their memory requests, before it writes `0x12A0`? With which
  registers, and with which limit of time?
- Does it depend on the flags? For example, is the invalidation of the page catalogue (bit 2) held back while a data master
  uses that catalogue?
- Is there another step between `0x3818` and `0x12A0`, or after them, on this GPU?

**Assumption until then:** the running jobs finish first: the firmware waits for them for at most 100 ms and starts no new one
meanwhile. This was a workaround.

**Answer (`6007b5e`, `kernel-ccb.md`):** the command is executed at once, with the three writes that we have. The BXE-2-32 no longer waits ([E076](logRefs/36.29.52.182/E076-slots-mmucache-samples.md)), nor does the BXM-4-64 ([E007](logRefs/36.56.104.183/E007-preemption-and-the-start-of-a-transfer.md)).

#### Q47 — Power-off between a geometry and its fragment: which state must be kept? (answered in `6007b5e`: the PM state is saved at `POW_OFF_REQ`; implemented in E075)

The host may power the GPU off after a geometry finished and before the fragment of the same
HWRTData is kicked, for example while the fragment waits for a fence. The fragment then fails on
both GPUs, with a page fault at address 0 or a hang
([E071](logRefs/36.29.52.182/E071-power-off-after-geometry.md)). "Teardown" and "Warm boot" in
`power-management.md` do not mention this case.

1. **At `POW_OFF_REQ`:** which state must the firmware write to memory, where, and in which order
   relative to the unit power-down and the cache operations?
2. **After the warm boot:** what must be restored, and when: at boot or at the next kick?
3. **Both GPUs:** is the answer the same for the BXE-2-32 and the BXM-4-64?

**Assumption until answered:** the SLC is flushed and nothing else is kept. A kernel patch
(`patches-bug-fix/06-power-between-geometry-and-fragment`) keeps the GPU on between the two jobs.

**Answer (`6007b5e`, `power-management.md`):** implemented in [E075](logRefs/36.29.52.182/E075-pm-state-at-power-off.md), with one difference: the catalogue bases go to `*_last_cat_base`. Not run on the BXM-4-64.

#### Q46 — Values missing in the BXM-4-64 specification (open, 2026-12-23)

The firmware passes the whole battery without them
([E003](logRefs/36.56.104.183/E003-parity-with-the-bxe.md)), so none is urgent. All refer to
`docsClean/BXM-4-64/`.

1. **Power request** (`power-management.md` 2.1): how many units is `n_units` on this GPU, or which
   register gives it?
2. **Overallocation** (`boot-gpu-init.md` 3.1): where do `temp_overalloc` (`0x4050`) and
   `shared_overalloc` (`0x06D8`) come from?
3. **TPU filter mode** (4.3): only `0x17B8 |= 2` is listed. Is the value from
   `sysinit.filter_flags` not written on this GPU?
4. **Unit reset** (3.1): `0x6000 = 0` only, without a pulse from 1 to 0?
5. **HWR soft reset:** `hardware-recovery.md` step 9 asserts the full value and then ORs the extra
   bits; `power-management.md` 2.2 says that the HWR path only ORs them. Which one is right?
6. **`0x0630`** (3.2): it only works after `0x0720 = 0x15`
   ([E002](logRefs/36.56.104.183/E002-pds-0630-depends-on-0720.md)), but the list has it before.
   What is the real order, and are there other dependencies?
7. **`0x0F48`:** `kick-compute-and-3d.md` 2.1.1 c) calls it `isp_zload_base`; step 20 and
   `partial-render-spm.md` call it `isp_zlsctl`. Is the first a mistake?

**Assumption until answered:** 1: no unit bit is set; 2: not written; 3: not written; 4: no pulse;
5: `hardware-recovery.md`; 6: `0x0630` is written last; 7: `isp_zlsctl`.

#### Q45 — Hang detection on the BXE-2-32: how is lack of progress noticed before the deadline? (answered in `6007b5e`: a periodic check of progress registers and USC slots; implemented in E074)

`hardware-recovery.md` (BXE-2-32) lists page faults, failed polls and "the deadlines armed at each
kick". Our watchdog only compares the run time with `max_deadline_ms`, which the mainline host sets
to 30 s. A job that hangs without a page fault, such as an all-zero transfer, holds the GPU for
those 30 s ([E070](logRefs/36.29.52.182/E070-faults-and-hangs.md)). The BXM-4-64 specification
describes a three-stage check (signatures, cycle counters, full check); we do not assume that it
applies to this GPU.

1. **Is there a progress check** on the BXE-2-32, separate from `max_deadline_ms`?
2. **What it samples.** Which registers for each data master, and how is "no progress" decided?
3. **When.** Sampling period, and how many samples without progress make a lockup?
4. **Legitimate long shaders.** An endless loop also makes progress by some counters. Which case
   goes to the progress check, and which to the deadline?
5. **What is reported.** Reset reason and `hwr_type`: lockup or overrun?

**Assumption until answered:** only the deadline is checked.

**Answer (`6007b5e`, `hardware-recovery.md`):** implemented for the BXE-2-32 in [E074](logRefs/36.29.52.182/E074-progress-check.md). Off on the BXM-4-64.

#### Q44 — Hard context switch (HCS) and the context-switch profiles: what exactly happens? (answered in `6007b5e`: the reference never forces a store and ignores `hcs_deadline_ms`; ours does it if the host gives a deadline, E096)

Tested again in [E081](logRefs/36.29.52.182/E081-forced-store.md) with the reset sequence of E074 to E076: after a store that is forced
during a geometry job, the next jobs are right. The hang below was our bug. Not run on the BXM-4-64.

[E059](logRefs/36.29.52.182/E059-hcs-watchdog.md) implements HCS from `scheduler.md` ("if the store does
not complete in the configured time, the firmware forces the switch"), the public
`runtime_cfg.hcs_deadline_ms`, and the strings `HWR_60`, `MAIN_132` (`Triggered HCS (see HWR
logs)`) and `MAIN_133`. With a 1 ms deadline:
- a 3D HCS recovers cleanly;
- after an HCS that interrupts a **pending TA store**, the next first geometry kick hangs:
  `CR[0x0C68]` stays 1 (`HW poll … reg:0x00000c68 val:0x00000001`) until the 30 s
  watchdog. A normal HWR does not do this.

1. **Deadline 0.** Does `hcs_deadline_ms == 0` (what the mainline host leaves) disable HCS,
   or is there a default deadline?
2. **When it is measured.** From the store request? Is it checked on the timer tick, or
   with a dedicated timer?
3. **What "force the switch" does.** A full HWR of the GPU, or a reset of the one data
   master (`CTXSWITCH_SRESET_EN`: "soft reset")? Is the command being stored discarded,
   or retried from the start? Which `hwr_type` and reset reason go to the host?
4. **HCS during a TA store.** Besides the normal recovery, what must be reset so that the
   next geometry kick's `0x0C68` completes?

   Measured in [E060](logRefs/36.29.52.182/E060-kernel-ctx-switch-param.md):
   - when HCS fires, `CR[0x0430]` already reads 1 (done, no `NEED_RESUME`) while the TA
     still runs;
   - the soft reset clears neither `0x0430` nor `0x0438`–`0x0460`;
   - restoring `0x0CC0` and `0x0438`–`0x0460` to their values before the request (0) does
     not help.

   Is there a VDM/TA store abort or acknowledge, for example a write to `0x0430`? Or a
   reset bit that the HCS recovery adds to the soft reset? Or does the reference never
   force a TA store, waiting for `TA_FINISHED` as it does in practice?
5. **`CTXSWITCH_PROFILE_*`** (init config flags bits 16–18: FAST 1, MEDIUM 2, SLOW 3,
   NODELAY 4). What does each change: the delay before a store request, the HCS deadline,
   something else? And with no profile (0)?
6. **`CTXSWITCH_MODE_RAND`** (bit 0) and **`CTXSWITCH_SRESET_EN`** (bit 1): what does each
   enable?

**Assumptions until answered:**
- 0 disables HCS;
- the deadline starts at the request and is checked on the timer tick;
- forcing is a recovery that discards the command;
- the profile and mode flags are ignored.

The mainline host enables none of this.

**Answer (`6007b5e`, `scheduler.md`):** a store is never forced, of any data master, and the deadline, the profiles, `MODE_RAND` and `SRESET_EN` have no effect. `0x0430` only means something after `TA_FINISHED`. Our firmware forces it if the host sets `hcs_deadline_ms`, which is 0 by default (E096).

#### Q43 — TA context store: which public fields are the "task sizes"? (answered in `769e2ba`: `vdm_context_resume_task0..2`, `task0` ORed with `cmd_geom.regs.vdm_context_resume_task0_size`; sources from render context `+0x130`; end at `TA_FINISHED`; implemented in E058)

`scheduler.md` (`19b96b7`), "TA (geometry / DM 2) context store and resume", writes from
"buffer `buf`'s store task descriptors":
- `CR[0x0438]` = `task0`, `CR[0x0440]` = `task1`, `CR[0x0448]` = `task2`;
- `CR[0x0450]` = `task0_size | cmd_ta.vdm_context_store_task0_size_override`;
- `CR[0x0458]` = `task1_size`, `CR[0x0460]` = `task2_size`.

The public `rogue_fwif_geom_registers_caswitch.geom_state[2]` has ten fields per buffer:
`vdm_context_store_task0..2`, `vdm_context_resume_task0..2`, `vdm_context_store_task3..4`
and `vdm_context_resume_task3..4`. No field is named `*_size`.

1. Which `geom_state[buf]` fields go to `0x0438`/`0x0440`/`0x0448`, and which to
   `0x0450`/`0x0458`/`0x0460`? For example, are the "sizes" `vdm_context_store_task3`/`4`,
   or the `resume_task*` words?
2. Is `vdm_context_store_task0_size_override` the `cmd_geom` register-set field
   `vdm_context_resume_task0_size` (`0x2001_0000` in the observed jobs)?
3. Is `vdm_context_state_base_addr` / `ta_context_state_base_addr` taken from the render
   context's `static_render_context_state.ctxswitch_regs[0]` (render context `+0x130`) or
   from the command?
4. Which DM 2 completion event marks the end of a store: `TA_FINISHED` as usual, or also
   `TA_TERMINATE`?

**Answer (`769e2ba`, `scheduler.md`):** see the E058 summary.

#### Q42 — After an HWR that discards a geometry, what happens to the 3D of that render? (answered in `05cfa90`: discard a 3D or non-first TA on an HWRTData in state `HWR`; implemented in E056)

[E053](logRefs/36.29.52.182/E053-hwr-cache-zeroing.md) and
[E054](logRefs/36.29.52.182/E054-freelist-reconstruction-hold.md) set up the following.
- A `multiframe` renderer keeps submitting frames on one device and one framebuffer.
- Beside it, `hwr-frag` locks up the 3D.
- The 30 s watchdog finds DM 3 locked (the guilty context) and DM 2 overrunning (the
  renderer's geometry, waiting). It discards both commands (`Discarded cmd on DM…`) and
  resets.

The firmware then:
- requests the free-list reconstruction and holds DM 2/3 until the update (E054);
- zeroes the TPC/RTC on the next first kick (E053).

About 36 ms after the first HWR, **the renderer's 3D locks up**, and the kernel reports a
page fault at address 0. The 3D is very likely the 3D of the frame whose geometry was
discarded. A second HWR follows. Depending on timing there is sometimes a third, after
another 30 s. 1–3 frames are wrong, and the frames after them are right.

The result is identical when the E053 zeroing or the E054 hold is disabled.

1. When the HWR discards a geometry command, what does the firmware do with the 3D command
   (`FRAG` / `FRAG_PR`) of the same HWRTData that is still queued in the render context? Is
   it run, skipped and its fences updated, or is the context marked so that the 3D is
   discarded too?
2. Does the firmware check `hwrtdata.state` (`HWR`, set by the firmware and again by the
   host's reconstruction) or `HWRTDATA_HAS_LAST_GEOM` (which the host clears) before
   kicking a 3D? What does it do when the geometry did not complete?
3. An innocent context's geometry that merely waited (`Guilty overrunning` on DM 2): is
   it discarded, or retried after the reset?

**Answer (`05cfa90`, `hardware-recovery.md`):** the kick of a 3D or of a non-first TA on an HWRTData in state `HWR` (9) is discarded without touching the GPU, and its fences are updated; a first kick moves the state to 2. A waiting DM 2 geometry is discarded, not retried. Implemented in E056.

#### Q41 — On-demand ZS/MSAA buffer backing: when to unback, and what to do when backing fails? (answered in `05cfa90`: unback only at cleanup; a failed backing lets `FRAG_PR` run without the buffer; implemented in E056)

[E052](logRefs/36.29.52.182/E052-zsbuffer-on-demand.md) implements the request side from
`partial-render-spm.md` ("requested on demand ... only when `cmd_geom.pr_buffer_fw_addr[]`
is non-zero"), the public `rogue_fwif_prbuffer` (`buffer_id`, `on_demand`, `state`), the
FWCCB/KCCB payloads and the public `SPM` trace strings (ids 21–31, 42, 46–52). The spec
does not say:

1. **When the buffers are unbacked.** Assumed: when the final (non-partial) render of the
   HWRTData that backed them finishes. Or at a later point (context cleanup, never)?
2. **A failed backing** (`ZSBUFFER_BACKING_UPDATE` with `done = false`, trace `SPM_42`).
   Assumed: the TA stays stopped and the watchdog recovers the context. Or does the partial
   render run without the buffer, or is the request repeated?
3. **Which buffers a partial render needs.** Assumed: both `pr_buffer_fw_addr[ZS]` and
   `[MSAA]` of the geometry command that ran out of memory, before the `FRAG_PR` is kicked,
   both through `FWCCB_ZSBUFFER_BACKING` (there is no separate MSAA command). Does the
   reference check `cmd_frag` flags first (for example, only when the render has a depth or
   stencil buffer)? `MAIN_47` ("No ZS Buffer used for partial render (store)") suggests a
   check at the `FRAG_PR` kick.
4. **Unbacking pending when a partial render needs the buffer again.** Assumed: wait for the
   unbacking update, then request the backing again.
5. **Cleanup.** Assumed: `CLEANUP_ZSBUFFER` is busy while a request is pending or while the
   buffer is backed for a render that has not finished (traces `CLEANUP_8`/`_9`).

The mainline kernel never fills `pr_buffer_fw_addr[]` (it only sets `frame_num` and
`hwrt_data_fw_addr` of `cmd_shared`), so none of this runs on the current stack.

#### Q40 — 3D context store and resume: what is saved, and how a store is told from a normal end? (answered in `05cfa90`: `0x0130` bit 3 and `0x1038` bit 0; `0x1008`, `0x0360`, `0x0370` saved; implemented in E056)

Implementing preemption (phase 8 of the old roadmap, Q24). [E051](logRefs/36.29.52.182/E051-3d-store-probe.md)
requested a 3D store on our firmware (`BCAST[0x1000] = 1` while `(ISP_RENDER & 3) != 3`,
when a higher-priority 3D waited, `testGpuFwVulkan prio-3d`):
- the low-priority render ended about 40 k timer ticks after the request (instead of
  ~1.7 s), with the normal `PIXELBE_END_RENDER` and no fault;
- **`PM_3D_MEM_FREE` did not follow**, and the free list stored from PM context 1 still had
  the 6 pages allocated;
- at that completion `ISP_RENDER`, `0x1000`, `0x1020`, `0x0298` and `0x01C8` all read **0**,
  exactly as at the end of a normal render. `EVENT_STATUS` was `0x400` in both cases.

So the registers in the spec do not show whether the store happened, nor where the per-pipe
value that the resume writes into `0x1020` comes from. Questions:

1. **Store or end.** After a store request, how does the firmware tell, at
   `PIXELBE_END_RENDER`, that the render was stored rather than finished (a status register
   or bit, or the missing `PM_3D_MEM_FREE`)? Can the request arrive too late and the render
   finish normally?
2. **What is saved into `rogue_fwif_frag_ctx_state`.** Which registers are read at store
   completion for `frag_reg_pm_deallocated_mask_status`, `frag_reg_dm_pds_mtilefree_status`
   and each `frag_reg_isp_store[]` entry? How many entries on BXE-2-32
   (`num_isp_ipp_pipes`?), and which of the trace formats (`CSW_20`, `CSW_39`, `CSW_42`)
   does this core use?
3. **Resume writes.** The register that takes each `frag_reg_isp_store[]` entry (`CR[0x1020]`
   alone, or one per pipe?), and which field goes to `0x0298` and which to `0x01C8`. Where in
   the kick are they written: after phase D, before `0x0F00 = 1`?
4. **Completion of a stored render.** Which steps of the normal completion are skipped: the
   wait for `PM_3D_MEM_FREE`, the free-list store from PM context 1, the PM-MMU
   invalidation, the cache flush, the UFO updates, the retire. Which HWRTData state is set
   (the trace shows `HWRTData0State=3`)? Is `NEED_RESUME` set in `fw_com_ctx_flags` at that
   point, and cleared at the resume kick?
5. **Resume kick.** Is it the normal 3D kick of the same command (PM load of the same
   HWRTData, free lists from the structures, `CSW resume:1`), plus the writes of item 3? Does
   a render-target array restart at the stored layer?
6. **When to request.** Besides priority: the HCS watchdog (time, and what "forces the
   switch" does), what happens when `(ISP_RENDER & 3) == 3` (retry later?), and whether a
   `TQ_3D` is ever stored (`CSW_12` exists).
7. **Geometry.** Since the TA store is only satisfied at the end of the TA on this stack, is
   the TA side just the `CSW_17` / `CSW_16` traces around the normal `TA finished`, or does
   the firmware also program `0x0428`, `0x0CC0`, `0x0438`–`0x0460` and `0x0468 = 1` (the
   **[D]** sequence in `observed-sequences.md`)?

**Answer (`05cfa90`, `scheduler.md`):** see the E056 summary. The TA and CDM stores, and
the layout of the geometry context-state buffer, stay `PENDING`.

#### Q39 — What gives the background object its render target index (layered loads and partial renders)? (answered in `1524931`: only `0x03D8`; `FRAG_PR` runs the layer loop; implemented in E049)

With render-target arrays:
- **The end-of-tile program gets the current layer.** It reads `RENDER_TGT_ID` from
  `BCAST[0x03D8]` (Q33).
- **The background object does not.** Mesa's load-op program for a layered attachment
  (`rta_load_clear`, `pvr_usc.c`) adds `RENDER_TGT_ID × layer_size` to the texture address, and
  on the board it always loads layer 0. Seen with our firmware and with the manufacturer's (Q37).
  We now write `pds_bgnd0..3`, `isp_bgobjvals`, `isp_bgobjdepth` and `0x0F10` again on every
  layer, as the Q36 answer says, with no change.
- **Consequences:**
  - a `LOAD` render over several layers loads layer 0 into every layer. Mesa now avoids that
    case by deferring the clears of the other layers to transfers;
  - a partial render of a layered render cannot work either: the final render of layer *k*
    must reload layer *k*'s partial result through the background object (Mesa's SPM), and it
    gets layer 0's. `testGpuFwVulkan bigpb-layers` page-faults at the partial render with both
    firmwares.
1. Is there a register, or a field of one the firmware already writes, that gives
   `RENDER_TGT_ID` to the PDS/USC background task (normal and partial-render background)? If
   so, which one, and when is it written on each layer (before the `0x0F00` launch)?
2. If the hardware never passes the layer to the background task on this core, does the
   manufacturer firmware avoid layered partial renders some other way (for example by
   rendering only layer 0 in a `FRAG_PR`, or by refusing the partial render)?

#### Q38 — `testGpuFwVulkan stress`: intermittent lockups with four contexts (both firmwares) (answered in `1524931`: cross-context PM free-list sync; implemented in E049, `stress` 8/8; the remaining ~4 % failures were a bug in our sync, fixed in E050: 400/400)

[E047](logRefs/36.29.52.182/E047-testGpuFwVulkan-investigation-tests.md). `stress` runs `multiframe`, `pre-ta`,
`pre-cdm` and `xfer` on four devices at once.
- **With our firmware** it fails about half the time: 3 of 6 runs, with Mesa RTA off and on.
- **The failing runs** show `Guilty overrunning` and `Guilty lockup` resets. The firmware
  trace shows `Lockup detected on DM3` and a BIF0 page fault (MMU status `0x9041`, request
  `0x0000ed0000001180`), and a later frame of one device reads wrong pixels.
- **Our rerun of the manufacturer firmware** failed `stress` too, with RTA off and on. The
  `9d74761` baselines record a passing run.
1. How often does `stress` fail on the manufacturer firmware (for example 10 runs of
   `testGpuFwVulkan -k stress`)?
2. In a failing run, which job locks up, and what does the manufacturer firmware's trace show
   around the first `Guilty overrunning`: which DM, which context, what was running on the
   other DMs?
3. Does the manufacturer firmware do anything when several contexts have work queued at once
   that our scheduler does not: preemption, context-switch requests, or ordering between DM 2
   and DM 3 of different contexts?

#### Q37 — Render-target array with load op LOAD: the background load reads layer 0 (answered by data, testGpuFwVulkan baselines `9d74761`: the manufacturer firmware fails step 3 the same way; E047)

[E047](logRefs/36.29.52.182/E047-testGpuFwVulkan-investigation-tests.md). Most testGpuFwVulkan failures, including the
step-3 failure of Q36 and the `msaa` failure of Q34, were a Mesa synchronisation bug. Mesa
ignores render-pass dependencies to `VK_SUBPASS_EXTERNAL`, so the read-back copy raced the
render. testGpuFwVulkan now puts an explicit barrier before every read-back.
- **With that barrier, `msaa` with RTA on passes.** Q34 was the race, not the PBE resolve.
- **`rta` step 3 changes.** The setup:
  - Mesa `5d2dc45` with RTA on;
  - a render pass with load op `LOAD` over a 6-layer 2D array view;
  - `vkCmdClearAttachments` on layer 1 (whole area) and on an inner rect of layer 5.
- **What happens:**
  - the bitmap marks layers 0, 1 and 5, and our firmware renders `{0, 1, 5}`, writing
    `BCAST[0x03D8]` = 0, 1, 5;
  - the clears land in the right layers (layer 1 passes, layer 5's inner rect is right);
  - **outside the rect, layer 5 holds layer 0's contents**: the background load read layer 0.
- **Mesa's load-op program** (`pvr_usc.c`, `rta_load_clear`, set for a single view with
  `layer_count > 1`) adds `layer_id × layer_size` to the texture address. `layer_id` is
  `RENDER_TGT_ID`. The end-of-tile program sees the right `RENDER_TGT_ID`; the background
  program behaves as if it saw 0.
1. With the manufacturer firmware v1.1, the RTA-enabled Mesa and **the current testGpuFwVulkan** (with
   the read-back barrier), does `testGpuFwVulkan rta` step 3 pass? The Q36 run was made before the
   barrier, so the race hid this case.
2. Does the background object (`pds_bgnd`) get `RENDER_TGT_ID` from `BCAST[0x03D8]`, or from
   another register or state that must be set per layer? If another, which one, and when is it
   written (before each layer's `0x0F00` kick)?
3. With the current testGpuFwVulkan, which of the other tests fail on the manufacturer firmware? We
   pass 42 of 50, and the 6 failures left are the Mesa-bug detectors (`second-*`). Running
   `testGpuFwVulkan -k -B <baseline> all` from the current testGpuFwVulkan gives both answers.

#### Q36 — Render-target array with load op LOAD: the clears of the touched layers are lost (answered in `88e48e7`: the manufacturer firmware fails the same way, Mesa side; bit 0 comes from the hardware/VDM stream)

[E045](logRefs/36.29.52.182/E045-rta-fw-1.1.md), `testGpuFwVulkan rta` step 3 (testGpuFwVulkan after this change):
- the 6-layer colour image is filled by earlier render passes;
- a render pass with load op `LOAD` and **no draw** runs `vkCmdClearAttachments` on layer 1
  (whole area) and layer 5 (an inner rect).

With the RTA-enabled Mesa (`5d2dc45`, `gs_rta_support` on):
- the geometry marks layers 0, 1 and 5 (bitmap `0x23`, `CR[0x0D20]` = 3);
- our firmware renders exactly those (`valid_render_targets[] = {0, 1, 5}`, `RENDER_TGT_ID` =
  layer, region headers at `rgn_header + stride × layer`, `CR[0x03E0]` 0/0/1);
- layers 1 and 5 come back with their **old** contents: the load works, the clears are missing;
- layer 0 is unchanged, which is right.

The other layered renders of the same test pass with RTA on: 6 layers with load op `CLEAR`
(colour + D32), 6 stencil layers (D24S8), and a 3D image viewed as a 2D array. With RTA off in
Mesa, step 3 passes too.
1. With the manufacturer firmware v1.1 and the same RTA-enabled Mesa, does `testGpuFwVulkan rta`
   step 3 pass?
2. Does the fragment kick do anything per layer for the background object of a `LOAD` render
   (`pds_bgnd`, `isp_bgobjvals`, `0x0F10`) that the spec does not list?
3. Why is layer 0 marked in the RTC bitmap when only layers 1 and 5 get geometry?

#### Q34 — MSAA resolve in the PBE (`downscale`) writes nothing (`msaa` with `gs_rta_support`; answered in `b50fabe`; E047: it was the Mesa read-back race, `msaa` with RTA on now passes)

[E045](logRefs/36.29.52.182/E045-rta-fw-1.1.md). When Mesa sees firmware 1.1 it turns `gs_rta_support` on, and
with it it resolves MSAA attachments in the PBE at the end of the render
(`attachment->is_pbe_downscalable`, PBE `REG_WORD0.downscale`, bit 56), instead of a separate
transfer. With the old Mesa (no RTA) `testGpuFwVulkan msaa` passes. With RTA on, the render runs
(one layer, no RTA loop, no fault, `HWRTData0State=5`) but every resolved pixel is 0.
1. Does the fragment kick do anything different when a PBE word has `downscale` set: another
   register, a sample-count field, a different `0x0F30` (`ISP_AA`) or `0x0FA0` (`ISP_MSCTL`)
   value, or a step at `PIXELBE_END_RENDER`?
2. Or does the firmware pass the PBE words through unchanged, so that the problem is on the
   Mesa side?

#### Q35 — `CR[0x0D20]` reads 0 at TA finished of the last kick (render-target arrays; answered in `b50fabe`, implemented in E045: bitmap scan at the last kick through a GPU-MMU walk)

[E045](logRefs/36.29.52.182/E045-rta-fw-1.1.md). Six-layer render in two geometry kicks (`FIRSTKICK`, then
`LASTKICK`), RTC present:
- **First kick:** `CR[0x0D20]` reads 6 at TA finished.
- **Last kick:** we write `CR[0x0D20] = 6` before the kick, then it reads 0 at TA finished.

The spec reads `CR[0x0D20]` only at TA finished of a non-last kick, and at the last kick it
scans the RTC bitmap (`rtc_dev_addr + 0x200`). We cannot map client memory yet, so we keep the
count of the earlier kicks and list layers `0..max_rts-1` when the count equals `max_rts`.
1. Does `CR[0x0D20]` count the layers set for the first time in the current kick, or is it reset
   by `CR[0x0CB8] = 1`?
2. At TA finished of the last kick, does the firmware read `CR[0x0D20]` at all, or does it take
   the count from the bitmap scan only?
3. How does the firmware map `rtc_dev_addr + 0x200`: which MMU context (the render context's
   memory context?), and which window (remap slot, TLB entry)?

#### Q31 — Who fills `rta_ctl.active_render_targets` and `valid_render_targets[]`? (render-target arrays; answered in `dd37220`, implemented in E045)

The Q27 answer runs the layer loop only when `rta_ctl.active_render_targets` (`+0xD8`) is
non-zero. The mainline kernel creates the HWRTData with `active_render_targets = 0`,
`render_target_index = 0` and a `valid_render_targets` array of `max_rts` u32 entries that it
does not initialise. Mesa never writes them. So something in the firmware sets them.
1. When are `active_render_targets` and `valid_render_targets[]` written (geometry kick,
   `TA finished`, fragment kick), and from what (a register read back after the TA, e.g.
   `0x0D20`, the RTC, the command)? What is `cumul_active_render_targets` (`+0xDC`) used for?
2. With `max_rts = 6` and geometry in only some layers, does the reference render all six
   layers (each needs its clear/store) or only the layers with geometry?
3. Does the fragment kick reset `render_target_index`/`current_render_target` at the start of
   each render, and `active_render_targets` at the end?
4. Are `rgnhdr_single_rt_size` / `rgnhdr_scratch_offset` (fragment regs `+440`/`+444`) used?
5. Does a partial render (`FRAG_PR`) of a layered render loop over the layers too
   (`rta_num_partial_renders_fw_addr`)?

Our choice until answered (E045): at the fragment kick, if `active_render_targets == 0`
and `max_rts > 1`, fill `valid[i] = i`, set `active_render_targets = max_rts`, and clear it
again after the last layer.

#### Q32 — Occlusion queries: which register takes `isp_oclqry_base`? (answered in `dd37220`: `CR[0x0FC0/0x0FC4]`; `queries` passes, E045)

With the manufacturer firmware, `testGpuFwVulkan queries` reads an occlusion count of `960`; with
ours it reads `0` (E044). Our fragment kick does not write `rogue_fwif_frag_regs`
`isp_oclqry_base` (`+112`, 64-bit) nor `isp_oclqry_stride` (`+80`); the register table of
`kick-compute-and-3d.md` does not list them, and no public header gives their address.
1. Which register(s) does the fragment kick write from `isp_oclqry_base` (and
   `isp_oclqry_stride`, `isp_zls_pixels` `+84`, `isp_xtp_pipe_enable` `+48`, `tpu` `+56`,
   `pixel_phantom` `+64`, `fb_cdc_zls` `+144`, `isp_dummy_stencil/depth_store_base`
   `+424`/`+432`), and under which condition?
2. Does the firmware do anything at the end of the render for the query counters (a flush,
   a write-back), before the DM 3 cache flush?

#### Q33 — Who supplies the render-target id to the end-of-tile program? (answered in `dd37220`: `BCAST[0x03D8]`; `rta` passes, E045)

[E045](logRefs/36.29.52.182/E045-rta-fw-1.1.md). With firmware 1.1 and a public Mesa that enables
`gs_rta_support`, the layer loop runs (`Kick RTA render 2 of 6` … `6 of 6`). But every layer
is written to layer 0: a 6-layer colour image shows the layer-5 clear colour in layer 0.
- **Public Mesa:** for an image that is not 3D, the end-of-tile program computes the PBE
  address as `state + rta_element_stride × layer_id` (`pvr_usc.c`, `nir_umad64_32`).
  `layer_id` is the USC special register `RENDER_TGT_ID` (`PCO_SR_RENDER_TGT_ID`).
- **The spec** (`kick-compute-and-3d.md`, "Render-target arrays") adds `layer` to bits
  `27:14` of PBE word 1 only when `(word0_hi & 3) == 2`, which is `TWIDDLE_3D`. A 2D array
  image has `memlayout` 1 (twiddled) or 0 (linear), so that step does nothing for it. In our
  trace `word0_hi` is `0x0200007D` and `max_rts` is 6: no MRT is selected.
1. What gives `RENDER_TGT_ID` a value other than 0 in the end-of-tile program? Is it a
   register the firmware writes per layer (which one, which value: the layer index or
   `valid_render_targets[index]`), or does the hardware take it from the region header?
2. If it is a register, is it written once per layer next to `0x0F20/0x0F24`, or at the
   first layer only?
3. Is the `RENDER_TGT_ID` for a 3D image (`TWIDDLE_3D`) the same value, with the `zslice`
   add as an extra?

#### Q30 — Restart after the second partial render on the same HWRTData (answered in `50055ae` and `partial-render-spm.md`; implemented in E049, `bigpb` passes; item 4, on-demand ZS backing, in E052 and E056)

[E043](logRefs/36.29.52.182/E043-pm-mmu-inval-first-kick-reset-hwr.md), `testGpuFwVulkan bigpb` frame 3 (4 M
triangles). The partial render now runs:
- `FENCE_PR` is passed through the SPM failing-UFO check without being consumed;
- the `FRAG_PR` is kicked with PM context 1 = the geometry's current catalogues and SPs,
  `0x0338 = 1`, `pds_pr_bgnd`, no ZLS.

**The first one works**:
- `PR executed`;
- the restart: `0x0338 = 0`, slot 1 dropped, state 1, context-0 select, `0x0290`,
  `0x0198`, `0x1348`, `0x01B8` + poll, `0x0328`, `0x0CA8`;
- the TA continues until the next OOM.

The **second** partial render on the same HWRTData runs (14 ms). At its restart:
- the `0x01B8` poll times out;
- a BIF0 page fault follows (MMU status `0x1021`, request `0x0011f08001008ff0`).

With the full PM-MMU invalidation in the restart (SLC `0x10`, `BIF_CTRL_INVAL = 4`,
`0x1348`, each polled) instead of `0x1348` alone, **the board hung**.

1. The exact restart sequence after a partial render, with polls and order. In
   particular:
   - what "save the 3D PM context's catalogue bases" writes, and where;
   - is the PM-MMU invalidation in the restart the full three-step one, or `0x1348` only?
2. Before the second partial render's `FRAG_PR`, does PM context 1 take the geometry's
   catalogues again, or does it continue from the first partial render's state?
3. What should `0x01B8` wait for, and what does the reference do when it does not clear?
4. Partial renders of a render pass with a depth attachment: which ZLS values does the
   `FRAG_PR` use (the reference's `ZSBUFFER_BACKING`)? Is it the command's ZLS registers
   with load/store forced, or nothing?

#### Q29b — The second HWRTData of a render-target dataset still fails (answered in `d244503`, fixed in E043)

[E042](logRefs/36.29.52.182/E042-spec-fab1fc9-tpc-oom-init.md). The Q29 answer is implemented:
- the TA-finished sequence: VHEAP store, TPC flush `0x0C50` with its poll, RTC flush;
- the full geometry cache flush;
- RTC programming (`0x0CB0 = 0`, `0x0CE0 = 1/3`, `0x0CB8 = 1`, `0x0D20`);
- `0x0C68` on first kicks only.

None of the new polls times out. Repeated renders on **one** HWRTData work (many per
device in `basic_draw`). Every render on the **second** HWRTData of a dataset fails:
- `testGpuFwVulkan pre-3d` render 2 (`RTD 0xc0138000`): the TA takes 21 local pages and stalls:
  - `0x0D00 = 0x0F`;
  - no `PM_OUT_OF_MEMORY`;
- `testGpuFwVulkan bigpb` frame 1 (`RTD 0xc00bc000`): BIF0 page fault in the TA at once:
  - MMU status `0x8001`;
  - request status `0x00006e0002b3a000`;
- `renderpass1…d32_sfloat.input.clear.dont_care.draw`: the TA of the second HWRTData
  finishes, then the 3D faults on the IPF read at `0x2000` (request
  `0x0010250000002000`).

With `CONTEXT_PB_BASE = 0` and no free-list reload, as the reference does for the second
HWRTData, `pre-3d` render 2 still stalls.

Per HWRTData we write:
- MLIST base `0x02D8`;
- `PM_CAT_BASE_*0` = the HWRTData's `*_cat_base` (0 from the host);
- list SPs 0;
- free lists;
- region headers `0x0C38` (`+0x80` from HWRTData 0, as the reference);
- TPC `0x0C40` (shared);
- VHeap table `0x0248` (shared);
- VDM stream base `0x0408`;
- `te_psg`, `ppp_ctrl` from the command.

1. Is anything per HWRTData written that we do not write: a register, or a firmware write
   to HWRTData / HWRTData-common / region-header memory before the first kick of
   HWRTData 1?
2. Does the reference select which HWRTData of the pair is active (the trace prints
   `HWRTData0State` / `HWRTData1State`)? Where does it get the pair from, and does it
   write the index anywhere (`te_psg`, `0x0D20`, a PM register)?
3. In `pre-3d` on the reference: the trace lines and the register writes from `3D
   finished` of render 1 to `Kick TA` of render 2 (RTD of HWRTData 1).
4. After a lockup and HWR on a render, every later TA on the device stalls, also on
   HWRTData 0. What does recovery reset in the PM/TA besides the `SOFT_RESET` pulse
   (`Zero RTC for FWCtx`, free-list reconstruction, `0x0D20`, …)?

#### Q29 — Why does the second render on a device stall the TA? (answered in `fab1fc9` and `d244503`; fixed in E042/E043, see Q29b; the later "frame 1" failures were a Mesa bug, E047)

[E041](logRefs/36.29.52.182/E041-render-default-and-spm.md), `testGpuFwVulkan pre-3d`. One device draws the same
quad several times, and Mesa alternates the two HWRTData of the render-target dataset.

Render 1 (HWRTData 0) works:
- `Load Freelist` local `SP 0x1f`, global `0x1bf`;
- `TA finished`, the 3D, `PM_3D_MEM_FREE`;
- `Store Freelist` back to `0x1f`/`0x1bf`.

Render 2 (HWRTData 1) loads **exactly the same free-list values**:
- `CONTEXT_PB_BASE = 3`;
- both free lists reloaded;
- list SPs and catalogues from 0;
- `0x0C38`/`0x0C40`/`0x0408` from HWRTData 1 and its command.

The TA then takes 21 local pages and stops:
- `0x0D00 = 0x0F`;
- no `PM_OUT_OF_MEMORY`;
- lockup after 30 s.

From then on **every** geometry kick stalls, also:
- on HWRTData 0 again;
- on another device's first render;
- after the GPU was powered off and on between the renders.

`basic_draw` (one render per device) passes 203/331.

1. What does the reference do at `TA finished` and before the next first geometry kick
   that we do not do? In particular the **TPC flush** (Q19b item 1): register, value, poll,
   and whether it runs at every `TA finished`.
2. Does the reference write anything to memory between two renders: TPC contents,
   region headers, the RTC, `rtc_dev_addr` / `macrotile_array_dev_addr`, HWRTData fields?
3. In `pre-3d` on the reference, the trace lines from `TA finished` of render 1 to
   `Kick TA` of render 2, with the register writes in between (same sampling as the
   Q16m answer).
4. For render 2 the reference may print `CONTEXT_PB_BASE set to 0x0` (shared free lists,
   as for the second HWRTData of a render pass). Is a reload with `0x3` and identical
   values expected to work?

#### Q27 — What does firmware 1.1 change for render-target arrays (`gs_rta_support`)? (answered in `fab1fc9`; implemented in E045, with Q31–Q39)

Mesa MR 40973 enables `gs_rta_support` only for firmware 1.1 or later, and the acceptance
oracle expects `FW version v1.1`. We keep reporting 1.0 until we implement what 1.1
changes. In the same form as the other answers:
1. how the geometry and fragment kicks use `rogue_fwif_hwrtdata.rta_ctl`,
   `rgnhdr_single_rt_size`, `rgnhdr_scratch_offset`, `zls_stride` and `sls_stride`;
2. per-layer region headers and PBE addressing, if the firmware takes part in them;
3. any other firmware-visible difference between the v1.0 and v1.1 open images.

#### Q16n — Input-attachment render: state outside the dumped ranges (resolved by the Q29b answer: `d32_sfloat.input.*` 72/72 in E043)

Our second render now matches `input-attachment-dump.md` in every dumped range
([E040](logRefs/36.29.52.182/E040-input-attachment-dump-diff.md)), and the shared-PB rule
(`CONTEXT_PB_BASE` 3 → 0, no reload) is in place. It still faults on an IPF control read at
`0x2000`.
1. During that second render in the reference: the non-zero registers in `0x0800–0x0BFF`,
   `0x1000–0x14FF` and `0x1800–0x3FFF`, especially BIF/PM (`0x1200–0x12FC`, `0x0200–0x03FC`,
   `0x2000–0x20FC`).
2. Does the reference use the HWRTData's `macrotile_array_dev_addr` or `rtc_dev_addr`
   (geometry or fragment kick)? Our kicks write neither.
3. Is anything written to memory by the firmware between the two renders (region headers,
   HWRTData fields such as the `*_last_cat_base`, `pm_alist_stack_pointer`)?

#### Q16m — Input-attachment renders, `FRAG_PR`, and multi-kick geometry (answered; see E039; the input case was fixed with Q29b, E043)

With the Q16l answer applied ([E038](logRefs/36.29.52.182/E038-zls-mem-free-and-depth.md)):
- `basic_draw` passes 203/331, with no failures (the rest is not supported);
- `PM_3D_MEM_FREE` is seen after every render;
- depth load and store work.

Open:
1. **Renders that read an input attachment** (`renderpass1.suballocation.formats.*.input.*`,
   36 of 81 for `d32_sfloat`). The second subpass's render (colour only, `flags` `0x8000`,
   `isp_ctl` `0x80011000`) faults on a **read at GPU VA `0x2000`**: BIF0 MMU status
   `0xD001`, request `0x00102500_00002000`. During such a render in the original, which
   fragment-kick registers hold values that ours does not write? A full-range sample of
   `0x0600–0x07FC`, `0x0F00–0x0FFC`, `0x1500–0x17FC` and `0x4000–0x40FC` during that
   render would let us diff.
2. **`FRAG_PR`** (cCCB type `0x2ABC80CC`) is queued before every fragment command. We
   retire it without running it. What does the original do with it when no partial render
   is needed? Does it stay unrun, or does it have side effects (UFO updates, HWRTData
   state)?
3. **Multi-kick geometry, OOM, grow and partial renders.** Which registers does the
   firmware write for a geometry kick that is not the first (`First kick:0`) of the same
   HWRTData, and for the OOM paths of `partial-render-spm.md` (pause, free-list update,
   resume, PR)? Register list and order, in the same form as the load commands.

#### Q16l — Remaining render items after the first working draws (answered, see E038)

Since [E037](logRefs/36.29.52.182/E037-pm-list-sp-load-commands.md) the clean firmware renders:
- `simple_draw` 4/4 and `api.smoke` 8/8;
- `basic_draw` 201/331 (2 fail, 128 not supported);
- no faults.

Open points, in priority order:
1. **`PM_3D_MEM_FREE` (`EVENT_STATUS` bit 8) is never seen on our firmware**, although the
   pages do come back (`0x0350` → `0x1F`). Is an enable needed (a register, or a bit in
   `0x03E0`/`0x0388`), or a clear of a previous state? What does the firmware wait on
   before the next load of the same PM context?
2. The **`0x0C68` context-enable poll** (write 1, poll bit 0 = 1) fails on the second and
   later geometry kicks of a process; the TA still runs. Does the original clear `0x0C68`
   (or something else) at geometry completion?
3. **ZLS**: which registers take `isp_zlsctl`, `isp_zload_store_base` and
   `isp_stencil_load_store_base` (and `fb_cdc_zls`), and under which `flags` bits
   (`DEPTHBUFFER`, `STENCILBUFFER`)?
4. **`0x0F28` in the 3D kick** ("render target state"): its source field and value for a
   normal render.
5. `basic_draw.draw.point_list.45` and `basic_draw.misc.flat_b_sat_error` fail on image
   comparison. If the original passes them, which fragment-kick register differs?

#### Q16k — Loading the ALIST/MLIST stack pointers of PM context 1, and freeing the pages after the 3D (answered + E037: commands `0x0288`/`0x0190`)

The geometry finishes, and **the first draw of a run renders correctly** 
([E035](logRefs/36.29.52.182/E035-pm-freelist-load-commands.md),
[E036](logRefs/36.29.52.182/E036-first-3d-render.md)). At the fragment kick we load PM context 1:
- local `0x0218`/`0x0230`/`0x0398`, then the command `0x0200`;
- global `0x2078` bank, then the command `0x20A8`;
- `0x02B0 = 0`, `0x02E0`, `PM_CAT_BASE_*1` = the catalogues the geometry built;
- the geometry's ALIST/MLIST SPs written to `0x0278`/`0x02C8`.

Problems:
- **`0x0280`/`0x02D0` stay 0.** They are not writable.
- After the 3D, the local live SP of context 1 (`0x0350`) **stays `0x10`**, where the
  original climbs back to `0x1F`. The pages are never freed.
- The next draw's geometry then writes at GPU address `0x10` and faults.

1. How are the ALIST/MLIST stack pointers of a PM context loaded (trace RTD 12, `Loading
   stack-pointers for 1 (0:MidTA,1:3D) on context 1, MLIST = …, ALIST = …`)? Which value
   registers, which **load command** register (like `0x0208`/`0x20B0`), and which poll?
   Is the same mechanism used for context 0 at a geometry kick that is not the first?
2. How does the PM free the render's pages after the 3D (Q20)? Is it automatic once
   context 1 holds the right ALIST/MLIST, or does the firmware issue a command (at the
   kick or at `PIXELBE_END_RENDER`)? What does the firmware wait for before it reads the
   free lists back?
3. Is there a **store** command that captures a context's live free-list state (`Store
   Freelist … for PMDM0` at the fragment kick, and at HWRTData cleanup), or does the
   firmware read the live registers directly? If it reads them, which registers hold the
   local live allocated-page counts?
4. Must anything be reset in PM context 0 or 1 between two renders (for example
   `PM_CAT_BASE_*`, `0x03D0`/`0x03D4`, or the HWRTData state) before the next geometry
   load?

#### Q16j — The exact register writes from `Activate MemCtx` to `Load Freelist` (answered: free-list load commands, E035)

With the Q16i answer applied ([E034](logRefs/36.29.52.182/E034-pm-copy-q16i-variants.md)), our register
state at the geometry kick matches every value the spec observed in the original:
- `0xF320` = 0;
- the unit values of the first load (`0x1500`, `0x1780`, `0x1788`, `0x178C`, `0x0FA0`,
  `0x17B8`);
- `CAT_BASE1` and the TA field of `CAT_BASE_INDEX`, written before or after the PM writes;
- `0x20F8`, `0x0240`, `0x03D0`/`0x03D4`;
- local and global free lists, base first;
- `0x02B0`.

The live stack pointers `0x0348`/`0x20C8` still stay 0. Sampling has shown that the missing
step changes no register value. Sampling cannot settle this; it needs the original's
**write sequence**, in the spec's usual form (offset, value or value source, order, polls):
1. Every register write and poll from `PM running primary config` (trace PM 30) to
   `CONTEXT_PB_BASE set to …` (RTD 3) at a first geometry load. Include **writes of a value
   the register already holds**, writes to registers outside the sampled ranges, and any
   read whose result is waited on.
2. In particular, what the "primary config" selection step writes (PM 30 / PM 31), and
   whether the free-list registers are written through a different bank or alias (for
   example a per-config window) rather than at `0x0210`/`0x20B8` directly.
3. If the copy is triggered by a write to a register we already write (a "commit" or
   "load" bit), which register, which bit, and in what order relative to `+0x00`/`+0x08`.

#### Q16i — What action copies the loaded free list into the PM's live stack pointers? (answered in part, E034; resolved with Q16j/Q16k)

With the Q16h answer applied ([E033](logRefs/36.29.52.182/E033-pm-first-load-flags.md)), our PM state
after init equals the original's: the same non-zero list, with `0x20F8` going 0 → 1 at the
load. At the first geometry load we write, in the observed order: `0x20F8 = 1`, `0x0240`,
`0x03D0 = 0x100`, `0x03D4 = 1`, `0x0210`/`0x0224`, `0x20B8`/`0x20C0`/`0x20D0`/`0x20D4`,
`0x02B0 = 3`, `0x0398`/`0x039C`, MLIST, VHeap. Every value lands, but **`0x0348` and
`0x20C8` stay 0**: read by our firmware right after the writes, and still 0 seconds later.
Also tried: `0x0388 = 1`, handshakes before, around and after the writes, a
`PM_PAGE_MANAGEOP` pause, the broadcast bank, clocks ON, 32-bit writes, and the bases
rewritten after the tops.

The Q16h answer says the copy is **a separate step** (5–13 µs after the `+0x08` write in 48
of 136 loads), so it is something that leaves no value change in 6 µs sampling.
1. In the 48 delayed loads, **which register changed in the same sample as the late live
   copy**, or in the sample just before it? Any register at all, inside or outside the PM
   ranges: `0x0D00`, EVENT_STATUS, MTS, `0x0420`, `0x0C68`, BIF/MMU (`0x1200–0x12FC`), SLC.
2. Do `0x03D0`/`0x03D4` change in the **same** sample as the local live copy (`0x0348`) in
   later loads, or always one sample before? Which one comes first decides whether they are
   a command (written by the firmware) or a status (set by the PM after the copy).
3. Is a **PM TLB / MMU invalidation** (`0x1348` "PM TLB", or `MMU_CTRL_INVAL` with the PM
   or all-contexts bit) or an **SLC flush** issued between the free-list writes and the
   live copy? An operation like that would leave no value change.
4. If register sampling cannot catch it, **which firmware trace lines** (group and id, from
   the public trace list) appear between `UFL-TA-Base`/`FL-TA-Base` and `Kick TA` at a
   first load?

#### Q16h — What makes the PM copy `+0x08`/`0x0224` into its live stack pointers? (answered: first-load registers, see E033)

With the Q16g answer applied ([E032](logRefs/36.29.52.182/E032-pm-live-sp-load-variants.md)): `0x0240 =
0x80_0000_0000`, local `0x0210`/`0x0224`, geometry bank `0x20B8`/`0x20C0`/`0x20D0`/`0x20D4`,
`0x02B0 = 3`, MLIST, VHeap. The values land, but **`0x20C8` and `0x0348` stay 0**, read by
the firmware itself right after the writes. Tried without effect: handshakes after the
writes, no handshakes, `PM_PAGE_MANAGEOP` pause around the writes (`0x02A8` acks it), the
broadcast bank, all clocks forced ON, 32-bit writes. With the PM writes **between**
`0x0250 = 1` and `0x0258 = 1`, the `0x0258` poll fails and a read at address 0 faults
(request status `0x0011B000_00000000`: `TAG_SB 4`, `TAG_ID 0x1B`).

1. Before the **first** geometry load after boot, does the original write anything to the
   PM that is not in the per-kick list: in GPU init, at the first kick, or at a freelist
   `FREELISTS_RECONSTRUCTION`/init command? A register sweep of `0x0200–0x03FC` and
   `0x2000–0x20FC` **right after boot, before any job**, compared with ours (we can send
   ours), would show it.
2. Is there a PM register that must be non-zero for the live registers to load, for example
   a PM context select, a "PM enable", the PB size (`0x2090`… total pages), or the
   `0x02F8` counter the answer saw start counting?
3. Is the `0x20C8` change in the same sample as the `0x20C0` change also seen when
   `0x0250`/`0x0258` are skipped? What is the requester with `TAG_SB 4` / `TAG_ID 0x1B`
   (which unit reads at the base address)?

### A. Geometry (TA) kick (2026-11-09; all answered, see each heading)

The questions from here down were written on 2026-11-09, when nothing could be drawn yet.
Compute, transfers, power, HWR and statistics worked then; the geometry and fragment kicks,
the parameter-buffer handling and preemption were missing. All of them were answered
afterwards, partly by `docsClean` and partly by experiments (E027–E043).

#### Q16g — How does the firmware load the free lists into the PM's live state? (resolved: free-list load commands, E035/E037)

After the Q16f answer ([E031](logRefs/36.29.52.182/E031-pm-live-stack-pointers.md)):
- The live global stack pointer `0x2088` and the live counter `0x2098` **read 0 although
  we write them**. `0x2088` is also not writable in our E008 probe.
- `PM_CAT_BASE_{VCE,TE,ALIST}0` **stay 0** for the whole job. There is no MMU fault in
  any bank.
- So the PM has taken no page at all: its live stack pointers are 0, and the free lists
  look empty to it.

Written before the PM handshakes:
- local: `0x0210` base, `0x0224` loaded top, `0x0398`/`0x039C` counts;
- global bank: `0x2078` base, `0x2090`/`0x2094` counts;
- `0x02B0 = 3`, VHeap `0x0248`, MLIST `0x02D8`;
- then `0x0250 = 1` / poll bit 0 = 1, `0x0258 = 1` / poll bit 0 = 0.

Both polls succeed.

1. What copies the loaded values into the live stack pointers: the `0x0250`/`0x0258`
   handshakes, or another register?
   - What is `0x2080` (`+0x08` of the bank: `0x20`, `0x108`, `0x109`)? Is it the source of
     the live SP, a page count, or a command?
   - Is there an equivalent for the local free list?
2. Does the PM read anything from **memory** at load time? For example the free list's
   page stack at the base address, or a header the host prepares that our firmware should
   update first.
3. Right after a geometry load in the original, before the TA trigger, what do `0x2088`
   and the (unidentified) live local stack pointer read? If they are already the stack top
   by then, which register write made them so?

#### Q16f — PM page catalogues on a first kick (resolved: catalogue bases and the first-kick PM reset, E037/E043)

With every PM register the spec identified now programmed as observed
([E030](logRefs/36.29.52.182/E030-ta-global-freelist-pb-base.md)): the local FL (`0x0210`, `0x0224`,
`0x0398/0x039C`), the global FL bank (`0x2078`, `0x2090/0x2094/0x20A0`), `CONTEXT_PB_BASE`
`0x02B0 = 3`, MLIST `0x02D8`, VHeap, the TA state `0x0CB0` and the constants. Geometry still
waits forever for its first page. `0x0D00` reads `0x0F` (units 0–3 idle, 4–5 busy), the
inverse of the original's `0x30–0x35` while running.

The answer to Q16b says `PM_CAT_BASE_{VCE,TE,ALIST}0` receive **new valid entries (bit 0
set) at every geometry kick**, while the host leaves the HWRTData catalogue bases at 0. We do
not write guessed values there: they are physical addresses used without the MMU.
1. **Who writes `PM_CAT_BASE_*0` before or at a first kick, and with what?** Does the
   firmware take pages from a free list (which one, and how is the stack popped), or does
   the PM do it after an enable? Which enable or register makes it do so?
2. Are the `PM_CAT_BASE_*0` values related to the HWRTData (`pm_mlist_dev_addr`,
   `vheap_table_dev_addr`, `macrotile_array_dev_addr`) or to the free lists? A few
   example values with the matching free-list base and stack top from one run would let
   us check the relation without the code.
3. Which register holds the global free list's **stack pointer** (`SP = …` in the trace)?
   We use `0x2080` (22-bit, the bank-1 pair is `0x20C0`) as a guess.
4. What do bits 4 and 5 of `0x0D00` report, given that ours are busy (0) while the
   original's are idle (1) during geometry?

#### Q16e — The PM still allocates nothing (resolved: the PM allocates since E037)

With the Q16b/Q16c answers applied ([E029](logRefs/36.29.52.182/E029-ta-pm-registers-from-answers.md)),
the geometry runs (`PERF_TA_CYCLE` counts; `0x0420` counts the kick; `0x0D00` goes
`0x3F` → `0x0F`). It still stops after the first 64 bytes of the control stream: local
stack top stays `0x1F`, ALIST/MLIST stay 0. Programmed for PM context 0:
- `0x0210` local base, `0x0224` stack top, `0x0398`/`0x039C` counts;
- `0x0248` VHeap, `0x02D8` MLIST base;
- `PM_CAT_BASE_*0` = 0 (first kick), handshakes `0x0250`/`0x0258`;
- `0x0CB0` TA state base, constants of Q16c.

Questions:
1. **Global free list:** which registers hold its base, stack top, total and counts for
   PM context 0? The 0x2000 block (`0x2078` + `0x2090/0x2094`) was tried with no effect.
   The answer said they are outside `0x0200–0x043F`. Could the dirty team sample
   `0x0440–0x0800` and `0x2000–0x2200` the same way?
2. **PM start:** must the firmware write `PM_PAGE_MANAGEOP` (`0x02A0`) or another register
   to start or unpause allocation for a first kick? (It reads 0 during our stalled job.)
3. **What does `0x0D00 = 0x0F` mean** (bits 4 and 5 clear while the TA runs)? Which units
   are those?
4. Is anything else written between the PM handshakes and the VDM trigger that the
   register sampling cannot show, for example a write that self-clears? A write-ordered
   list for one first kick would settle this, even without field names.

#### Q16b — PM free-list registers (answered in part; resolved with Q16e–Q16k)

With the TA kick of [E028](logRefs/36.29.52.182/E028-ta-kick-bringup.md), geometry starts: the TA
cycle counter runs and the VDM fetches its first 64 bytes. The PM then hands out no page:
the stack top stays `0x1F`, and ALIST/MLIST stay 0. Programmed so far for PM context 0:
- `0x0248` = VHeap;
- `0x0210` = local free list address;
- `0x0220` = `current_pages` (low 22 bits) | stack top (`0x0224`);
- `PM_CAT_BASE_{VCE,TE,ALIST}0` = HWRTData cat bases (0 on a first kick);
- `0x0278`/`0x02C8` = ALIST/MLIST SP;
- `0x02D8` = `pm_mlist_dev_addr` (guess);
- handshakes `0x0250`/`0x0258`.

Questions:
- Which registers receive each value the public "Load Freelist" trace prints, for the
  local and the global free list and for each PM context: TotalPMPages, FL-addr, stacktop,
  Alloc Page Count, Alloc MMU Page Count? The E008 masks show 22-bit fields at
  `0x0220` (low/high), `0x02B8` and `0x02C8`, 33-bit fields at `0x0268`/`0x0278`, a 16-bit
  field at `0x0298`, and 40/44-bit addresses at `0x0218`, `0x0230`, `0x0240`, `0x02D8` and
  `0x02E0`.
- Is the low field of `0x0220` the total page count?
- Which register is `PM_MLIST0_BASE`, and is `pm_mlist_dev_addr` loaded on a first kick?
- On a first kick the host leaves the HWRTData's `vce/te/alist_cat_base` at 0. Does the
  firmware write anything to `PM_CAT_BASE_*0`, or does the PM fill them itself?
- Is any other PM enable needed: `PM_PARTIAL_RENDER_ENABLE`, a PM "context select" or
  "start", the macrotile array (`PM_MTILE_ARRAY`)?

#### Q16c — geometry registers still unmatched (resolved: geometry kick complete, E028–E042)

After a working geometry job the spec saw `0x0C30/0x0C34 = 2/3`, `0x0C48 = 8`,
`0x0C70 = 3`, `0x0C90` (64-bit) = `0x3089705F`, `0x0CA0 = 0x10`, `0x0CE0 = 1` and
`0x0D00 = 0x3F`. Which of these are written by the firmware, and with what (constants,
command fields, `hwrtdata_common` fields)? E027 matched the others by value (`0x0C98`,
`0x0C18`, `0x0C08`, `0x0C10`, `0x0C20`, `0x0C78`, `0x0C80`, `0x0418`). Please confirm those.

#### Q16d — context-state registers (resolved: VDM context-state base, E028)

[E028](logRefs/36.29.52.182/E028-ta-kick-bringup.md) found by experiment that the hardware reads
`[0x0CB0] + 0x200` when the geometry context is enabled, and that
`0x0CB0 = geom_reg_ta_context_state_base_addr` removes the fault. Please confirm, and give:
- the register for `geom_reg_vdm_context_state_base_addr` (`0x0428` is a candidate);
- the meaning of `0x0CE0`, `0x0CB8`, `0x0C48` and `0x0D20` for a new kick.

#### Q15 — What is a "register set"? (answered, see the Answered table)

`kick-geometry-ta.md` writes `CR[set+0xC00…0xC98]`, `CR[set+0xCB0…0xCE0]`,
`CR[set+0x4098]` and the run register `CR[set+0x400]`, and says the set's displacement is
part of the offset. The trace says "Setup register set=1 DM=…", which matches the BIF slot
the firmware picks.
- Is the register set the BIF catalogue slot (1–7) chosen by the memory-context
  activation, or a separate index?
- How is `set` turned into an address: base offset and stride per set? For set 1, what is
  the absolute offset of `set+0x400` and of `set+0xC00`?
- Do compute and transfer use register sets too? (Today they only use `CAT_BASE_INDEX`
  and that works.)

#### Q16 — Loading the HWRTData into the PM, geometry phase (answered in `kick-geometry-ta.md` phase B and Q16b–Q16m; implemented E033–E043)

Phase B says "the command's HWRTData is loaded into the PM, for the geometry buffer and
for the list (MLIST)", then gives only the handshakes `CR[0x250]`/`CR[0x258]`. The sequence
itself is needed:
- **Which registers** receive which fields of `rogue_fwif_hwrtdata`?
  - `pm_mlist_dev_addr`, `pm_mlist_stack_pointer`, `pm_alist_stack_pointer`;
  - `vce_cat_base[4]`, `te_cat_base[4]`, `alist_cat_base` and their `*_last_cat_base`.
    The public `ROGUE_CR_BIF_PM_CAT_BASE_VCE0/TE0/ALIST0/VCE1/TE1/ALIST1` are at
    `0x1248–0x1280`: which of the two banks, and how do the 4 entries map?
  - `vheap_table_dev_addr`, `tail_ptrs_dev_addr`, `macrotile_array_dev_addr`,
    `rgn_header_dev_addr`, `rtc_dev_addr`.
- **Free lists:** from `freelists_fw_addr[]` (local and global), which `rogue_fwif_freelist`
  fields (`freelist_dev_addr`, `current_dev_addr`, `current_stack_top`, `current_pages`,
  `ready_pages`, `pm_global_pb`) go to which PM registers?
- **First kick vs later kicks** of the same render (`ROGUE_GEOM_FLAGS_FIRSTKICK`,
  state `KICK_GEOM_FIRST`/`KICK_GEOM`): what is loaded only on the first kick, and what is
  reloaded from the HWRTData on later kicks?
- **Order:** where do these writes go relative to the `0x250`/`0x258` handshakes?

#### Q17 — Register-set values that come from state, not from the command (answered in `kick-geometry-ta.md`; implemented E027/E028)

The phase-C table names their sources only as "state":
- `CR[set+0xC28]`, "context RTData address in the PM": which value exactly (an address
  from the HWRTData, an index)?
- `CR[set+0xC38]`/`CR[set+0xC40]`: what is written before the poll, and which value is
  awaited?
- `CR[set+0xC88…0xC98]`: the spec says the split of `vdm_ctrl_stream_base` and the control
  field can be finished "from public field widths". Please give the exact words written to
  `+0xC88`, `+0xC90`, `+0xC98` for a first kick, and which command flag selects
  `tpu_border_colour_table` versus `vdm_draw_indirect0` in `+0xC80`.
- `CR[set+0x4098]` (byte): which command field?
- `rogue_fwif_geom_regs.ppp_ctrl`: the spec says it is consumed by the PM/HWRTData load
  path. Which register receives it?
- **`rogue_fwif_hwrtdata_common`** (`screen_pixel_max`, `multi_sample_ctl`, `tpc_stride`,
  `tpc_size`, `te_screen`, `mtile_stride`, `teaa`, `te_mtile1/2`, `isp_merge_*`,
  `rgn_header_size`, `isp_mtile_size`): which of these does the firmware write, to which
  registers, and in the TA kick, the 3D kick, or both?

#### Q18 — TA state buffer and context registers for a new (non-resumed) kick (answered in `kick-geometry-ta.md`; implemented E028)

Phase D lists `CR[set+0xCE0]`, `CR[set+0xCB0]` (poll), `CR[set+0xCB8] = 1`,
`CR[set+0xC48]` and `CR[0xD20]` = state buffer address, without values.
- What is written to each for a **new** kick, and from which fields?
  `rogue_fwif_geom_registers_caswitch` (`geom_reg_vdm_context_state_base_addr`,
  `…_resume_addr`, `geom_reg_ta_context_state_base_addr`) and
  `rogue_fwif_geom_ctx_state_per_geom` (`geom_reg_vdm_call_stack_pointer(_init)`) look
  related.
- What does the `CR[set+0xCB0]` poll wait for?
- Is `CR[0x40A8] = 1` (primary core) needed on a single-core GPU?
- Which value is written to `BCAST[0x0408]`/`0x040C` and `CR[0x418]` (the free-list/ALIST
  broadcast of phase E)?

#### Q19 — TA completion (answered, Q19b in the Answered table; implemented E041/E042)

- Events: completion is `TA_FINISHED` (bit 5, routed by `MTS_DM2`). Must the firmware also
  handle `TA_TERMINATE` (bit 6), and when does it occur?
- **Write-back:** after the TA, which PM registers are read back into the HWRTData
  (`pm_alist_stack_pointer`, `pm_mlist_stack_pointer`, …) and into each
  `rogue_fwif_freelist` (`current_stack_top`, `current_dev_addr`, `allocated_page_count`)?
  How does `state` move (`GEOM_FINISHED`; first/last kick)?
- **Cache flush:** the completion-flush table gives the geometry variant only partly
  (`0x0688 = 1`, `0x0668 = 5`, SLC `DM_TA`). Please give the full ordered geometry
  sequence, as for fragment and compute: steps 1–9, the `0x1608`/`0x1720` values, and the
  MCU fence. Where does the "TPC flush" fit?
- Is a PM "unload" or pause needed before the next TA of another HWRTData?

### B. Fragment (3D) kick (2026-11-09; all answered)

#### Q20 — Loading the HWRTData into the PM, fragment phase, and PM deallocation (answered in `kick-compute-and-3d.md` and Q16k; implemented E037/E038, PM sync E049)

Phase A says "Load the HWRTData into the PM (fragment phase)", and "pause the PM
deallocation" for a partial render.
- Which registers and fields does the fragment-phase load write (MLIST, region headers,
  macrotile array, free lists for deallocation)?
- How is "pause the PM deallocation" done?
- **After the 3D:** how are the PB pages returned to the free list? Is it automatic
  (event `PM_3D_MEM_FREE`, bit 8), or does the firmware drive it? Which `rogue_fwif_freelist`
  fields does the firmware update, and how does `state` move (`FRAG_FINISHED`)?

#### Q21 — Sources of the 3D registers (answered in `kick-compute-and-3d.md`; implemented E038–E040)

- **"Render target state":** where do `BCAST[0x3E40]`, `BCAST[0x0F18]`, `BCAST[0x0F28]`,
  the ZS pair `BCAST[0x0FA8/0x0FAC]`, and the 64-bit `BCAST[0x0F20/0x0F24]` of phase B come
  from? Fields of `rogue_fwif_hwrtdata(_common)` (for example `rgn_header_dev_addr` or
  `macrotile_array_dev_addr` for `0x0F20`), or something else?
- `BCAST[0x40A0]` (byte) = `cmd+0x7C`. That is `rogue_fwif_frag_regs.view_idx` (regs + 68).
  Correct?
- The remaining `rogue_fwif_frag_regs` fields the table does not place: `isp_bgobjdepth`,
  `isp_bgobjvals`, `isp_aa`, `isp_ctl`, `tpu`, `pixel_phantom`, `isp_scissor_base`,
  `isp_dbias_base`, `isp_oclqry_base`, `isp_zlsctl`, `isp_zload_store_base`,
  `isp_stencil_load_store_base`, `tpu_border_colour_table`, `pds_bgnd[3]`, `pds_pr_bgnd[3]`,
  `isp_dummy_stencil/depth_store_base`, `rgnhdr_single_rt_size`, `rgnhdr_scratch_offset`.
  Which register receives each, and is any of them conditional?
  - The phase-C `cmd+0x98…+0xA4` → `0x0FB0…0x0FBC` looks like `isp_zlsctl` and
    `isp_zload_store_base`. Please confirm.
- `rogue_fwif_cmd_frag.flags` (`DEPTHBUFFER`, `STENCILBUFFER`, `GET_VIS_RESULTS`,
  `SCRATCHBUFFER`, `PREVENT_CDM_OVERLAP`…), `zls_stride`, `sls_stride`: what does each
  change in the kick?
- Phase F says a normal 3D kick writes `CR[0x0298] = 0` and `CR[0x01C8] = 0`. Where in
  the sequence?

#### Q22 — Combined geometry + fragment kick and interlocks (answered, see the Answered table)

- For KCCB `COMBINED_GEOM_FRAG_KICK` (117), and for separate kicks on one render context:
  must the fragment wait for the TA of the same HWRTData to finish (state
  `GEOM_FINISHED`)? Is that wait done through the cCCB fences, or by the firmware itself?
- With DM overlap enabled (`INICFG_DISABLE_DM_OVERLAP` clear on this GPU), which DMs may
  run at the same time (TA + 3D of different renders, 3D + compute)? What does
  `ROGUE_FRAG_FLAGS_PREVENT_CDM_OVERLAP` enforce?

### C. Parameter buffer exhaustion (SPM) (2026-11-09; answered)

#### Q23 — Out-of-memory, free-list grow, partial render, ZS backing (answered in `partial-render-spm.md`, Q28, Q30; implemented E037–E049, on-demand ZS backing in E052 and E056)

`partial-render-spm.md` gives the protocol but no registers:
- **Detecting OOM:** `PM_OUT_OF_MEMORY` (bit 7, `MTS_DM2`). How does the firmware tell
  which free list (local or global) ran out, and read how many pages were used?
- **Using the ready pages:** which PM registers are changed to hand `ready_pages` to the
  TA, and how is the TA resumed (a register write, or a new kick)?
- **Grow:** after KCCB `FREELIST_GROW_UPDATE` (`delta_pages`, `new_pages`, `ready_pages`),
  which PM registers change before resuming?
- **Partial render** (`FRAG_PR`): how does it differ from a normal 3D kick (`pds_pr_bgnd`,
  `pr_buffer_fw_addr[]`, no ZS load/store)? How is the TA restarted afterwards, and which
  HWRTData fields are updated (`HWRTDATA_PARTIAL_RENDERED`, state `PARTIALRENDERFINISHED`)?
- **ZS backing:** when does the firmware send `ZSBUFFER_BACKING`, and what does it do on
  `ZSBUFFER_BACKING_UPDATE`?
- **Free-list reconstruction after HWR:** what does the firmware compute from
  `freelist_hwr_snapshot[]` and send in `FREELISTS_RECONSTRUCTION`, and what does it do
  on the reply?

### D. Preemption (2026-11-09; answered and implemented)

#### Q24 — Context store and resume (CDM, TA, 3D) (answered in `scheduler.md` and `kick-compute-and-3d.md`; implemented: fragments in E056 and E057, compute in E092, geometry in E058 and E095)

- **When** does the firmware decide to store a running context (priority of a newly
  ready context, deadline, host request)?
- **Store sequence per DM:**
  - 3D: `BCAST[0x1000] = 1` while `(ISP_RENDER & 3) != 3`;
  - CDM: through `CDM_CONTEXT_STORE_STATUS` `0x04A0` and the `cdm_terminate_pds`
    programs?
  - TA: through the VDM store tasks in `geom_registers_caswitch`?

  Which event or poll says the store is complete? Where is the state saved
  (`context_state_addr`, buffer A/B with `ROGUE_FWIF_CTX_USING_BUFFER_A/B`)?
- **Resume sequence per DM:** for 3D the spec gives `CR[0x1020]`, `ISP_RENDER |= 0x10`,
  then `CR[0x0298]`/`CR[0x01C8]`. Please give the CDM and TA equivalents and how
  `fw_com_ctx_flags` (`NEED_RESUME`) is maintained.

## Answered

| Q | Answer | Where |
|---|---|---|
| Q29 / Q29b second HWRTData | PM-MMU invalidation (SLC `0x10`, `BIF_CTRL_INVAL = 4`, `0x1348`) at every first kick, HWRTData switch and 3D finished; first-kick `0x0258` + PM reset pulses `0x0290`/`0x0198`; full HWR teardown. **Implemented: `pre-3d`, `pre-ta` pass.** | `docsClean/kick-geometry-ta.md`, `hardware-recovery.md`; [E043](logRefs/36.29.52.182/E043-pm-mmu-inval-first-kick-reset-hwr.md) |
| Q19b TPC flush, geometry flush, cache zeroing | TA finished: `0x0260` VHEAP store, `0x0C50 = 0x40000000` + poll, RTC flush `0x0CB8 = 2`; full DM 2 flush column; zeroing via CPU + `0x0258`/`0x0250`. **Implemented**, CPU zeroing included ([E053](logRefs/36.29.52.182/E053-hwr-cache-zeroing.md)). | `docsClean/kick-geometry-ta.md`; [E042](logRefs/36.29.52.182/E042-spec-fab1fc9-tpc-oom-init.md) |
| Q25 NPOT copies | GPU-init step 9 TPU/PBE/ISP defaults (`0x17B8` mode, `0x1780`, …). **Implemented: `copy_and_blit` 23/23.** | `docsClean/boot-gpu-init.md`; [E042](logRefs/36.29.52.182/E042-spec-fab1fc9-tpc-oom-init.md) |
| Q28 OOM resume | `0x0328 = 1` after the paused update; stop with `0x0320`/`0x0CF0`, resume with `0x0328` + `0x0CF8`; PR restart sequence; always the global list. **Implemented: `bigpb` frame 0 completes.** | `docsClean/partial-render-spm.md`; [E042](logRefs/36.29.52.182/E042-spec-fab1fc9-tpc-oom-init.md) |
| Q1 MTS init / event routing | `MTS_DMn_INTERRUPT_ENABLE` (DM0 `0x89200`, DM2 `0xA0`, DM3 `0x08`, DM4 `0x04`), `EVENT_ENABLE = 0`, `INTCTX = 0xFFFF`, `BGCTX = 1`. **Implemented**, but see Q9. | `docsClean/boot-gpu-init.md` B/C; [E011](logRefs/36.29.52.182/E011-event-enable-0x0128.md) |
| Q2 device info | values of the open image (SLC 16 KiB, 6 ERNs, `LAYOUT_MARS`, `XE_MEMORY_HIERARCHY`, …). **Implemented** in `tools/mkfw.py`. | `docsClean/memory-model.md`; [E001](logRefs/36.29.52.182/E001-sys-bus-secure-reset.md) |
| Q3 remap order | low word, high word, read back the high word. **Implemented.** | `docsClean/memory-model.md` |
| Q4 geometry register set | `rogue_fwif_geom_regs` field → `CR[set+0xC..]` mapping. **Implemented.** | `docsClean/kick-geometry-ta.md`; [E028](logRefs/36.29.52.182/E028-ta-kick-bringup.md) |
| Q5 3D start | RMW `ISP_RENDER \| 0x10`, readiness `(ISP_RENDER & 3) == 3`. Tried for TQ, see Q8. | `docsClean/kick-compute-and-3d.md` |
| Q6 dust power | firmware-controlled: `0x0050` mask, `0x0038` request plus `POWER_COMPLETE` poll. **Implemented** at boot; per job only with `POW_RASCALDUST`, which mainline does not set. | `docsClean/boot-gpu-init.md` D |
| Q8 TQ_3D start | second launch write `BCAST[0x0F00] = 1`, mandatory BIF gate, `0x06B0` not written, completion on `PIXELBE_END_RENDER`. **Implemented: the pipe starts.** Output is still wrong, see Q12. | `docsClean/kick-compute-and-3d.md`; [E017](logRefs/36.29.52.182/E017-tq3d-launch-fault-at-zero.md) |
| Q9 IRQ task | section-B routing is enough; end with `0x0B08 = 2` and a read-back; no "which DM" register. **Confirmed**: HW2 fires on every completion; E016 was a race. | `docsClean/boot-gpu-init.md` B′; [E018](logRefs/36.29.52.182/E018-irq-task-delivery.md) |
| Q10 zero workgroups | no special case: one kick per command. **Confirmed**: `empty_workgroup_x/y/z` pass once no stuck job is left. | `docsClean/kick-compute-and-3d.md`; [E019](logRefs/36.29.52.182/E019-hwr-and-compute-basic-67.md) |
| Q12 TQ address 0 | PBE two banks, `0x0FD8`, conditional `0x0F20`. **Implemented**, but the fault remains: see Q13. | `docsClean/kick-compute-and-3d.md`; [E020](logRefs/36.29.52.182/E020-tq3d-pbe-two-banks.md) |
| Q13 TQ destination | the destination is in the end-of-tile program data; complete table with conditions. **Implemented**: no more address-0 fault, TQs complete. See Q14. | `docsClean/kick-compute-and-3d.md`; [E022](logRefs/36.29.52.182/E022-tq3d-completes-first-tile-lost.md) |
| Q14 first tile lost | launch = `ISP_RENDER = isp_render` then `0x0F00`, with `\|= 0x10` only on resume; per-DM cache flush before retiring. **Implemented: no failures in five groups.** | `docsClean/kick-compute-and-3d.md`; [E023](logRefs/36.29.52.182/E023-tq-launch-order-and-dm-flush.md) |
| Q15 register set | no per-set addressing: fixed offsets in the geometry core's bank. Trace "register set N" = `CAT_BASE{N+1}`. **Used in E028.** | `docsClean/kick-geometry-ta.md` |
| Q22 geometry → fragment | a `FENCE_PR` in the fragment cCCB on the geometry timeline UFO, both started by `COMBINED_GEOM_FRAG_KICK`. The extra HWRTData-state hold is still `TO CONFIRM`. | `docsClean/client-ccb.md` |
| Q25 transfer fields | the Q13 table is the whole kick; the remaining failures are host-side | `docsClean/kick-compute-and-3d.md` |
| Q26 KCCB no-ops | the mainline host never sends them; consuming them with `CMD_EXECUTED` is enough | `docsClean/kernel-ccb.md` |
| Q11 HWR reset | SLC idle → partial renders off → SOFT_RESET pulse `0x13FFFC1D/0xFFEFFE00` → units re-init and BIF rebuild → discard → resume. **Implemented and working** (~0.28 ms). | `docsClean/hardware-recovery.md`; [E019](logRefs/36.29.52.182/E019-hwr-and-compute-basic-67.md) |
| Q7 GPU units init, exec bases | PDS `0x0610` (found by experiment, [E009](logRefs/36.29.52.182/E009-pds-exec-base-0x0610.md)), USC `0x4008/0x4010/0x4028`; the full section-A sequence. `0x0FC8` (E012) is an ISP register. **Implemented: compute works.** | `docsClean/boot-gpu-init.md` A; [E013](logRefs/36.29.52.182/E013-gpu-units-init-compute-pass.md) |
