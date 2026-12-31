<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Mesa patch plan for PowerVR B-Series

The first goal is to pass the Vulkan 1.2 CTS on the BXE-2-32 (SpacemiT K1)
and BXM-4-64 (SpacemiT K3) using only the fixes and platform patches in
groups 01 and 02. Start from Mesa `58359c2`. Keep this baseline reproducible
while adding features in three further stages.

Phase A is complete. Phase B version reporting is implemented. Board and CTS validation remain open. The Vulkan versions below are
targets. Results from the full patch series do not establish that a shorter
series passes the same tests.

## Validation stages

Each stage includes all preceding groups. Run the applicable Vulkan CTS on
both GPUs at each checkpoint, with experimental patches disabled.

| Stage | Last group | Kernel UAPI | FWIF | Vulkan target | Goal |
|---|---|---|---|---|---|
| 1 | 02 | 1.1 | 1.1 | 1.2 | Establish the baseline and start without the environment override |
| 2 | 06 | 1.1 | 1.1 | 1.3 | Add native features, emulation and optimizations on the same interfaces |
| 3 | 10 | 1.2 | 1.1 | 1.3 | Add context loss reporting, queued sparse binds and CPU-cached memory |
| 4 | 14 | 1.3 | 1.2 | 1.4 | Add firmware timestamps and validate Vulkan 1.4 |

## Application order

Apply each group in full before starting the next. Number the top-level
groups consecutively. Restart the patch series at `01` inside each group.
Keep empty groups as placeholders and skip them during application.

```text
01-patches-bugs-fix/
02-patches-platform/
    01-dril-spacemit/
    02-start-without-variable/
    03-report-vulkan-1.2/

03-patches-new-features/
04-patches-new-features-emulate/
05-patches-performance/
06-patches-platform/
    01-report-vulkan-1.3/

07-patches-new-features-UAPI1.2/
    01-lost-contexts/
    02-queue-sparse-binds/
08-patches-new-features-emulate-UAPI1.2/
09-patches-performance-UAPI1.2/
    01-cached-memory/
    02-enable-cached-memory/
10-patches-platform-UAPI1.2/

11-patches-new-features-UAPI1.3-FWIF1.2/
    01-timestamps/
12-patches-new-features-emulate-UAPI1.3-FWIF1.2/
13-patches-performance-UAPI1.3-FWIF1.2/
14-patches-platform-UAPI1.3-FWIF1.2/
    01-report-vulkan-1.4/

15-patches-experimental/
```

## Platform checkpoints

### Stage 1 — Vulkan 1.2

Keep all three platform patches. The first integrates the SpacemiT display
driver. The second lets the two target GPUs start without
`PVR_I_WANT_A_BROKEN_VULKAN_DRIVER`. Leave other GPUs unchanged.

The third patch explicitly selects Vulkan 1.2 for both target GPUs.
Full conformance remains a validation goal. Review `apiVersion`, `conformanceVersion`,
`pvr_device_is_conformant()` and the startup warning together. Track the
CTS release separately from the API version. Only claim official conformance
and retire the warning once the applicable Khronos process is complete.

### Stage 2 — Vulkan 1.3

Keep the version checkpoint after group 05. Verify buffer device address,
robust image access, pipeline creation cache control and pipeline creation
feedback, then check all required features and limits. Group 06 raises the advertised API to 1.3. Validate without UAPI 1.2 extensions.

### Stage 3 — UAPI 1.2 with FWIF 1.1

Validate context loss, asynchronous VM_BIND and cached memory. Keep group 10
empty unless platform reporting needs to change. The current implementation
cannot provide the Vulkan 1.4 timestamp guarantee on this configuration.

### Stage 4 — UAPI 1.3 with FWIF 1.2

Group 14 reports Vulkan 1.4 on the two validated GPUs when all requirements
are met. Require UAPI 1.3, FWIF 1.2 and the kernel's
`DRM_PVR_FW_INFO_TIMESTAMPS` capability for the current timestamp path.
Verify `timestampComputeAndGraphics` and test the Vulkan 1.3 fallback with
timestamps unavailable. A version number alone cannot establish support.

## Migration and acceptance

1. Classify each existing patch by its earliest valid group. Keep fixes to
   newly introduced code with the feature that needs them. Reserve group 01
   for defects present in the baseline.
2. Rebase the patches in group order. Resolve dependencies that currently
   require returning to an earlier folder. Build Mesa after each group.
3. Update `apply-patches.py` to discover numbered groups and apply each once.
   Add an inclusive `--until` option for checkpoints 02, 06, 10 and 14.
   Default to group 14 and keep group 15 opt-in.
4. Reproduce each checkpoint from a clean base. Verify the advertised API,
   features, limits and conformance information with `vulkaninfo`. Check
   startup without the override and hardware acceleration through Zink.
5. Record the Mesa, kernel and firmware revisions, UAPI and FWIF versions,
   GPU BVNC, CTS release, case list and results for each board. Investigate
   failures, crashes, timeouts and unexpected skips before accepting a stage.
   Rerun affected earlier checkpoints whenever a shared patch changes.

## Planned test migration to testGpuFwVulkan

Move both local suites to the `testGpuFwVulkan` repository as a separate
follow-up to Phase A. Keep the Mesa patch series unchanged during the move.

| Current directory | Programs | Coverage to preserve |
|---|---|---|
| `test/` | `vk1.4-test`, `vk1.4-options` | Vulkan features, optional capabilities, shader output, device loss and timestamp drift |
| `05-patches-performance/test/` | `perf-test`, optional `gl-test` | Correctness checks, Vulkan benchmarks and OpenGL through Zink |

1. Map each case to the existing tests in `testGpuFwVulkan`. Record the
   earliest applicable checkpoint (02, 06, 10 or 14) and required capabilities.
   Keep fault injection, long-running tests and benchmarks opt-in.
2. Port the sources, GLSL and SPIR-V assembly, shader generation rules and
   license notices. Use the destination build system and a configurable
   Vulkan include path. Preserve driver selection, test filters and result
   reporting. Keep EGL and OpenGL dependencies optional.
3. Run both copies on K1 and K3 with the same Mesa, kernel and firmware at
   each applicable checkpoint. Compare case coverage, verdicts, skips and
   output checks. Record benchmark units, workloads and run conditions so
   performance results remain comparable. Run Vulkan CTS separately.
4. Once parity is verified, document the replacement commands and destination
   revision, update references in both repositories and remove the two local
   copies. Keep the originals available until then.

## Phase B version reporting

The reporting patches are in [02/03](02-patches-platform/03-report-vulkan-1.2/),
[06/01](06-patches-platform/01-report-vulkan-1.3/) and
[14/01](14-patches-platform-UAPI1.3-FWIF1.2/01-report-vulkan-1.4/).
Group 10 inherits the version from 06. The host image copy patch in 03/13
has a refreshed context line for the new `get_api_version(pdevice)` call.

| Through group | Patches | Target GPU API | Git tree |
|---|---:|---|---|
| 02 | 32 | 1.2 | `435faf40f1ec21fece118f0e065d6297a2aabd3e` |
| 06 | 128 | 1.3 | `84d358515ae2742acc2447d0dcb63a713a934be6` |
| 10 | 133 | 1.3 | `4d248c961f7df2c063bbfaae1d29ecaec452ea8f` |
| 14 | 136 | 1.4 with timestamps, otherwise 1.3 | `c6bd72fcd2de11b101e3b127c81e83449007a9b3` |

