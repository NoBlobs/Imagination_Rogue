<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Mesa patches for the PowerVR `pvr` Vulkan driver

Fixes to Mesa's `pvr` driver found while running the testGpuFwVulkan battery with this firmware
(E048 in [`docs/logRefs/36.29.52.182/`](../docs/logRefs/36.29.52.182/E048-mesa-kernel-fixes.md)).
They are kept here as patches, not as local changes in a Mesa tree. Like Mesa, they are under the
MIT license.

**Base:** Mesa `main` at `d6ad437c38f` ("radv: workaround a SDMA issue with DCC and E5B9G9R9 on
GFX10.3", 2026-12-01). Apply them in folder order. Until 2026-12-01 the base was `ad9b5de2dbe7`;
patches 01 and 02 apply unchanged on both, 03 only on the new base (it fixes code that main
introduced after `ad9b5de2dbe7`).

They need a kernel that reports the firmware version (powervr UAPI 1.1.0,
`DRM_PVR_DEV_QUERY_FW_INFO_GET`, in `patchs/patchs-linux/patchs-community-pvr`): without it Mesa assumes
firmware 1.0 and turns `gs_rta_support` off.

The patches are in groups `patchs-*`, one `NN-*` folder per patch series:

| Folder | Patch | Fixes |
|---|---|---|
| `patchs-bug-fix/01-subpass-external-deps` | `pvr: Apply render pass dependencies on VK_SUBPASS_EXTERNAL` | A copy after a render pass raced the render: the driver dropped the pass's dependencies on outside work. Fixes the testGpuFwVulkan `second-*` tests. |
| `patchs-bug-fix/02-layered-load-clears` | `pvr: Defer layered clears when a render loads a layered attachment` | A render-target-array render that loads a layered colour attachment loaded layer 0 into every layer (the background object does not get the layer index). Fixes testGpuFwVulkan `rta` step 3. |
| `patchs-bug-fix/03-rta-clear-vertex-program` | `pvr: Fix layered clears after the pdsc vertex program conversion` | Regression of main `cb57b7ac78f` ("pvr: convert vertex programs to pdsc"): layered `vkCmdClearAttachments` used the vertex shader without a render-target index and lost `baseArrayLayer`, so every layered clear landed on layer 0. Fixes testGpuFwVulkan `rta` step 1 and the layer-0 wipe in `bigpb-layers`. |

## Apply

With `apply-patchs.py`, the same model as `../patchs-linux/apply-patchs.py`: the Mesa tree is
`./mesa` (git-ignored), and every run recreates the branch `pvr-bxe-2-32` from the base and
applies the `patchs-*/NN-*` folders in order with `git am -3`. `./mesa-upstream` (also
git-ignored) is a clone of main used to check the patches against newer upstream.

```bash
./apply-patchs.py              # tree ./mesa, branch pvr-bxe-2-32
./apply-patchs.py --dry-run    # only list the patches
```

Numbered folders (`NN-*`) hold only bug fixes and features meant for upstream; they are always
applied. Experiments go in folders named `EXP-*` (no number), applied only when asked for,
after the numbered ones:

```bash
./apply-patchs.py --exp EXP-name    # numbered + this experiment (repeatable)
./apply-patchs.py --exp all         # numbered + every EXP-* folder
```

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
`VK_ICD_FILENAMES=$HOME/mesa-dev/share/vulkan/icd.d/powervr_mesa_icd.riscv64.json`.

## Result

With the three patches on `d6ad437c38f` (2026-12-01, BPI-F3 16 GB, firmware with the
partial-render free-list fix): testGpuFwVulkan `all` gives 48 pass / 1 fail / 2 skip; `hwr` 0/4
and `prio` 3/3 as before. The failure is `bigpb-layers`: Mesa main uses more parameter buffer, so
frame 1 runs a partial render on a render-target array. After a partial render Mesa's
`pds_pr_bgnd` is the same CLEAR program as `pds_bgnd`, so the colour stored by the partial render
is not reloaded (the manufacturer firmware gives the same image), and the firmware's partial
render on a render-target array is still being fixed. Without the patches, main gives 41 pass /
8 fail (`second-*`, `rta`, `bigpb-layers`).

On the old base, with patches 01 and 02, firmware v1.1 and the `patchs/patchs-linux` kernel (2026-11-30, BPI-F3 8 GB):
testGpuFwVulkan `all` gives 48 pass / 2 skip, the same as the baseline
`mainline-mesa-pvr-bxe-2-32-manufacturer-fw-1.1` on all 50 tests.
