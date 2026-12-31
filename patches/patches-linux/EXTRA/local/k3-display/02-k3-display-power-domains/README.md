# 02 – riscv: dts: power domains of the K3 display

**Origin:** ours.
**Depends on:** `../02-power-domain` (the one of the K1 folder, in the branch) and
`../../../community/k3-display/02-display`.

## The bug

The display works after the boot, because the bootloader leaves its power domains on. The kernel turns the domains
that nobody uses off when the last driver has probed, and the device tree of the v4 series doesn't say that the
display uses them. On the Pico-ITX the monitor lost the image when the USB modules were loaded, and only a reboot
brought it back.

## The change

| Node | Domain |
|---|---|
| `dpu@c0340000` | `K3_PMDOMAIN_LCD0` |
| `dpu@c0440000`, `dp@cac88000` | `K3_PMDOMAIN_LCD1` |

The first patch allows `power-domains` in the two bindings, the second one has the nodes. The eDP controller
(`edp@cac84000`), which no board enables, was left as it is: we can't test it.

## Verification

On the Pico-ITX (2026-12-29), the image stays with the USB modules loaded. The device tree of that kernel had the same
three properties. `LCD0` belongs to a DPU that this board doesn't enable, so it was not exercised. `dt_binding_check` was
**not** run.
