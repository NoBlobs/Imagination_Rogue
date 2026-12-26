<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Imagination Rogue B-Series free firmware

This is free firmware (GPLv3, GNU C23) for the MIPS microcontroller of
Imagination PowerVR Rogue **B-Series** GPUs. It is a clean-room implementation
and runs under the mainline Linux `powervr` driver and the Mesa `pvr` Vulkan
driver. The firmware needs only one change in the driver: accepting the BVNC as
experimental. The patches for the two boards, and the bug fixes found on the way,
are in [patchs/](#patches).

| GPU | BVNC | SoC | Board | State |
|---|---|---|---|---|
| **BXE-2-32** | `36.29.52.182` | SpacemiT K1 | Banana Pi BPI-F3 | runs Vulkan, 64 of 64 |
| **BXM-4-64** | `36.56.104.183` | SpacemiT K3 | K3 Pico-ITX | runs Vulkan, 61 of 61 tests with an older firmware |

The numbers are those of `all` in [testGpuFwVulkan](https://github.com/NoBlobs/testGpuFwVulkan), on Linux 7.4 and Mesa
`f725b21` with the patches of this repository. This is a beta: it is good for development, not for production.

| Suite | BXE-2-32 (2026-12-26) | BXM-4-64 (2026-12-24) |
|---|---|---|
| testGpuFwVulkan, `all` | 64 of 64 | 61 of 61 |
| testGpuFwVulkan, recovery, priority, load and benchmarks | 29 of 29 | not run with this version |
| [testGpuFwLinuxPvr](https://github.com/NoBlobs/testGpuFwLinuxPvr) | 112 of 113; `sys-suspend` cannot run on this board | not run with this version |
| Vulkan CTS, a sample of 10046 cases | all of the 1996 supported ones pass | not run |

**The BXM-4-64 has not run the firmware and the patches since 2026-12-25 yet.** The details are in
[docs/acceptance-tests/](docs/acceptance-tests/index.rst).

## Status

Both GPUs, unless noted:

| Area | State |
|---|---|
| Boot, `firmware_started` handshake, firmware trace | works |
| Kernel CCB commands (MMUCACHE, CLEANUP, POW, …) | works |
| Client CCB scheduling, fences and updates | works |
| Runtime PM: idle → power off → warm boot | works, but see the power-off between a geometry and its fragment below |
| Compute | works |
| Transfer | works |
| Geometry and fragment, render-target arrays | works |
| Parameter memory: free list grow, out of memory | works, but see the partial renders below |
| Hardware recovery (HWR) | works, also for errors of the parameter manager: the job at fault is discarded and reported to the host, with the address of a page fault. Other jobs that are lost with it are reported too |
| Statistics | GPU utilisation counters and time correlation published for the host |
| Timestamps of Vulkan | works, with the kernel patch `patchs-vk1.4/03-job-timestamp` |
| Preemption (context switch) | works for fragments and compute, and is on by default with our kernel patches (`ctx_switch=0xC` of `patchs/patchs-linux/patchs-experimental`). **Compute needs our Mesa**: with another one, load `powervr` with `ctx_switch=0x4`. Both of our suites pass on the BXE-2-32 ([E092](docs/logRefs/36.29.52.182/E092-compute-preemption.md)); not tested on the BXM-4-64 |
| Clock that follows the load | works on the BXE-2-32, chosen by Linux or by the firmware. **Off by default**: add `powervr.dvfs=linux` or `powervr.dvfs=firmware` to the command line of the kernel ([E097](docs/logRefs/36.29.52.182/E097-clock-follows-the-load.md)) |
| Performance counters | work on the BXE-2-32, with `tools/pvr-perf.py` ([E098](docs/logRefs/36.29.52.182/E098-performance-counters.md)) |

Known problems:

- **Partial renders** need a patch for Mesa: when a frame has so much geometry that the
  parameter memory runs out (`bigpb` from 5 million triangles on the BXE-2-32, 12
  million on the BXM-4-64), Mesa without
  `patchs/patchs-mesa/patchs-vk1.4/28-partial-render` loses the image
  ([E073](docs/logRefs/36.29.52.182/E073-partial-render-mesa.md)).
- **A reset takes innocent work with it.** What runs or waits next to the job at fault can be lost, and its application gets
  `VK_ERROR_DEVICE_LOST` ([E085](docs/logRefs/36.29.52.182/E085-innocent-render-and-unbind.md)).
- **No preemption of transfers, and geometry is off by default:** urgent work waits for the end of that part of the job that runs. `ctx_switch=0xE` turns
  geometry on ([E095](docs/logRefs/36.29.52.182/E095-geometry-and-layer-preemption.md)). With a Mesa without our
  patches, that of compute must be off too (`ctx_switch=0x4`), or programs lose the device.
- **BXM-4-64 only**, fixed or changed since the last run on the board, but not tested there yet:
  - a power-off between a geometry and its fragment loses the render
    ([E071](docs/logRefs/36.29.52.182/E071-power-off-after-geometry.md)). The kernel patch
    `patchs/patchs-linux/patchs-bug-fix/06-power-between-geometry-and-fragment` keeps the GPU on in between. On the BXE-2-32 the
    firmware saves the state ([E075](docs/logRefs/36.29.52.182/E075-pm-state-at-power-off.md));
  - page faults at address 0, rarely, if the kernel changes the page tables while a job runs
    ([E004](docs/logRefs/36.56.104.183/E004-mmucache-during-a-job.md));
  - with more than 7 contexts at the same time, a transfer sometimes hangs
    ([E006](docs/logRefs/36.56.104.183/E006-transfers-beside-other-clients.md));
  - a hang without a page fault is only found after 30 s. The BXE-2-32 finds it in 0.1 to 0.4 s
    ([E074](docs/logRefs/36.29.52.182/E074-progress-check.md)).
- **Lost contexts:** applications only get `VK_ERROR_DEVICE_LOST` with the kernel patches and
  with the patches for Mesa.

The experiments behind these results are in [docs/logRefs/](docs/logRefs/README.md), and
the open questions in [docs/questions.md](docs/questions.md).

## Clean-room process

The work is split between two teams:

- The **dirty team** analysed the original firmware and wrote a functional
  specification for each GPU. They contain no code. Each is published as its own
  public repository and included here as a git submodule:
  - BXE-2-32 (SpacemiT K1):
    [docsClean/BXE-2-32/](docsClean/BXE-2-32/README.md), from
    [NoBlobs-docsClean/Imagination_BXE-2-32](https://github.com/NoBlobs-docsClean/Imagination_BXE-2-32);
  - BXM-4-64 (SpacemiT K3):
    [docsClean/BXM-4-64/](docsClean/BXM-4-64/README.md), from
    [NoBlobs-docsClean/Imagination_BXM-4-64](https://github.com/NoBlobs-docsClean/Imagination_BXM-4-64).
- The **clean team** wrote everything else in this repository. Its only sources are:
  - `docsClean/BXE-2-32/` and `docsClean/BXM-4-64/`, each for its own GPU;
  - the public upstream Linux `drm/imagination` headers and driver;
  - public Mesa;
  - public MIPS architecture documents;
  - experiments on the boards with **this** firmware, recorded in
    [docs/logRefs/](docs/logRefs/README.md).

The clean team never read, ran or disassembled the vendor firmware or the vendor
driver sources. Gaps in the specification are sent back as questions in
[docs/questions.md](docs/questions.md).

## Repository layout

```
docsClean/   functional specifications from the dirty team, one git submodule per GPU (read-only)
src/         firmware: C23, Makefile, linker script
src/bvnc/<b.v.n.c>/  per-GPU constants (bvnc.h), sequences (seq.c) and microMIPS assembly (boot.S, vectors.S)
patchs/patchs-linux/  Linux patches and the script that applies them
patchs/patchs-mesa/   Mesa patches and the script that applies them
tools/       .fw packer, trace-ID generator, deploy / test / register-probe scripts
docs/        implementation documentation
docs/logRefs/<b.v.n.c>/  experiment log of each GPU (E001…)
build/       build output (git-ignored)
```

## Getting the sources

The specifications in `docsClean/` are submodules, so clone with them:

```bash
git clone --recurse-submodules <this repository>
```

In an existing clone, `git submodule update --init` fetches them. To move to a newer
version of a specification, run `git submodule update --remote docsClean/BXE-2-32` (or
`docsClean/BXM-4-64`), then commit the new pointer.

## Building

Requirements: python3, and GCC (14 or later) and binutils for little-endian MIPS. The
default toolchain is a `mipsel-elf` one in `/opt/rgxcross`:

```bash
make -C src                        # BXE-2-32 (default BVNC=36.29.52.182)
make -C src BVNC=36.56.104.183     # BXM-4-64
```

Cross compilers of the distributions work too, that of Debian 13 (`gcc-14-mipsel-linux-gnu`) and that of
Fedora (`gcc-mips64-linux-gnu`). The BXE-2-32 results above are of a build with the one of Fedora, GCC 16.2.1:

```bash
make -C src CROSS=/usr/bin/mipsel-linux-gnu- GCC=/usr/bin/mipsel-linux-gnu-gcc-14    # Debian
make -C src CROSS=/usr/bin/mips64-linux-gnu- GCC=/usr/bin/mips64-linux-gnu-gcc \
     LD="/usr/bin/mips64-linux-gnu-ld -m elf32ltsmip"                                # Fedora
```

The output is `build/free_rogue_<b.v.n.c>_v<FWIF>.fw` (`FWIF ?= 1.2`, the FWIF ABI
version it implements), the container that the mainline driver loads. The driver
asks for `powervr/rogue_<b.v.n.c>_v<FWIF major>.fw`, so install it under that name.
Build flags, the toolchain and the experiment knobs are described in
[docs/firmware/build-and-toolchain.rst](docs/firmware/build-and-toolchain.rst).

## Patches

| Folder | Content |
|---|---|
| [patchs-enable-k1-bxe_2_32](patchs/patchs-linux/patchs-enable-k1-bxe_2_32/README.md) | GPU of the K1: power domain, BVNC, device tree, defconfig |
| [patchs-enable-k3-bxm_4_64](patchs/patchs-linux/patchs-enable-k3-bxm_4_64/README.md) | the same for the K3, and its UFS |
| [patchs-bug-fix](patchs/patchs-linux/patchs-bug-fix/README.md) | bugs of the `powervr` driver that affect every GPU; three can be triggered without privileges |
| [patchs-vk1.4](patchs/patchs-linux/patchs-vk1.4/README.md) | UAPI that a Vulkan 1.4 driver needs: reporting lost contexts, timestamps, memory that is cached on the CPU, and asynchronous binds (`VM_BIND`) |
| [patchs-experimental](patchs/patchs-linux/patchs-experimental/README.md) | `ctx_switch` and `hcs_deadline_ms` parameters |
| [patchs-performance](patchs/patchs-linux/patchs-performance/README.md) | the clock that follows the load, and the performance counters |
| `patchs-community-k1`, `-k3`, `-pvr` | series by other authors that are not in mainline yet |
| [patchs-mesa](patchs/patchs-mesa/README.md) | fixes to the Mesa `pvr` driver, Vulkan 1.4, and [optional paths that are faster](patchs/patchs-mesa/patchs-performance/README.md) |

## Running on a board

1. Build the kernel. With a clone of Linux that has the `v7.4` tag in
   `patchs/patchs-linux/linux`, this script creates the branch `k1-gpu`, which is for
   both boards:

   ```bash
   cd patchs/patchs-linux && ./apply-patchs.py
   ```

   The READMEs of the two `patchs-enable-*` folders say how to build it.
2. Install the firmware where the kernel finds it before the stock location (for the
   K3, change both names to `36.56.104.183`):

   ```bash
   sudo install -D -m 0644 build/free_rogue_36.29.52.182_v1.2.fw \
       /lib/firmware/updates/powervr/rogue_36.29.52.182_v1.fw
   ```

3. Load the driver:

   ```bash
   sudo modprobe powervr exp_hw_support=1
   ```

   The kernel log should show `FW version v1.2 (build 1 OS)` and
   `Initialized powervr 1.2.0 for cac00000.gpu`.
4. For Vulkan, build Mesa with its patches: see
   [patchs/patchs-mesa/README.md](patchs/patchs-mesa/README.md).

`tools/deploy.sh` and the other scripts automate these steps for the K1.

## Documentation

The documentation in `docs/` is written in reStructuredText and built with Sphinx (`make -C docs`, see [docs/README.md](docs/README.md)):

| Section | License | Content |
|---|---|---|
| [docs/index.rst](docs/index.rst) | `GPL-3.0-or-later` | documentation index, status overview and provenance labels |
| [docs/hardware/](docs/hardware/index.rst) | `CC-BY-SA-4.0` | GPU architecture (BXE-2-32 so far), MIPS memory/remap, RGX registers, GPU bring-up/PM/HWR, reference board and safety rules |
| [docs/linux-driver/](docs/linux-driver/index.rst) | `GPL-2.0-only` | mainline `powervr` driver role, UAPI, kernel integration, `.fw` container/ABI, host↔firmware protocol, test workflow |
| [docs/mesa-driver/](docs/mesa-driver/index.rst) | `MIT` | the Vulkan driver of Mesa: architecture, compiler, kernel interface, build and debug, patches and features |
| [docs/firmware/](docs/firmware/index.rst) | `GPL-3.0-or-later` | source architecture, GCC toolchain and knobs, boot/runtime/TLB, scheduler and kicks, power/HWR/stats, status and experiments |
| [docs/acceptance-tests/](docs/acceptance-tests/index.rst) | `GPL-3.0-or-later` | the test suites, how to run them, and their results |
| [docs/logRefs/](docs/logRefs/README.md) | `GPL-3.0-or-later` | experiments and raw findings, one folder per BVNC |

## License

Copyright (C) 2026 Thalles Campagnani

This project is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version. It is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See [LICENSE](LICENSE) for details.

This project is not affiliated with or endorsed by Imagination, SpacemiT, Banana Pi
or Samsung; product names belong to their owners.
