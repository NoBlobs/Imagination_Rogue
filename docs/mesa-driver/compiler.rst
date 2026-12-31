.. SPDX-License-Identifier: MIT
.. Copyright (C) 2026 Thalles Campagnani

===============
Shader compiler
===============

PCO (``src/imagination/pco/``) compiles the shaders for the USC. The application gives
SPIR-V, Mesa turns it into NIR, its common format, and PCO does the rest.

Steps
=====

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Function
     - What it does
   * - ``pco_preprocess_nir()``
     - Optimizes each shader alone, and replaces what the hardware does not have,
       like 64-bit integers
   * - ``pco_link_nir()``
     - Removes outputs of a stage that the next one does not read
   * - ``pco_lower_nir()``
     - Uses what is known about the pipeline: descriptors, attachments, robustness,
       samples
   * - ``pco_postprocess_nir()``
     - Last optimizations in NIR
   * - ``pco_trans_nir()``
     - NIR to the PCO IR, which has the instructions of the USC
   * - ``pco_process_ir()``
     - The passes on the PCO IR, below
   * - ``pco_encode_ir()``
     - PCO IR to the binary

The passes of ``pco_process_ir()``, in order: constants, optimization, virtual-register
copy removal, removal of dead code, booleans and control flow, scheduling, register
allocation, and grouping. The USC executes *instruction groups*, which do several
operations at once, so the last pass puts instructions that fit together in one group.

When NIR leaves SSA, values that come from branches or change in loops become virtual
registers, which PCO read and wrote with separate ``mbyp`` instructions.
``patches-performance/16-register-copies`` adds ``pco_opt_vregs()`` right after the first
``pco_opt()`` to read and write virtual registers directly inside a basic block when safe,
and fixes the no-op ``mbyp`` removal at the end of ``pco_ra`` so copies such as
``mbyp r0, r0`` are dropped (:exp:`36.56.104.183/E011`).

``pco_isa.py``, ``pco_ops.py`` and ``pco_map.py`` describe the instructions, and Mesa
generates the encoder from them.

Registers
=========

Each invocation has at most 248 temporary registers of 32 bits. What does not fit goes to
memory (*spilling*), which is slower.

Values that come from an ``if``, or change in a loop, can go to memory too, since
``patches-bug-fix/14-spilled-virtual-registers``. Vectors can't. If there are still too many registers when only vectors are left,
``patches-bug-fix/10-spilled-vectors`` allocates again, with a register for each component and a new
vector before each use. Before it, the compiler aborted (:exp:`E082`).

**With more than one sample there are fewer.** A fragment task takes the registers of all of
its samples at once. On the BXE-2-32, if registers × samples is more than 384, the task never
starts and the GPU hangs:

.. list-table::
   :header-rows: 1
   :widths: 30 35 35

   * - Samples
     - Registers that run
     - Registers that hang
   * - 1
     - 248 (all)
     - —
   * - 2
     - 192
     - 196
   * - 4
     - 96
     - 100

``patches-bug-fix/08-multisample-registers`` limits them. Without the merging of pixels
(``EXP-enable-pixel-merging``) twice as many run, but that is slower than using memory. The BXM-4-64
uses the same limits, which were not measured there (Q53, :exp:`E083`).

**With a barrier there are fewer too.** A compute task gets its registers when it starts, and keeps them
while it waits. If the tasks that wait leave no room for another one of their work-group, none of them
ever goes on and the GPU hangs (:exp:`36.56.104.183/E009`). ``patches-bug-fix/15-barrier-registers`` has the
limits, for work-groups of more than 32 invocations, which have more than one task. It also puts a fence
between two shaders with barriers if one of them runs one work-group at a time:

.. list-table::
   :header-rows: 1
   :widths: 46 27 27

   * - Registers
     - BXE-2-32
     - BXM-4-64
   * - Many work-groups run at the same time
     - up to 24
     - up to 16
   * - One work-group of 256 runs at a time
     - up to 48
     - up to 96
   * - One work-group of 128 runs at a time
     - up to 96
     - up to 192

Inputs with several samples
===========================

If the render has more than one sample, the fragment shader always runs once for each sample. Inputs
are calculated at the centre of the pixel, and those with ``sample`` or ``centroid`` at the sample. The
hardware also has a mode for ``centroid``, but it does not always take the same position (:exp:`E087`).

Small types
===========

The registers have 32 bits. Integers of 8 and 16 bits are calculated in 32, and so are 16-bit
floats, with a rounding after each operation. ``EXP-native-float16`` uses ``F16SOP``, which does
two operations of 16 bits at once (:exp:`E079`).

Linking without compiling
=========================

With ``patches-performance/10-fast-linking``, a pipeline made of libraries is linked by putting
binaries that already exist one after the other:

.. code-block:: text

   attribute prologs → vertex shader        fragment shader → epilog (blending, attachments)

On the BXE-2-32 it takes 0.4 ms instead of 14 to 15 ms, for 187 of 200 random pipelines. The other
ones still compile something. The code can be a bit slower, because the compiler does not see both
shaders.