A clean replay on `58359c2` produced the trees above. The final standard tree
differs from Phase A only in `src/imagination/vulkan/pvr_physical_device.c`.
The three optional experiments still apply. An isolated C test exercised the
version selectors across four checkpoints, four BVNCs, both timestamp states
and the Mesa override (64 cases). The driver preserves the upstream behavior
for other BVNCs. For the two target GPUs, `conformanceVersion` is zero and
the warning remains until the conformance process is complete.

The physical device translation unit compiled at all four checkpoints.
On x86-64, `vulkaninfo --summary` with the group 14 driver and the PowerVR
DRM shim reported the following on both simulated BVNCs, without overrides.

| Shim | UAPI | FWIF | Timestamps | Device API | Conformance |
|---|---|---|---|---|---|
| Group 10 | 1.2 | 1.1 | No | 1.3.370 | 0.0.0.0 |
| Group 14 | 1.3 | 1.2 | Yes | 1.4.370 | 0.0.0.0 |

Group 07 now implements the firmware query when the shim advertises UAPI
1.2. Without it, enumeration failed before reaching the Vulkan 1.3 fallback.
Group 11 adds the timestamp capability to that query. The shim validates
enumeration only. Hardware execution and CTS are still pending.

## Phase A verification

The original and re-exported series each applied 134 commits on
`58359c2840f33668cfa6b007a87f7e31a9552930`. Both final Git trees are
`da9b65a26a1c3f6689c5855a8e94e93b54f22cad`.
`git diff --exit-code mesa-reference phase-a-final --` returned zero.
The exported files were replayed independently. Their intermediate trees
also matched the corresponding rebase checkpoints. Commit IDs can vary with
the committer and date. Each inventory link points to the exact patch whose
first line identifies the exporting commit.

The following historical check requires the frozen Phase A patch set.
Use the Phase B hashes above for the current series.

```sh
./apply-patches.py --tree ./mesa --branch pvr-phase-a
test "$(git -C ./mesa rev-parse 'pvr-phase-a^{tree}')" = da9b65a26a1c3f6689c5855a8e94e93b54f22cad
```

The complete `--exp all` run was compared separately. Applying the three
unchanged experiments to either series produced tree
`95896bba408e90157fd6c59d94b02f3b37e8ca6e`. The standard checkpoints
`--until 02`, `--until 06` and `--until 10` were replayed from the base
and compared with the matching prefixes. The original author, author date,
subject and sign-off lines were preserved for all 134 standard patches.

### Build checks

The host build used Meson and Ninja on x86-64. The targets were the
PowerVR Vulkan driver (`libvulkan_powervr_mesa.so`) and the PowerVR DRM
shim (`libpowervr_noop_drm_shim.so`). Empty groups inherit the preceding
tree. These checks do not cover the boards or Vulkan CTS.

| Through group | Patches | Git tree | Host build |
|---|---:|---|---|
| 01 | 29 | `a795e5fff8f40b6e73a219d7f8aaf831c36bf330` | Passed |
| 02 | 31 | `22a2ca9e265898dc48f251eb6b1268c101a4f63f` | Passed |
| 03 | 79 | `090724f2d497a811b2491e7f5924478a987e0f74` | Passed |
| 04 | 90 | `d486164ff3df3428388ea1645b4e78c66a04f7d7` | Passed |
| 05 | 126 | `fc0e8527960fa680545cf2487cb10c4578d1b470` | Passed |
| 07 | 128 | `8b335f04b2eae60330cac96b24f663fad6b63ebd` | Passed |
| 09 | 131 | `21d1c88c3029e5ed03ecd1dd0a6fae8cebf43b5d` | Passed |
| 11 | 133 | `9cf114613c18fb6d6afaa05ba8f33fa456108c1d` | Passed |
| 14 | 134 | `da9b65a26a1c3f6689c5855a8e94e93b54f22cad` | Passed |

To repeat the host build from a Mesa checkout with the required development
libraries installed, configure once and rebuild the two targets after each
group. Use a separate branch for each prefix to preserve earlier checkpoints.

```sh
meson setup build -Dbuildtype=plain -Dvulkan-drivers=imagination \
  -Dgallium-drivers=zink -Dplatforms= -Dglx=disabled -Degl=enabled \
  -Dgbm=enabled -Dllvm=enabled -Dtools=drm-shim -Dvideo-codecs=
ninja -C build src/imagination/vulkan/libvulkan_powervr_mesa.so \
  src/imagination/drm-shim/libpowervr_noop_drm_shim.so
```

### Replay procedure

Reorganize the existing series before changing the driver's behavior. The
reference was the **working copy** selected by `apply-patches.py --dry-run`,
including the UAPI 1.3 changes. Freeze that copy before any moves. The
inventory covers 134 standard patch files in 106 series, with 487 file
touches across 131 distinct paths. Experimental patches are outside this
comparison. The SHA-256 of the ordered output of `sha256sum` on the relative
patch paths, one file per line from the Mesa patch directory, is
`059fe820ebced7414abf90bc68b9154871a8b2b5efbf6eacd5c7531908327af9`.

Use two clean, disposable Mesa worktrees at the same resolved commit
`58359c2`. Apply the frozen series in its original order first and save the
result as `mesa-reference`. If that fails, record the first failure and
establish a reproducible reference before changing the order. Replay the
proposed groups separately. Preserve authorship and sign-offs, and keep the
original IDs in the migration log when splitting or folding commits.

Re-export the new series, apply the exported files from scratch and name
that result `phase-a-final`. Compare the two committed trees in the same
Mesa repository. Both commands must succeed.

```sh
git diff --exit-code mesa-reference phase-a-final --
test "$(git rev-parse 'mesa-reference^{tree}')" = "$(git rev-parse 'phase-a-final^{tree}')"
```

Tree equality covers tracked content, paths and modes. It allows different
commit IDs and patch counts. Also build after each group. A clean final diff
cannot detect a broken intermediate build. Keep a map from every original ID
to its resulting commit or commits, including any changes that cancel out.

Phase A kept API selection in 134. Phase B added two reporting patches and
adapted 134. The inventory below retains the original Phase A IDs.

## Dependencies that cross group boundaries

The replay kept one commit per source patch. Several series moved as a
unit when they needed code that did not exist in the proposed earlier group.
Two compile failures exposed dependencies beyond the initial text matches.
The sparse queue flags in 037 need the physical device handle originally
introduced by 036. The 16K rendering path in 113 needs the quadrant fields
originally bundled with geometry shaders in 112. Both declarations now travel
with the first consumer. Neither fix alters the final tree.

