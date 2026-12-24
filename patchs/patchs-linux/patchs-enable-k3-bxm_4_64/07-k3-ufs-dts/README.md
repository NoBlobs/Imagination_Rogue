# 07-k3-ufs-dts

Nó `ufs@c0e00000` no `k3.dtsi` e habilitação na Pico-ITX. Sem ele, e sem o driver de
`../../patchs-community-k3/07-ufs`, o kernel não encontra a UFS e não monta o rootfs da placa.

A série do driver (v9) não traz mais o patch de DTS. O nó segue o exemplo do binding
`spacemit,k3-ufshc.yaml` dessa série.

`freq-table-hz` não está no exemplo do binding, mas é necessária: sem ela (ou uma tabela OPP) o
`ufshcd-pltfrm` ignora a lista de clocks, eles nunca são ligados e o boot para esperando o rootfs.

Testado em 2026-12-23 na K3 Pico-ITX de 16 GB com o Linux 7.4 (`7.4.0-00022`): a placa inicia pela
UFS, `systemctl is-system-running` responde `running`, o `powervr` carrega e os 11 testes do
`testGpuFwVulkan` que passavam no 7.4-rc4 continuam passando.
