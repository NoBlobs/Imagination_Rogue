<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Mesa patches for the PowerVR `pvr` Vulkan driver

Fixes to Mesa's `pvr` driver found while running the testGpuFwVulkan battery with this firmware
(E048 in [`docs/logRefs/36.29.52.182/`](../../docs/logRefs/36.29.52.182/E048-mesa-kernel-fixes.md)).
They are kept here as patches, not as local changes in a Mesa tree. Like Mesa, they are under the
MIT license.

## Apply

Use a clean Mesa checkout at `58359c2840f33668cfa6b007a87f7e31a9552930`.
The [migration record](plan.md) maps the original 134 patches to their new
locations. Group numbers set application order. Series numbers restart at
01 within each group. Empty checkpoints reserve space for later work.

```sh
./apply-patches.py --dry-run
./apply-patches.py --tree ./mesa --branch pvr-phase-b
./apply-patches.py --tree ./mesa --branch pvr-baseline --until 02
./apply-patches.py --dry-run --until 06
./apply-patches.py --dry-run --until 10
./apply-patches.py --dry-run --exp all
```

The default includes groups 01–14. Use `--until NN` for any complete prefix.
Group 15 is opt-in after the full series with `--exp EXP-name` (repeatable)
or `--exp all`. Use a fresh branch for the first run after migration.
Rebased patches can have new patch IDs even when the final tree matches.
The default branch remains `pvr-bxe-2-32`.

## Physical device API version

The standard patches report Vulkan 1.2 at group 02 and 1.3 at groups
06 and 10 for BXE-2-32 and BXM-4-64. Group 14 upgrades to 1.4 when the DRM
winsys reports timestamp support. Otherwise it retains 1.3. Other BVNCs
retain the upstream default. The Mesa version override takes precedence.

