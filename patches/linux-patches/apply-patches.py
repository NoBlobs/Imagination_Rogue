#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
"""Apply the patches for the SpacemiT K1 (BXE-2-32) and K3 (BXM-4-64) GPUs on top
of Linux v7.4.

The series manifest lists complete folders in application order. See README.md
for the checkpoint and board profiles. Each run starts from the selected base
and uses git am without three-way fallback.

So that no work is lost, the script refuses to run if the tree has
uncommitted changes, or if the branch already exists with a commit that
matches no patch (compared by `git patch-id`): turn that commit into a patch
in one of the folders first, or use --force to discard it.

If a patch fails, `git am` is aborted and the branch keeps the patches that
were already applied.

Usage:
  ./apply-patches.py                       # tree ./linux, branch k1-gpu
  ./apply-patches.py --tree ~/linux --branch my-branch
  ./apply-patches.py --dry-run             # only list what would be applied
"""

import argparse
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent

BASE = "v7.4"

# Folder names and expected counts guard against truncation and interleaving.
NUMBERED = {
    "00-patches-community-pvr": 1,
    "01-patches-enable": 12,
    "02-patches-bugs-fix": 12,
    "03-patches-new-features": 1,
    "05-patches-new-features-UAPI1.2": 4,
    "06-patches-performance-FWIF1.2": 4,
    "07-patches-new-features-UAPI1.3-FWIF1.2": 1,
    "08-patches-experimental": 1,
}
EXTRAS = {
    "EXTRA/community/k1-eeprom": 2,
    "EXTRA/community/k3-ufs": 2,
    "EXTRA/local/k3-ufs": 2,
    "EXTRA/community/k3-display": 16,
    "EXTRA/local/k3-display": 3,
    "EXTRA/local/k3-usb": 1,
    "EXTRA/local/k1-display": 3,
}
SUPPORT_GROUP = "04-patches-supported"
K1_PROMOTION = "0001-drm-imagination-promote-bxe-2-32-to-supported.patch"
K3_PROMOTION = "0002-drm-imagination-promote-bxm-4-64-to-supported.patch"
# Both IDs share a fall-through in the experimental block. The standalone
# K3 diff must keep the K1 case and its experimental return.
PROMOTIONS = {
    "k1": (K1_PROMOTION,),
    "k3": ("k3-only.mbox",),
    "both": (K1_PROMOTION, K3_PROMOTION),
}
CHECKPOINTS = {"03": "1.1", "05": "1.2", "06": "1.2", "07": "1.3", "08": "1.3"}
DEFAULT_STOP = {"1.2": "05", "1.3": "07"}


def git(tree, *args, check=True, capture=False):
    """Run a git command in the tree and return the completed process."""
    return subprocess.run(
        ["git", "-C", str(tree), *args],
        check=check,
        text=True,
        stdout=subprocess.PIPE if capture else None,
        stderr=subprocess.PIPE if capture else None,
    )


def collect_patches(uapi="1.3", *, until=None, numbered_only=False, review=False,
                    supported=None):
    """Read the ordered manifest. Only explicit entries are eligible."""
    if supported and (review or supported not in PROMOTIONS):
        sys.exit("error: invalid support selection")
    stop = "03" if review else until or DEFAULT_STOP[uapi]
    if stop not in CHECKPOINTS or (until and CHECKPOINTS[stop] != uapi):
        sys.exit(f"error: incompatible UAPI {uapi} and checkpoint {stop}")

    manifest = HERE / "series"
    if not manifest.is_file():
        sys.exit(f"error: missing manifest {manifest}")
    names = manifest.read_text().splitlines()
    groups = {**NUMBERED, **EXTRAS}
    if len(names) != sum(groups.values()) or len(set(names)) != len(names):
        sys.exit("error: missing or duplicate entries in series")

    patches = []
    offset = 0
    for group, count in groups.items():
        selected = (group[:2] <= stop if group in NUMBERED else not numbered_only)
        if review:
            selected = group[:2] in ("00", "02")
        for name in names[offset:offset + count]:
            rel = Path(name)
            if (not name.startswith(group + "/") or ".." in rel.parts
                    or str(rel) != name or rel.suffix != ".patch"):
                sys.exit(f"error: expected a patch in {group}, got {name!r}")
            if selected:
                patch = HERE / rel
                if not patch.is_file():
                    sys.exit(f"error: missing patch {patch}")
                patches.append((group, patch))
        offset += count
        if group == "03-patches-new-features" and supported:
            for filename in PROMOTIONS[supported]:
                patch = HERE / SUPPORT_GROUP / filename
                if not patch.is_file():
                    sys.exit(f"error: missing patch {patch}")
                patches.append((SUPPORT_GROUP, patch))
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
        if patch_id(diff) in ids:
            continue
        # K1 HDMI uses one context line so it works with and without OPPs.
        short = git(tree, "show", "--format=", "-U1", rev, capture=True).stdout
        if patch_id(short) not in ids:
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
    ap.add_argument("--uapi", choices=DEFAULT_STOP,
                    help="1.2 through folder 05 or 1.3 through 07 (default)")
    ap.add_argument("--until", choices=CHECKPOINTS,
                    help="last numbered folder, before board extras (08 includes experimental HCS)")
    ap.add_argument("--numbered-only", action="store_true",
                    help="omit all optional board patches")
    ap.add_argument("--review", action="store_true",
                    help="only community PowerVR and fixes (00 + 02)")
    ap.add_argument("--supported", choices=PROMOTIONS,
                    help="opt in to K1/K3 support promotion for hardware testing")
    args = ap.parse_args()
    if args.review and (args.uapi or args.until or args.numbered_only or args.supported):
        ap.error("--review is a standalone selection")
    if args.until and args.uapi and CHECKPOINTS[args.until] != args.uapi:
        ap.error("--until is incompatible with --uapi")
    if args.review:
        args.uapi = "1.1"
    elif args.until:
        args.uapi = CHECKPOINTS[args.until]
    else:
        args.uapi = args.uapi or "1.3"

    # Without this, with the output in a pipe, the script's text comes after git's.
    sys.stdout.reconfigure(line_buffering=True)

    tree = args.tree.resolve()
    patches = collect_patches(args.uapi, until=args.until,
                              numbered_only=args.numbered_only, review=args.review,
                              supported=args.supported)

    print(f"Base: {args.base}   Tree: {tree}   Branch: {args.branch}   UAPI: {args.uapi}")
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
        r = git(tree, "am", "--no-3way", "--quiet", str(p), check=False, capture=True)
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
