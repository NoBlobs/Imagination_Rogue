.. SPDX-License-Identifier: CC-BY-SA-4.0
.. Copyright (C) 2026 Thalles Campagnani

=============================
Geometry (TA) kick registers
=============================

Register-level hardware specification of the **Geometry / Tiling Accelerator
(TA / VDM, DM 2)** kick (:dc:`kick-geometry-ta`, experimentally verified in
:exp:`E027`–:exp:`E043`).

Register-bank addressing note: geometry registers sit at fixed offsets
(``0x0400``, ``0x0C00``, …) in the geometry core's bank
(``0xCF800000 + core * 0x80000``; on single-core BXE-2-32, always the
primary core bank). The trace's ``Setup register set = N`` refers to BIF
catalogue slot ``N + 1`` (``CAT_BASE{N+1}``), not an extra register offset.

Mandatory kick phases (A–G)
===========================

Each phase depends on the completion of the previous phase:

A. Preconditions
----------------

* GPU power domain on and GPU units initialised (:doc:`gpu-bringup`).
* If this is the first kick after GPU units init and ``rf_cmd_addr != 0``,
  run the firmware compute job first (no-op on mainline ``powervr``).
* Bind the memory context to a BIF slot (1–7) and select it in
  ``ROGUE_CR_BIF_CAT_BASE_INDEX`` TA field (bits 2:0).
* ``ROGUE_CR_MULTICORE_GEOMETRY_CTRL_COMMON`` (``0xF320``) remains ``0`` on
  single-core BXE-2-32 (``[spec]`` Q16i, :exp:`E034`).

B. Load render target into PM context 0
---------------------------------------

* **First kick of an HWRTData** (``GEOM_FLAGS_FIRSTKICK``):

  * Load local and global freelists into PM context 0 (bases, stack tops,
    counts + load commands ``0x0208`` and ``0x20B0``;
    :doc:`parameter-manager-and-spm`).
  * Program ``0x0240/0x0244 = 0x80_0000_0000``, ``PM_VHEAP_TABLE``
    (``0x0248``), ``PM_MLIST0_BASE`` (``0x02D8``), ``CONTEXT_PB_BASE``
    (``0x02B0 = 3`` for separate freelists, ``0`` for shared-PB subpasses;
    :exp:`E040`), and ``0x03D0 = 0x100`` / ``0x03D4 = 1``.
  * Load zero ALIST/MLIST stack pointers via ``0x0278``/``0x02C8`` and
    commands ``0x0288``/``0x0190`` (:exp:`E037`), and clear
    ``PM_CAT_BASE_*0`` so the PM allocates fresh catalogue pages from the
    local freelist.

* **Non-first kick on the same HWRTData** (``First kick:0``, e.g. layered
  renders): **skip** the PM load — PM context 0 keeps its live stack
  pointers, catalogues and freelist state (:exp:`E039`, ``[spec]`` Q16m).
* **PM handshakes** (after PM writes, never around them; :exp:`E032`): the first kick writes
  ``CR[0x0258] = 1``, a later one ``CR[0x0250] = 1``; poll bit 0 until ``0``. The first kick then
  pulses ``0x0290`` and ``0x0198`` (:exp:`E043`).
* **PM MMU**: before the first kick, and when the HWRTData changes, flush the SLC and invalidate the
  page catalogue and the PM TLB (``0x1348``). Without it a second render faults (:exp:`E043`).

C. Geometry (TE / PPP / VDM) registers
--------------------------------------

Compiled from ``rogue_fwif_cmd_geom`` (``0x70`` B),
``rogue_fwif_hwrtdata``, ``rogue_fwif_hwrtdata_common`` and
``rogue_fwif_geom_ctx_state_per_geom`` (:dc:`kick-geometry-ta`, :exp:`E027`,
:exp:`E028`, :exp:`E029`):

