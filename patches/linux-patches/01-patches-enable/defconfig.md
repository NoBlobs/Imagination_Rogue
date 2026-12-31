# 0007 – riscv: defconfig with the power domain and PowerVR

**Origin:** ours.
**Depends on:** patches 0005 and 0006 (the `CONFIG_SPACEMIT_PM_DOMAINS` symbol only exists with it).

## What changes

In `arch/riscv/configs/defconfig`:

```
CONFIG_DRM_POWERVR=m
CONFIG_SPACEMIT_PM_DOMAINS=m
```

Each line is where `make savedefconfig` puts it, to keep the order of the file.

## Why it is needed

Without it, `make defconfig` gives a kernel that has the GPU node in the DT but no driver for it or
for its power domain. Both are modules: `SPACEMIT_PM_DOMAINS` is loaded automatically through the alias
of the auxiliary device (`auxiliary:spacemit_ccu.k1-apmu-pmdomain`), and `powervr` through the `of:`
alias of the compatible.

## Optional

This patch is only a convenience. If you use your own `.config` (for example the one of a
distribution), you can omit this patch and enable the two symbols by hand.