| Original IDs | What changes when the order changes |
|---|---|
| 097–103, 105–108 | Port fixes to the earliest code that exhibits the bug. In 099 the sampler metadata in `pvr_iface.h` overlaps 064. In 106 the small-integer pass from 032 is nearby. Re-anchor those fixes without importing the later features. Check the descriptor binding path in 105 and dynamic rendering path in 108 against the base. |
| 028, 052, 054, 056, 063, 107 | Keep 028 in group 03. Apply 056, 063 and 107 in group 04 once primitive assembly provides the index consumers and vertex multiplier. |
| 029, 030, 035–037, 039, 043, 053, 061, 111, 115 | Implement queue families and ordinary queries without timestamps. In 115 the `queue->gfx_ctx` guard belongs with the status callback in 029. Reapply the timestamp bits in 036 after the final queue layout is known. Reconcile query availability and render splitting with 039 and 111. Generic command-buffer checks in 043, 053 and 061 may only need refreshed context. |
| 052–055, 057, 111, 112, 114 | Apply the full geometry shader and polygon point size series in 05 after primitive linkage, shader parts and fast linking. This keeps the geometry feature bit with its implementation. |
| 068, 074–079, 083, 085–088, 118, 121–122 | Keep the dynamic-state and multi-draw switches with their implementations in 05. The shader-object code in 118 uses dynamic pipeline state and quadrant rendering from 113. Apply it after the pipeline work. Rebase the extension lists in 123 and 126 without exposing later features early. |
| 094, 101, 117 | The stage-less signal fix from 101 applies to the base. Keep 117 in group 05 after the wait array in 094 so its extra slot and wait apply together. |
| 069–070, 072, 129, 133 | 072 shares device property context with cached memory. 133 inserts queued-bind support beside `supports_cpu_cached` in `pvr_drm.c`. Apply 072 and 133 without that field, then add it in 070. Keep the cache operation check in 129. |
| 029, 035–036, 070, 133 | Rebuild the Mesa DRM header and shim in interface order. Start with context state and VM_BIND, then cached BOs, then firmware timestamps. Keep the no-op VM_BIND entry when 035 updates the shim. Compare both header and shim against the reference. |
| 118, 132 | The title of 132 says it enables pixel merging. The diff restores `job->disable_pixel_merging = true` after 118 set it to false. Preserve the final assignment and its original comment. Keep both changes traceable even if folded. |
| 036, 067, 134 | Keep startup permission separate from API selection. Preserve the version override, both BVNC checks, the 1.3 fallback without timestamps and the 1.2 default for other devices. |


## Patch inventory

The IDs and source series below refer to the frozen working copy. Links
identify the new group, local series and exported file. The order of rows
is the order of application. The file counts and text matches describe the
original patches. The original directory keys are retained for comparison.

| Key | Original directory |
|---|---|
| B | `patches-bugs-fix` |
| N | `patches-new-features` |
| E | `patches-new-features-emulate` |
| R | `patches-performance` |
| P | `patches-platform` |
| U | `patches-new-features-UAPI1.2` |
| T | `patches-new-features-UAPI1.3-FWIF1.2` |

**Predecessors** lists selected ordering constraints for the primary portion,
including conservative series ordering and feature enablement. A dash means
no explicit predecessor was selected. **Text matches** lists earlier patches
whose added lines reappear as context or removals in the same path. The scan
used adjacent pairs of lines with at least 36 combined characters after
stripping whitespace from each diff line and a unique earlier source patch.
It found 144 patch pairs, of which 21 reversed order in the initial proposal. These
matches flag places to inspect. Common code can match by coincidence and
symbol dependencies can exist without a match. **Files** counts distinct
paths touched by the original patch.



### 01-patches-bugs-fix

