.. SPDX-License-Identifier: GPL-3.0-or-later
.. Copyright (C) 2026 Thalles Campagnani

=======================================
``boot.S`` and ``vectors.S`` — Assembly
=======================================

The reset code and the exception page are per GPU: each BVNC has its own
``boot.S`` and ``vectors.S`` in ``src/bvnc/<b.v.n.c>/``, next to its
``bvnc.h`` (which also holds the wired TLB layout they use).

BXE-2-32 (``36.29.52.182``)
===========================

``boot.S``
----------

.. asm-autodoc:: bvnc/36.29.52.182/boot.S

``vectors.S``
-------------

.. asm-autodoc:: bvnc/36.29.52.182/vectors.S

BXM-4-64 (``36.56.104.183``)
============================

.. c:namespace-push:: bxm

Same entry-point names as the BXE-2-32 files, documented under the ``bxm``
C namespace.

``boot.S``
----------

.. asm-autodoc:: bvnc/36.56.104.183/boot.S

``vectors.S``
-------------

.. asm-autodoc:: bvnc/36.56.104.183/vectors.S

.. c:namespace-pop::
