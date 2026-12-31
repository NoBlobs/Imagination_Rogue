# 02 – riscv: defconfig: UFS of the K3

**Origin:** ours.
**Depends on:** the driver in `../../../community/k3-ufs/01-ufs` and the node in `../01-k3-ufs-dts`.

It enables `CONFIG_SCSI_UFSHCD`, `CONFIG_SCSI_UFSHCD_PLATFORM` and `CONFIG_SCSI_UFS_SPACEMIT`, all built in. The
riscv defconfig has no UFS, so without this patch a kernel built from it does not find the root filesystem of
the Pico-ITX. Built in, it does not need an initramfs.

With your own `.config`, set the same three options.
