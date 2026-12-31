<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Thalles Campagnani -->

# Imagination Rogue B-Series free firmware

This is free firmware (GPLv3, GNU C23) for the MIPS microcontroller of
Imagination PowerVR Rogue **B-Series** GPUs. It is a clean-room implementation
and runs under the mainline Linux `powervr` driver and the Mesa `pvr` Vulkan
driver. The firmware needs only one change in the driver: accepting the BVNC as
experimental. The patches for the two boards, and the bug fixes found on the way,
are in [patches/](#patches).

| GPU | BVNC | SoC | Board | State |
|---|---|---|---|---|
| **BXE-2-32** | `36.29.52.182` | SpacemiT K1 | Banana Pi BPI-F3 | runs Vulkan, 64 of 64 |
| **BXM-4-64** | `36.56.104.183` | SpacemiT K3 | K3 Pico-ITX | runs Vulkan, 64 of 64 |

The numbers are those of `all` in [testGpuFwVulkan](https://github.com/NoBlobs/testGpuFwVulkan), on Linux 7.4 and Mesa
`f725b21` with the patches of this repository. This is a beta: it is good for development, not for production.

| Suite | BXE-2-32 (2026-12-26) | BXM-4-64 (2026-12-26) |
|---|---|---|
| testGpuFwVulkan, `all` | 64 of 64 | 64 of 64 |
| testGpuFwVulkan, recovery, priority, load and benchmarks | 29 of 29 | 29 of 29 |
| [testGpuFwLinuxPvr](https://github.com/NoBlobs/testGpuFwLinuxPvr) | 112 of 113; `sys-suspend` cannot run on this board | 112 of 113; the same |
| Vulkan CTS, two samples of about 10000 cases | all of the 1997 and 1996 supported ones pass | all of the 1997 and 1996 supported ones pass |

The details are in
[docs/acceptance-tests/](docs/acceptance-tests/index.rst).

## Status

Both GPUs, unless noted:

| Area | State |
|---|---|
| Boot, `firmware_started` handshake, firmware trace | works |
| Kernel CCB commands (MMUCACHE, CLEANUP, POW, …) | works |
| Client CCB scheduling, fences and updates | works |
| Runtime PM: idle → power off → warm boot | works |
| Compute | works |
| Transfer | works |
| Geometry and fragment, render-target arrays | works |
| Parameter memory: free list grow, out of memory | works, but see the partial renders below |
| Hardware recovery (HWR) | works, also for errors of the parameter manager: the job at fault is discarded and reported to the host, with the address of a page fault. Other jobs that are lost with it are reported too |
| Statistics | GPU utilisation counters and time correlation published for the host |
| Timestamps of Vulkan | works, with the kernel patch `patches-vk1.4/03-job-timestamp` |
| Preemption (context switch) | The [Linux patch](patches/patches-linux/03-patches-new-features/) enables fragment preemption on the K1 and K3 by BVNC. See [K1 tests](docs/logRefs/36.29.52.182/E090-fragment-preemption-suites.md) and [K3 tests](docs/logRefs/36.56.104.183/E007-preemption-and-the-start-of-a-transfer.md). |
| Clock that follows the load | works on the BXE-2-32 only (our device tree has no frequencies for the BXM-4-64 yet), chosen by Linux or by the firmware. **Off by default**, and then the BXE-2-32 stays at 819.2 MHz and the BXM-4-64 at 1 GHz: add `powervr.dvfs=linux` or `powervr.dvfs=firmware` to the command line of the kernel ([E097](docs/logRefs/36.29.52.182/E097-clock-follows-the-load.md)) |
| Performance counters | work on the BXE-2-32, with `tools/pvr-perf.py` ([E098](docs/logRefs/36.29.52.182/E098-performance-counters.md)) |

Known problems:

- **Partial renders** need a patch for Mesa: when a frame has so much geometry that the
  parameter memory runs out (`bigpb` from 5 million triangles on the BXE-2-32, 12
  million on the BXM-4-64), Mesa without
  `patches/patches-mesa/03-patches-new-features/20-partial-render` loses the image
  ([E073](docs/logRefs/36.29.52.182/E073-partial-render-mesa.md)).
- **A reset takes innocent work with it.** What runs or waits next to the job at fault can be lost, and its application gets
  `VK_ERROR_DEVICE_LOST` ([E085](docs/logRefs/36.29.52.182/E085-innocent-render-and-unbind.md)).
- **Only fragments are preempted by default on K1 and K3.** Use [`powervr.ctx_switch`](patches/patches-linux/03-patches-new-features/01-ctx-switch/#boot-time-override) for testing. Urgent work can wait for transfers, geometry and compute jobs. Compute and geometry preemption require additional Mesa support.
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
patches/patches-linux/  Linux patches and the script that applies them
patches/patches-mesa/   Mesa patches and the script that applies them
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

The default kernel series uses UAPI 1.3 with FWIF 1.2 for Vulkan timestamps.
For FWIF 1.1, use `make -C src FWIF=1.1` and pass `--uapi 1.2` to the Linux
patch script. The same Mesa build supports both configurations.

| Folder | Content |
|---|---|
| [Linux series](patches/patches-linux/README.md) | Ordered profiles, firmware versions, application instructions and replay tests |
| [GPU enablement](patches/patches-linux/01-patches-enable/) | K1 and K3 power domains, BVNCs, device trees and defconfig |
| [Common fixes](patches/patches-linux/02-patches-bugs-fix/) | Twelve fixes for the PowerVR driver |
| [Clock rates](patches/patches-linux/01-patches-enable/) and [preemption](patches/patches-linux/03-patches-new-features/) | GPU clocks and scheduler controls |
| [UAPI 1.2](patches/patches-linux/05-patches-new-features-UAPI1.2/) | Lost contexts, CPU-cached memory and asynchronous VM_BIND |
| [FWIF 1.2](patches/patches-linux/06-patches-performance-FWIF1.2/) and [UAPI 1.3](patches/patches-linux/07-patches-new-features-UAPI1.3-FWIF1.2/) | DVFS and counters, then job timestamps |
| [Board extras](patches/patches-linux/EXTRA/) | EEPROM, UFS, display and USB |
| [patches-mesa](patches/patches-mesa/README.md) | fixes to the Mesa `pvr` driver, Vulkan 1.4, and [optional paths that are faster](patches/patches-mesa/05-patches-performance/README.md) |

## Running on a board

1. Build the kernel. With a clone of Linux that has the `v7.4` tag in
   `patches/patches-linux/linux`, this script creates the branch `k1-gpu`, which is for
   both boards:

   ```bash
   cd patches/patches-linux && ./apply-patches.py
   ```

   The READMEs of the two `patches-enable-*` folders say how to build it.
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
   `Initialized powervr 1.3.0 for cac00000.gpu`.
4. For Vulkan, build Mesa with its patches: see
   [patches/patches-mesa/README.md](patches/patches-mesa/README.md).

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
