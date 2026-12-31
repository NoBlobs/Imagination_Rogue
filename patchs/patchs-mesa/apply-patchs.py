#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
"""Apply the patches for the `pvr` Vulkan driver on top of Mesa main (f725b21c8d5).

Same model as ../patchs-linux/apply-patchs.py. The patches live in NN-*
folders inside the patchs-* groups next to this script, applied in the order
of GROUPS and, in each group, in alphabetical order. The bug fixes from 17 on
come last, because they change code of the other groups:
  patchs-bug-fix/01-subpass-external-deps     (VK_SUBPASS_EXTERNAL dependencies)
  patchs-bug-fix/02-layered-load-clears       (deferred clears in a multi-layer LOAD)
  patchs-bug-fix/03-rta-clear-vertex-program  (layered clears after pdsc, cb57b7ac78f)
  patchs-bug-fix/04-fine-derivatives          (dFdxFine and dFdyFine)
  patchs-bug-fix/05-masked-attachments        (write mask of zero, early tests)
  patchs-bug-fix/06-linear-image-size         (textureSize() of linear images)
  patchs-bug-fix/07-spilled-registers         (more values than registers)
  patchs-bug-fix/08-multisample-registers     (registers of all of the samples)
  patchs-bug-fix/09-synchronization2-stages   (stages of the vertex input)
  patchs-bug-fix/10-spilled-vectors           (more vectors than registers)
  patchs-bug-fix/11-centroid                  (centroid inputs with several samples)
  patchs-bug-fix/12-compute-context-store     (compute context switching)
  patchs-bug-fix/13-geometry-context-store    (geometry context switching)
  patchs-bug-fix/14-spilled-virtual-registers (more values from ifs and loops than registers)
  patchs-bug-fix/15-barrier-registers         (hangs of work-groups at a barrier)
  patchs-bug-fix/16-block-copies              (copies of ETC2, EAC and ASTC)
  patchs-vk1.4/01-buffer-device-address       (pointers and coherent accesses)
  patchs-vk1.4/02-vulkan-1.3-features         (robustness, pipeline creation)
  patchs-vk1.4/03-variable-pointers           (pointers to storage buffers)
  patchs-vk1.4/04-pipeline-robustness         (robustness per pipeline)
  patchs-vk1.4/05-maintenance6                (bind status, no index buffer)
  patchs-vk1.4/06-lost-contexts               (VK_ERROR_DEVICE_LOST)
  patchs-vk1.4/07-transfer-queue              (transfer-only queue family)
  patchs-vk1.4/08-limits                      (limits of Vulkan 1.4)
  patchs-vk1.4/09-small-integers              (8 and 16-bit integers)
  patchs-vk1.4/10-color-attachments           (8 colour attachments)
  patchs-vk1.4/11-local-read                  (dynamic rendering local read)
  patchs-vk1.4/12-timestamps                  (timestamp queries)
  patchs-vk1.4/13-sparse                      (sparse binding)
  patchs-vk1.4/14-small-types-and-queries     (int64, float16, inherited queries)
  patchs-vk1.4/15-astc-and-host-copy          (ASTC, copies made by the CPU)
  patchs-vk1.4/16-descriptor-indexing         (descriptor indexing)
  patchs-vk1.4/17-draw-indirect-count         (draw count from a buffer)
  patchs-vk1.4/18-viewports-and-layers        (16 viewports, layers)
  patchs-vk1.4/19-blend-and-multisample       (dual source, storage images)
  patchs-vk1.4/20-samples-and-samplers        (sample counts, min and max filters)
  patchs-vk1.4/21-sparse-images               (partially resident images)
  patchs-vk1.4/22-lines-and-polygons          (line modes, polygons as lines)
  patchs-vk1.4/23-capture-assembled-primitives (transform feedback with 22)
  patchs-vk1.4/24-long-strips                 (stipple and restart in linear time)
  patchs-vk1.4/25-bresenham-polygons          (Bresenham lines of polygons)
  patchs-vk1.4/26-null-index-buffer           (indirect draws without indices)
  patchs-vk1.4/27-xfb-16bit-outputs           (transform feedback of 16 bits)
  patchs-vk1.4/28-partial-render              (renders out of parameter memory)
  patchs-vk1.4/29-nir-validation              (debug builds, undefined colors)
  patchs-vk1.4/30-fragment-subgroups          (subgroups in fragments, quads)
  patchs-vk1.4/31-byte-count-draws           (draws with the count of the transform feedback)
  patchs-vk1.4/32-null-descriptors           (loads of null descriptors)
  patchs-vk1.4/33-index-buffer-bounds        (indices after the end of the buffer)
  patchs-vk1.4/34-4444-formats               (formats with the alpha in the high bits)
  patchs-vk1.4/35-vertex-buffer-bounds       (null vertex buffers, and their size)
  patchs-vk1.4/36-robust-buffer-access2      (exact bounds of buffers)
  patchs-vk1.4/37-start-without-variable     (no variable to start the driver)
  patchs-performance/01-pipeline-cache        (compiled shaders in the cache)
  patchs-performance/02-cached-memory         (memory cached on the CPU)
  patchs-performance/03-multi-draw            (many draws in one command)
  patchs-performance/04-ordered-attachments   (attachment reads in order)
  patchs-performance/05-dynamic-states        (the rest of the dynamic states)
  patchs-performance/06-first-instance        (first instance back to zero)
  patchs-performance/07-graphics-pipeline-library (pipelines in parts)
  patchs-performance/08-render-fixes          (depth of levels, resolves)
  patchs-performance/09-render-to-single-sampled (multisampling in the tiles)
  patchs-performance/10-fast-linking          (pipelines linked without compiling)
  patchs-performance/11-fully-dynamic-states  (blending and captures of Zink)
  patchs-performance/12-hidden-fragments      (opaque objects, sample mask)
  patchs-performance/13-render-setup          (end-of-tile programs, datasets)
  patchs-performance/14-combined-samplers     (samplers that shaders don't copy)
  patchs-performance/15-submit-without-waiting (vkQueueSubmit() doesn't wait)
  patchs-performance/16-register-copies       (avoid copies around virtual registers, drop no-op mbyp)
  patchs-bug-fix/17-linear-images             (filtering and storage)
  patchs-bug-fix/18-bgra-storage-images       (stores to B8G8R8A8_UNORM)
  patchs-bug-fix/19-buffer-copy-alignment     (copies to unaligned addresses)
  patchs-bug-fix/20-signals-without-stages    (signals with a stage mask of 0)
  patchs-bug-fix/21-scaled-vertex-formats     (USCALED and SSCALED)
  patchs-bug-fix/22-display-page-flips        (images queued for the display)
  patchs-bug-fix/23-dril-spacemit             (GLX on the display of the K3)

The numbered folders (NN-*) are fixes or features for upstream and are always
applied. Experiments live in EXP-* folders (no number) and are applied only
when asked for with --exp, after the numbered ones and in the order given.

Mesa is changed only through patches in these folders, never by hand in the
tree. Every run recreates the branch from the original base and applies each
patch with `git am -3`, so the branch is always exactly the result of the
patches.

So that no work is lost, the script refuses to run if the tree has
uncommitted changes, or if the branch already exists with a commit that
matches no patch (compared by `git patch-id`): turn that commit into a patch
in an NN-* folder first, or use --force to discard it.

If a patch fails, `git am` is aborted and the branch keeps the patches that
were already applied.

Usage:
  ./apply-patchs.py                       # tree ./mesa, branch pvr-bxe-2-32
  ./apply-patchs.py --tree ~/mesa --branch my-branch
  ./apply-patchs.py --dry-run             # only list what would be applied
  ./apply-patchs.py --exp EXP-tq-trace    # numbered ones + this experiment
  ./apply-patchs.py --exp all             # numbered ones + every EXP-*
"""

