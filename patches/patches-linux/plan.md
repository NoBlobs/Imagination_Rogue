# Linux patch series reorganization

The original Phase A profiles passed replay and cross-builds. The revised order has been replayed on v7.4. The [application script](apply-patches.py) reads the [ordered manifest](series). The [migration map](migration.tsv) preserves every original ID and path. Folder 04 contains opt-in Phase B candidates. Hardware qualification is still pending.

## Baseline and checkpoints

Use Linux v7.4 at `87b69755cfd30f028f8f8822a7f1ea88036f7d88`. IDs 01–66 refer permanently to the original 66-patch dry-run order with `--uapi 1.3`. ID 14 now enables the GPU by default in `k3.dtsi` by omitting `status`. The Pico-ITX override (15) was retired. The 65-patch baseline keeps the original IDs. The 1.2 selection also omits 55 and 59–62. The two original trees differ in 25 files (+1270, −20).

Counts exclude optional promotions in 04. The default path ends at 07. Select `--until 08` to include HCS on top of the BVNC-specific fragment policy.

| Last numbered folder | Patches with extras | UAPI / FWIF | Mesa checkpoint | Git tree with extras |
|---|---:|---|---|---|
| 03 | 55 | 1.1 / 1.1 | 02 or 06 | `77bf86975bbb240f4509c889823a7106d56289e9` |
| 05 | 59 | 1.2 / 1.1 | 10 | `a8aa20904c1ef7f7384f792b605c6f667d26d9e6` |
| 06 | 63 | 1.2 / 1.2 | 10 | `389777c0b2b0db34e068c4128b7173b010fb32d8` |
| 07 | 64 | 1.3 / 1.2 | 14 | `02c232696673aac546afe6fd00202d64b8ab05ce` |
| 08 | 65 | 1.3 / 1.2 | 14 | `f28c0a30a7cd9d2afda6085d78e700d69526226d` |

Mesa pairings are test targets. Vulkan advertisement and CTS results require separate validation.

### PowerVR without board extras

| Last folder | Patches | Git tree without extras |
|---|---:|---|
| 03 | 26 | `e282b0ac3b44d48a1febe914057b8b287ea6ffc5` |
| 05 | 30 | `69ecd5ca5989ad003a0308ffaa569a2f4e452661` |
| 06 | 34 | `7eb702e3767bfbc8646277422a362cc1bb74fd76` |
| 07 | 35 | `336494aede4ae5f6c2a548431064570f5929f6a7` |
| 08 | 36 | `b6894c445aab22b6c3e220f820eb9483fe044af6` |

## Application order

Finish each folder before starting the next. Reset numbered series directories to 01 in each folder, retain descriptive suffixes and keep the four-digit file order within each series. Preserve nested b4 directories, provenance and explicit series order.

| Folder | Count | Original IDs in application order |
|---|---:|---|
| `00-patches-community-pvr` | 1 | 40 |
| `01-patches-enable` | 12 | 05, 13, 01, 02, 03, 04, 07, 14, 06, 17, 18, 08 |
| `02-patches-bugs-fix` | 12 | 43, 44, 45, 46, 47, 48, 49, 51, 57, 56, 58, 63 |
| `03-patches-new-features` | 1 | 41 |
| `04-patches-supported` | 2 optional | One per BVNC, selected by `--supported` |
| `05-patches-new-features-UAPI1.2` | 4 | 50, 52, 53, 54 |
| `06-patches-performance-FWIF1.2` | 4 | 59, 60 (includes internal parts of 55), 61, 62 |
| `07-patches-new-features-UAPI1.3-FWIF1.2` | 1 | 55 (remaining changes) |
| `08-patches-experimental` | 1 optional | 42 (HCS deadline) |

### 04-patches-supported — validation per GPU

Two candidate patches are available directly under `04-patches-supported/`. Both are pending hardware validation. Neither has an original patch ID. Keep experimental recognition in 01 and common fixes in 02.

| Candidate file | Target | BVNC | Initial test board |
|---|---|---|---|
| `0001-drm-imagination-promote-bxe-2-32-to-supported.patch` | K1 BXE-2-32 MC1 | `36.29.52.182` | Banana Pi BPI-F3 |
| `0002-drm-imagination-promote-bxm-4-64-to-supported.patch` | K3 BXM-4-64 MC1 | `36.56.104.183` | K3 Pico-ITX |

Each patch moves only its own BVNC to `PVR_GPU_SUPPORTED` in `pvr_gpu_support_level()` in `pvr_device.c` and updates the support list in `pvr_drv.c`. Preserve firmware declarations, UAPI, FWIF and the checks for all other cores. The script inserts them after 00 → 01 → 02 → 03. The K3-only selection uses a separate mail rendering to preserve the experimental K1 case. See the [application details and verified trees](04-patches-supported/README.md). Publish only validated promotions. A pending GPU stays experimental and does not block the other.

