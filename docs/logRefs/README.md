<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Experiment log (logRefs)

This folder records the experiments on the board that produced a new finding: a
behaviour the spec did not describe, an assumption confirmed or refuted, or a hardware
fact found by observation. The experiments are kept per GPU core, in
`logRefs/<b.v.n.c>/`, because a finding on one GPU does not carry over to
another. Each file covers one experiment and has these parts:

- **Question**: what we wanted to know
- **Set-up**: firmware build, kernel, commands
- **Observation**: raw values, with large dumps in `<b.v.n.c>/data/`
- **Conclusion**: what changed in the code or the docs
- **Clean-room note**: why the method is acceptable

Clean-room rule for every experiment: we observe **our own firmware** and the GPU
hardware it drives, through the public host driver and `/dev/mem`. The vendor firmware
is never run, read or disassembled, and no dirty-team material is used.

| GPU | BVNC | SoC | Experiments |
|---|---|---|---|
| BXE-2-32 | `36.29.52.182` | SpacemiT K1 | [36.29.52.182/](36.29.52.182/README.md) (E001…) |
| BXM-4-64 | `36.56.104.183` | SpacemiT K3 | [36.56.104.183/](36.56.104.183/README.md) (E001…) |

Experiment ids are numbered per GPU. The Sphinx role ``:exp:`E013` `` links an
experiment of the BXE-2-32; ``:exp:`36.56.104.183/E001` `` names the GPU
explicitly.