| ID | Original series / file | Export | Predecessors | Text matches | Files | Action |
|---|---|---|---|---|---:|---|
| 001 | `B/01-subpass-external-deps/0001` | [01/01/0001](01-patches-bugs-fix/01-subpass-external-deps/0001-pvr-Apply-render-pass-dependencies-on-VK_SUBPASS_EXT.patch) | — | — | 3 | Base render-pass barriers. Retain external dependencies. |
| 002 | `B/02-layered-load-clears/0001` | [01/02/0001](01-patches-bugs-fix/02-layered-load-clears/0001-pvr-Defer-layered-clears-when-a-render-loads-a-layer.patch) | — | — | 1 | Base layered attachment loads. Keep before 003. |
| 003 | `B/03-rta-clear-vertex-program/0001` | [01/03/0001](01-patches-bugs-fix/03-rta-clear-vertex-program/0001-pvr-Fix-layered-clears-after-the-pdsc-vertex-program.patch) | 002 | — | 5 | Layered clear program. Retest the load and clear pair. |
| 004 | `B/04-fine-derivatives/0001` | [01/04/0001](01-patches-bugs-fix/04-fine-derivatives/0001-pco-Use-the-fine-operations-in-the-short-encodings-o.patch) | — | — | 1 | Base derivative encoding. |
| 005 | `B/05-masked-attachments/0001` | [01/05/0001](01-patches-bugs-fix/05-masked-attachments/0001-pco-Keep-the-attachments-that-an-opaque-shader-doesn.patch) | — | — | 1 | Base masked attachment handling. |
| 006 | `B/06-linear-image-size/0001` | [01/06/0001](01-patches-bugs-fix/06-linear-image-size/0001-pco-Fix-the-size-and-the-levels-of-images-with-a-str.patch) | — | — | 1 | Base linear layout. Check 097–098 against it. |
| 007 | `B/07-spilled-registers/0001` | [01/07/0001](01-patches-bugs-fix/07-spilled-registers/0001-pco-Give-each-spilled-value-its-own-register-around-.patch) | — | — | 1 | Base spill allocation. Keep before 010 and 017. |
| 008 | `B/08-multisample-registers/0001` | [01/08/0001](01-patches-bugs-fix/08-multisample-registers/0001-pco-Limit-the-temps-of-fragment-shaders-by-the-numbe.patch) | — | — | 4 | Base fragment register budget. Carry into 068. |
| 009 | `B/09-synchronization2-stages/0001` | [01/09/0001](01-patches-bugs-fix/09-synchronization2-stages/0001-pvr-Handle-the-vertex-stages-of-VK_KHR_synchronizati.patch) | — | — | 1 | Base vertex-stage masks. Check signal ordering separately in 101. |
| 010 | `B/10-spilled-vectors/0001` | [01/10/0001](01-patches-bugs-fix/10-spilled-vectors/0001-pco-Spill-the-components-of-vectors.patch) | 007 | — | 3 | Vector component spills. |
| 011 | `B/11-centroid/0001` | [01/11/0001](01-patches-bugs-fix/11-centroid/0001-pco-Interpolate-centroid-inputs-at-the-sample.patch) | — | — | 1 | Base centroid interpolation. |
| 012 | `B/12-compute-context-store/0001` | [01/12/0001](01-patches-bugs-fix/12-compute-context-store/0001-pco-End-the-loop-that-stores-the-shared-registers.patch) | — | — | 1 | Compute store loop. Keep 012–014 together. |
| 013 | `B/12-compute-context-store/0002` | [01/12/0002](01-patches-bugs-fix/12-compute-context-store/0002-pvr-Fix-the-addresses-of-the-context-store-programs.patch) | 012 | — | 2 | Compute context store addresses. |
| 014 | `B/12-compute-context-store/0003` | [01/12/0003](01-patches-bugs-fix/12-compute-context-store/0003-pvr-Make-the-software-fence-of-compute-only-where-th.patch) | 013 | — | 5 | Compute fence placement. |
| 015 | `B/13-geometry-context-store/0001` | [01/13/0001](01-patches-bugs-fix/13-geometry-context-store/0001-pvr-fix-the-number-of-shared-registers-of-a-render-w.patch) | — | — | 2 | Geometry shared-register count. |
| 016 | `B/13-geometry-context-store/0002` | [01/13/0002](01-patches-bugs-fix/13-geometry-context-store/0002-pvr-pdsc-store-the-shared-registers-when-a-geometry-.patch) | 013, 015 | 013 | 6 | Geometry store programs share the corrected store machinery. |
| 017 | `B/14-spilled-virtual-registers/0001` | [01/14/0001](01-patches-bugs-fix/14-spilled-virtual-registers/0001-pco-Spill-virtual-registers.patch) | 007, 010 | 007, 010 | 1 | Virtual register spills. |
| 018 | `B/15-barrier-registers/0001` | [01/15/0001](01-patches-bugs-fix/15-barrier-registers/0001-pvr-pco-Fix-hangs-of-work-groups-with-barriers-and-m.patch) | 008, 017 | 008 | 6 | Preserve barrier and register budget fixes before later compiler work. |
| 019 | `B/16-block-copies/0001` | [01/16/0001](01-patches-bugs-fix/16-block-copies/0001-pvr-Fix-copies-of-block-compressed-images-with-layer.patch) | — | — | 2 | Base compressed copies. Recheck with 100. |
| 097 | `B/17-linear-images/0001` | [01/17/0001](01-patches-bugs-fix/17-linear-images/0001-pvr-Report-linear-filtering-for-DRM-format-modifiers.patch) | — | — | 1 | Base DRM modifier filtering. Check 006. |
| 098 | `B/17-linear-images/0002` | [01/17/0002](01-patches-bugs-fix/17-linear-images/0002-pvr-Support-storage-images-with-linear-tiling.patch) | 097 | — | 1 | Linear storage image support. |
| 099 | `B/18-bgra-storage-images/0001` | [01/18/0001](01-patches-bugs-fix/18-bgra-storage-images/0001-pvr-pco-Support-storage-images-with-B8G8R8A8_UNORM.patch) | — | 064 | 5 | Base BGRA storage path. Rebase 064 around it. |
| 100 | `B/19-buffer-copy-alignment/0001` | [01/19/0001](01-patches-bugs-fix/19-buffer-copy-alignment/0001-pvr-Fix-the-alignment-of-the-destination-in-buffer-c.patch) | 019 | — | 1 | Buffer copy alignment. |
| 101 | `B/20-signals-without-stages/0001` | [01/20/0001](01-patches-bugs-fix/20-signals-without-stages/0001-pvr-Signal-after-all-of-the-work-when-a-signal-has-n.patch) | 009 | — | 1 | Stage-less signals. Port the fix to the original queue before 094. |
| 102 | `B/21-scaled-vertex-formats/0001` | [01/21/0001](01-patches-bugs-fix/21-scaled-vertex-formats/0001-pvr-pco-Support-the-scaled-vertex-formats.patch) | — | — | 2 | Base scaled vertex formats. |
| 103 | `B/22-display-page-flips/0001` | [01/22/0001](01-patches-bugs-fix/22-display-page-flips/0001-vulkan-wsi-display-Always-start-the-thread-that-hand.patch) | — | — | 1 | Base display WSI thread. Independent of DRIL registration. |
| 105 | `B/24-null-descriptor-set-layout/0001` | [01/23/0001](01-patches-bugs-fix/23-null-descriptor-set-layout/0001-pvr-Skip-NULL-descriptor-sets-and-layouts-when-bindi.patch) | — | — | 1 | Base descriptor binding null checks. Recheck layout handling in 079. |
| 106 | `B/25-fsign-signed-zero/0001` | [01/24/0001](01-patches-bugs-fix/24-fsign-signed-zero/0001-pco-Lower-fsign-with-float-comparisons.patch) | — | 032 | 2 | Base signed zero lowering. |
| 108 | `B/27-dynamic-rendering-ds-format/0001` | [01/25/0001](01-patches-bugs-fix/25-dynamic-rendering-ds-format/0001-pvr-Use-image-format-for-dynamic-rendering-depth-ste.patch) | — | — | 1 | Base depth/stencil format selection. Recheck with 080–083. |

### 02-patches-platform

| ID | Original series / file | Export | Predecessors | Text matches | Files | Action |
|---|---|---|---|---|---:|---|
| 104 | `P/01-dril-spacemit/0001` | [02/01/0001](02-patches-platform/01-dril-spacemit/0001-dril-Add-spacemit.patch) | — | — | 2 | SpacemiT DRIL registration. Keep separate from 103. |
| 067 | `P/02-start-without-variable/0001` | [02/02/0001](02-patches-platform/02-start-without-variable/0001-pvr-let-the-BXE-2-32-and-the-BXM-4-64-start-without-.patch) | — | — | 1 | Restrict startup exception to both BVNCs. Keep the warning. |

### 03-patches-new-features

