<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# E098: performance counters

2026-12-26. The same setup as in [E097](E097-clock-follows-the-load.md).

## Question

The registers of the counters are public, and Q59 says what some of them count. Do they give the right numbers for each job?

## Result

**Yes.** The firmware reads the counters at the start and at the end of each job, and the driver gives the records in debugfs (`pvr_perf`). `tools/pvr-perf.py` prints them.

`bigpb` draws 4194304 triangles without shared vertices, twice:

| Counter | Expected | Measured |
|---|---|---|
| Triangles in | 4194304 | 4194304 |
| Invocations of the vertex shader | 12582912 | 12582912 |
| Workgroups of `pre-cdm`, 64 per dispatch, of 64 invocations each | 64 | 128 |

The last one is not what Q59 calls it. That answer tried workgroups of 32 invocations. With 64 the counter is twice as high, so it counts the **tasks of up to 32 invocations** that a
workgroup is divided into. The tool calls it `cs_tasks`.

The records also show what the firmware does: a render that was stored is there in parts, with the mark `not finished`, and each part says which other data masters ran.

A test that uses the GPU all the time wrote more than 4096 records without a reader, and the rest was counted as lost. No job waits for the reader.

## Limits

- The counters belong to the whole GPU. If two data masters run at once, each record has the work of both. The record says so (`with TA`).
- What the texture and shader blocks count is not known, so their counters are off. `--select` turns them on.
- The format is of this firmware. Programs like PVRTune can't read it.
