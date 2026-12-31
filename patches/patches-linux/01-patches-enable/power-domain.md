# 0005–0006 – pmdomain: power domain driver of the SpacemiT K1/K3

**Origin:** community, Yixun Lan (`dlan@kernel.org`).
**Series:** "[PATCH v5 0/2] PM: spacemit: Add power domain support" (2026-11-18),
<https://patch.msgid.link/20261118-04-k3-pm-support-v5-0-42394acdf3e3@kernel.org>
**Status:** under review (merge requested from Ulf Hansson). Acked-by from Conor Dooley on the binding,
tested on the BPI-F3 (Frédéric Mahé) and on the OrangePi RV2 (Iker Pedrosa). Same mbox as in
`../EXTRA/unused/patches-community-k3/01-power-domain/`.
**Depends on:** patches 0003 and 0004 (the driver binds to the auxiliary device
`spacemit_ccu.k1-apmu-pmdomain`).

## Why it is needed

The binding of the K1 GPU requires `power-domains`, and `powervr` calls `dev_pm_domain_attach` in the
probe. The GPU is in a power domain of its own in the APMU which, after boot, may be off and isolated.
Without a genpd provider the probe of the GPU never finishes, and with the domain off any access to
the GPU registers hangs the bus.

## Patches

1. `0001-dt-bindings-power-spacemit-Add-power-domain-controll.patch`: creates
   `include/dt-bindings/power/spacemit,k1-power.h` (and the one of the K3). The GPU of the K1 is
   `K1_PMDOMAIN_GPU` = 1.
2. `0002-pmdomain-spacemit-Add-power-domain-driver.patch`:
   `drivers/pmdomain/spacemit/spacemit-pm-domains.c`, a genpd driver (`CONFIG_SPACEMIT_PM_DOMAINS`,
   can be a module). For the GPU of the K1 it uses register `0xd0` of the APMU: to power on, it sets
   SLEEP1 (bit 2), then SLEEP2 (bit 3), then releases the isolation (bit 1), with waits of 15–20 µs in
   between, and waits for bit 0 of the APMU status register; to power off it does the reverse.

## Notes

- The IDs start at 0 (`K1_PMDOMAIN_VPU` = 0). The old version of our fork (`spacemit,k1-power.h` with
  `K1_PD_GPU` = 2) is **not** compatible: old DTs that use that header must change to
  `K1_PMDOMAIN_GPU`.
- The register sequence of the GPU is the same as in our own driver, used until v7.4-rc1
  (`k1-apmu-pd.c`).