| ID | Original series / file | Export | Predecessors | Text matches | Files | Action |
|---|---|---|---|---|---:|---|
| 020 | `N/01-buffer-device-address/0001` | [03/01/0001](03-patches-new-features/01-buffer-device-address/0001-nir-handle-the-2x32-global-intrinsics-where-they-mat.patch) | — | — | 3 | NIR global intrinsics. Start the address series. |
| 021 | `N/01-buffer-device-address/0002` | [03/01/0002](03-patches-new-features/01-buffer-device-address/0002-pco-lower-the-memory-model-before-lowering-the-barri.patch) | 020 | — | 1 | Memory ordering before barrier lowering. |
| 022 | `N/01-buffer-device-address/0003` | [03/01/0003](03-patches-new-features/01-buffer-device-address/0003-pco-reindex-after-copying-the-sources-of-vecs.patch) | 021 | — | 1 | Reindex vector sources. Keep with 020–021. |
| 023 | `N/02-vulkan-1.3-features/0001` | [03/02/0001](03-patches-new-features/02-vulkan-1.3-features/0001-pvr-fix-the-contents-of-the-robustness-buffer.patch) | — | — | 1 | Robustness buffer initialization. |
| 024 | `N/02-vulkan-1.3-features/0002` | [03/02/0002](03-patches-new-features/02-vulkan-1.3-features/0002-pvr-implement-pipeline-creation-cache-control-and-cr.patch) | — | — | 1 | Pipeline control and feedback. Precedes cache changes in 068. |
| 025 | `N/02-vulkan-1.3-features/0003` | [03/02/0003](03-patches-new-features/02-vulkan-1.3-features/0003-pco-bounds-check-image-and-texel-buffer-accesses.patch) | 023 | — | 5 | Image and texel bounds. Base for 027. |
| 026 | `N/03-variable-pointers/0001` | [03/03/0001](03-patches-new-features/03-variable-pointers/0001-pco-support-variable-pointers-to-storage-buffers.patch) | 020 | — | 3 | Storage-buffer pointers. Enable in 127. |
| 027 | `N/04-pipeline-robustness/0001` | [03/04/0001](03-patches-new-features/04-pipeline-robustness/0001-pvr-implement-pipeline-robustness.patch) | 023, 025 | 025 | 2 | Pipeline robustness. |
| 028 | `N/05-maintenance6/0001` | [03/05/0001](03-patches-new-features/05-maintenance6/0001-pvr-implement-maintenance6.patch) | — | 027 | 4 | Maintenance6 and null index handling. Keep the size fix from 107. |
| 030 | `N/07-transfer-queue/0001` | [03/06/0001](03-patches-new-features/06-transfer-queue/0001-pvr-add-a-queue-family-that-only-supports-transfers.patch) | — | — | 4 | Transfer-only queue. Rebase around 029 and 036. |
| 031 | `N/08-limits/0001` | [03/07/0001](03-patches-new-features/07-limits/0001-pvr-raise-the-limits-to-the-values-that-Vulkan-1.4-r.patch) | — | — | 2 | Device limits. Reconcile with 109–110 and 113. |
| 032 | `N/09-small-integers/0001` | [03/08/0001](03-patches-new-features/08-small-integers/0001-pco-support-8-and-16-bit-integers-and-their-access-i.patch) | — | 026 | 8 | Small integers. Keep before 038 and 042. |
| 033 | `N/10-color-attachments/0001` | [03/09/0001](03-patches-new-features/09-color-attachments/0001-pvr-support-8-color-attachments.patch) | 031 | — | 1 | Eight color attachments. |
| 034 | `N/11-local-read/0001` | [03/10/0001](03-patches-new-features/10-local-read/0001-pvr-pco-implement-VK_KHR_dynamic_rendering_local_rea.patch) | 033 | 028 | 8 | Local reads. Preserve attachment changes for 073. |
| 037 | `N/13-sparse/0001` | [03/11/0001](03-patches-new-features/11-sparse/0001-pvr-implement-sparse-binding.patch) | 030 | 030, 036 | 12 | Acquire the physical device handle here for basic sparse binding before 036. |
| 038 | `N/14-small-types-and-queries/0001` | [03/12/0001](03-patches-new-features/12-small-types-and-queries/0001-pco-support-64-bit-integers-16-bit-floats-and-small-.patch) | 032 | 032 | 6 | Wider type coverage and float16. |
| 039 | `N/14-small-types-and-queries/0002` | [03/12/0002](03-patches-new-features/12-small-types-and-queries/0002-pvr-implement-inherited-occlusion-queries.patch) | — | 036 | 9 | Inherited occlusion queries. Separate timestamp-specific edits into 036. |
| 040 | `N/15-astc-and-host-copy/0001` | [03/13/0001](03-patches-new-features/13-astc-and-host-copy/0001-pvr-add-the-ASTC-formats.patch) | — | — | 2 | ASTC format support. |
| 041 | `N/15-astc-and-host-copy/0002` | [03/13/0002](03-patches-new-features/13-astc-and-host-copy/0002-pvr-implement-host-image-copies-and-replayable-buffe.patch) | 020, 037, 040 | 028, 037 | 15 | Host copies and address replay. Keep before 049 and 070. |
| 042 | `N/16-descriptor-indexing/0001` | [03/14/0001](03-patches-new-features/14-descriptor-indexing/0001-pvr-pco-implement-descriptor-indexing.patch) | 025, 032 | 031, 032, 034 | 16 | Descriptor indexing and lowering. |
| 043 | `N/17-draw-indirect-count/0001` | [03/15/0001](03-patches-new-features/15-draw-indirect-count/0001-pvr-implement-indirect-draws-with-a-count-from-a-buf.patch) | — | 036, 039 | 6 | Indirect draw count. Retain ordinary draws before 050. |
| 044 | `N/18-viewports-and-layers/0001` | [03/16/0001](03-patches-new-features/16-viewports-and-layers/0001-pvr-pco-implement-multiple-viewports-and-layers.patch) | — | 042 | 11 | Viewport and layer linkage. Keep before 052 and 112. |
| 045 | `N/19-blend-and-multisample/0001` | [03/17/0001](03-patches-new-features/17-blend-and-multisample/0001-pco-remove-the-second-blend-source-after-blending.patch) | — | — | 1 | Dual-source cleanup. |
| 046 | `N/19-blend-and-multisample/0002` | [03/17/0002](03-patches-new-features/17-blend-and-multisample/0002-pco-support-multisample-storage-images.patch) | — | — | 2 | Multisampled storage images. |
| 047 | `N/20-samples-and-samplers/0001` | [03/18/0001](03-patches-new-features/18-samples-and-samplers/0001-pvr-support-pipelines-with-different-sample-counts-w.patch) | 039 | 039 | 2 | Attachment-free sample counts. Recheck query state. |
| 048 | `N/20-samples-and-samplers/0002` | [03/18/0002](03-patches-new-features/18-samples-and-samplers/0002-pvr-pco-implement-the-reduction-modes-of-samplers-an.patch) | 042 | 042 | 8 | Sampler reduction and LOD. |
| 049 | `N/21-sparse-images/0001` | [03/19/0001](03-patches-new-features/19-sparse-images/0001-pvr-implement-partially-resident-images.patch) | 037, 041 | 037, 041 | 8 | Sparse images. Preserve synchronous binding. |
| 058 | `N/28-partial-render/0001` | [03/20/0001](03-patches-new-features/20-partial-render/0001-pvr-keep-the-tiles-when-a-render-runs-out-of-paramet.patch) | — | — | 3 | Partial render tile retention. Check render setup in 091–092. |
| 059 | `N/29-nir-validation/0001` | [03/21/0001](03-patches-new-features/21-nir-validation/0001-nir-pco-fix-what-the-validation-of-debug-builds-reje.patch) | — | 034 | 5 | Split NIR validation fixes by owning pass if any target 052. |
| 060 | `N/30-fragment-subgroups/0001` | [03/22/0001](03-patches-new-features/22-fragment-subgroups/0001-pco-nir-support-subgroups-in-fragment-shaders-and-qu.patch) | — | 032, 042 | 6 | Fragment subgroup and quad operations. Enable in 128. |
| 061 | `N/31-byte-count-draws/0001` | [03/23/0001](03-patches-new-features/23-byte-count-draws/0001-pvr-split-the-render-for-the-draws-with-the-count-of.patch) | 034, 039 | 036 | 1 | Byte-count render split. Rebase before emulated primitives. |
| 062 | `N/32-null-descriptors/0001` | [03/24/0001](03-patches-new-features/24-null-descriptors/0001-pco-Lower-null-descriptors-before-the-robustness.patch) | 025, 042 | — | 1 | Order null lowering before robustness. Audit 051 context. |
| 064 | `N/34-4444-formats/0001` | [03/25/0001](03-patches-new-features/25-4444-formats/0001-pvr-pco-support-the-4444-formats-with-alpha-in-the-h.patch) | — | 048 | 9 | 4444 format support. Preserve 099 on rebase. |
| 065 | `N/35-vertex-buffer-bounds/0001` | [03/26/0001](03-patches-new-features/26-vertex-buffer-bounds/0001-pvr-support-null-vertex-buffers-and-the-bound-size-o.patch) | — | 023 | 3 | Vertex buffer size and null bindings. |
| 066 | `N/36-robust-buffer-access2/0001` | [03/27/0001](03-patches-new-features/27-robust-buffer-access2/0001-pvr-pco-support-robustBufferAccess2.patch) | 025, 027, 062, 065 | 025, 027, 048, 062 | 9 | Robust access. Rebase primitive-specific portions in 052. |
| 109 | `N/38-texel-buffers-rgb32-128m/0001` | [03/28/0001](03-patches-new-features/28-texel-buffers-rgb32-128m/0001-pvr-enable-RGB32-uniform-texel-buffers-and-128M-maxT.patch) | 031 | — | 2 | RGB32 texel buffers and limit. |
| 110 | `N/39-compute-shared-memory-32k/0001` | [03/29/0001](03-patches-new-features/29-compute-shared-memory-32k/0001-pvr-pco-raise-maxComputeSharedMemorySize-to-32-KiB-w.patch) | 018, 031 | — | 2 | Shared-memory limit and spill path. |
| 113 | `N/42-16k-quadrant-render-transfer/0001` | [03/30/0001](03-patches-new-features/30-16k-quadrant-render-transfer/0001-pvr-split-16384x16384-render-clear-copy-depth-into-4.patch) | 031, 047, 109 | — | 7 | Keep quadrant storage and rendering together, including the fields from 112. |
| 115 | `N/44-dedicated-compute-queue/0001` | [03/31/0001](03-patches-new-features/31-dedicated-compute-queue/0001-pvr-expose-dedicated-compute-queue-family.patch) | 030 | 029, 030, 036 | 4 | Dedicated compute family. Move status and timestamp integration to 029 and 036. |
| 116 | `N/45-mutable-descriptor-type/0001` | [03/32/0001](03-patches-new-features/32-mutable-descriptor-type/0001-pvr-enable-VK_EXT_mutable_descriptor_type.patch) | 042 | — | 3 | Mutable descriptor types. |
| 119 | `N/48-enable-4444-formats/0001` | [03/33/0001](03-patches-new-features/33-enable-4444-formats/0001-pvr-enable-VK_EXT_4444_formats.patch) | 064 | — | 1 | Expose 4444 formats. |
| 120 | `N/49-enable-buffer-device-address/0001` | [03/34/0001](03-patches-new-features/34-enable-buffer-device-address/0001-pvr-enable-bufferDeviceAddress.patch) | 020, 021, 022 | — | 1 | Expose buffer addresses. |
| 123 | `N/52-enable-optional-features/0001` | [03/35/0001](03-patches-new-features/35-enable-optional-features/0001-pvr-enable-the-optional-features.patch) | 041, 042, 043, 044, 048 | — | 1 | Enable optional bits individually after their implementations. |
| 124 | `N/53-enable-robust-buffer-access2/0001` | [03/36/0001](03-patches-new-features/36-enable-robust-buffer-access2/0001-pvr-enable-robustBufferAccess2.patch) | 066 | — | 1 | Expose robustBufferAccess2. |
| 125 | `N/54-enable-sparse/0001` | [03/37/0001](03-patches-new-features/37-enable-sparse/0001-pvr-enable-sparse-resources.patch) | 037, 049 | — | 1 | Expose sparse resources independently of VM_BIND. |
| 126 | `N/55-enable-vulkan-1.3-features/0001` | [03/38/0001](03-patches-new-features/38-enable-vulkan-1.3-features/0001-pvr-enable-the-image-robustness-and-pipeline-creatio.patch) | 023, 024, 025 | — | 1 | Enable Vulkan 1.3 features. Rebase around 122. |
| 127 | `N/56-enable-vulkan-1.4-features/0001` | [03/39/0001](03-patches-new-features/39-enable-vulkan-1.4-features/0001-pvr-enable-the-features-of-Vulkan-1.4.patch) | 026, 027, 028, 032, 034, 038 | 117, 126 | 1 | Expose feature bits. Defer any bit whose implementation moves later. |
| 128 | `N/57-enable-fragment-subgroups/0001` | [03/40/0001](03-patches-new-features/40-enable-fragment-subgroups/0001-pvr-enable-subgroups-in-fragment-shaders-and-quad-op.patch) | 060 | — | 1 | Expose fragment subgroups. |

