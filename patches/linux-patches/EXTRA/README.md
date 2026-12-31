# Board extras

The [manifest](../series) interleaves complete community and local series.
Apply K1 EEPROM, K3 UFS (community then local), K3 display (community then local),
K3 USB and finally K1 display. The local K3 display defconfig replaces downloaded
patch 0016. The K1 HDMI hunk must apply both with and without the GPU OPP table.
The unused directory preserves alternative or duplicate series and historical indexes.
