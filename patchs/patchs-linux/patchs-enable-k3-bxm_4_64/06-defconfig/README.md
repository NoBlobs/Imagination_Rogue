# 06 – riscv: defconfig with the power domain and PowerVR

**Origin:** ours.
**Depends on:** folder 02 (the `CONFIG_SPACEMIT_PM_DOMAINS` symbol only exists with it).

## What changes

In `arch/riscv/configs/defconfig`:

```
CONFIG_DRM_POWERVR=m
CONFIG_SPACEMIT_PM_DOMAINS=m
```

Each line is where `make savedefconfig` puts it. The diff is the same as in the `05-defconfig` folder
of the K1; only the commit message talks about the K3.

## Why it is needed

Without it, `make defconfig` gives a kernel with the GPU node in the DT but no driver for it or for its
power domain. Both modules are loaded automatically: the power domain one through the alias
`auxiliary:spacemit_ccu.k3-apmu-pmdomain`, and `powervr` through the `of:` alias of the compatible.

## Optional

If you use your own `.config`, you can skip this folder and enable the two symbols by hand.
