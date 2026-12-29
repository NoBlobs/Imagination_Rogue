#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
"""Apply the patches for the SpacemiT K1 (BXE-2-32) and K3 (BXM-4-64) GPUs on top
of Linux v7.4.

Order:
  1. patchs-enable-k1-bxe_2_32  (01 to 06: power domain, powervr, DT, defconfig, clock)
  2. patchs-community-k1        (only 05-bpif3-eeprom-mac: MAC from the EEPROM)
  3. patchs-community-k3        (only 07-ufs: UFS host driver, for the K3 rootfs)
  4. patchs-enable-k3-bxm_4_64  (only 04, 05, 07 and 08: powervr BXM-4-64, K3 GPU and UFS DT, clock)
  5. patchs-community-k3        (only 10-display-clk and 08-display: DisplayPort output of the K3)
  6. patchs-enable-k3-bxm_4_64  (only 09 to 12: display, UFS and USB in the defconfig, display power domains)
  7. patchs-community-pvr       (DRM_PVR_DEV_QUERY_FW_INFO_GET, UAPI 1.1.0)
  8. patchs-experimental        (ctx_switch and hcs_deadline_ms parameters)
  9. patchs-bug-fix             (powervr driver fixes, 01 to 07)
 10. patchs-vk1.4               (UAPI needed by Vulkan 1.4, UAPI 1.2.0)
 11. patchs-bug-fix             (08 to 10, which come after 10: 08 also fixes its code)
 12. patchs-performance         (clock that follows the load, performance counters)
 13. patchs-bug-fix             (11, the latest one)
 14. patchs-enable-k1-bxe_2_32  (07-k1-display: K1 HDMI display driver, DT and defconfig)

The kernel is changed only through patches in these folders, never by hand in
the tree. Every run recreates the branch from the original base (v7.4)
and applies each patch with `git am -3`, so the branch is always exactly the
result of the patches.

So that no work is lost, the script refuses to run if the tree has
uncommitted changes, or if the branch already exists with a commit that
matches no patch (compared by `git patch-id`): turn that commit into a patch
in one of the folders first, or use --force to discard it.

If a patch fails, `git am` is aborted and the branch keeps the patches that
were already applied.

Usage:
  ./apply-patchs.py                       # tree ./linux, branch k1-gpu
  ./apply-patchs.py --tree ~/linux --branch my-branch
  ./apply-patchs.py --dry-run             # only list what would be applied
"""

import argparse
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent

BASE = "v7.4"

# Groups in application order: (folder, subfolders). With subfolders None,
# every NN-* folder of the group is applied in alphabetical order; with a
# list, only those, in that order. In a folder, the patches are the loose
# NNNN-*.patch files (git format-patch format) or, in folders downloaded with
# b4, the ones listed in the "series" file of *.patches/.
#
# From patchs-community-k1 only 05 is applied: 00 and 01 are the same series
# that patchs-enable-k1-bxe_2_32 already applies, and 02 to 04 are not part
# of this branch.
#
# From patchs-community-k3 only 07 (UFS host driver), 08 (display) and 10 (the
# clock patch that 08 needs) are applied: the K3 boots from UFS, and v7.4 has no
# driver for it or for the display. The last patch of 08 is in SKIP, see there.
#
# From patchs-enable-k3-bxm_4_64 only 04 (BVNC 36.56.104.183 in powervr), 05
# (GPU node in k3.dtsi and on the Pico-ITX), 07 (the same for UFS) and 08 (GPU at 1 GHz) are applied: 01 and 02 are
# identical to the K1 ones (same patch-id), 06 has the same diff as the K1
# 05-defconfig, 09 replaces the patch in SKIP, 10 enables the UFS, 11 and 12 complete the display and the USB, and 03 (probe without power-domains) is an alternative not
# needed when the power domain works (see its README).
GROUPS = [
    ("patchs-enable-k1-bxe_2_32", ["01-clk-pm-aux", "02-power-domain",
                                   "03-pvr-bxe-2-32", "04-k1-gpu-dts",
                                   "05-defconfig", "06-k1-gpu-clock"]),
    ("patchs-community-k1", ["05-bpif3-eeprom-mac"]),
    ("patchs-community-k3", ["07-ufs"]),
    ("patchs-enable-k3-bxm_4_64", ["04-pvr-bxm-4-64", "05-k3-gpu-dts",
                                   "07-k3-ufs-dts", "08-k3-gpu-clock"]),
    ("patchs-community-k3", ["10-display-clk", "08-display"]),
    ("patchs-enable-k3-bxm_4_64", ["09-k3-display-defconfig",
                                   "10-k3-ufs-defconfig",
                                   "11-k3-display-power-domains",
                                   "12-k3-usb-defconfig"]),
    ("patchs-community-pvr", None),
    ("patchs-experimental", None),
    ("patchs-bug-fix", ["01-job-cmd-double-free", "02-sync-null-syncobj",
                        "03-runtime-idle-after-irq", "04-hwrt-layer-limit",
                        "05-stop-gpu-before-free",
                        "06-power-between-geometry-and-fragment",
                        "07-mmu-flush-race"]),
    ("patchs-vk1.4", None),
    ("patchs-bug-fix", ["08-unbind-while-in-use", "09-hard-reset-of-a-hung-gpu",
                       "10-irq-handler-waits-for-suspend"]),
    ("patchs-performance", None),
    ("patchs-bug-fix", ["11-close-with-running-jobs"]),
    ("patchs-enable-k1-bxe_2_32", ["07-k1-display"]),
]