.. list-table::
   :header-rows: 1
   :widths: 22 44 34

   * - Offset (core bank)
     - Data source / value
     - Notes & scaling
   * - ``0x0408`` / ``0x040C``
     - ``geom_regs.vdm_ctrl_stream_base`` (64-bit)
     - VDM control stream base
   * - ``0x0410`` / ``0x0414``
     - Read-only VDM current stream pointer
     - Observed at ``base + 0x3C / +0x40`` (:exp:`E028`)
   * - ``0x0418`` / ``0x041C``
     - ``geom_ctx_state.geom_reg_vdm_call_stack_pointer_init`` (64-bit)
     - ``VDM_CALL_STACK_POINTER`` (:exp:`E027`)
   * - ``0x0420``
     - Hardware geometry kick counter (``+1`` per kick)
     - Read-only telemetry (:exp:`E029`)
   * - ``0x0428``
     - VDM context-state base, from the static state of the render context
     - 40-bit 16 B mask (:exp:`E008`)
   * - ``0x0C00``
     - ``hwrtdata_common.te_aa``
     - ``TE_AA``
   * - ``0x0C08`` / ``0x0C10``
     - ``hwrtdata_common.te_mtile1`` / ``te_mtile2``
     - Scales ×4 per side (``0x100000`` at 256×256, ``0x400000`` at
       1024×1024)
   * - ``0x0C18``
     - ``hwrtdata_common.te_screen``
     - Max X/Y in 16×16 tiles (``0x0000_F00F`` for 256×256, ``0x0003_F03F``
       for 1024×1024)
   * - ``0x0C20``
     - ``hwrtdata_common.mtile_stride``
     - Scales with area (``0x10`` for 256×256, ``0x100`` for 1024×1024)
   * - ``0x0C28``
     - ``geom_regs.te_psg``
     - ``TE_PSG`` (observed ``0x0002_0000``)
   * - ``0x0C30`` / ``0x0C34``
     - Constants ``2`` / ``3``
     - Unchanged across 256×256 and 1024×1024
   * - ``0x0C38`` / ``0x0C3C``
     - ``hwrtdata.rgn_header_dev_addr`` (64-bit)
     - ``TE_PSGREGION_ADDR`` (region headers base)
   * - ``0x0C40`` / ``0x0C44``
     - ``hwrtdata.tail_ptrs_dev_addr`` (64-bit)
     - ``TE_TPC_ADDR`` (tail pointer cache)
   * - ``0x0C48``
     - ``hwrtdata_common.tpc_stride``
     - Only with an RTC (layered renders)
   * - ``0x0C70`` / ``0x0CA0``
     - Constants ``3`` / ``0x10``
     - Not written by our firmware (:exp:`E029`)
   * - ``0x0C80``
     - ``hwrtdata_common.multi_sample_ctl``, or ``flipped_multi_sample_ctl``
     - ``0x0C78`` is for one sample, a unit default (``0x88``)
   * - ``0x0C88``
     - ``geom_regs.ppp_ctrl``
     - ``PPP_CTRL`` (observed ``0x202``)
   * - ``0x0C90`` / ``0x0C94``
     - ``0x3089_705F`` / ``0x3089_705F``
     - Unit default (:doc:`gpu-bringup`)
   * - ``0x0C98``
     - ``hwrtdata_common.screen_pixel_max``
     - ``PPP_SCREEN``: ``(width - 1) | ((height - 1) << 16)``
   * - ``0x0CB0``
     - ``hwrtdata.rtc_dev_addr`` (64-bit), ``0`` without layers
     - Render-target cache; read at ``+0x200`` on context enable (:exp:`E028`)
   * - ``0x0CC0``
     - TA context-state base (64-bit)
     - Only to store and resume (section D)
   * - ``0x0CB8`` / ``0x0D20``
     - ``1`` / ``hwrtdata.active_render_targets``
     - RTC control; layers that are in use
   * - ``0x0CE0``
     - ``1`` first kick, ``3`` later ones, ``0`` with an RTC
     - —
   * - ``0x17A0`` / ``0x17A4``
     - ``geom_regs.tpu_border_colour_table`` (64-bit)
     - Shared register with fragment kick

D. Context-switch state and post-HWR zeroing
--------------------------------------------

* **Store** (:exp:`E095`): write the state bases ``0x0428`` and ``0x0CC0``, the store tasks
  ``0x0438``–``0x0448`` and the resume tasks ``0x0450``–``0x0460``, then ``0x0468 = 1``. After
  ``TA_FINISHED``, ``0x0430`` has bit 0 (done) and bit 1 (stored).
* **Resume**: the control stream is the stored VDM state, ``0x0418`` is the address that the store
  left there, and ``TE_PSG`` has bit 19. The state buffer changes between A and B.
* After HWR, if ``hwrtdata.geom_caches_need_zeroing`` is set, the first kick
  zeroes the TPC (``tail_ptrs_dev_addr``, ``tpc_size`` bytes) and the RTC
  (``rtc_dev_addr``, ``0x300`` bytes) with the CPU, through the GPU MMU
  (``geom_zero_caches()``, E053).
* ``CR[0x40A8] = (primary_core & 1)`` selects core/TE routing.

E. Context enable (mandatory poll)
----------------------------------

At the first kick of an HWRTData, write ``CR[0x0C68] = 1`` and poll it until bit 0 = ``0``: the
region headers are then initialised. On hardware, ``0x0C68``
reads ``1`` for ≤ 20 µs while ``0x0D00`` drops from ``0x3F`` to ``0x1F``,
then returns to ``0`` about 60 µs before ``0x0420`` increments
(``[spec]`` Q16l, :exp:`E028`, :exp:`E038`).

F. Trace, timing and watchdog
-----------------------------

Emit trace ``MAIN_119`` (``Kick TA``), sample ``ROGUE_CR_TIMER``, arm the
DM 2 watchdog deadline and record DM 2 execution state.

G. Trigger (last write)
-----------------------

Write ``CR[0x0400] = 1`` (TA/VDM run trigger). Everything in phases A–F must
be complete before this store.

Geometry completion
===================

* ``MTS_DM2_INTERRUPT_ENABLE = 0xA0`` routes only ``TA_FINISHED`` (bit 5)
  and ``PM_OUT_OF_MEMORY`` (bit 7) to HW2; ``TA_TERMINATE`` (bit 6) is not
  routed.
* Geometry completion flushes the TPC (``0x0C50``, bit 30) and, with layers, the RTC (``0x0CB8 = 2``).
  After a kick that is not the last one it also stores the VHeap (``0x0260 = 1``). Then it updates
  ``hwrtdata.state``, flushes the caches (:doc:`kicks-compute-3d-transfer`), retires the cCCB
  command and applies UFO updates (:exp:`E042`).
* The freelist state reached by geometry is stored back from PM context 0 at
  the subsequent **fragment kick** of the same HWRTData (not at
  ``TA_FINISHED``).
