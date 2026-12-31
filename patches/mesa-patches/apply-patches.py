#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
"""Apply numbered Mesa patch groups in ascending order on Mesa 58359c2.

Each standard group is applied in full. Empty groups are checkpoints.
Use --until 02, 06, 10 or 14 for a stage, and --dry-run to list patches.
Experimental series are opt-in and follow the standard groups.
"""

import argparse
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent

# Mesa main, "ir3: Use cat.u32 with half sources for NIR's pack_*_2x16_split." (2026-12-30).
BASE = "58359c2"

GROUP_RE = re.compile(r"^(\d{2})-patches-")
FOLDER_RE = re.compile(r"^\d{2}-")
EXP_DIR = HERE / "15-patches-experimental"
EXP_PREFIX = "EXP-"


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
            if name:
                patch = quilt / name
                if not patch.is_file():
                    sys.exit(f"error: {series} names {name}, which does not exist")
                out.append(patch)
    return out


def exp_folders(names):
    """The EXP-* folders asked for (\"all\" = every one, in alphabetical order)."""
    if not EXP_DIR.is_dir():
        if names and "all" not in names:
            sys.exit(f"error: {EXP_DIR} does not exist")
        return []
    avail = sorted(d for d in EXP_DIR.iterdir()
                   if d.is_dir() and d.name.startswith(EXP_PREFIX))
    if "all" in names:
        return avail
    out = []
    for n in names:
        d = EXP_DIR / n
        if not (d.is_dir() and n.startswith(EXP_PREFIX)):
            sys.exit(f"error: {n} is not an EXP-* folder in {EXP_DIR}")
        out.append(d)
    return out


def collect_patches(exp=(), until=14):
    """Walk complete groups, rejecting gaps or duplicate numbers."""
    groups = sorted(d for d in HERE.iterdir()
                    if d.is_dir() and GROUP_RE.match(d.name))
    if [int(d.name[:2]) for d in groups] != list(range(1, 16)) or groups[-1] != EXP_DIR:
        sys.exit("error: expected groups 01 through 14 and 15-patches-experimental")
    dirs = []
    for group in groups[:until]:
        series = sorted(d for d in group.iterdir()
                        if d.is_dir() and FOLDER_RE.match(d.name))
        for i, folder in enumerate(series, 1):
            if int(folder.name[:2]) != i:
                sys.exit(f"error: expected series {i:02} in {group}")
        dirs.extend(series)
    dirs += exp_folders(exp)
    patches = []
    for d in dirs:
        found = patches_in(d)
        if not found:
            sys.exit(f"error: no .patch in {d}")
        patches += found
    if not patches:
        sys.exit(f"error: no NN-patches-*/NN-* folder with patches in {HERE}")
    return patches


def patch_id(text):
    """``git patch-id --stable`` of a diff (or None if there is no diff)."""
    r = subprocess.run(["git", "patch-id", "--stable"], input=text, text=True,
                       stdout=subprocess.PIPE, check=True)
    return r.stdout.split()[0] if r.stdout.strip() else None


def lost_commits(tree, base, branch, patches):
    """The commits of base..branch that no patch reproduces."""
    ids = {patch_id(p.read_text(errors="replace")) for p in patches}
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
                 f"(try: git -C {tree} fetch upstream)")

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
                     "\nExport them to an NN-* or EXP-* folder (git format-patch) "
                     "or use --force to discard them.")


def main():
    ap = argparse.ArgumentParser(
        description="Apply the pvr driver patches on top of Mesa main.")
    ap.add_argument("--tree", type=Path, default=HERE / "mesa",
                    help="Mesa tree (default: ./mesa next to the script)")
    ap.add_argument("--base", default=BASE,
                    help=f"base commit (default: {BASE})")
    ap.add_argument("--branch", default="pvr-bxe-2-32",
                    help="branch to (re)create (default: pvr-bxe-2-32)")
    ap.add_argument("--force", action="store_true",
                    help="recreate the branch even if it has commits that "
                         "are in no patch (they are lost)")
    ap.add_argument("--exp", action="append", default=[], metavar="EXP-name",
                    help="also apply this EXP-* folder (repeatable; "
                         "'all' = every one)")
    ap.add_argument("--dry-run", action="store_true",
                    help="only list the patches, without touching the tree")
    ap.add_argument("--until", type=int, choices=range(1, 15), default=14,
                    metavar="NN", help="last standard group, inclusive (01 to 14)")
    args = ap.parse_args()
    if args.exp and args.until != 14:
        ap.error("experimental patches require the full standard series")

    # Without this, with the output in a pipe, the script's text comes after git's.
    sys.stdout.reconfigure(line_buffering=True)

    tree = args.tree.resolve()
    patches = collect_patches(args.exp, args.until)

    print(f"Base: {args.base}   Tree: {tree}   Branch: {args.branch}")
    print(f"{len(patches)} patches:")
    for p in patches:
        print(f"  {p.relative_to(HERE)}")

    if args.dry_run:
        return 0

    check_tree(tree, args.base, args.branch, patches, args.force)

    # Always from scratch: the branch goes back to the original base and gets the patches.
    git(tree, "switch", "--quiet", "-C", args.branch, args.base)

    for n, p in enumerate(patches, 1):
        print(f"[{n}/{len(patches)}] {p.relative_to(HERE)}")
        r = git(tree, "am", "-3", "--quiet", str(p), check=False, capture=True)
        if r.returncode:
            print(r.stdout, r.stderr, sep="", file=sys.stderr)
            git(tree, "am", "--abort", check=False, capture=True)
            print(f"\nerror: failed at {p.relative_to(HERE)}; 'git am' "
                  f"aborted. The branch {args.branch} keeps the {n - 1} "
                  "patches before it.", file=sys.stderr)
            return 1

    print(f"\nDone: {len(patches)} patches applied on the branch {args.branch}.")
    git(tree, "log", "--oneline", f"{args.base}..HEAD")
    return 0


if __name__ == "__main__":
    sys.exit(main())
