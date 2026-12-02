# 05 – riscv: defconfig com power domain e PowerVR

**Origem:** nosso.
**Depende de:** pasta 02 (o símbolo `CONFIG_SPACEMIT_PM_DOMAINS` só existe
com ela).

## O que muda

Em `arch/riscv/configs/defconfig`:

```
CONFIG_DRM_POWERVR=m
CONFIG_SPACEMIT_PM_DOMAINS=m
```

Cada linha foi posta na posição em que o `make savedefconfig` a coloca, para
não bagunçar a ordem do arquivo.

## Por que é necessária

Sem ela, um `make defconfig` gera um kernel que tem o nó da GPU no DT mas
nenhum driver para ele nem para o domínio de energia. Os dois ficam como
módulo: o `SPACEMIT_PM_DOMAINS` é carregado sozinho pelo alias do
auxiliary device (`auxiliary:spacemit_ccu.k1-apmu-pmdomain`), e o `powervr`
pelo `of:` alias do compatible.

## Opcional

Este patch é só conveniência. Quem usa um `.config` próprio (por exemplo o
de uma distro) pode pular esta pasta e ligar os dois símbolos à mão.
