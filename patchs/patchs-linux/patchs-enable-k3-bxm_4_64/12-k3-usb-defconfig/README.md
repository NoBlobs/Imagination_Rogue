# 12 – riscv: defconfig: USB of the K3

**Origin:** ours.

It enables `CONFIG_USB_DWC3` and `CONFIG_PHY_SPACEMIT_K3_COMBO_PHY`, both as modules. `CONFIG_USB_DWC3_GENERIC_PLAT` comes
with the first one. Mainline already has the drivers and the nodes, but not the options, so the keyboard and the
mouse of a Pico-ITX don't work with a kernel built from the defconfig.

Apply `../11-k3-display-power-domains` too: without it, the monitor loses the image when these modules are loaded.

On the Pico-ITX (2026-12-29), a keyboard and a mouse work with both modules. They were built for a kernel that was already
installed. A whole kernel built from this defconfig has not been booted.
