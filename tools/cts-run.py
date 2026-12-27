#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
"""Run ON THE BOARD: the Vulkan CTS, or an even sample of it, with one line per case.

  cts-run.py DEQP_VK LIST_DIR OUT [--step N] [--first K] [--only GROUP,...] [--skip FILE] [--stall S]

LIST_DIR is mustpass/main/vk-default of the CTS. --step N takes one case of each N, from the case --first. deqp-vk is
started again after a crash, a lost device or S seconds without output, and goes on with the next case. A second run
with the same OUT goes on where the first one stopped. OUT/results.txt has "STATUS case", OUT/summary.txt the counts.
Choose the driver with VK_DRIVER_FILES."""
import argparse, collections, os, pathlib, re, select, subprocess, sys, time

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument("deqp"), ap.add_argument("lists"), ap.add_argument("out")
ap.add_argument("--step", type=int, default=1), ap.add_argument("--first", type=int, default=0)
ap.add_argument("--only", default=""), ap.add_argument("--skip"), ap.add_argument("--stall", type=float, default=60)
ap.add_argument("--group", type=int, default=2000, help="cases for each start of deqp-vk")
a = ap.parse_args()
deqp, out = pathlib.Path(a.deqp).resolve(), pathlib.Path(a.out).resolve()
out.mkdir(parents=True, exist_ok=True)
results = out / "results.txt"

skip = set()
if a.skip:
    skip = {l.strip() for l in open(a.skip) if l.strip() and l[0] != "#"}
only = set(filter(None, a.only.split(",")))
cases = []
for f in sorted(pathlib.Path(a.lists).rglob("*.txt")):
    top = f.relative_to(a.lists).parts[0].removesuffix(".txt")
    if only and top not in only:
        continue
    cases += [l.strip() for l in open(f) if l.strip()]
cases = [c for c in cases[a.first::a.step] if c not in skip]
done = {l.split()[1] for l in open(results)} if results.exists() else set()
todo = [c for c in cases if c not in done]
print(f"{len(cases)} cases, {len(cases) - len(todo)} done before", flush=True)

START = re.compile(rb"^Test case '(.+)'\.\.")
END = re.compile(rb"^  (Pass|Fail|NotSupported|QualityWarning|CompatibilityWarning|InternalError|ResourceError|Waiver|"
                 rb"Crash|Timeout|DeviceLost)\b ?(.*)")
log = open(results, "a", buffering=1)


def run(group):
    """Run the cases and return those that have a result. deqp-vk has its own order, not the one of the list."""
    lst = out / "group.txt"
    lst.write_text("\n".join(group) + "\n")
    p = subprocess.Popen([deqp, f"--deqp-caselist-file={lst}", "--deqp-log-filename=/dev/null",
                          "--deqp-log-images=disable", "--deqp-log-shader-sources=disable",
                          f"--deqp-shadercache-filename={out / 'shadercache.bin'}"],
                         cwd=deqp.parent, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    ran, cur, buf, last, why, head = set(), None, b"", time.time(), "Crash", b""
    while True:
        if not select.select([p.stdout], [], [], 1)[0]:
            if time.time() - last > a.stall:
                why = "Timeout"
                p.kill()
                break
            continue
        d = os.read(p.stdout.fileno(), 65536)
        if not d:
            break
        last = time.time()
        head = (head + d)[:2000]
        *lines, buf = (buf + d).split(b"\n")
        for l in lines:
            if m := START.match(l):
                cur = m[1].decode()
            elif cur and (m := END.match(l)):
                log.write(f"{m[1].decode()} {cur} {m[2].decode(errors='replace') if m[1] != b'Pass' else ''}".rstrip() + "\n")
                ran.add(cur)
                cur = None
    p.stdout.close()
    p.wait()
    if not ran and not cur:
        sys.exit(f"deqp-vk ended before the first case, exit code {p.returncode}:\n{head.decode(errors='replace')}")
    if cur:
        # deqp-vk ended in this case
        log.write(f"{why} {cur} exit code {p.returncode}\n")
        ran.add(cur)
    return ran


t0, total = time.time(), len(todo)
while todo:
    ran = run(todo[:a.group])
    todo = [c for c in todo if c not in ran]
    print(f"{total - len(todo)} of {total} in {time.time() - t0:.0f} s", flush=True)

count, groups = collections.Counter(), collections.defaultdict(collections.Counter)
for l in open(results):
    s, c = l.split()[:2]
    count[s] += 1
    groups[c.split(".")[1]][s] += 1
with open(out / "summary.txt", "w") as f:
    for g, c in [("all", count)] + sorted(groups.items()):
        print(f"{g:32}" + " ".join(f"{k}={v}" for k, v in c.most_common()), file=f)
print(open(out / "summary.txt").read(), end="")
