.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

================================================================
``bvnc/36.56.104.183/bvnc.h`` — Per-GPU constants (BXM-4-64, K3)
================================================================

The BXM-4-64 of the SpacemiT K3, from its own specification
(:dcm:`docsClean/BXM-4-64/ <README>`). The device information and the kick
constants are complete, and the sequences that differ from other GPUs are in
its ``seq.c`` (:doc:`bvnc-seq`); ``make BVNC=36.56.104.183`` builds, but
nothing has run on a K3 yet. The open points for the specification team are listed at
the end of the header.

.. c:namespace:: bvnc_36_56_104_183

.. c:autodoc:: bvnc/36.56.104.183/bvnc.h
