<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E058 — `docsClean` `769e2ba`: TA context store and resume (Q43)

**Question.** Implement the TA (DM 2) context store and resume with the exact register
sources from `769e2ba` (`scheduler.md`, answer to Q43).

## Firmware change (`src/geom.c`, with hooks in `kick.c`, `sched.c`, `hwr.c`, `pm.c`)

- **Gate:** `ROGUE_FWIF_INICFG_OS_CTXSWITCH_GEOM_EN` (bit 1), or `EXP_CSW_FORCE`.
- **Request** (`geom_csw_request()`, when a higher-priority geometry waits for the busy
  TA, and the SPM is not handling an out-of-memory event; that last condition is an
  assumption). The sources are the render context's `ctxswitch_regs[0]` (`+0x130`) and the
  A/B buffer `buf = geom_ctx_state.geom_current_idx` (`+0x20`):
  - `CR[0x0428]` = `vdm_context_state_base_addr`;
  - `CR[0x0CC0]` = `ta_context_state_base_addr`;
  - `CR[0x0438]`, `[0x0440]`, `[0x0448]` = `geom_state[buf].vdm_context_store_task0..2`;
  - `CR[0x0450]` = `vdm_context_resume_task0 | cmd_geom.regs.vdm_context_resume_task0_size`;
  - `CR[0x0458]`, `[0x0460]` = `vdm_context_resume_task1..2`;
  - `CR[0x0468] = 1`, traced as `CSW_17`.
- **End at `TA_FINISHED`** (`geom_csw_end()`): poll `CR[0x0430]` bit 0, then trace
  `CSW_16`.
  - Without bit 1, the TA had simply finished: `hwrtdata.flags &= ~0x400` and the normal
    completion follows.
  - With bit 1:
    - `geom_ctx_state.vdm_call_stack_pointer = CR[0x0418]`;
    - `hwrtdata.flags |= 0x400`;
    - VHeap store, TPC flush and RTC flush;
    - the PM stack pointers and catalogues are saved for a reload after eviction (as at TA
      finished);
    - trace `CSW_13`;
    - the `GEOM` command stays at the head of its queue, and the context yields to the one
      that preempted it.
- **Resume** (`kick_geom()`, when `hwrtdata.flags & 0x400`):
  - `BCAST[0x0408] = vdm_context_state_base_addr`, instead of the control-stream base;
  - `geom_current_idx ^= 1` (`CSW_30`);
  - `CR[0x0418]` = the saved resume address (`CSW_14`);
  - `Kick TA … CSW resume:1`.

  **Assumption:** the resumed kick is treated as a later kick. Its first-kick work (PM
  reset pulses, region-header init `0x0C68`, layer reset, cache zeroing) was done before
  the store, and repeating it would discard the stored TA's state.
- **Normal TA finished** clears `hwrtdata.flags` bit 10. An HWR already clears it (Q42).
  `geom_done()`'s flushes and PM saves moved into `geom_flush_tail()` and `geom_save_pm()`,
  which the store end reuses.

## Results (board)

**`EXP_CSW_FORCE` build** (`8758c773…`), 3 runs of `prio-ta -p low`:
- one store per run (`Higher priority context scheduled for DM 2`, then
  `*** TA context store start`);
- each time `CR[0x0430]` bit 1 was clear: the TA ran to its end and completed normally. No
  poll timeout, no reset, no fault.
- The probe latency is unchanged (avg 95–103 ms).
- This is the reference's behaviour on this stack (Q24): "the store request is satisfied
  at the end of the TA", and no TA resume was ever observed.
- In the same runs the low job's 3D was preempted and resumed 10 times per run (`Kick 3D …
  CSW resume:1`).

**Default build** (`560631ae…`):

| Run | Result |
|---|---|
| `testGpuFwVulkan -k all` | **48 pass / 0 fail / 2 skip** |
| `stress` | **30/30** |
| `prio-3d`, `prio-ta`, `prio-cdm` | pass, no reset |

## Conclusion

All three context-store protocols are implemented, each behind its `OS_CTXSWITCH_*_EN`
flag:
- **3D:** works (E057);
- **CDM:** faults on this host, like the original firmware;
- **TA:** the store request arrives but the hardware finishes the TA first, like the
  original firmware.

The resume path of the TA is written to the spec, but it has not run on the board: no store
has completed with `NEED_RESUME` on this stack.