These checkpoints affect `VkPhysicalDeviceProperties.apiVersion`. The loader
and instance version can differ. For the two target BVNCs, the driver keeps
its non-conformance warning and returns `0.0.0.0` for `conformanceVersion`
pending formal validation. See [Phase B](plan.md#phase-b-version-reporting).

## OpenGL and OpenGL ES

Group 14 also selects Zink in Mesa's DRI loader when it identifies a PowerVR
render device and Mesa was built with Zink. Builds that ship both components
include `zink` in `-Dgallium-drivers` and `imagination` in `-Dvulkan-drivers`,
with EGL and the desired OpenGL APIs enabled. Install the Vulkan driver and its
manifest in the normal loader search path so Zink can find it.

After loading the kernel module manually, start a new application or EGL test.
OpenGL and OpenGL ES contexts report the versions supported by Zink on the
Vulkan device. No driver-selection override is required on the PowerVR path.

| Group | Series | Patch files | Cumulative |
|---|---:|---:|---:|
| [`01-patches-bugs-fix`](01-patches-bugs-fix/) | 25 | 29 | 29 |
| [`02-patches-platform`](02-patches-platform/) | 3 | 3 | 32 |
| [`03-patches-new-features`](03-patches-new-features/) | 40 | 48 | 80 |
| [`04-patches-new-features-emulate`](04-patches-new-features-emulate/) | 9 | 11 | 91 |
| [`05-patches-performance`](05-patches-performance/) | 24 | 36 | 127 |
| [`06-patches-platform`](06-patches-platform/) | 1 | 1 | 128 |
| [`07-patches-new-features-UAPI1.2`](07-patches-new-features-UAPI1.2/) | 2 | 2 | 130 |
| [`08-patches-new-features-emulate-UAPI1.2`](08-patches-new-features-emulate-UAPI1.2/) | 0 | 0 | 130 |
| [`09-patches-performance-UAPI1.2`](09-patches-performance-UAPI1.2/) | 2 | 3 | 133 |
| [`10-patches-platform-UAPI1.2`](10-patches-platform-UAPI1.2/) | 0 | 0 | 133 |
| [`11-patches-new-features-UAPI1.3-FWIF1.2`](11-patches-new-features-UAPI1.3-FWIF1.2/) | 1 | 2 | 135 |
| [`12-patches-new-features-emulate-UAPI1.3-FWIF1.2`](12-patches-new-features-emulate-UAPI1.3-FWIF1.2/) | 0 | 0 | 135 |
| [`13-patches-performance-UAPI1.3-FWIF1.2`](13-patches-performance-UAPI1.3-FWIF1.2/) | 0 | 0 | 135 |
| [`14-patches-platform-UAPI1.3-FWIF1.2`](14-patches-platform-UAPI1.3-FWIF1.2/) | 2 | 2 | 137 |

The following catalog records earlier testing. Its folder numbers and
experimental switches refer to the series at the time of those tests.
Use the [Phase A inventory](plan.md#patch-inventory) for the current order.

## Historical patch notes

**Base:** Mesa `main` at `f725b21c8d5` ("iris: fix autostrip_state initialization and setting",
2026-12-23). Apply them in folder order. Earlier bases were `d6ad437c38f` (2026-12-01) and, before
it, `ad9b5de2dbe7`. No patch needed a code change for this base; 02 was exported again only to
refresh its context lines (its old context, from `ad9b5de2dbe7`, applied only as a 3-way merge, so
`apply-patches.py` took the result for unsaved work and refused a second run). Patch 03 fixes code
that main introduced after `ad9b5de2dbe7`.

They need a kernel that reports the firmware version (powervr UAPI 1.1.0,
`DRM_PVR_DEV_QUERY_FW_INFO_GET`, in `patches/linux-patches/00-patches-community-pvr`): without it Mesa assumes
firmware 1.0 and turns `gs_rta_support` off.

The patches are in groups `patches-*`, one `NN-*` folder per patch series:

| Folder | Patch | Fixes |
|---|---|---|
| `patches-bug-fix/01-subpass-external-deps` | `pvr: Apply render pass dependencies on VK_SUBPASS_EXTERNAL` | A copy after a render pass raced the render: the driver dropped the pass's dependencies on outside work. Fixes the testGpuFwVulkan `second-*` tests. |
| `patches-bug-fix/02-layered-load-clears` | `pvr: Defer layered clears when a render loads a layered attachment` | A render-target-array render that loads a layered colour attachment loaded layer 0 into every layer (the background object does not get the layer index). Fixes testGpuFwVulkan `rta` step 3. |
| `patches-bug-fix/03-rta-clear-vertex-program` | `pvr: Fix layered clears after the pdsc vertex program conversion` | Regression of main `cb57b7ac78f` ("pvr: convert vertex programs to pdsc"): layered `vkCmdClearAttachments` used the vertex shader without a render-target index and lost `baseArrayLayer`, so every layered clear landed on layer 0. Fixes testGpuFwVulkan `rta` step 1 and the layer-0 wipe in `bigpb-layers`. |
| `patches-bug-fix/04-fine-derivatives` | `pco: Use the fine operations in the short encodings of the derivatives` | `dFdxFine()` and `dFdyFine()` gave the coarse derivative, the same for the whole quad, unless their source was negated or an absolute value. Fixes the quad operations of `30-fragment-subgroups`. |
| `patches-bug-fix/05-masked-attachments` | `pco: Keep the attachments that an opaque shader doesn't write` | With early fragment tests and write masks of zero for all of the attachments, the pixels lost what they had. Fixes `perf-test masked`. |
| `patches-bug-fix/06-linear-image-size` | `pco: Fix the size and the levels of images with a stride` | `textureSize()` gave half of the size of a linear image, because the state of these images has the number of levels where the other ones have the base level. Fixes `dEQP-VK.image.host_image_copy.dispatch_*.linear.*`. |
| `patches-bug-fix/07-spilled-registers` | `pco: Give each spilled value its own register around an instruction` | A shader with more values than registers got wrong ones when an instruction uses two that are in memory. Found with `SEED=4 perf-test link`, see [E083](../../docs/logRefs/36.29.52.182/E083-spilled-registers.md). |
| `patches-bug-fix/08-multisample-registers` | `pco: Limit the temps of fragment shaders by the number of samples` | A fragment shader with more than 96 registers and 4 samples (192 and 2) hung the GPU, because a task takes the registers of all of the samples at once. Now the rest goes to memory. The limit was measured on the BXE-2-32; the BXM-4-64 uses the same one until it is measured (Q53). See [E083](../../docs/logRefs/36.29.52.182/E083-spilled-registers.md). |
| `patches-bug-fix/09-synchronization2-stages` | `pvr: Handle the vertex stages of VK_KHR_synchronization2` | Semaphores and barriers whose only stages are `INDEX_INPUT`, `VERTEX_ATTRIBUTE_INPUT` or `PRE_RASTERIZATION_SHADERS` waited for nothing. Fixes `dEQP-VK.synchronization2.cross_instance.*_read_vertex_input.*`. |
| `patches-bug-fix/10-spilled-vectors` | `pco: Spill the components of vectors` | The compiler aborted when there were more vectors than registers, because only scalars can go to memory. Fixes two crashes of `dEQP-VK.ssbo.phys.layout.*`. `PCO_DEBUG=ra_no_coalesce` always uses the new path. |
| `patches-bug-fix/11-centroid` | `pco: Interpolate centroid inputs at the sample` | With several samples, the same render sometimes gave other values for the `centroid` inputs of fragment shaders. See [E087](../../docs/logRefs/36.29.52.182/E087-centroid.md) and `perf-test centroid`. |
| `patches-bug-fix/12-compute-context-store` | 3 patches | With compute context switching on, the first store lost the device: a page fault at `0xd0`, or a program that never ended. **Needed with our kernel**, which turns it on by default (`ctx_switch=0xC`). See [E092](../../docs/logRefs/36.29.52.182/E092-compute-preemption.md). |
| `patches-bug-fix/13-geometry-context-store` | 2 patches | With geometry context switching on (`ctx_switch=0xE`), the shared registers were not stored, and the vertex shader went on with zeros. Also the number of shared registers of a render that has 256 or more. See [E095](../../docs/logRefs/36.29.52.182/E095-geometry-and-layer-preemption.md). |
| `patches-bug-fix/14-spilled-virtual-registers` | `pco: Spill virtual registers` | The compiler aborted when there were more values that come from an `if`, or change in a loop, than registers. `15` makes that more likely, because it leaves fewer registers. |
| `patches-bug-fix/15-barrier-registers` | `pvr, pco: Fix hangs of work-groups with barriers and many registers` | A compute shader with a barrier, work-groups of more than 32 invocations and more than 16 (BXM-4-64) or 32 registers (BXE-2-32) could hang the GPU, also beside another shader with a barrier. See [E009](../../docs/logRefs/36.56.104.183/E009-barriers-and-registers.md) and `vk1.4-test`, `barrier-regs`. |
| `patches-bug-fix/16-block-copies` | `pvr: Fix copies of block compressed images with layers and with a stride` | Copies between a buffer and an ETC2, EAC or ASTC image with several layers used the wrong memory, and those with a linear image failed. Fixes `dEQP-VK.image.host_image_copy.simple.*`. See [E009](../../docs/logRefs/36.56.104.183/E009-barriers-and-registers.md) and `vk1.4-test`, `block-copy`. |
| `patches-bug-fix/17-linear-images` | 2 patches | Linear images: filtering with a DRM format modifier, and storage images. Windows are linear images on this driver. |
| `patches-bug-fix/18-bgra-storage-images` | 1 patch | Compute shaders can write to `B8G8R8A8_UNORM`, the format of most windows. |
| `patches-bug-fix/19-buffer-copy-alignment` | 1 patch | Buffer copies to an address that isn't aligned could fail, because the driver looked at the offset of the source. |
| `patches-bug-fix/20-signals-without-stages` | 1 patch | A semaphore with a stage mask of 0 was signalled before the work. wlroots uses that, and `cage` lost the GPU in the first frames. |
| `patches-bug-fix/21-scaled-vertex-formats` | 1 patch | The `USCALED` and `SSCALED` vertex formats, which Zink otherwise converts on the CPU for every draw. |
| `patches-bug-fix/22-display-page-flips` | 1 patch | Without a window system, a finished image could wait for the next call of the application to be shown. In the common code of Mesa. |
| `patches-bug-fix/23-dril-spacemit` | 1 patch | GLX with the GPU on the display of the K3. |
| `patches-vk1.4/01-buffer-device-address` | 3 patches | Pointers, coherent accesses and a register allocator bug in the compiler. |
| `patches-vk1.4/02-vulkan-1.3-features` | 3 patches | Image robustness, pipeline creation control and feedback, robustness buffer. |
| `patches-vk1.4/03-*` to `11-*` | 1 patch each | Variable pointers, pipeline robustness, maintenance6, lost contexts, transfer queue, limits, 8 and 16-bit integers, 8 colour attachments, local read. |
| `patches-vk1.4/12-timestamps` | 2 patches | Timestamp queries. Need the firmware and the kernel patches of this repository. |
| `patches-vk1.4/13-sparse` | 1 patch | Sparse binding, and buffers without all of their memory. Optional in Vulkan 1.4. |
| `patches-vk1.4/14-*` to `22-*` | 1 to 3 patches each | Optional features: 64-bit integers and small types, ASTC, host image copies, descriptor indexing, draw count, viewports, dual source blending, multisample storage images, samplers, sparse images, lines and polygon modes. `22-*` also fixes `flat` inputs of clipped triangles, and the first instance of indirect draws. |
| `patches-vk1.4/23-*` to `27-*` | 1 patch each | Transform feedback with the lines and polygons of `22-*`, long strips in linear time, Bresenham lines of polygons, indirect draws without an index buffer, 16-bit outputs with transform feedback. |
| `patches-vk1.4/28-partial-render` | `pvr: keep the tiles when a render runs out of parameter memory` | A frame with too much geometry lost what was in the tiles, because the driver gave the load operations as the program that restores them. Fixes testGpuFwVulkan `bigpb` from 5M triangles on the BXE-2-32 and 12M on the BXM-4-64. |
| `patches-vk1.4/29-nir-validation` | 1 patch | What the validation of debug builds rejected, and the blending of colors with an undefined component. |
| `patches-vk1.4/30-fragment-subgroups` | 1 patch | Subgroup operations in fragment shaders, and quad operations. Only tested on the BXE-2-32. |
| `patches-vk1.4/31-byte-count-draws` | 1 patch | `vkCmdDrawIndirectByteCountEXT()` ended the render without keeping it, and crashed in a secondary command buffer. |
| `patches-vk1.4/32-null-descriptors` | 1 patch | Loads of a null texel buffer without a format returned (0, 0, 0, 1), and not zero. |
| `patches-vk1.4/33-index-buffer-bounds` | 1 patch | Draws read indices after the end of the index buffer, which could fault the GPU. |
| `patches-vk1.4/34-4444-formats` | 1 patch | The formats of `VK_EXT_4444_formats`, with the right opaque black border. Only tested on the BXE-2-32. |
| `patches-vk1.4/35-vertex-buffer-bounds` | 1 patch | `vkCmdBindVertexBuffers2()` with a null buffer crashed, and a size smaller than the buffer was not respected. Only tested on the BXE-2-32. |
| `patches-vk1.4/36-robust-buffer-access2` | 1 patch | `robustBufferAccess2`: what is out of bounds reads exactly zero and is not written, component by component. Only tested on the BXE-2-32. |
| `patches-vk1.4/37-start-without-variable` | 1 patch | The BXE-2-32 and the BXM-4-64 start without `PVR_I_WANT_A_BROKEN_VULKAN_DRIVER`, so OpenGL uses the GPU by itself. The driver still warns that it is not conformant. |
| `patches-performance/01-*` to `16-*` | 1 to 4 patches each | Optional paths that are faster: pipeline cache, cached memory, multi draw, dynamic states, pipeline libraries, multisampling in the tiles, pipelines that are linked without compiling, `vkQueueSubmit()` without waiting for the GPU, hidden fragments that are not shaded, and fewer register copies in the compiler. Also eleven bug fixes. Tested on both boards, except `10-*`, which only ran on the BXE-2-32: see [its guide](05-patches-performance/README.md). |
| `EXP-enable-4444-formats`, `EXP-enable-buffer-device-address`, `EXP-enable-fragment-subgroups`, `EXP-enable-optional-features`, `EXP-enable-robust-buffer-access2`, `EXP-enable-sparse`, `EXP-enable-vulkan-1.3-features`, `EXP-enable-vulkan-1.4-features` | 1 patch each | Turn those features on. Only with `--exp all`. |
| `EXP-enable-cached-memory`, `EXP-enable-dynamic-states`, `EXP-enable-graphics-pipeline-library`, `EXP-enable-graphics-pipeline-library-fast-linking`, `EXP-enable-multi-draw`, `EXP-enable-pixel-merging`, `EXP-enable-render-to-single-sampled`, `EXP-group-vertex-attributes` | 1 patch each | Turn the ones of `patches-performance` on. Only with `--exp all`. |
| `EXP-native-float16` | 1 patch | 16-bit floats use `F16SOP`, the instruction of the hardware for them, instead of 32 bits. Only tested on the BXE-2-32. |
| `EXP-framebuffer-compression` | 1 patch | With `PVR_DEBUG=fbc`, the PBE compresses color attachments that are only drawn to and sampled. Only tested on the BXE-2-32. |
| `EXP-queue-sparse-binds` | 1 patch | `vkQueueBindSparse` gives its binds and semaphores to the kernel (`DRM_IOCTL_PVR_VM_BIND`) and does not wait on the CPU. It tries the ioctl with a call that does nothing; if the kernel does not have it, nothing changes. Tested on the BXE-2-32 with both. |
| `EXP-report-vulkan-1.4` | 1 patch | Reports Vulkan 1.4 on the BXE-2-32 and the BXM-4-64. Only with `--exp`, and only with the other ones (the ones for sparse and for the optional features are not needed). |

`patches-bug-fix/17-*` to `23-*` were found with games and desktops on the K3, see
[E010](../../docs/logRefs/36.56.104.183/E010-display-and-desktops.md). They only ran on the BXM-4-64.

Vulkan 1.4 has its own document, with what each patch does and how it was tested:
[`patches-vk1.4/README.md`](03-patches-new-features/README.md). The results below are from before it.

Changes to Mesa are made only as patches in these folders, never by hand in the tree. The
script refuses to run if the tree has uncommitted changes, or if the branch has a commit that
no patch reproduces (`git patch-id`): export it as a patch first, or pass `--force` to drop it.

## Build for the board

On the board (riscv64, LLVM and libclc installed: the driver needs `mesa_clc`), into a private
prefix that leaves the system Mesa alone:

```bash
meson setup build -Dprefix=$HOME/mesa-dev -Dbuildtype=release \
  -Dvulkan-drivers=imagination -Dgallium-drivers= -Dplatforms= \
  -Dglx=disabled -Degl=disabled -Dgbm=disabled -Dopengl=false \
  -Dgles1=disabled -Dgles2=disabled -Dllvm=enabled -Dvulkan-layers= \
  -Dtools= -Dvideo-codecs=
ninja -C build install
```

Then run Vulkan programs with
`VK_DRIVER_FILES=$HOME/mesa-dev/share/vulkan/icd.d/powervr_mesa_icd.riscv64.json`.

## Result

On `f725b21c8d5` (2026-12-23) the three patches apply and the driver builds (x86-64 with LLVM 22,
and cross-compiled for riscv64 with GCC 14). testGpuFwVulkan 0.3 `all`, one run on each board:

| Board | Firmware, kernel | Pass | Fail | Skip |
|---|---|---|---|---|
| BPI-F3 8 GB (BXE-2-32) | `c34472b3`, `7.4.0-rc4-00014-g1aec6762d79e` | 48 | 1 | 2 |
| K3 Pico-ITX (BXM-4-64) | `dcb44399`, `7.4.0-rc4-00021-g39f8ac690b24` | 11 | 38 | 2 |

- On the BXE `rta` and the eight `second-*` tests pass. The failure is `bigpb-layers`, as with the
  three patches on `d6ad437c38f` (below). `hwr` and `prio` were not run.
- On the BXM all 51 verdicts are the same as with `d6ad437c38f` + 01 + 02 in the same session. Most
  of the failures come from the BXM transfer fault, so they say little about the patches.

Main changed attachment clears between the two bases (`268634560a8`, `e5bcfeaf42c`: clears now also
run when `vkCmdNextSubpass2` starts a new hardware render); no test got worse.

With the three patches on `d6ad437c38f` (2026-12-01, BPI-F3 16 GB, firmware with the
partial-render free-list fix): testGpuFwVulkan `all` gives 48 pass / 1 fail / 2 skip; `hwr` 0/4
and `prio` 3/3 as before. The failure is `bigpb-layers` (see the sweep below). The explanation written
then, not yet proven: Mesa main uses more parameter buffer, so
frame 1 runs a partial render on a render-target array. After a partial render Mesa's
`pds_pr_bgnd` is the same CLEAR program as `pds_bgnd`, so the colour stored by the partial render
is not reloaded (the manufacturer firmware gives the same image), and the firmware's partial
render on a render-target array is still being fixed. Without the patches, main gives 41 pass /
8 fail (`second-*`, `rta`, `bigpb-layers`).

### Which Mesa commit makes `bigpb-layers` fail

Measured on 2026-12-23 on the BPI-F3 8 GB (BXE-2-32), Linux 7.4 (`7.4.0-00022-gc83ecaf35c99`),
firmware `c34472b3`, 4 million triangles, one run for each of 13 drivers built between `ad9b5de2dbe7`
and `d6ad437c38f` (the old one ran twice):

- The test passes up to `4fe65247ffb` and fails from **`5461852c06a`** ("pvr: convert kick usc program
  to pdsc") on, always with the same 19456 wrong pixels in frame 1, layer 0, and no GPU reset.
- That commit does not create the problem, it lowers the triangle count where it appears. With the
  same firmware, on 7.4-rc4, the old Mesa already failed at 5 million (passed at 4), and the new one fails at 3.75 million
  (passes at 3.5).
- The cause is in our firmware, not in that commit: the layered render of frame 0 leaves 210 pages
  unreturned, so frame 1 runs out of memory (E067 and E068, `docs/logRefs/36.29.52.182/`). With the fix in
  `src/frag.c`, the test passes with both Mesa versions at 4 million triangles.

On the old base, with patches 01 and 02, firmware v1.1 and the `patches/linux-patches` kernel (2026-11-30, BPI-F3 8 GB):
testGpuFwVulkan `all` gives 48 pass / 2 skip, the same as the baseline
`mainline-mesa-pvr-bxe-2-32-manufacturer-fw-1.1` on all 50 tests.
