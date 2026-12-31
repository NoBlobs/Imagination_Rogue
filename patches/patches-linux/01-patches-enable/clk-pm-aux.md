# 0003–0004 – clk: spacemit: auxiliary device of the power domain

**Origin:** community, Yixun Lan (`dlan@kernel.org`).
**Series:** "[PATCH 0/2] clk: spacemit: extend to support pm domain driver" (2026-10-08),
<https://lore.kernel.org/spacemit/20261008-04-k3-clk-pm-aux-v1-0-8372d7307694@kernel.org/>
**Status:** applied on 2026-11-26 to the SpacemiT tree, branch `clk-for-next` (commits `92abd348af18`
and `a2aa2b526090`), expected in v7.5. Not in v7.4-rc4 yet. Tested by Iker Pedrosa on the OrangePi
RV2.

## Why it is needed

On the K1, the power control registers of the blocks (VPU, GPU, LCD…) are inside the APMU, the same
region that the `ccu-k1` clock driver already maps. Instead of two drivers fighting for the same
`reg`, the CCU exposes sub-functions as *auxiliary devices* that share the regmap. v7.4-rc4 only does
this for the reset (`k1-apmu-reset`). Without these patches nobody creates the device that the power
domain driver (patches 0005 and 0006) looks for, the GPU domain is never registered and `powervr` stays in
`-EPROBE_DEFER` forever.

## Patches

1. `0001-clk-spacemit-rename-to-generic-ccu-aux-register-func.patch`: renames
   `spacemit_ccu_reset_register()` to a generic function that registers an auxiliary device (it takes
   the name of the device), with no change in behaviour.
2. `0002-clk-spacemit-register-pm-domain-auxiliary-driver.patch`: adds `pm_name` to
   `struct spacemit_ccu_data`, sets `.pm_name = "k1-apmu-pmdomain"` in the APMU of the K1 (and the
   equivalent for the K3) and registers that device in the probe of the CCU. The device shows up as
   `spacemit_ccu.k1-apmu-pmdomain.N` on the auxiliary bus.

## Files changed

`drivers/clk/spacemit/ccu_common.{c,h}`, `ccu-k1.c`, `ccu-k3.c`.

## Notes

- Downloaded from lore as they were sent (without the `Tested-by`/`Reviewed-by` that Iker sent later
  in the thread). When v7.5-rc1 is out, this folder goes away: the commits will be in mainline.
