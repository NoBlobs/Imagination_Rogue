# 01 – clk: spacemit: auxiliary device of the power domain

**Origin:** community, Yixun Lan (`dlan@kernel.org`).
**Series:** "[PATCH 0/2] clk: spacemit: extend to support pm domain driver" (2026-10-08),
<https://lore.kernel.org/spacemit/20261008-04-k3-clk-pm-aux-v1-0-8372d7307694@kernel.org/>
**Status:** applied on 2026-11-26 to the SpacemiT tree, branch `clk-for-next` (commits `92abd348af18`
and `a2aa2b526090`), expected in v7.5. Not in v7.4-rc4 yet. It is the prerequisite named in the cover
letter of the power domain series (folder 02).

Same files as in `../../patches-enable-k1-bxe_2_32/01-clk-pm-aux/`.

## Why it is needed

The power registers of the K3 GPU (`0xd0`) are inside the APMU, the region that the `ccu-k3` clock
driver already maps. The CCU exposes sub-functions as *auxiliary devices* that share the regmap; in
v7.4-rc4 only the reset one exists. Without these patches nobody creates
`spacemit_ccu.k3-apmu-pmdomain`, the driver of folder 02 never probes, and the GPU stays in
`-EPROBE_DEFER`.

## Patches

1. `0001-…rename-to-generic-ccu-aux-register-func.patch`: renames `spacemit_ccu_reset_register()` to a
   generic function that registers an auxiliary device, with no change in behaviour.
2. `0002-…register-pm-domain-auxiliary-driver.patch`: adds `pm_name` to `struct spacemit_ccu_data` and
   sets `.pm_name = "k3-apmu-pmdomain"` in the APMU of the K3 (and `"k1-apmu-pmdomain"` in the K1).

## Notes

Downloaded from lore as they were sent, without the `Tested-by`/`Reviewed-by` that came later in the
thread. They go away when v7.5-rc1 is out.
