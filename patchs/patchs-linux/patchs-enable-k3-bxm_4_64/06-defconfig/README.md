# 06 – riscv: defconfig com power domain e PowerVR

**Origem:** nosso.
**Depende de:** pasta 02 (o símbolo `CONFIG_SPACEMIT_PM_DOMAINS` só existe
com ela).

## O que muda

Em `arch/riscv/configs/defconfig`:

```
CONFIG_DRM_POWERVR=m
CONFIG_SPACEMIT_PM_DOMAINS=m
```

Cada linha está na posição em que o `make savedefconfig` a coloca. O diff é
o mesmo da pasta `05-defconfig` da K1; só a mensagem do commit fala da K3.

## Por que é necessária

Sem ela, `make defconfig` gera um kernel com o nó da GPU no DT mas sem
driver para ela nem para o domínio de energia. Os dois módulos carregam
sozinhos: o de power domain pelo alias
`auxiliary:spacemit_ccu.k3-apmu-pmdomain`, o `powervr` pelo alias `of:` do
compatible.

## Opcional

Quem usa um `.config` próprio pode pular esta pasta e ligar os dois
símbolos à mão.