### 04-patches-new-features-emulate

| ID | Original series / file | Export | Predecessors | Text matches | Files | Action |
|---|---|---|---|---|---:|---|
| 050 | `E/22-lines-and-polygons/0001` | [04/01/0001](04-patches-new-features-emulate/01-lines-and-polygons/0001-pvr-load-all-of-the-parameters-of-indirect-draws-tha.patch) | 043 | — | 1 | Unaligned indirect arguments for primitive assembly. |
| 051 | `E/22-lines-and-polygons/0002` | [04/01/0002](04-patches-new-features-emulate/01-lines-and-polygons/0002-pco-keep-the-interpolation-of-the-outputs-of-vertex-.patch) | — | — | 1 | Preserve vertex output interpolation before 052. |
| 052 | `E/22-lines-and-polygons/0003` | [04/01/0003](04-patches-new-features-emulate/01-lines-and-polygons/0003-pvr-pco-implement-the-line-rasterization-modes-and-p.patch) | 043, 044, 050, 051 | 042, 043, 044 | 15 | Line and polygon assembly before index bounds. |
| 053 | `E/23-capture-assembled-primitives/0001` | [04/02/0001](04-patches-new-features-emulate/02-capture-assembled-primitives/0001-pvr-capture-the-original-primitives-when-others-are-.patch) | 052 | 024, 036, 043, 052 | 4 | Capture original primitives before expanding them. |
| 054 | `E/24-long-strips/0001` | [04/03/0001](04-patches-new-features-emulate/03-long-strips/0001-pvr-pco-make-the-cost-of-long-strips-linear-when-the.patch) | 052, 053 | 052, 053 | 6 | Linear strip assembly before 107. |
| 055 | `E/25-bresenham-polygons/0001` | [04/04/0001](04-patches-new-features-emulate/04-bresenham-polygons/0001-pvr-pco-draw-the-Bresenham-lines-of-polygons.patch) | 052, 054 | 052 | 3 | Polygon Bresenham path. |
| 056 | `N/26-null-index-buffer/0001` | [04/05/0001](04-patches-new-features-emulate/05-null-index-buffer/0001-pvr-limit-the-indices-of-indirect-draws-without-an-i.patch) |028, 043, 052| 028 | 4 |Keep indirect null index handling after assembly.|
| 063 | `N/33-index-buffer-bounds/0001` | [04/06/0001](04-patches-new-features-emulate/06-index-buffer-bounds/0001-pvr-Don-t-read-indices-after-the-end-of-the-index-bu.patch) | 056 | 056 | 2 | Indirect bounds before 107. |
| 107 | `B/26-bind-index-buffer2-size/0001` | [04/07/0001](04-patches-new-features-emulate/07-bind-index-buffer2-size/0001-pvr-Respect-the-size-passed-to-vkCmdBindIndexBuffer2.patch) |028, 052, 054, 063| 052, 054, 063 | 2 |Apply binding size checks to all consumers together.|
| 057 | `N/27-xfb-16bit-outputs/0001` | [04/08/0001](04-patches-new-features-emulate/08-xfb-16bit-outputs/0001-pco-capture-16-bit-outputs-with-the-transform-feedba.patch) | 053 | 032, 052, 053 | 4 | 16-bit capture outputs. Keep XFB changes together. |
| 111 | `N/40-xfb-two-pass-overflow-queries/0001` | [04/09/0001](04-patches-new-features-emulate/09-xfb-two-pass-overflow-queries/0001-pvr-pdsc-two-pass-transform-feedback-overflow-and-ex.patch) | 053, 057 | — | 2 | Two-pass XFB queries. Keep timestamp paths in 036. |

