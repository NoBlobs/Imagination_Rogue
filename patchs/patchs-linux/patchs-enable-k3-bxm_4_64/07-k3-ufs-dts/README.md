# 07 – riscv: dts: UFS node of the K3, enabled on the Pico-ITX

**Origin:** ours.

The `ufs@c0e00000` node in `k3.dtsi`, enabled on the Pico-ITX. Without it, and without the driver in
`../../patchs-community-k3/07-ufs`, the kernel does not find the UFS and does not mount the root
filesystem of the board.

The driver series no longer has the DTS patch. The node follows the example of the
`spacemit,k3-ufshc.yaml` binding of that series.

`freq-table-hz` is not in the example of the binding, but it is needed: without it (or an OPP table)
`ufshcd-pltfrm` ignores the list of clocks, they are never enabled and the boot stops waiting for the
root filesystem.

Tested on 2026-12-23 on the 16 GB K3 Pico-ITX with Linux 7.4 (`7.4.0-00022`): the board boots from the
UFS (driver v9), `systemctl is-system-running` answers `running`, `powervr` loads, and the 11 tests of
`testGpuFwVulkan` that passed on 7.4-rc4 still pass.

The driver here is now v11 (2026-12-10). Its clocks, reset and `compatible` are those of v9, so this node did not
change, and the Pico-ITX boots from the UFS with it (2026-12-29). The author also posted a
[node of their own](https://patch.msgid.link/20261203-08-k3-ufs-add-dts-v6-1-8e0fe7290c6c@kernel.org) (v6, with an
OPP table instead of `freq-table-hz`), and others tested v11 with it on a Pico-ITX.
