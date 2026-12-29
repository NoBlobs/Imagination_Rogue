#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
"""Measure which trace points of the firmware a workload reaches.

Runs a command on the board with the firmware trace on, reads the trace ring
over and over while it runs, and lists the TRACE() points of the sources that
were and were not seen. Entries overwritten between two reads are lost, so a
point that is "not seen" may still have run once: repeat before trusting it.

    sudo tools/fw-coverage.py [-s SRC] [-o seen.json] [-m old.json]... -- COMMAND...
    tools/fw-coverage.py [-s SRC] -m seen.json [-m more.json]...    (report only)

The command runs as the user who called sudo, with that user's environment
variables given as VAR=value before it.
"""
import argparse
import glob
import json
import os
import re
import subprocess
import sys
import threading
import time

NUM = re.compile(r"0x[0-9a-fA-F]+|(?<![\w#])-?\d+")
SPEC = re.compile(r"%(?:0?\d*\.?\d*)(?:ll|l)?([xXdusi])")


def squash(text):
    """The text with every number replaced by '#': the identity of its format."""
    return re.sub(r"\s+", " ", NUM.sub("#", text)).strip()


def formats(src):
    """SFID name -> squashed format, from the generated header."""
    out, doc = {}, None
    for line in open(os.path.join(src, "include/sfid.h")):
        m = re.match(r"/\*\* ``(.*)`` \(", line)
        if m:
            doc = m[1]
        m = re.match(r"#define (SFID_\w+)\s", line)
        if m and doc is not None:
            text = re.sub(r"0x(?=%)", "", doc)
            out[m[1]] = squash(SPEC.sub("7", text).replace("%%", "%"))
            doc = None
    return out


def points(src, bvnc):
    """Every TRACE() of the sources: (file, line, sfid, tag or None, tag is exact)."""
    files = sorted(glob.glob(os.path.join(src, "*.c")))
    files += sorted(glob.glob(os.path.join(src, "bvnc", bvnc, "*.c")))
    out = []
    for f in files:
        text = open(f).read()
        for m in re.finditer(r"\bTRACE\((SFID_\w+)", text):
            i, depth = m.end(), 1
            while depth:
                depth += {"(": 1, ")": -1}.get(text[i], 0)
                i += 1
            args = text[m.end():i - 1].lstrip(", \n\t")
            tag = re.match(r"(0x[0-9A-Fa-f]{8})u?\s*(\|)?", args)
            out.append((os.path.relpath(f, src), text.count("\n", 0, m.start()) + 1, m[1],
                        int(tag[1], 16) if tag else None, not (tag and tag[2])))
    return out


class Reader(threading.Thread):
    """Reads the trace rings until stopped and keeps the set of what it saw."""

    def __init__(self, base):
        super().__init__(daemon=True)
        self.base, self.stop, self.seen, self.reads = base, False, {}, 0

    def run(self):
        prev = [set(), set()]
        while True:
            last = self.stop
            for t in (0, 1):
                try:
                    lines = set(open(f"{self.base}/trace_{t}").read().splitlines())
                except OSError:
                    continue
                for line in lines - prev[t]:
                    self.add(line.partition("] : ")[2])
                prev[t] = lines
            self.reads += 1
            if last:
                return

    def add(self, text):
        key = squash(text)
        if set(key) <= {"#", " "}:      # only numbers: the first one is the tag
            key += "|" + text.split(None, 1)[0].lower() if text else ""
        self.seen[key] = self.seen.get(key, 0) + 1


def hits(seen, fmt, tag, exact):
    if fmt is None:
        return 0
    if not set(fmt) <= {"#", " "}:
        return seen.get(fmt, 0)
    n = 0
    for key, count in seen.items():
        f, _, first = key.partition("|")
        if f != fmt or not first.startswith("0x"):
            continue
        v = int(first, 16)
        if tag is None or v == tag or (not exact and v >> 16 == tag >> 16 and v & tag == tag):
            n += count
    return n


def main():
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    here = os.path.dirname(os.path.abspath(__file__))
    p.add_argument("-s", "--src", default=os.path.join(here, "../src"))
    p.add_argument("-B", "--bvnc", default="36.56.104.183")
    p.add_argument("-o", "--output", help="save what was seen")
    p.add_argument("-m", "--merge", action="append", default=[], help="add an earlier result")
    p.add_argument("-a", "--all", action="store_true", help="list the points seen too")
    p.add_argument("command", nargs="*")
    a = p.parse_args()
    seen, code = {}, 0

    for f in a.merge:
        for k, n in json.load(open(f)).items():
            seen[k] = seen.get(k, 0) + n
    if a.command:
        base = next(iter(glob.glob("/sys/kernel/debug/dri/*/pvr_fw")), None)
        if not base:
            sys.exit("no pvr_fw in debugfs (run with sudo, on the board)")
        mask = open(f"{base}/trace_mask").read().strip()
        reader = Reader(base)
        cmd = a.command
        if "SUDO_USER" in os.environ:
            cmd = ["sudo", "-u", os.environ["SUDO_USER"], "env"] + cmd
        open(f"{base}/trace_mask", "w").write("0x80007ffe")
        try:
            reader.start()
            code = subprocess.run(cmd).returncode
            time.sleep(0.2)
            reader.stop = True
            reader.join()
        finally:
            open(f"{base}/trace_mask", "w").write(mask)
        print(f"== {reader.reads} reads of the trace, {sum(reader.seen.values())} entries")
        for k, n in reader.seen.items():
            seen[k] = seen.get(k, 0) + n
    if a.output:
        json.dump(seen, open(a.output, "w"), indent=0)

    fmts, pts = formats(a.src), points(a.src, a.bvnc)
    got = [(pt, hits(seen, fmts.get(pt[2]), pt[3], pt[4])) for pt in pts]
    for (f, line, sfid, tag, _), n in got:
        if a.all or not n:
            print(f"{n or '-':>8}  {f}:{line}  {sfid}" + (f"  0x{tag:08X}" if tag else "") +
                  f"  {fmts.get(sfid, '')[:90]}")
    print(f"== {sum(1 for _, n in got if n)} of {len(got)} trace points seen")
    sys.exit(code)


main()
