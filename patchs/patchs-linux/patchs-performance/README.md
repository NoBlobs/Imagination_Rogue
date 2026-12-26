# Performance patches for the `powervr` driver

| Folder | What it adds | Default |
|---|---|---|
| [01-dvfs](01-dvfs/) | the core clock follows the load, chosen by Linux or by the firmware | off: the clock stays fixed |
| [02-performance-counters](02-performance-counters/) | a record of each job in debugfs, with cycles and counters | off until something is written to `enable` |

`../apply-patchs.py` applies them last: they use the timestamps of `../patchs-vk1.4/03-job-timestamp`. Both
need the free firmware of this repository, which says in the header of its file what it supports
(`PVR_FW_FLAGS_DVFS`, `PVR_FW_FLAGS_PERF`). The versions of the UAPI and of the firmware interface stay at 1.2.

## 01-dvfs: the clock

Without parameters nothing changes: the GPU runs at the frequency of the device tree. The parameters are read when the
module is loaded, also from the command line of the kernel (GRUB), as `powervr.dvfs=linux`:

| Parameter | Value |
|---|---|
| `dvfs` | `fixed` (default), `linux` (devfreq, governor `simple_ondemand`) or `firmware` |
| `dvfs_min_mhz` | the lowest clock, in MHz. 0 (default): the lowest of the OPP table |
| `dvfs_max_mhz` | the highest clock, in MHz. 0 (default): the highest of the OPP table |

- **linux:** devfreq reads the load every 50 ms from the counters of the firmware. The state is in
  `/sys/class/devfreq/cac00000.gpu/`, where `min_freq`, `max_freq` and `governor` can be changed too.
- **firmware:** the driver sends `DVFS_CONTROL` (command 240) with the limits after each boot of the firmware. The
  firmware looks at the load every 20 ms and asks for a frequency; the driver sets it, because the clock belongs to Linux.

Both need an OPP table in the device tree. The K1 has one (307.2, 409.6, 491.52, 614.4 and 819.2 MHz). **The K3 has none**: its
frequencies are not known, so its clock stays fixed and the driver says so. The voltage doesn't change in any mode: the K1
feeds the GPU from the supply of the core, which has other users.

## 02-performance-counters

The files are in `/sys/kernel/debug/dri/<device>/pvr_perf/`, only for root. `tools/pvr-perf.py` of this repository reads them.

| File | Use |
|---|---|
| `enable` | `0x1` a record of each job, `0x2` of each change of the clock, `0` off |
| `select` | what the counters count: `<block> <counter> <value>`; the blocks are 0 geometry, 1 raster, 2 hub, 3 texture, 4 shader |
| `stream` | the records, in binary; a read takes them out of the ring |
| `dropped` | records lost because the ring (4096) was full |

