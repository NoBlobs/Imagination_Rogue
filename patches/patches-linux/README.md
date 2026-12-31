# Linux v7.4 PowerVR patch series

Run from this directory. The [manifest](series) lists the files (including optional HCS) in application order.
The [migration map](migration.tsv) relates each original ID and path to its new location.
The [plan](plan.md) records dependencies, reference trees and validation criteria.

```sh
./apply-patches.py --dry-run
./apply-patches.py --tree ~/linux --branch k1-gpu
./apply-patches.py --tree ~/linux --branch pvr-12 --uapi 1.2
./apply-patches.py --tree ~/linux --branch pvr-perf --until 06
./apply-patches.py --tree ~/linux --branch pvr-review --review
```

Each application starts from v7.4 and recreates the chosen branch. Use a fresh branch
when migrating from the old layout. The patch-ID check protects earlier commits including
the old versions of the rebased patches. Keep the original branch until its tree has been
compared with the new one. A failed patch stops the run. The script uses plain Git mail
application with three-way merging disabled.

| Last folder | UAPI | FWIF | Numbered only | With board extras |
|---|---|---|---:|---:|
| `--until 03` | 1.1 | 1.1 | 26 | 55 |
| `--until 05` or `--uapi 1.2` | 1.2 | 1.1 | 30 | 59 |
| `--until 06` | 1.2 | 1.2 | 34 | 63 |
| `--until 07` or `--uapi 1.3` (default) | 1.3 | 1.2 | 35 | 64 |
| `--until 08` (experimental HCS) | 1.3 | 1.2 | 36 | 65 |

Use `--numbered-only` to omit the 29 board extras. Keep the extras for systems that
boot from K3 UFS or need the board display drivers. The standalone `--review` selection
applies only 00 and 02 (13 patches). It excludes the experimental BVNC additions.
On the enabled boards, use matching firmware and `powervr.exp_hw_support=1`.

| Folder | Purpose |
|---|---|
| [00](00-patches-community-pvr/) | Community firmware query |
| [01](01-patches-enable/) | Shared power domains, K1 and K3 GPU nodes, experimental BVNCs, defconfig and initial clocks |
| [02](02-patches-bugs-fix/) | Twelve common fixes, including open-file lifetime, IRQ and close handling |
| [03](03-patches-new-features/) | Fragment preemption on K1 and K3 |
| [04](04-patches-supported/) | Optional support promotion for hardware testing |
| [05](05-patches-new-features-UAPI1.2/) | Context state, cached BOs and VM_BIND |
| [06](06-patches-performance-FWIF1.2/) | Firmware time correlation, devfreq, K1 OPPs and performance counters |
| [07](07-patches-new-features-UAPI1.3-FWIF1.2/) | Public job timestamps |
| [08](08-patches-experimental/) | Optional hard context switch deadline |
| [EXTRA](EXTRA/) | Board support, grouped by origin and applied in manifest order |

Use `--supported k1`, `--supported k3` or `--supported both` to insert folder 04 after
context switching in 03. Omit `exp_hw_support=1` when testing a promoted GPU. Hardware
qualification is pending. The counts above exclude these optional patches.
Only `--until 08` includes `hcs_deadline_ms`. The downloaded b4 series retain their original
metadata. The manifest skips K3 display patch 0016 in favor of the rebased local copy.
[Unused sources](EXTRA/unused/) are outside the manifest.

Run `python3 -m unittest -v` for selection tests. Set `PVR_LINUX_TREE` to a local Git
checkout containing v7.4 to replay the patches in an isolated Git index and verify
all checkpoint hashes. To compare independent branches, run
`git diff --exit-code old-branch new-branch` in the Linux repository.
