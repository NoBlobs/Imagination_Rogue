# 02 – `hcs_deadline_ms` parameter

**File:** `drivers/gpu/drm/imagination/pvr_fw.c` (`fw_runtime_cfg_init()`)
**Experiments:** [E059](../../../../docs/logRefs/36.29.52.182/E059-hcs-watchdog.md) and
[E060](../../../../docs/logRefs/36.29.52.182/E060-kernel-ctx-switch-param.md)
**Depends on:** 01, to have any effect (without a context switch there is no store to force) and
because the patch has context from it.

## What it does

Mainline leaves `rogue_fwif_runtime_cfg.hcs_deadline_ms` at 0, so the firmware never forces a *hard
context switch* (HCS). This patch creates the `hcs_deadline_ms` parameter (default 0) and writes its
value to that field: a context store that takes longer than the deadline is forced.

**Our firmware ignores the value since 2026-12-25**, as the reference does (Q44): a store is never forced. Build the
firmware with `EXP="-DEXP_HCS_MS=n"` for that. The rest of this page is about the firmware before that day.

## Warning: do not use a short deadline

On the BPI-F3, with the free firmware (E060):

| Parameters | `-k all` | `prio-ta` | Resets |
|---|---|---|---|
| `ctx_switch=0x6` | 48 / 0 / 2 | passes | 0 |
| `ctx_switch=0x6 hcs_deadline_ms=500` | 48 / 0 / 2 | **fails**: HCS on the TA, and the next TA hangs on `0x0C68` | 3 |

When the HCS fires during a geometry (TA) store, the state stays stuck inside the VDM/TA and the soft
reset of the recovery did not clear it. The next geometry kick never saw `0x0C68` go back to 0.

That was a bug of our reset sequence, corrected in E074 to E076. With it, a forced store costs one reset and the next jobs are right
([E081](../../../../docs/logRefs/36.29.52.182/E081-forced-store.md), on the K1). The job that is forced is still lost.

**In practice:** leave it at 0 (the default), or use a deadline longer than the longest TA.
