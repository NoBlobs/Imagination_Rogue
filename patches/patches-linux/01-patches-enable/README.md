# K1 and K3 GPU enablement

Apply the twelve patch files directly in numerical order after the community firmware query.
The two experimental GPU IDs come first. The shared clock and power-domain changes follow,
then defconfig and the K3 and K1 GPU nodes. Patches 0010–0011 fix the [K3 clock gate and set 1 GHz](k3-gpu-clock.md). Patch 0012 sets the [K1 clock to 819.2 MHz](k1-gpu-clock.md). Keep these changes together for submission. Dynamic scaling remains in folder 06.

Both SoCs enable the GPU by default.
See [K1](K1.md) and [K3](K3.md) for board-specific setup and historical test results.
