# 06 – The GPU is powered off between a geometry and its fragment

**Files:** `pvr_hwrt.c`, `pvr_hwrt.h`, `pvr_queue.c`

Unlike the other folders, this is a **workaround for the free firmware**, not a bug of the driver. The firmware
now keeps the state of a geometry across a power-off, and on the K1 it does not need this patch any more
([E075](../../../../docs/logRefs/36.29.52.182/E075-pm-state-at-power-off.md)). The patch stays for older firmware,
and until the same is tested on the K3.

## The problem

A job holds a runtime PM reference until it is done. If the fragment job is submitted later than the
geometry job of the same render, for example because it waits for a fence, nothing keeps the GPU on
in between. After the autosuspend delay (50 ms) it is powered off, and the fragment fails with a page
fault at address 0 or a hang
([E071](../../../../docs/logRefs/36.29.52.182/E071-power-off-after-geometry.md)).

Mesa submits both jobs together, so its applications do not take this path.

## The change

The HWRT data holds one power reference of its own:

| Event | Reference of the HWRT data |
|---|---|
| geometry job submitted to the firmware without its fragment | taken, once per render |
| partial render (`FRAG_PR`) | kept: the fragment is still to come |
| fragment job submitted to the firmware | dropped: that job holds its own until it is done |
| HWRT dataset destroyed, or its fd closed | dropped |

## Limits

- An application that submits a geometry and never its fragment keeps the GPU on until it destroys
  the dataset or exits.
- A suspend of the whole system between the two jobs still loses the render.

## Verification

- On the K1, 2026-12-25: `geom-hold` and `rec-gap` pass, and the GPU stays on in all of the pauses. **Not run on the K3.**
- It applies on v7.4 after 04 and 05, and the patches of `../../05-patches-new-features-UAPI1.2` that change
  `pvr_queue.c` apply after it.
- The new functions and `pvr_queue_run_job()` were compiled with stubs and run through the cases of
  the table, a failed `pvr_power_get()` and four threads on one HWRT data: the count of references
  always returns to zero.

The tests, in `testGpuFwLinuxPvr`:

- `geom-hold`: the reference is taken by a geometry alone, and dropped by the fragment, by destroying
  the dataset and by closing the fd;
- `rec-gap`: a recording, with a pause after each geometry; the image must be right.

By hand, the split of E071 (geometry submitted alone, 150 ms of sleep, then the fragment, with
`autosuspend_delay_ms` at 20) must pass, and `runtime_status` must read `active` during the
sleep and `suspended` after the render.
