#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
"""Show the performance counters of the GPU: one line per job.

Needs root, a firmware with the performance counters and the kernel patch
``pvr_perf`` of this repository. The records come from debugfs
(``/sys/kernel/debug/dri/*/pvr_perf/``).

    pvr-perf.py                        # until Ctrl+C
    pvr-perf.py --summary -- vkcube    # while a program runs, only the totals
    pvr-perf.py --select ta:0=0x8000   # choose what a counter counts
    pvr-perf.py --csv out.csv --time 5

What the values of ``--select`` mean is in docs/hardware/hwperf-trace.md of
the clean documentation. The default ones have names here.
"""
import argparse
import csv
import glob
import os
import struct
import subprocess
import sys
import time

BLOCKS = ("ta", "raster", "hub", "tpu", "usc")
COUNTERS = 4
DMS = {0: "GP", 1: "TDM", 2: "TA", 3: "3D", 4: "CDM"}
RECORD = struct.Struct("<8I2Q20I")
MASK_JOB, MASK_CLOCK = 1, 2
RECORD_JOB, RECORD_CLOCK = 1, 2
NOT_FINISHED = 1

# (block, what it counts): (name, divisor)
NAMES = {
    ("ta", 0x00008000): ("prims_in", 1),
    ("ta", 0x00002000): ("prims_outside", 1),
    ("ta", 0x00001000): ("prims_facing_away", 1),
    ("ta", 0x00070080): ("prims_out", 1),
    ("raster", 0x0023001F): ("fragments", 2),
    ("hub", 0x000D0001): ("vertices", 1),
    ("hub", 0x00100020): ("cs_tasks", 1),   # of up to 32 invocations
}


def find_dir():
    """Find the debugfs directory of the counters."""
    dirs = sorted(glob.glob("/sys/kernel/debug/dri/*/pvr_perf"))
    dirs = [d for d in dirs if os.path.exists(d + "/enable")]
    if not dirs:
        sys.exit("No performance counters: they need root, debugfs, the kernel patch and a "
                 "firmware that has them")
    return dirs[-1]


def put(path, text):
    """Write a text to a file of debugfs."""
    with open(path, "w", encoding="ascii") as f:
        f.write(text)


def parse_select(text):
    """Parse ``block:counter=value``."""
    try:
        where, value = text.split("=")
        block, counter = where.split(":")
        result = BLOCKS.index(block), int(counter), int(value, 0)
    except ValueError:
        raise argparse.ArgumentTypeError(f"not block:counter=value: {text}") from None
    if not 0 <= result[1] < COUNTERS:
        raise argparse.ArgumentTypeError(f"counters go from 0 to {COUNTERS - 1}: {text}")
    return result


def columns(path):
    """Get (index, name, divisor) of each counter that counts something."""
    cols = []
    with open(path + "/select", encoding="ascii") as f:
        for line in f:
            block, counter, value = (int(x, 0) for x in line.split())
            if not value:
                continue
            name, div = NAMES.get((BLOCKS[block], value), (f"{BLOCKS[block]}{counter}", 1))
            cols.append((block * COUNTERS + counter, name, div))
    return cols


def main():
    """Read the records and print them."""
    ap = argparse.ArgumentParser(description=__doc__.split("\n", maxsplit=1)[0])
    ap.add_argument("--select", type=parse_select, action="append", default=[],
                    metavar="BLOCK:COUNTER=VALUE", help="what a counter counts, 0 = nothing; "
                    "blocks: " + ", ".join(BLOCKS))
    ap.add_argument("--time", type=float, help="stop after this many seconds")
    ap.add_argument("--csv", metavar="FILE", help="write the records to a CSV file")
    ap.add_argument("--summary", action="store_true", help="print only the totals")
    ap.add_argument("command", nargs="*", help="run this program, and stop when it ends")
    args = ap.parse_args()

    path = find_dir()
    for block, counter, value in args.select:
        put(path + "/select", f"{block} {counter} {value:#x}")
    cols = columns(path)
    names = [name for _, name, _ in cols]
    totals = {}
    first = None

    out = None
    if args.csv:
        out = open(args.csv, "w", newline="", encoding="ascii")  # pylint: disable=consider-using-with
        writer = csv.writer(out)
        writer.writerow(["type", "dm", "pid", "ext_job", "int_job", "start_ns", "end_ns", "clock_hz",
                         "cycles", "finished", "with"] + names)
    if not args.summary:
        print(f"{'start ms':>10} {'us':>8} {'dm':>4} {'pid':>7} {'job':>7} {'MHz':>4} "
              f"{'cycles':>10} " + " ".join(f"{n:>{max(len(n), 9)}}" for n in names))

    def show(rec):
        nonlocal first
        kind, dm, flags, pid, ext, job, hz, cycles, start, end = rec[:10]
        values = [rec[10 + i] // div for i, _, div in cols]
        others = "+".join(name for d, name in DMS.items() if flags >> 8 & 1 << d)
        first = start if first is None else first
        if out:
            writer.writerow([kind, DMS.get(dm, dm), pid, ext, job, start, end, hz, cycles,
                             int(not flags & NOT_FINISHED), others] + values)
        ms = (start - first) / 1e6
        if kind == RECORD_CLOCK:
            if not args.summary:
                print(f"{ms:10.3f} clock {hz / 1e6:.1f} MHz")
            return
        total = totals.setdefault(dm, [0, 0, 0] + [0] * len(cols))
        for i, value in enumerate([1, end - start, cycles] + values):
            total[i] += value
        if not args.summary:
            print(f"{ms:10.3f} {(end - start) / 1e3:8.1f} {DMS.get(dm, dm):>4} {pid:7} {job:7} "
                  f"{hz / 1e6:4.0f} {cycles:10} "
                  + " ".join(f"{v:>{max(len(n), 9)}}" for n, v in zip(names, values))
                  + (f"  with {others}" if others else "")
                  + ("  not finished" if flags & NOT_FINISHED else ""))

    fd = os.open(path + "/stream", os.O_RDONLY)

    def drain(use=True):
        while data := os.read(fd, RECORD.size * 512):
            if use:
                for rec in RECORD.iter_unpack(data):
                    show(rec)

    def dropped():
        with open(path + "/dropped", encoding="ascii") as f:
            return int(f.read())

    drain(False)    # what an earlier use left
    lost = dropped()
    put(path + "/enable", str(MASK_JOB | MASK_CLOCK))
    child = None
    code = 0
    try:
        child = subprocess.Popen(args.command) if args.command else None  # pylint: disable=consider-using-with
        end_time = time.monotonic() + args.time if args.time else None
        while (child is None or child.poll() is None) and \
              (end_time is None or time.monotonic() < end_time):
            drain()
            time.sleep(0.02)
    except KeyboardInterrupt:
        pass
    finally:
        put(path + "/enable", "0")
        drain()
        lost = dropped() - lost
        os.close(fd)
        if out:
            out.close()
    if child:
        code = child.poll() or 0
    print()
    for dm, total in sorted(totals.items()):
        print(f"{DMS.get(dm, dm):>4}: {total[0]} jobs, {total[1] / 1e6:.3f} ms, {total[2]} cycles"
              + "".join(f", {n} {v}" for n, v in zip(names, total[3:]) if v))
    if lost:
        print(f"{lost} records were lost: the ring was full")
    sys.exit(code)


if __name__ == "__main__":
    main()
