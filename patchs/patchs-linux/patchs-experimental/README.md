# Experimental patches for the `powervr` driver

**Local** changes, for experiments. They are neither bug fixes nor features for upstream: the DRM
maintainers do not usually accept module parameters as a policy interface. They are kept here for
anyone who needs to reproduce the experiments of the free firmware
([E060](../../../docs/logRefs/36.29.52.182/E060-kernel-ctx-switch-param.md)).

| Folder | Parameter | Writes to | Default |
|---|---|---|---|
| [01-ctx-switch](01-ctx-switch/README.md) | `ctx_switch` | `rogue_fwif_osdata.fw_os_config_flags` | `0xC`: fragments and compute (mainline: no preemption) |
| [02-hcs-deadline-ms](02-hcs-deadline-ms/README.md) | `hcs_deadline_ms` | `rogue_fwif_runtime_cfg.hcs_deadline_ms` | 0 (no hard context switch, as in mainline) |

With both at 0, the driver behaves exactly like mainline.

**With a Mesa that lacks `patchs-bug-fix/12-compute-context-store`, use `ctx_switch=0x4` or `0`.** The default breaks it, see below.

## Applying

`../apply-patchs.py` applies them, together with the other folders, on v7.4 (branch `k1-gpu`).

Both only change `drivers/gpu/drm/imagination/pvr_fw.c`. The order matters (02 has context from 01).
They also apply on a clean v7.4-rc4 and on top of `../patchs-enable-k1-bxe_2_32`, `../patchs-bug-fix`
and `../patchs-community-pvr`.

## Use

```bash
sudo modprobe -r powervr
sudo modprobe powervr exp_hw_support=1 ctx_switch=0x4
```

The values are read once, when the firmware is initialised in the probe (permission `0400`). To change
them, reload the module.

With `ctx_switch=0x4` (only fragments), all of the suites pass on the BXE-2-32, and an urgent render waits for 0.1 s at worst instead of 1.4 s
([E090](../../../docs/logRefs/36.29.52.182/E090-fragment-preemption-suites.md)). The BXM-4-64 passes them with the default
([E007](../../../docs/logRefs/36.56.104.183/E007-preemption-and-the-start-of-a-transfer.md)).

`0x8` (compute) needs `patchs-bug-fix/12-compute-context-store` in Mesa. **With an older Mesa the first store loses the device**, and any program can cause it, so don't use
`0x8` or the default without it. The kernel can't tell which Mesa runs. With it, both of our suites pass on the BXE-2-32 with `ctx_switch=0xC`, and an urgent dispatch of short
workgroups waits for 3 ms at worst instead of 1.4 s ([E092](../../../docs/logRefs/36.29.52.182/E092-compute-preemption.md)).

## Path to upstream, if it ever makes sense

If the tests show that preemption of fragment and compute (`ctx_switch=0xC`) is the right behaviour
for all cores (or for those that support it), the patch for upstream would turn it on **by default**
in the driver, without a parameter. Compute would first need a way to know that Mesa has the fix. The HCS deadline should not be proposed: the reference firmware ignores it
(Q44 in [`docs/questions.md`](../../../docs/questions.md)).

## Before using them

The patches carry the author's `Signed-off-by`, but they are not meant to be sent.
