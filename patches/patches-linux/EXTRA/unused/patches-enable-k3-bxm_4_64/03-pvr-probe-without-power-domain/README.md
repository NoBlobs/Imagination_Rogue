# 03 – drm/imagination: probe without `power-domains`

**Origin:** community, Baihui Liang (SpacemiT). It is the **GPU** entry of the wiki
`../../patches-community-k3/Home.mediawiki`.
**Series:** "[PATCH v3 0/2] drm/imagination: support GPU probe without power-domains" (2026-07-28),
<https://lore.kernel.org/spacemit/20260728010513.1627950-1-liangbaihui@linux.spacemit.com/>
**Status:** under review. In the thread, Krzysztof Kozlowski asked for changes to the binding, and the
author promised a v4 (2026-07-29) that has not appeared yet.
**Depends on:** nothing.

## What it does

In `pvr_power_domains_init()` (`drivers/gpu/drm/imagination/pvr_power.c`), a node without the
`power-domains` property (`-ENOENT`) no longer makes the probe fail: the driver goes on as if there
were no domain to attach.

## Only patch 2/2

The series has two patches. 1/2 (the `spacemit,k3-gpu` binding) is **not** here because v7.4-rc4
already has a different version of it, accepted in October 2026 (`16f30811a935`, also by Baihui Liang).
The accepted version treats the K3 like the TH1520 and **requires** a `power-domains`, the opposite of
what v3 proposed. Applying 1/2 would conflict.

## Is it really needed?

With folders 01, 02 and 05, the GPU node describes the domain and this patch changes nothing (the
`-ENOENT` never happens). It is here as an **alternative**: if the GPU domain managed by Linux causes
trouble on the K3 (the author says that on the vendor system the bootloader powers the GPU on and Linux
never touches it), removing the `power-domains` line from the node is enough for `powervr` to probe
with the GPU already powered by the bootloader. Such a DT does not pass `dt-validate` with the current
binding.

It can safely be skipped when the power domain works.
