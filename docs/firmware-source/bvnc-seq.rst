.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

==============================================
``bvnc/<bvnc>/seq.c`` — Per-GPU sequences
==============================================

Each GPU implements the functions of :doc:`inc-bvnc_seq` (and
``dust_power``) in its own ``src/bvnc/<b.v.n.c>/seq.c``, from its own
specification only. The two files use the same function names, so each is
documented under its own C namespace.

BXE-2-32 (``36.29.52.182``)
===========================

.. c:namespace-push:: seq_36_29_52_182

.. c:autodoc:: bvnc/36.29.52.182/seq.c

.. c:namespace-pop::

BXM-4-64 (``36.56.104.183``)
============================

.. c:namespace-push:: seq_36_56_104_183

.. c:autodoc:: bvnc/36.56.104.183/seq.c
   :clang: -UBVNC_HEADER, -DBVNC_HEADER="bvnc/36.56.104.183/bvnc.h"

.. c:namespace-pop::
