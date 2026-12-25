<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E081 — Forced context switch (HCS) with the corrected recovery

**Question.** In E060, a store that was forced during a geometry job left the VDM locked: the reset didn't clear it, and the next
geometry job hung on `0x0C68`. The answer to Q44 says that a complete recovery is enough. The sequence of the recovery was corrected in
E074 to E076. Is it enough now?

## Setup

BXE-2-32, `powervr` with `ctx_switch=0x6` (geometry and fragment). Three builds of the same source:

| Build | A store is forced after |
|---|---|
| normal | never, as the reference does |
| `EXP="-DEXP_HCS_MS=500"` | 500 ms |
| `EXP="-DEXP_HCS_MS=5"` | 5 ms |

After each load, `testGpuFwVulkan` runs `prio-ta`, `prio-3d` and `prio-mix`, one after the other and without loading the module again.

## Results

| Build | `prio-ta` | `prio-3d` | `prio-mix` | Resets |
|---|---|---|---|---|
| normal | pass; the probes wait for the end of the geometry job, 1368 ms at worst | pass; 90 ms at worst | pass | 0 |
| 500 ms | device lost | pass; 90 ms at worst | pass | 1 |
| 5 ms | device lost | device lost | pass | 2 |

- **The recovery works.** Each forced store costs one reset, and what runs after it is right. In E060 there were 3 resets, and the next
  geometry job hung.
- "Device lost" is what has to happen: a forced store can't be resumed, so the job is thrown away, and the kernel blames its context
  (reason 3, overrunning).
- A geometry store only ends with the job, and a fragment store takes about 46 ms (E060). So 500 ms only hits the long geometry job,
  and 5 ms hits both.

## Conclusion

The cause of the hang in E060 was our reset sequence. The default doesn't change: a store is never forced, because it only trades a
delay for a lost job. The K3 was not tested.