import argparse
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent

# Mesa main, "ir3: Use cat.u32 with half sources for NIR's pack_*_2x16_split." (2026-12-30).
BASE = "58359c2"

# patchs-* groups next to the script, with NN-name folders (upstream) inside;
# and EXP-name folders (experiments) next to the script.
# patchs-performance changes code that patchs-vk1.4 adds, so it comes after it.
# Each entry has the first and the last number that it applies: the bug fixes
# from 17 on change code of the other two groups.
GROUPS = (
    ("patches-bugs-fix", 1, 16),
    ("patches-new-features", 1, 21),
    ("patches-new-features-emulate", 22, 25),
    ("patches-new-features", 26, 36),
    ("patches-platform", 2, 2),
    ("patches-performance", 1, 16),
    ("patches-bugs-fix", 17, 22),
    ("patches-platform", 1, 1),
    ("patches-bugs-fix", 24, 99),
    ("patches-new-features", 38, 99),
    ("patches-performance", 17, 99),
    ("patches-new-features-emulate", 26, 99),
    ("patches-new-features-1.2", 1, 99),
    ("patches-new-features-1.2-emulate", 1, 99),
    ("patches-platform", 3, 99),
)
GROUP_RE = re.compile(r"^patches-")
FOLDER_RE = re.compile(r"^\d\d-")
EXP_DIR = HERE / "patches-experimental"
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


def collect_patches(exp=()):
    """Return the list of patches in application order."""
    found = {g.name for g in HERE.iterdir()
             if g.is_dir() and GROUP_RE.match(g.name) and g.name != EXP_DIR.name}
    known = {g for g, _, _ in GROUPS}
    if found != known:
        sys.exit("error: the patches-* folders are not the ones of GROUPS: "
                 + ", ".join(sorted(found ^ known)))
    dirs = [d for g, first, last in GROUPS for d in sorted((HERE / g).iterdir())
            if d.is_dir() and FOLDER_RE.match(d.name)
            and first <= int(d.name[:2]) <= last]
    dirs += exp_folders(exp)
    patches = []
    for d in dirs:
        found = patches_in(d)
        if not found:
            sys.exit(f"error: no .patch in {d}")
        patches += found
    if not patches:
        sys.exit(f"error: no patchs-*/NN-* folder with patches in {HERE}")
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
    args = ap.parse_args()

    # Without this, with the output in a pipe, the script's text comes after git's.
    sys.stdout.reconfigure(line_buffering=True)

    tree = args.tree.resolve()
    patches = collect_patches(args.exp)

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