### 05-patches-performance

| ID | Original series / file | Export | Predecessors | Text matches | Files | Action |
|---|---|---|---|---|---:|---|
| 068 | `R/01-pipeline-cache/0001` | [05/01/0001](05-patches-performance/01-pipeline-cache/0001-pvr-look-compiled-shaders-up-in-the-pipeline-cache.patch) | 024, 034, 044, 052, 053, 054 | 008, 024, 034, 044, 052, 053, 054 | 7 | Pipeline cache after assembly. |
| 071 | `R/03-multi-draw/0001` | [05/02/0001](05-patches-performance/02-multi-draw/0001-pvr-fix-gl_BaseVertex-of-consecutive-draws-and-draws.patch) | — | 053, 054 | 1 | Base vertex and empty instance fixes before multi-draw. |
| 072 | `R/03-multi-draw/0002` | [05/02/0002](05-patches-performance/02-multi-draw/0002-pvr-add-vkCmdDrawMultiEXT-and-vkCmdDrawMultiIndexedE.patch) | 071 | 043, 066, 070, 071 | 5 | Multi-draw implementation. |
| 073 | `R/04-ordered-attachments/0001` | [05/03/0001](05-patches-performance/03-ordered-attachments/0001-pvr-pco-read-the-color-attachments-in-rasterization-.patch) | 034 | 068 | 3 | Ordered color attachment reads. |
| 074 | `R/05-dynamic-states/0001` | [05/04/0001](05-patches-performance/04-dynamic-states/0001-pvr-compile-the-graphics-pipelines-from-the-state-of.patch) | 027, 034, 053, 066, 068 | 027, 034, 053, 054, 066, 068 | 2 | Runtime pipeline state. |
| 075 | `R/05-dynamic-states/0002` | [05/04/0002](05-patches-performance/04-dynamic-states/0002-pvr-compile-variants-for-the-dynamic-states-of-the-s.patch) | 052, 054, 068, 072, 074 | 052, 053, 054, 068, 072, 074 | 6 | Dynamic shader variants. |
| 076 | `R/05-dynamic-states/0003` | [05/04/0003](05-patches-performance/04-dynamic-states/0003-pvr-support-the-OpenGL-range-of-the-depth-clipping.patch) | 044, 052, 075 | 039, 044, 047, 052 | 4 | Depth clipping variants. |
| 077 | `R/05-dynamic-states/0004` | [05/04/0004](05-patches-performance/04-dynamic-states/0004-pvr-emit-the-state-again-when-any-dynamic-state-chan.patch) | 074, 075 | — | 1 | Re-emit changed dynamic state. |
| 078 | `R/06-first-instance/0001` | [05/05/0001](05-patches-performance/05-first-instance/0001-pvr-change-the-program-of-the-attributes-when-the-fi.patch) | 071, 077 | — | 1 | Restore attributes when first instance returns to zero. |
| 079 | `R/07-graphics-pipeline-library/0001` | [05/06/0001](05-patches-performance/06-graphics-pipeline-library/0001-pvr-support-the-libraries-of-graphics-pipelines.patch) | 068, 074, 075 | 024, 068, 074, 075 | 2 | Graphics pipeline libraries. |
| 080 | `R/08-render-fixes/0001` | [05/07/0001](05-patches-performance/07-render-fixes/0001-pvr-forget-the-dynamic-render-when-a-render-pass-beg.patch) | — | — | 1 | Reset stale dynamic rendering state. Recheck 108. |
| 081 | `R/08-render-fixes/0002` | [05/07/0002](05-patches-performance/07-render-fixes/0002-pvr-resolve-the-depth-of-more-than-one-render-of-a-r.patch) | 080 | — | 1 | Depth resolves across renders. |
| 082 | `R/08-render-fixes/0003` | [05/07/0003](05-patches-performance/07-render-fixes/0003-pvr-render-to-the-depth-of-a-level-of-an-image-that-.patch) | 081 | — | 1 | Nonzero mip depth targets. |
| 083 | `R/09-render-to-single-sampled/0001` | [05/08/0001](05-patches-performance/08-render-to-single-sampled/0001-pvr-support-multisampled-render-to-single-sampled.patch) | 080, 081, 082 | 001, 054, 075 | 6 | Multisampled render to single sample. |
| 084 | `R/10-fast-linking/0001` | [05/09/0001](05-patches-performance/09-fast-linking/0001-pco-fix-the-temps-of-vectors-when-registers-are-spil.patch) | 017 | — | 1 | Spilled vector temporaries before split compilation. |
| 085 | `R/10-fast-linking/0002` | [05/09/0002](05-patches-performance/09-fast-linking/0002-pco-nir-compile-shaders-in-parts.patch) | 025, 052, 059, 084 | 034, 042, 045, 052 | 12 | Compile shader parts. |
| 086 | `R/10-fast-linking/0003` | [05/09/0003](05-patches-performance/09-fast-linking/0003-pvr-link-the-libraries-of-graphics-pipelines-without.patch) | 068, 079, 085 | 068, 073, 074, 075, 079 | 3 | Fast library linking. |
| 087 | `R/11-fully-dynamic-states/0001` | [05/10/0001](05-patches-performance/10-fully-dynamic-states/0001-pvr-compile-the-blending-when-all-of-its-state-is-dy.patch) | 075, 077 | 075 | 1 | Dynamic blending. |
| 088 | `R/11-fully-dynamic-states/0002` | [05/10/0002](05-patches-performance/10-fully-dynamic-states/0002-pvr-start-transform-feedback-when-the-variant-is-kno.patch) | 053, 075, 087 | 053, 072, 075 | 3 | Variant-dependent transform feedback start. |
| 089 | `R/12-hidden-fragments/0001` | [05/11/0001](05-patches-performance/11-hidden-fragments/0001-pvr-upload-the-sample-mask-again-when-it-changes.patch) | 077 | 077 | 1 | Re-upload sample masks. |
| 090 | `R/12-hidden-fragments/0002` | [05/11/0002](05-patches-performance/11-hidden-fragments/0002-pvr-pco-let-the-hardware-skip-the-hidden-fragments.patch) | 005, 085, 089 | 085, 086 | 6 | Hidden-fragment optimization. |
| 091 | `R/13-render-setup/0001` | [05/12/0001](05-patches-performance/12-render-setup/0001-pvr-keep-the-end-of-tile-programs.patch) | — | 086 | 6 | Render program reuse. Keep context reset integration for 029. |
| 092 | `R/13-render-setup/0002` | [05/12/0002](05-patches-performance/12-render-setup/0002-pvr-reuse-the-datasets-of-the-render-targets.patch) | 047, 091 | 086, 091 | 5 | Render target dataset reuse. |
| 093 | `R/14-combined-samplers/0001` | [05/13/0001](05-patches-performance/13-combined-samplers/0001-pvr-pco-choose-the-border-color-in-combined-image-sa.patch) | 064 | 064 | 2 | Combined sampler border color. |
| 094 | `R/15-submit-without-waiting/0001` | [05/14/0001](05-patches-performance/14-submit-without-waiting/0001-pvr-don-t-wait-for-the-previous-submit-in-vkQueueSub.patch) | 037, 101 | 037 | 1 | Submission waits before 117. |
| 095 | `R/16-register-copies/0001` | [05/15/0001](05-patches-performance/15-register-copies/0001-pco-drop-no-op-copies-after-register-allocation.patch) | 007, 010 | — | 1 | Eliminate redundant copies. |
| 096 | `R/16-register-copies/0002` | [05/15/0002](05-patches-performance/15-register-copies/0002-pco-avoid-copies-around-virtual-registers.patch) | 017, 095 | — | 3 | Virtual register copies. |
| 112 | `N/41-geometry-shader/0001` | [05/16/0001](05-patches-performance/16-geometry-shader/0001-pvr-pco-zink-implement-native-hardware-geometryShade.patch) |044, 052, 057, 068, 074, 079, 085, 086| 044, 052, 053, 057, 066, 068, 074, 079, 085, 086 | 18 |Apply geometry support after pipeline integration.|
| 114 | `N/43-polygon-mode-point-size/0001` | [05/17/0001](05-patches-performance/17-polygon-mode-point-size/0001-pvr-pco-enable-polygonModePointSize.patch) | 052, 112 | 052 | 2 | Point size in emulated polygon modes. |
| 117 | `N/46-maintenance8-maintenance9/0001` | [05/18/0001](05-patches-performance/18-maintenance8-maintenance9/0001-pvr-pco-enable-VK_KHR_maintenance8-and-VK_KHR_mainte.patch) |030, 037, 094| 030, 037 | 3 |Apply maintenance8/9 after the queue rewrite.|
| 118 | `N/47-shader-object/0001` | [05/19/0001](05-patches-performance/19-shader-object/0001-pvr-implement-VK_EXT_shader_object.patch) | 075, 079, 083, 112, 113 | 075, 083 | 8 | Shader objects need dynamic variants. Keep after pipeline changes. |
| 121 | `N/50-enable-dynamic-states/0001` | [05/20/0001](05-patches-performance/20-enable-dynamic-states/0001-pvr-enable-the-rest-of-the-dynamic-states-and-VK_EXT.patch) | 074, 075, 076, 077, 087 | — | 1 | Expose dynamic states. |
| 122 | `N/51-enable-multi-draw/0001` | [05/21/0001](05-patches-performance/21-enable-multi-draw/0001-pvr-enable-VK_EXT_multi_draw-and-VK_EXT_rasterizatio.patch) | 072, 073 | 116 | 1 | Expose multi-draw. |
| 130 | `R/18-enable-graphics-pipeline-library/0001` | [05/22/0001](05-patches-performance/22-enable-graphics-pipeline-library/0001-pvr-enable-VK_EXT_graphics_pipeline_library.patch) | 079 | 072, 122 | 1 | Enable graphics pipeline libraries independently of cached BOs. |
| 131 | `R/19-enable-graphics-pipeline-library-fast-linking/0001` | [05/23/0001](05-patches-performance/23-enable-graphics-pipeline-library-fast-linking/0001-pvr-enable-graphicsPipelineLibraryFastLinking.patch) | 086, 130 | 130 | 1 | Advertise fast linking. |
| 132 | `R/20-enable-pixel-merging/0001` | [05/24/0001](05-patches-performance/24-enable-pixel-merging/0001-pvr-enable-the-merging-of-pixels.patch) | 118 | 118 | 1 | Restore disabled pixel merging. Preserve the actual diff. |

