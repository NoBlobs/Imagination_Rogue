<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E059 — Hard context switch (HCS) watchdog; context-switch profiles and DM 6

**Question.** Close the gaps left after E058 that matter on the mainline stack:
- the HCS watchdog;
- the `CTXSWITCH_PROFILE_*` / `MODE_RAND` / `SRESET_EN` init flags;
- the second geometry data master (DM 6).

## Sources

- `scheduler.md` "Preemption": a store request arms an HCS watchdog, and "if the store
  does not complete in the configured time, the firmware forces the switch".
- Public `rogue_fwif_runtime_cfg.hcs_deadline_ms`. The mainline host never writes it, so
  it is 0.
- Public trace strings:
  - `HWR_60` `HCS DM%d's Context Switch failed to meet deadline. Current time …, deadline …`;
  - `MAIN_132` `DM %d failed to Context Switch on time. Triggered HCS (see HWR logs).`;
  - `MAIN_133` `HCS changed to %d ms`.
- `scheduler.md` and `data-masters.md`: DM 6 (`GEOM2`) is "multicore only; not used on this
  single-core SoC".

## Firmware change (`src/hwr.c`, hooks in `frag.c`, `kick.c`, `geom.c`)

- **`hcs_arm(dm)`:** called right after each context-store request (3D, CDM, TA). It sets
  a `CR_TIMER` deadline of `hcs_deadline_ms`, and traces `MAIN_133` when the value
  changes.
- **`hcs_disarm(dm)`:** called when the store ends, whether stored or finished. A recovery
  clears every deadline.
- **`hcs_check()`:** run by the timer-tick watchdog before the overrun check. A busy data
  master past its deadline is recovered (`HWR_60`, `MAIN_132`, `hwr_recover`).
- **Assumptions (Q44):**
  - `hcs_deadline_ms == 0` disables HCS (the mainline value);
  - "forcing the switch" is a recovery of the data master, as "see HWR logs" suggests: the
    command being stored is discarded.
- `EXP_HCS_MS` sets the deadline for tests.

## Test (board, `EXP_CSW_FORCE` + `EXP_HCS_MS=1`)

The deadline is too short on purpose:

| Test | Trace | Result |
|---|---|---|
| `prio-3d` | `3D context store start` → `HCS DM3's Context Switch failed to meet deadline` → `Triggered HCS` → HWR | the low job is discarded (wrong pixels, as expected for a forced switch); the probes run; 1 reset; no hang |
| `prio-ta` | `TA context store start` → `HCS DM2's …` → `Triggered HCS` → HWR (reconstruction, hold, discard all fine) | **the next first geometry kick hangs**: `HW poll … reg:0x00000c68 val:0x00000001`, then the 30 s overrun watchdog |

After a reset that interrupts a pending TA store, the region-header initialisation
(`0x0C68`) no longer completes. A normal HWR (E053) does not do this. The spec does not say
what an HCS on the geometry resets beyond a normal recovery. Writing the VDM store
registers back to 0 would be a guess → Q44.

## Profiles, modes, DM 6

- **`CTXSWITCH_PROFILE_*`** (bits 16–18 of the init config flags), **`CTXSWITCH_MODE_RAND`**
  and **`CTXSWITCH_SRESET_EN`**: the public header gives only the names. The spec does not
  say what they change. Still ignored → Q44.
- **DM 6:** nothing to do on this SoC.

## Default build (`a1798874…`)

| Run | Result |
|---|---|
| `testGpuFwVulkan -k all` | **48 pass / 0 fail / 2 skip** |
| `stress` | **30/30** |
| `prio-3d`, `prio-ta`, `prio-cdm` | pass, no reset |

HCS is inert by default: `hcs_deadline_ms = 0`, and the mainline host enables no context
switch.