# Patches of downloaded series that are not applied. The folders keep the series
# as they were posted, so what is left out is listed here.
#
# The defconfig patch of the display does not apply after our 05-defconfig,
# which changes the same lines: patchs-enable-k3-bxm_4_64/09 has it rebased.
SKIP = {
    "0016_riscv_defconfig_spacemit_k3_enable_display_driver.patch",
}


def git(tree, *args, check=True, capture=False):
    """Run a git command in the tree and return the completed process."""
    return subprocess.run(
        ["git", "-C", str(tree), *args],
        check=check,
        text=True,
        stdout=subprocess.PIPE if capture else None,
        stderr=subprocess.PIPE if capture else None,
    )


def patches_in(folder):
    """The patches of an NN-* folder, in the order they must be applied."""
    loose = sorted(folder.glob("*.patch"))
    if loose:
        return loose
    out = []
    for quilt in sorted(folder.glob("*.patches")):
        series = quilt / "series"
        if not series.is_file():
            sys.exit(f"error: {quilt} has no series file")
        for line in series.read_text().splitlines():
            name = line.split("#", 1)[0].strip()
            if name and name not in SKIP:
                patch = quilt / name
                if not patch.is_file():
                    sys.exit(f"error: {series} names {name}, which does not exist")
                out.append(patch)
    return out


def collect_patches():
    """Return the list [(group, patch)] in application order."""
    patches = []
    for group, subs in GROUPS:
        gdir = HERE / group
        if not gdir.is_dir():
            sys.exit(f"error: folder not found: {gdir}")
        if subs is None:
            dirs = [sub for sub in sorted(gdir.iterdir()) if sub.is_dir()]
        else:
            dirs = [gdir / sub for sub in subs]
            for d in dirs:
                if not d.is_dir():
                    sys.exit(f"error: folder not found: {d}")
        found = [p for sub in dirs for p in patches_in(sub)]
        if not found:
            sys.exit(f"error: no .patch in {gdir}")
        patches += [(group, p) for p in found]
    return patches


def patch_id(text):
    """``git patch-id --stable`` of a diff (or None if there is no diff)."""
    r = subprocess.run(["git", "patch-id", "--stable"], input=text, text=True,
                       stdout=subprocess.PIPE, check=True)
    return r.stdout.split()[0] if r.stdout.strip() else None


def lost_commits(tree, base, branch, patches):
    """The commits of base..branch that no patch reproduces."""
    ids = {patch_id(p.read_text(errors="replace")) for _, p in patches}
    out = []
    revs = git(tree, "rev-list", "--reverse", f"{base}..refs/heads/{branch}",
               capture=True).stdout.split()
    for rev in revs:
        diff = git(tree, "show", "--format=", rev, capture=True).stdout
        if patch_id(diff) not in ids:
            out.append(git(tree, "log", "-1", "--format=%h %s", rev,
                           capture=True).stdout.strip())
    return out