These are project acceptance criteria informed by the [BXM-4-64 promotion precedent](https://kernel.googlesource.com/pub/scm/linux/kernel/git/mkl/linux-can/+/e55fead22ff9ee047ab9f1903860c4b43043514e) and the [upstream discussion of experimental support](https://lkml.iu.edu/2612.2/01825.html). They do not establish a universal CTS threshold or certify Vulkan conformance.

1. **Reproducible baseline.** Record the board, detected BVNC, kernel commit and config, DTB, Mesa revision, firmware filename, version and checksum. Confirm matching firmware availability in `linux-firmware` for upstream submission. Start with UAPI 1.1, FWIF 1.1 and the existing board clock, before performance or scheduler changes.
2. **Probe and isolation.** Compare the experimental baseline with `exp_hw_support=1` against the candidate with the parameter omitted. Verify cold boot, module reload, firmware initialization, render node creation and Vulkan device enumeration. With only one promotion applied, verify that the other BVNC still requires opt-in.
3. **Rendering and CTS.** Run graphics and compute workloads and the Vulkan CTS applicable to the advertised API, initially targeting Vulkan 1.2. Record the CTS version, command, pass, fail, skip and timeout counts, and logs. Require no new failures against the baseline. Investigate and document every remaining failure. Block promotion on unexplained failures or unresolved driver or firmware defects affecting reliable use.
4. **Stability and recovery.** Exercise sustained concurrent workloads, memory pressure, repeated runtime suspend and resume, process exit with queued jobs, unbind with open files and controlled GPU reset. Verify recovery with a fresh submission. Require no unexpected hangs, leaked resources, corruption, kernel warnings or unrecovered faults.
5. **Review and maintenance.** Attach the per-board results, known limitations and regression coverage to each submission. Identify a maintenance contact and verify that the tested support needs no pending interface changes. Repeat on the target DRM tree before submission.

After validation, record new hashes for each selected promotion set. Compare against the matching Phase A checkpoint and limit the delta to the two driver files above. Each promotion adds one patch to every subsequent checkpoint. With both, the full series has 38 numbered patches and 29 extras (67 total).

### Unnumbered board extras

Keep all board extras under a single unnumbered `EXTRA/` directory. Preserve the 20 community patches under `community/` and the 9 project integration patches under `local/`. Keep the rebased K3 display defconfig (35) in `local/` and retain its upstream attribution.

Apply these leaf folders after the selected PowerVR checkpoint in the listed order for full-tree parity. The Phase A numbered series has 36 patches and needs none of these 29 board patches to apply. The manifest interleaves the two origins. Finish each leaf folder before moving to the next. K1 display uses K3 display build context and follows the K1 EEPROM edits. Individual extras may depend on earlier extras. Include UFS when the K3 root filesystem requires it.

| Folder | Count | Original IDs in application order |
|---|---:|---|
| `EXTRA/community/k1-eeprom` | 2 | 09, 10 |
| `EXTRA/community/k3-ufs` | 2 | 11, 12 |
| `EXTRA/local/k3-ufs` | 2 | 16, 36 |
| `EXTRA/community/k3-display` | 16 | 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34 |
| `EXTRA/local/k3-display` | 3 | 35, 37, 38 |
| `EXTRA/local/k3-usb` | 1 | 39 |
| `EXTRA/local/k1-display` | 3 | 64, 65, 66 |

### Hardware testing and upstream submission

Use `00-patches-community-pvr` as the common base for developing and testing fixes. It tracks pending community changes to the PowerVR driver, currently the FW_INFO query (40). When updating Linux, check which changes have landed and apply only the outstanding ones. Revalidate the fixes whenever the queue changes.

For upstream review, apply `02-patches-bugs-fix` on top of 00 and submit only the fixes. Identify any pending prerequisites in the cover letter. Keep the local BVNC additions, platform changes and scheduler controls out of this series.

For local testing, apply 00 → 01 → 02. Folder 01 adds experimental recognition of the K1 BXE-2-32 (05) and K3 BXM-4-64 (13). Use `exp_hw_support=1` with matching firmware and PowerVR enabled. Folder 01 includes shared CCU and power domain support (01–04), the RISC-V defconfig module selections (07), the K3 SoC GPU node (14) and the K1 GPU node (06). Test probe and rendering at the assigned initial rates of 819.2 MHz on K1 and 1 GHz on K3. Compare the same board setup with and without 02.

| Verified selection | Git tree on v7.4 |
|---|---|
| 00 | `caf9950efe54a4659f4dd17af563e20662deea6f` |
| 00 + 02 (upstream review) | `fa22ba781d226ba12b28d677c2f0abdb33b3105c` |
| 01 alone (enablement submission) | `39c1a01b52cf16872caa03a3e17f62239a01ddb6` |
| 00 + 01 | `4a9d0295277c59592954e4da1bd4ce4e98ee67ed` |
| 00 + 01 + 02 | `e5bd1de68181849f618ed5c168865b258f478340` |

- IDs 43–49 and 51 each passed an independent `git apply --cached --check` on v7.4 plus 00. They can be reviewed separately. The ordering of 48 after 45 and 46 is conservative.
- ID 57 needs the context from 47 in `pvr_power.c`. The pair 47 → 57 applied with no other prerequisite. Keep them together when submitting the current diffs.
- All twelve adapted fixes applied without a three-way merge in both selections. Verify both trees after reorganizing.
- Before submission, retest against the target DRM maintainer tree and build the driver without the project additions. Application checks alone do not establish runtime correctness.

### Moving all common fixes into 02

The original diffs for 56, 58 and 63 do not apply as written. Rebase them in that order after 57. The Diff column below records original hunk dependencies. The Keep after column describes the new series.

| Original ID | Changes to carry in the revised patch |
|---|---|
| 56 | Keep open-file lifetime management, deferred release, job cancellation and DMA teardown. Hold the DRM device reference for userspace VM contexts on the original VM layout. Omit references to the future context-state ioctl and VM_BIND scheduler. |
| 58 | Place FWCCB work beside the scheduler workqueue without relying on the VM_BIND field. Bring the generic `pvr_fwccb_is_empty()` helper, declaration and paired release/acquire ordering forward from 50. An initial RISC-V build caught the missing helper. |
| 63 | Rebase the context reaper and queue drain on the original context and fence paths. Keep `atomic_dec_and_wake_up()` when 50 later adds reset handling. |
| 50 | Add the reset-specific handling and documentation around the existing FWCCB helper. Protect GET_CONTEXT_STATE with `drm_dev_enter()` and `drm_dev_exit()` from introduction. Preserve the reaper and its wakeup. |
| 53 | Refresh only the include context in `pvr_vm.c` around `drm_drv.h`. |
| 54 | Include all VM_BIND-specific adaptations here. Finalize the bind scheduler during device release, preserve probe error unwinding, guard bind execution against unplug with DRM enter/exit and return `-ENODEV` when unavailable. Schedule cleanup on `pvr_release_wq` because it may drop the final device reference. |

The rehearsal used temporary diffs outside this repository. The 12 fixes leave the public UAPI unchanged at 1.1. The RISC-V cross-build used v7.4 defconfig with DRM enabled and DRM_POWERVR=m. The driver linked as `powervr.o` after each of the three rebased fixes on the review base and after the complete local fix series. Further builds passed after 50, 53 and 54. The revised 54 was derived from the remaining diff to the 1.2 reference and checked against the original VM_BIND changes. Checkpoints 02 and 05 intentionally change because the fixes arrive earlier. The numbered and full trees from 06 onward retain their reference hashes. Before submission, test unbind with open files, IRQ activity during runtime suspend and process exit with pending jobs, both before and after VM_BIND.

### Ordering decisions

- Apply shared CCU, power and defconfig work once. K3 display registration (29) supplies the DRM build context for K1 (64). Keep defconfig edits in order 07 → 35 → 66. Test complete checkpoints for working GPUs.
- Keep all twelve files directly under `01-patches-enable/`, with no series subdirectory. Apply `0001-drm-imagination-enable-bxe-2-32.patch` (05) before `0002-drm-imagination-enable-bxm-4-64.patch` (13) because they edit the same tables. Move the firmware boot fix (51) and hard reset (57) into the common fixes. Both work before the 1.2 additions.
- Folder 01 ends with the K3 clock gate fix (17) with the rate changes for K3 (18, 1 GHz) and K1 (08, 819.2 MHz). Apply 17 before changing the K3 rate. Submit the clock changes with enablement.
- Keep 41 in 03. Enable fragment preemption only for BVNC 36.29.52.182 and 36.56.104.183 by default. Allow a boot-time override with `powervr.ctx_switch`. Rebase 62 without HCS, then apply 42 only in 08 after the counter buffer initialization patch. Its default deadline is zero.
- Keep the driver header progression 50 → 52 → 54 → 55. Apply VM preparation before VM_BIND.
- Apply FWIF 1.2 performance support in 06 while keeping UAPI 1.2. Expose job timestamps to userspace only in 07.

### Separating firmware timing from job timestamps

1. After 59, move the internal timing changes from 55 into 60. Include the changes to `pvr_fw.h` and `pvr_fw_info.h` and all hunks in `pvr_fw.c` except the one in `pvr_fw_info_get()`. This supplies the utilization buffer mapping, timestamp capability check and clock correlation used by devfreq. Export one cumulative patch for 60. Keep 61 and 62 in order.
2. In 07 retain the UAPI version bump, public header, FW_INFO advertisement, job and queue handling and POST_TIMESTAMP payload in 55. The original diff dependency of 60 on 55 is internal to the revised 60.
3. Check that 05 and 06 have identical `include/uapi/` and `pvr_drv.h`. Apply 55 in 07 and verify that 08 changes only `pvr_fw.c`.

## Dependency inventory

Read rows in application order. Each original series label links to the current patch file. Target means folder / local series / file, except for folder 01 where it means folder / file. **Keep after** lists functional prerequisites and conservative integration choices, including binding, configuration and series order. **Diff** lists earlier IDs that made a file hunk apply in the original sequence. For each shared path, the probe tried a later file diff immediately before and after an earlier edit. A transition from failure to success identifies context sensitivity. It cannot establish a minimal semantic dependency graph. A dash means no predecessor identified in that column. Transitive edges are generally omitted.

| ID | Original series / file | Target | Keep after | Diff | Purpose |
|---|---|---|---|---|---|
| 40 | [01-fw-info-query/0001](<00-patches-community-pvr/01-fw-info-query/v5_20261106_brajesh_gupta_drm_imagination_support_for_querying_firmware_information.patches/0001_drm_imagination_support_for_querying_firmware_information.patch>) | `00/01/0001` | — | — | Add FW_INFO query for UAPI 1.1 |
| 05 | [03-pvr-bxe-2-32/0001](<01-patches-enable/0001-drm-imagination-Add-BXE-2-32-MC1-as-experimental.patch>) | `01/0001` | — | — | Recognize BXE-2-32 BVNC |
| 13 | [04-pvr-bxm-4-64/0001](<01-patches-enable/0002-drm-imagination-Add-BXM-4-64-MC1-36.56.104.183-as-ex.patch>) | `01/0002` | 05 | 05 | Extend the same device tables for BXM-4-64 |
| 01 | [01-clk-pm-aux/0001](<01-patches-enable/0003-clk-spacemit-rename-to-generic-ccu-aux-register-func.patch>) | `01/0003` | — | — | Generalize CCU auxiliary registration |
| 02 | [01-clk-pm-aux/0002](<01-patches-enable/0004-clk-spacemit-register-pm-domain-auxiliary-driver.patch>) | `01/0004` | 01 | — | Register PM domain auxiliary devices |
| 03 | [02-power-domain/0001](<01-patches-enable/0005-dt-bindings-power-spacemit-Add-power-domain-controll.patch>) | `01/0005` | — | — | Define K1 and K3 power domain IDs |
| 04 | [02-power-domain/0002](<01-patches-enable/0006-pmdomain-spacemit-Add-power-domain-driver.patch>) | `01/0006` | 02, 03 | — | Implement shared power domains |
| 07 | [05-defconfig/0001](<01-patches-enable/0007-riscv-defconfig-Enable-SpacemiT-PM-domains-and-Power.patch>) | `01/0007` | 04 | — | Enable PM domains and PowerVR |
| 14 | [05-k3-gpu-dts/0001](<01-patches-enable/0008-riscv-dts-spacemit-k3-Add-GPU-node.patch>) | `01/0008` | 03, 04 | — | Enable GPU by default on K3 |
| 06 | [04-k1-gpu-dts/0001](<01-patches-enable/0009-riscv-dts-spacemit-k1-add-PowerVR-GPU-device-node.patch>) | `01/0009` | 03, 04 | — | Wire K1 GPU clocks and power |
| 17 | [08-k3-gpu-clock/0001](<01-patches-enable/0010-clk-spacemit-k3-Run-the-GPU-clock-while-its-rate-cha.patch>) | `01/0010` | 02 | — | Keep GPU gate running during rate changes |
| 18 | [08-k3-gpu-clock/0002](<01-patches-enable/0011-riscv-dts-spacemit-k3-run-the-GPU-at-1-GHz.patch>) | `01/0011` | 14, 17 | 14 | Assign K3 GPU clock at 1 GHz |
| 08 | [06-k1-gpu-clock/0001](<01-patches-enable/0012-riscv-dts-spacemit-k1-run-the-GPU-at-819.2-MHz.patch>) | `01/0012` | 06 | 06 | Assign K1 GPU clock at 819.2 MHz |
| 43 | [01-job-cmd-double-free/0001](<02-patches-bugs-fix/01-job-cmd-double-free/0001-drm-imagination-Fix-double-free-of-job-cmd-on-a-malf.patch>) | `02/01/0001` | — | — | Fix job command double free |
| 44 | [02-sync-null-syncobj/0001](<02-patches-bugs-fix/02-sync-null-syncobj/0001-drm-imagination-Fix-NULL-dereference-when-a-signal-o.patch>) | `02/02/0001` | — | — | Reject missing sync objects |
| 45 | [03-runtime-idle-after-irq/0001](<02-patches-bugs-fix/03-runtime-idle-after-irq/0001-drm-imagination-Re-check-runtime-idle-after-a-firmwa.patch>) | `02/03/0001` | — | — | Recheck runtime idle after IRQ |
| 46 | [04-hwrt-layer-limit/0001](<02-patches-bugs-fix/04-hwrt-layer-limit/0001-drm-imagination-Bound-the-layer-count-of-an-HWRT-dat.patch>) | `02/04/0001` | — | — | Bound HWRT layers |
| 47 | [05-stop-gpu-before-free/0001](<02-patches-bugs-fix/05-stop-gpu-before-free/0001-drm-imagination-Stop-the-GPU-before-freeing-the-firm.patch>) | `02/05/0001` | — | — | Stop GPU before releasing firmware memory |
| 48 | [06-power-between-geometry-and-fragment/0001](<02-patches-bugs-fix/06-power-between-geometry-and-fragment/0001-drm-imagination-Keep-the-GPU-on-between-geometry-and.patch>) | `02/06/0001` | 45, 46 | — | Hold power across geometry and fragment |
| 49 | [07-mmu-flush-race/0001](<02-patches-bugs-fix/07-mmu-flush-race/0001-drm-imagination-Wait-for-MMU-flushes-that-another-th.patch>) | `02/07/0001` | — | — | Serialize MMU flushes |
| 51 | [02-wait-for-fw-boot/0001](<02-patches-bugs-fix/08-wait-for-fw-boot/0001-drm-imagination-Wait-for-the-firmware-on-each-boot.patch>) | `02/08/0001` | — | — | Wait for firmware boot on each resume |
| 57 | [09-hard-reset-of-a-hung-gpu/0001](<02-patches-bugs-fix/09-hard-reset-of-a-hung-gpu/0001-drm-imagination-Do-not-give-up-the-hard-reset-of-a-G.patch>) | `02/09/0001` | 47 | 47 | Hard reset hung GPU |
| 56 | [08-unbind-while-in-use/0001](<02-patches-bugs-fix/10-unbind-while-in-use/0001-drm-imagination-Survive-an-unbind-while-files-are-op.patch>) | `02/10/0001` | 47, 57 | 54 | Handle unbind with open files |
| 58 | [10-irq-handler-waits-for-suspend/0001](<02-patches-bugs-fix/11-irq-handler-waits-for-suspend/0001-drm-imagination-Do-not-wait-for-a-runtime-suspend-in.patch>) | `02/11/0001` | 45, 56 | 54 | Coordinate IRQ handling with suspend and check FWCCB occupancy |
| 63 | [11-close-with-running-jobs/0001](<02-patches-bugs-fix/12-close-with-running-jobs/0001-drm-imagination-Keep-the-memory-of-a-closed-file-unt.patch>) | `02/12/0001` | 56 | 50, 56 | Drain or cancel pending work on close |
| 41 | [01-ctx-switch/0001](<03-patches-new-features/01-ctx-switch/0001-drm-imagination-Enable-fragment-preemption-on-K1-and-K3.patch>) | `03/01/0001` | 40 | — | Enable fragment preemption on K1 and K3 |
| 50 | [01-context-state/0001](<05-patches-new-features-UAPI1.2/01-context-state/0001-drm-imagination-Report-lost-contexts-to-userspace.patch>) | `05/01/0001` | 40, 56, 58, 63 | 40 | Report lost contexts in UAPI 1.2 |
| 52 | [04-cached-memory/0001](<05-patches-new-features-UAPI1.2/02-cached-memory/0001-drm-imagination-Let-userspace-ask-for-memory-that-is.patch>) | `05/02/0001` | 50 | 50 | Add cached BO flag |
| 53 | [05-vm-bind/0001](<05-patches-new-features-UAPI1.2/03-vm-bind/0001-drm-imagination-Prepare-the-VM-code-for-asynchronous.patch>) | `05/03/0001` | 49, 56 | — | Prepare VM operations |
| 54 | [05-vm-bind/0002](<05-patches-new-features-UAPI1.2/03-vm-bind/0002-drm-imagination-Add-an-ioctl-for-asynchronous-binds.patch>) | `05/03/0002` | 44, 50, 52, 53, 56, 58 | 50, 52, 53 | Expose VM_BIND with unplug-safe teardown |
| 59 | [01-dvfs/0001](<06-patches-performance-FWIF1.2/01-dvfs/0001-dt-bindings-gpu-img-powervr-rogue-Allow-an-OPP-table.patch>) | `06/01/0001` | — | — | Allow GPU OPP tables in binding |
| 60 | [01-dvfs/0002](<06-patches-performance-FWIF1.2/01-dvfs/0002-drm-imagination-Change-the-core-clock-with-the-load.patch>) | `06/01/0002` | 51, 56 | 51, 55, 56 | Include internal timing from 55 and integrate devfreq with firmware and clocks |
| 61 | [01-dvfs/0003](<06-patches-performance-FWIF1.2/01-dvfs/0003-riscv-dts-spacemit-k1-Add-the-operating-points-of-th.patch>) | `06/01/0003` | 08, 59, 60 | 08 | Supply K1 GPU operating points |
| 62 | [02-performance-counters/0001](<06-patches-performance-FWIF1.2/02-performance-counters/0001-drm-imagination-Add-performance-counters.patch>) | `06/02/0001` | 60 | 60 | Expose firmware performance counters via debugfs |
| 55 | [03-job-timestamp/0001](<07-patches-new-features-UAPI1.3-FWIF1.2/01-job-timestamp/0001-drm-imagination-Add-timestamps-to-the-jobs.patch>) | `07/01/0001` | 40, 54, 60 | 40, 54 | Expose job timestamps and advance UAPI to 1.3 |
| 42 | [01-hcs-deadline-ms/0001](<08-patches-experimental/01-hcs-deadline-ms/0001-drm-imagination-Add-hcs_deadline_ms-module-parameter.patch>) | `08/01/0001` | 41, 62 | 41 | Expose HCS deadline control |
| 09 | [05-bpif3-eeprom-mac/0001](<EXTRA/community/k1-eeprom/01-bpif3-eeprom-mac/0001-riscv-dts-spacemit-k1-bananapi-f3-Use-the-EEPROM-MAC.patch>) | `EXTRA/community/k1-eeprom/01/0001` | — | — | Read BPI-F3 MAC from EEPROM |
| 10 | [05-bpif3-eeprom-mac/0002](<EXTRA/community/k1-eeprom/01-bpif3-eeprom-mac/0002-riscv-defconfig-Enable-the-AT24-EEPROM-and-ONIE-TLV-.patch>) | `EXTRA/community/k1-eeprom/01/0002` | 09 | — | Enable AT24 and ONIE layout |
| 11 | [07-ufs/0001](<EXTRA/community/k3-ufs/01-ufs/v11_20261210_dlan_add_ufs_host_driver_support_for_spacemit_k3_soc.patches/0001_scsi_ufs_spacemit_dt_bindings_add_ufs_controller_for_k3_soc.patch>) | `EXTRA/community/k3-ufs/01/0001` | — | — | Describe K3 UFS host |
| 12 | [07-ufs/0002](<EXTRA/community/k3-ufs/01-ufs/v11_20261210_dlan_add_ufs_host_driver_support_for_spacemit_k3_soc.patches/0002_scsi_ufs_spacemit_k3_add_ufs_host_controller_driver.patch>) | `EXTRA/community/k3-ufs/01/0002` | 11 | — | Add UFS host driver |
| 16 | [07-k3-ufs-dts/0001](<EXTRA/local/k3-ufs/01-k3-ufs-dts/0001-riscv-dts-spacemit-k3-Add-UFS-controller-and-enable-.patch>) | `EXTRA/local/k3-ufs/01/0001` | 11, 12, 14 | 14 | Wire K3 UFS for root storage |
| 36 | [10-k3-ufs-defconfig/0001](<EXTRA/local/k3-ufs/02-k3-ufs-defconfig/0001-riscv-defconfig-Enable-the-SpacemiT-UFS-host-driver.patch>) | `EXTRA/local/k3-ufs/02/0001` | 12, 16 | — | Enable UFS in defconfig |
| 19 | [10-display-clk/0001](<EXTRA/community/k3-display/01-display-clk/0001-clk-spacemit-k3-parent-eDP-DP-pixel-clock-to-the-PHY-PLL.patch>) | `EXTRA/community/k3-display/01/0001` | 02 | — | Provide DP pixel clock parents |
| 20 | [08-display/0001](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0001_dt_bindings_display_spacemit_add_k3_saturn_dpu_controller.patch>) | `EXTRA/community/k3-display/02/0001` | — | — | Define Saturn DPU binding |
| 21 | [08-display/0002](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0002_dt_bindings_phy_add_spacemit_k3_innosilicon_dp_phy.patch>) | `EXTRA/community/k3-display/02/0002` | — | — | Define DP PHY binding |
| 22 | [08-display/0003](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0003_dt_bindings_display_spacemit_add_k3_innosilicon_dp_edp_controller.patch>) | `EXTRA/community/k3-display/02/0003` | — | — | Define DP controller binding |
| 23 | [08-display/0004](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0004_dt_bindings_soc_spacemit_allow_edp_dp_phy_pll_pixel_clocks_on_k3_apmu.patch>) | `EXTRA/community/k3-display/02/0004` | — | — | Describe APMU PLLs |
| 24 | [08-display/0005](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0005_phy_spacemit_add_innosilicon_dp_tx_phy_driver.patch>) | `EXTRA/community/k3-display/02/0005` | 21 | — | Implement Inno PHY |
| 25 | [08-display/0006](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0006_drm_spacemit_add_saturn_dpu_register_model.patch>) | `EXTRA/community/k3-display/02/0006` | — | — | Define DPU registers |
| 26 | [08-display/0007](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0007_drm_spacemit_add_saturn_dpu_core_types_cmdlist_and_display_mmu.patch>) | `EXTRA/community/k3-display/02/0007` | 25 | — | Introduce core types, command lists and MMU |
| 27 | [08-display/0008](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0008_drm_spacemit_add_saturn_dpu_hardware_backend.patch>) | `EXTRA/community/k3-display/02/0008` | 25, 26 | — | Implement Saturn backend |
| 28 | [08-display/0009](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0009_drm_spacemit_add_saturn_dpu_kms_pipeline.patch>) | `EXTRA/community/k3-display/02/0009` | 26, 27 | — | Implement KMS |
| 29 | [08-display/0010](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0010_drm_spacemit_add_saturn_dpu_drm_device_driver.patch>) | `EXTRA/community/k3-display/02/0010` | 26, 27, 28 | — | Register DPU and integrate build |
| 30 | [08-display/0011](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0011_drm_spacemit_add_innosilicon_dp_edp_controller_bridge_driver.patch>) | `EXTRA/community/k3-display/02/0011` | 22, 24, 26, 28, 29 | 26, 28, 29 | Integrate DP bridge |
| 31 | [08-display/0012](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0012_maintainers_add_spacemit_k3_display_driver_entry.patch>) | `EXTRA/community/k3-display/02/0012` | 29, 30 | — | Record display maintainers |
| 32 | [08-display/0013](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0013_riscv_dts_spacemit_k3_add_display_nodes.patch>) | `EXTRA/community/k3-display/02/0013` | 19, 20, 21, 22, 23, 24, 29, 30 | — | Describe K3 display pipeline |
| 33 | [08-display/0014](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0014_riscv_dts_spacemit_k3_pico_itx_enable_the_displayport_output.patch>) | `EXTRA/community/k3-display/02/0014` | 32 | — | Enable Pico display |
| 34 | [08-display/0015](<EXTRA/community/k3-display/02-display/v4_20261129_codykang_hk_drm_spacemit_add_spacemit_k3_display_support.patches/0015_riscv_dts_spacemit_k3_com260_ifx_enable_the_displayport_output.patch>) | `EXTRA/community/k3-display/02/0015` | 32, 33 | 33 | Enable COM260 IFX display and pin control |
| 35 | [09-k3-display-defconfig/0001](<EXTRA/local/k3-display/01-k3-display-defconfig/0001-riscv-defconfig-spacemit-k3-enable-display-driver.patch>) | `EXTRA/local/k3-display/01/0001` | 07, 29, 30, 34 | 07 | Enable K3 display using rebased defconfig |
| 37 | [11-k3-display-power-domains/0001](<EXTRA/local/k3-display/02-k3-display-power-domains/0001-dt-bindings-display-spacemit-Allow-power-domains-for.patch>) | `EXTRA/local/k3-display/02/0001` | 20, 22 | 20, 22 | Allow display power domains in schemas |
| 38 | [11-k3-display-power-domains/0002](<EXTRA/local/k3-display/02-k3-display-power-domains/0002-riscv-dts-spacemit-k3-Add-the-power-domains-of-the-d.patch>) | `EXTRA/local/k3-display/02/0002` | 03, 04, 32, 37 | 32 | Wire display power domains |
| 39 | [12-k3-usb-defconfig/0001](<EXTRA/local/k3-usb/01-k3-usb-defconfig/0001-riscv-defconfig-Enable-the-USB-of-the-SpacemiT-K3.patch>) | `EXTRA/local/k3-usb/01/0001` | — | — | Enable USB DWC3 and PHY modules |
| 64 | [07-k1-display/0001](<EXTRA/local/k1-display/01-k1-display/0001-drm-spacemit-k1-add-SpacemiT-K1-Saturn-display-drive.patch>) | `EXTRA/local/k1-display/01/0001` | 29 | 29 | Register K1 display alongside K3 |
| 65 | [07-k1-display/0002](<EXTRA/local/k1-display/01-k1-display/0002-riscv-dts-spacemit-add-K1-HDMI-display-nodes-and-ena.patch>) | `EXTRA/local/k1-display/01/0002` | 03, 04, 06, 08, 09, 64 | 61 | Wire K1 HDMI independently of OPP |
| 66 | [07-k1-display/0003](<EXTRA/local/k1-display/01-k1-display/0003-riscv-defconfig-spacemit-k1-enable-HDMI-display-driv.patch>) | `EXTRA/local/k1-display/01/0003` | 35, 64, 65 | 35 | Enable K1 display in defconfig |

## Phase A — preserving both trees

Before separating HCS, the original script and both dry-run lists were frozen before migration. The original 60- and 65-commit series were replayed on v7.4. The new script independently reproduced both full Git trees with three-way merging disabled. Both `git diff --exit-code` comparisons were empty. All 65 selected files are mapped. The nine refreshed patches are 50, 53, 54, 55, 56, 58, 60, 63 and 65. The remaining 56 are byte-identical.

The review series and the four numbered and full checkpoints are covered by [replay tests](test_apply_patches.py). The earlier rehearsal below explains the dependencies. Use the following checks again when refreshing the series.

1. Freeze the two dry-run lists and replay each from v7.4 in a disposable checkout. Save the original tree IDs above, including any locally modified patch content. Keep an old-to-new path map and update the links in this inventory when moving files.
2. Move only the selected series into the numbered folders and `EXTRA/` subtree. Of 123 stored patch files, 58 are outside the full selection (15 community K1, 37 community K3, 6 K3 enablement). Keep those sources available outside automatic selection. Preserve the skip for K3 display file 0016, replaced by 35. Avoid replaying duplicate CCU, PM and UFS variants or the alternate K3 probe.
3. Refresh the K1 HDMI diff as described below. Preserve authorship, subjects and all unrelated changes. Redistribute timing hunks between 55 and 60 as specified above. Rebase 56, 58, 63, 50, 53 and 54 as described above. Keep the other 56 patch payloads intact. Avoid whitespace cleanup, including existing warnings in 64.
4. Map UAPI 1.2 to 05 and 1.3 to 07. Offer 03, 06 and 08 as explicit stops. Keep the review selection independent and include board extras unless disabled.
5. Replay each prefix independently and incrementally. Compare the resulting trees with the table above and verify that only `pvr_fw.c` changed from the previous global preemption policy.
6. Build the RISC-V kernel, modules and DTBs at all five checkpoints. Smoke-test K1 and K3 boot, storage, display, PowerVR probe, firmware negotiation and Mesa submission. Exercise VM_BIND and close under load from 06 onward, then frequency control and counters at 07 and job timestamps at 08.

### K1 HDMI context across checkpoints

Patch 65 expects OPP context from 61 in `k1.dtsi`. Checkpoints 06 through 08 include 61. Keep 61 unchanged in the numbered series. For 65, export the resolved HDMI change from the original 1.2 history with `git diff -U1 tip~2 tip~1` where tip is the original 1.2 endpoint. Preserve all three files and the original metadata. Check the resulting diff against both DTS layouts.

A disposable index replay used this HDMI diff in memory and plain `git apply --cached`. All four numbered prefixes applied independently of the extras. Adding the seven leaf folders under `EXTRA/` in order reproduced all four full trees. The initial rehearsal used in-memory changes. The final HDMI diff uses the 1.2 preimage even when building the 1.3 series. Re-exporting it against the 1.3 preimage can silently move HDMI into the network bus on 1.2. Check the full tree IDs after any refresh. The K3 Pico-ITX, COM260 IFX and DeepComputing FML13V05 device trees from the full 1.3 series compiled with cpp and dtc. All three inherit the enabled GPU node. See the build results below for the full profiles.

### Phase A verification results

The automated tests passed, including the optional Git replay. Two fresh v7.4 checkouts ran the installed script with `--uapi 1.2` and `--uapi 1.3`. Both produced the reference tree IDs in the first table with zero differences. The commit IDs and order have changed.

Before HCS was separated, the four full profiles (old numbering 05–08) built successfully with RISC-V defconfig, `ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu-` and `make Image modules dtbs`. Each build produced `powervr.ko` and the K1 and K3 DTBs. A preliminary build picked up five files left over from a different profile in the temporary build directory. After restoring those files, every tracked source was verified against the corresponding Git tree before each build. The K1 display driver produced compiler warnings, including missing prototypes and unused variables. Its payload was preserved.

Physical K1 and K3 smoke tests remain open. The build host has no target GPU. No hardware promotion is implied by source equivalence or compilation.

## Phase B — separate review

Validate each GPU against the criteria in section 04 before enabling its promotion by default.

Review scheduler defaults and any change from firmware DVFS to utilization reporting with Linux frequency policy independently. Establish new reference trees for intentional behavior changes.
