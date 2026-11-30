.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

===============================================================
``bvnc/36.29.52.182/bvnc.h`` — Per-GPU constants (BXE-2-32, K1)
===============================================================

Everything in the firmware that depends on the GPU core: the BVNC, the device
information of the ``.fw`` container (read by ``tools/mkfw.py``) and the
hardware values the code uses. ``make BVNC=<b.v.n.c>`` selects the header;
a GPU without one does not build.

.. c:namespace:: bvnc_36_29_52_182

.. c:autodoc:: bvnc/36.29.52.182/bvnc.h