### 07-patches-new-features-UAPI1.2

| ID | Original series / file | Export | Predecessors | Text matches | Files | Action |
|---|---|---|---|---|---:|---|
| 029 | `U/06-lost-contexts/0001` | [07/01/0001](07-patches-new-features-UAPI1.2/01-lost-contexts/0001-pvr-report-lost-contexts.patch) | — | — | 11 | UAPI 1.2 context state. Integrate the graphics-context guard from 115. |
| 133 | `U/01-queue-sparse-binds/0001` | [07/02/0001](07-patches-new-features-UAPI1.2/02-queue-sparse-binds/0001-pvr-let-the-kernel-do-sparse-binds-in-the-order-of-t.patch) | 029, 037, 049, 094 | 037, 049, 070 | 9 | Add queued sparse binds with fallback. Keep shim changes independent of 035. |

### 09-patches-performance-UAPI1.2

| ID | Original series / file | Export | Predecessors | Text matches | Files | Action |
|---|---|---|---|---|---:|---|
| 069 | `R/02-cached-memory/0001` | [09/01/0001](09-patches-performance-UAPI1.2/01-cached-memory/0001-util-add-cache-operations-for-RISC-V.patch) | — | — | 5 | RISC-V cache operations. Keep immediately before 070. |
| 070 | `R/02-cached-memory/0002` | [09/01/0002](09-patches-performance-UAPI1.2/01-cached-memory/0002-pvr-support-memory-that-is-cached-on-the-CPU.patch) | 029, 041, 069, 133 | 037, 041 | 7 | UAPI cached BO creation. Rebase on queued binds. |
| 129 | `R/17-enable-cached-memory/0001` | [09/02/0001](09-patches-performance-UAPI1.2/02-enable-cached-memory/0001-pvr-enable-the-memory-that-is-cached-on-the-CPU.patch) | 069, 070 | — | 1 | Expose cached memory only when both checks pass. |

### 11-patches-new-features-UAPI1.3-FWIF1.2

| ID | Original series / file | Export | Predecessors | Text matches | Files | Action |
|---|---|---|---|---|---:|---|
| 035 | `T/12-timestamps/0001` | [11/01/0001](11-patches-new-features-UAPI1.3-FWIF1.2/01-timestamps/0001-pvr-drm-shim-report-the-version-1.3-of-the-driver.patch) | 029 | — | 1 | Shim advertises DRM 1.3 and FWIF 1.2. Keep the VM_BIND entry from 133. |
| 036 | `T/12-timestamps/0002` | [11/01/0002](11-patches-new-features-UAPI1.3-FWIF1.2/01-timestamps/0002-pvr-implement-timestamp-queries.patch) | 035, 039, 111, 115, 133 | 001, 030 | 15 | Port the timestamp path onto the final query, queue and DRM code. |

### 14-patches-platform-UAPI1.3-FWIF1.2

| ID | Original series / file | Export | Predecessors | Text matches | Files | Action |
|---|---|---|---|---|---:|---|
| 134 | `P/03-report-vulkan-1.4/0001` | [14/01/0001](14-patches-platform-UAPI1.3-FWIF1.2/01-report-vulkan-1.4/0001-pvr-report-Vulkan-1.4-for-BXE-2-32-and-BXM-4-64.patch) | 036, 120, 126, 127 | — | 1 | Preserve BVNC selection, timestamp gate and fallback. |
