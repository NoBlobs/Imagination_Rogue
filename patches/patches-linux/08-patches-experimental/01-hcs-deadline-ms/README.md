# 01 – `hcs_deadline_ms` parameter

**File:** `drivers/gpu/drm/imagination/pvr_fw.c` (`fw_runtime_cfg_init()`)
**Experiments:** [E059](../../../../docs/logRefs/36.29.52.182/E059-hcs-watchdog.md) and
[E060](../../../../docs/logRefs/36.29.52.182/E060-kernel-ctx-switch-param.md)
Apply with `--until 08`. This patch needs [context switching](../../03-patches-new-features/01-ctx-switch/) and uses the [performance counter](../../06-patches-performance-FWIF1.2/02-performance-counters/) initialization as patch context. The parameter is absent from the default series. The reference firmware ignores it (Q44 in [questions](../../../../docs/questions.md)).

## What it does

Mainline leaves `rogue_fwif_runtime_cfg.hcs_deadline_ms` at 0, so the firmware never forces a *hard
context switch* (HCS). This patch creates the `hcs_deadline_ms` parameter (default 0) and writes its
value to that field: a context store that takes longer than the deadline is forced.

The reference ignores the value (Q44). Our firmware uses it ([E096](../../../../docs/logRefs/36.29.52.182/E096-forced-context-switch.md)). The job that is forced is lost,
and a render of another context whose fragments wait can be lost too.

## History: a geometry that hung

E060 used an older kernel with a `ctx_switch` parameter on the BPI-F3. The current series enables only fragment preemption by default on K1 and K3.

| Parameters | `-k all` | `prio-ta` | Resets |
|---|---|---|---|
| `ctx_switch=0x6` | 48 / 0 / 2 | passes | 0 |
| `ctx_switch=0x6 hcs_deadline_ms=500` | 48 / 0 / 2 | **fails**: HCS on the TA, and the next TA hangs on `0x0C68` | 3 |

When the HCS fires during a geometry (TA) store, the state stays stuck inside the VDM/TA and the soft
reset of the recovery did not clear it. The next geometry kick never saw `0x0C68` go back to 0.

That was a bug of our reset sequence, corrected in E074 to E076. With it, a forced store costs one reset and the next jobs are right
([E081](../../../../docs/logRefs/36.29.52.182/E081-forced-store.md), on the K1). The job that is forced is still lost.

**In practice:** leave it at 0 (the default), unless an urgent job must never wait for longer than that.