def check_tree(tree, base, branch, patches, force):
    """Check that the tree is a usable git repository."""
    if git(tree, "rev-parse", "--git-dir", check=False, capture=True).returncode:
        sys.exit(f"error: {tree} is not a git repository")

    if git(tree, "rev-parse", "--verify", "--quiet", f"{base}^{{commit}}",
           check=False, capture=True).returncode:
        sys.exit(f"error: the base {base} does not exist in {tree} "
                 f"(try: git -C {tree} fetch --tags)")

    gitdir = Path(git(tree, "rev-parse", "--absolute-git-dir",
                      capture=True).stdout.strip())
    if (gitdir / "rebase-apply").exists():
        sys.exit("error: a 'git am' is in progress; "
                 f"run 'git -C {tree} am --abort' first")

    dirty = git(tree, "status", "--porcelain", "--untracked-files=no",
                capture=True).stdout.rstrip()
    if dirty:
        sys.exit(f"error: the tree {tree} has uncommitted changes:\n{dirty}")

    exists = not git(tree, "rev-parse", "--verify", "--quiet",
                     f"refs/heads/{branch}", check=False,
                     capture=True).returncode
    if exists and not force:
        lost = lost_commits(tree, base, branch, patches)
        if lost:
            sys.exit(f"error: the branch {branch} has commits that are in no "
                     "patch and would be lost:\n  " + "\n  ".join(lost) +
                     "\nExport them to a patch folder (git format-patch) "
                     "or use --force to discard them.")


def main():
    ap = argparse.ArgumentParser(
        description="Apply the K1 and K3 GPU patches on top of Linux v7.4.")
    ap.add_argument("--tree", type=Path, default=HERE / "linux",
                    help="Linux tree (default: ./linux next to the script)")
    ap.add_argument("--base", default=BASE,
                    help=f"base commit/tag (default: {BASE})")
    ap.add_argument("--branch", default="k1-gpu",
                    help="branch to (re)create (default: k1-gpu)")
    ap.add_argument("--force", action="store_true",
                    help="recreate the branch even if it has commits that "
                         "are in no patch (they are lost)")
    ap.add_argument("--dry-run", action="store_true",
                    help="only list the patches, without touching the tree")
    args = ap.parse_args()

    # Without this, with the output in a pipe, the script's text comes after git's.
    sys.stdout.reconfigure(line_buffering=True)

    tree = args.tree.resolve()
    patches = collect_patches()

    print(f"Base: {args.base}   Tree: {tree}   Branch: {args.branch}")
    print(f"{len(patches)} patches:")
    for group, p in patches:
        print(f"  {group}/{p.relative_to(HERE / group)}")

    if args.dry_run:
        return 0

    check_tree(tree, args.base, args.branch, patches, args.force)

    # Always from scratch: the branch goes back to the original base and gets the patches.
    git(tree, "switch", "--quiet", "-C", args.branch, args.base)

    current = None
    for n, (group, p) in enumerate(patches, 1):
        if group != current:
            print(f"\n== {group}")
            current = group
        print(f"[{n}/{len(patches)}] {p.relative_to(HERE / group)}")
        r = git(tree, "am", "-3", "--quiet", str(p), check=False, capture=True)
        if r.returncode:
            print(r.stdout, r.stderr, sep="", file=sys.stderr)
            git(tree, "am", "--abort", check=False, capture=True)
            print(f"\nerror: failed at {group}/{p.relative_to(HERE / group)}; "
                  f"'git am' aborted. The branch {args.branch} keeps the "
                  f"{n - 1} patches before it.", file=sys.stderr)
            return 1

    print(f"\nDone: {len(patches)} patches applied on the branch {args.branch}.")
    git(tree, "log", "--oneline", f"{args.base}..HEAD")
    return 0


if __name__ == "__main__":
    sys.exit(main())
