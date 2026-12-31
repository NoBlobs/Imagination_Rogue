# 02 – pmdomain: power domain driver of the SpacemiT K1/K3

**Origin:** community, Yixun Lan (`dlan@kernel.org`).
**Series:** "[PATCH v5 0/2] PM: spacemit: Add power domain support" (2026-11-18),
<https://patch.msgid.link/20261118-04-k3-pm-support-v5-0-42394acdf3e3@kernel.org> (the wiki
`../../patches-community-k3/Home.mediawiki` still points to v3).
**Status:** under review. Same mbox as in `../../patches-community-k3/01-power-domain/`.
**Depends on:** folder 01.

## Why it is needed

The K3 binding that went into mainline requires a `power-domains` for `spacemit,k3-gpu`, and `powervr`
calls `dev_pm_domain_attach` in the probe. This is the provider of that domain.

## Patches

1. `0001-dt-bindings-power-…-controll.patch`: creates
   `include/dt-bindings/power/spacemit,k3-power.h` (and the one of the K1). The GPU of the K3 is
   `K3_PMDOMAIN_GPU` = 1.
2. `0002-pmdomain-spacemit-Add-power-domain-driver.patch`:
   `drivers/pmdomain/spacemit/spacemit-pm-domains.c` (`CONFIG_SPACEMIT_PM_DOMAINS`).

## How the K3 powers the GPU on

Unlike on the K1, on the K3 the GPU domain uses the **hardware mode** (`use_hw = true`): to power on,
the driver sets `auto_pwr_on` (bit 0) and `hw_mode` (bit 4) in register `0xd0` of the APMU, waits about
300 µs and checks bit 8 of the status register. The hardware itself takes care of the SLEEP1/SLEEP2/ISO
sequence.

## Notes

The vendor kernel (`spacemit-com/linux-6.18`, `k3.dtsi`) uses a power domain node of its own
(`&power K3_PMU_GPU_PWR_DOMAIN`), which does not exist in mainline.
