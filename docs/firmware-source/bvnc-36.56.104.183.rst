.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

================================================================
``bvnc/36.56.104.183/bvnc.h`` — Per-GPU constants (BXM-4-64, K3)
================================================================

The BXM-4-64 of the SpacemiT K3, from its own specification
(:dcm:`docsClean/BXM-4-64/ <README>`). The device information and the kick
constants are complete. The unit-initialisation sequence is recorded as the
specification gives it, but ``gpu_init.c`` does not implement it yet, so
``make BVNC=36.56.104.183`` stops with an error naming the missing steps
(``BVNC_NEEDS_*``). The open points for the specification team are listed at
the end of the header.

.. c:namespace:: bvnc_36_56_104_183

.. c:autodoc:: bvnc/36.56.104.183/bvnc.h
