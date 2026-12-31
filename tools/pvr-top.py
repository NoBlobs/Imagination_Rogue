#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
"""Monitor PowerVR jobs from pvr_perf debugfs or summarize a pvr-perf.py CSV.

    sudo python3 tools/pvr-top.py
    sudo python3 tools/pvr-top.py --interval 0.5 --count 10 --plain
    python3 tools/pvr-top.py --csv capture.csv

Busy estimates use the union of recorded intervals. Jobs are reported only
when they stop. A live sample clips them to the current window. Global event
counts can include concurrent jobs. Do not run another stream reader.
"""

import argparse
import csv
import fcntl
import importlib.util
import math
import os
from pathlib import Path
import select
import shutil
import signal
import struct
import sys
import termios
import time
import tty
from collections import defaultdict
from contextlib import contextmanager
from dataclasses import dataclass, field

# Keep pvr-perf.py usable as a standalone capture tool on the boards.
spec = importlib.util.spec_from_file_location("pvr_perf", Path(__file__).with_name("pvr-perf.py"))
perf = importlib.util.module_from_spec(spec)
spec.loader.exec_module(perf)

ENGINES = {"TA": "Geometry", "3D": "Fragment", "CDM": "Compute", "TDM": "Transfer"}
DMS = {**perf.DMS, 6: "TA2"}
NS = 1_000_000_000


def union_ns(intervals):
    """Total covered time, even when records arrive in completion order."""
    end = total = 0
    for start, stop in sorted(intervals):
        total += max(0, stop - max(start, end))
        end = max(end, stop)
    return total


@dataclass
class Activity:
    spans: list = field(default_factory=list)
    cycles: int = 0
    partial: int = 0

    def add(self, span, cycles, finished):
        self.spans.append(span)
        self.cycles += cycles
        self.partial += not finished

    def busy(self, ns):
        return 100 * union_ns(self.spans) / ns


class Sample:
    def __init__(self, names, start=None, hz=0):
        self.names = names
        self.values = [0] * len(names)
        self.start = start
        self.end = start
        self.hz = hz
        self.changes = self.concurrent = self.clipped = 0
        self.gpu = Activity()
        self.engines = defaultdict(Activity)
        self.processes = defaultdict(lambda: defaultdict(Activity))

    def add(self, kind, dm, pid, start, end, hz, cycles, finished, overlap, values):
        if start < 0 or end < start:
            raise ValueError("invalid job timestamps")
        if self.end is None or end >= self.end:
            self.hz = hz
            self.end = end
        if kind == perf.RECORD_CLOCK:
            self.changes += 1
            return
        if kind != perf.RECORD_JOB:
            raise ValueError(f"unknown record type {kind}")
        if self.start is not None:
            if end <= self.start:
                return
            self.clipped += start < self.start
            start = max(start, self.start)
        self.concurrent += bool(overlap)
        for activity in (self.gpu, self.engines[dm], self.processes[pid][dm]):
            activity.add((start, end), cycles, finished)
        for i, value in enumerate(values):
            self.values[i] += value

    def binary(self, data, cols):
        for rec in perf.RECORD.iter_unpack(data):
            kind, dm, flags, pid, _, _, hz, cycles, start, end = rec[:10]
            self.add(kind, DMS.get(dm, str(dm)), pid, start, end, hz, cycles,
                     not flags & perf.NOT_FINISHED, flags >> 8,
                     (rec[10 + i] // div for i, _, div in cols))


def read_csv(path):
    with open(path, newline="", encoding="ascii") as f:
        reader = csv.reader(f)
        header = next(reader, [])
        if header[:11] != "type dm pid ext_job int_job start_ns end_ns clock_hz cycles finished with".split():
            raise ValueError("expected CSV from pvr-perf.py --csv")
        sample = Sample(header[11:])
        first = None
        for row in reader:
            if len(row) != len(header):
                raise ValueError(f"wrong field count on CSV line {reader.line_num}")
            start = int(row[5])
            first = start if first is None else min(first, start)
            sample.add(int(row[0]), "TA2" if row[1] == "6" else row[1], int(row[2]),
                       start, int(row[6]), int(row[7]), int(row[8]), int(row[9]),
                       row[10], map(int, row[11:]))
        if first is None or sample.end <= first:
            raise ValueError("capture has no measurable time span")
        sample.start = first
        return sample


def compact(value):
    for unit in ("", "K", "M", "G", "T"):
        if value < 1000:
            break
        value /= 1000
    return f"{value:.2f}{unit}" if unit else f"{value:.0f}"


def process_name(pid):
    try:
        return Path(f"/proc/{pid}/comm").read_text(errors="replace").strip()
    except OSError:
        return "-"


def dashboard(s, source, dropped, limit, live):
    ns = s.end - s.start
    seconds = ns / NS
    clock = f"{s.hz / 1e6:.1f} MHz" if s.hz else "unknown"
    lines = [f"PVR TOP   {source}   {seconds:.3f} s   Last clock {clock}   Changes {s.changes}",
             f"Records {len(s.gpu.spans)}   Partial {s.gpu.partial}   Concurrent {s.concurrent}"
             f"   Clipped {s.clipped}   Dropped {dropped}", "",
             "Engine      Estimated busy                     Records    Time ms     Cycles"]
    units = dict(ENGINES)
    for dm in s.engines:
        units.setdefault(dm, dm)
    for dm, name in [("", "GPU"), *units.items()]:
        a = s.engines[dm] if dm else s.gpu
        duration = union_ns(a.spans)
        pct = 100 * duration / ns
        bar = "#" * round(pct / 5)
        cycles = compact(a.cycles) if dm in ("TA", "3D", "CDM") else "-"
        lines.append(f"{name:<10}  [{bar:20}] {pct:6.1f}%   {len(a.spans):9}"
                     f" {duration / 1e6:10.2f} {cycles:>10}")
    if s.names:
        lines += ["", "Global events/s   (overlapping jobs can count the same events)"]
        pairs = [f"{name:<17} {compact(v / seconds):>9}" for name, v in zip(s.names, s.values)]
        lines.extend("     ".join(pairs[i:i + 2]) for i in range(0, len(pairs), 2))
    lines += ["", "    PID     GPU%     TA%     3D%    CDM%    TDM%   Records  " + ("Process" if live else "")]
    ranked = []
    for pid, engines in s.processes.items():
        spans = [span for a in engines.values() for span in a.spans]
        ranked.append((union_ns(spans), pid, len(spans)))
    for busy, pid, count in sorted(ranked, reverse=True)[:limit]:
        values = "".join(f"{s.processes[pid][dm].busy(ns):8.1f}" for dm in ENGINES)
        lines.append(f"{pid:7} {100 * busy / ns:8.1f}{values} {count:9}  "
                     + (process_name(pid) if live else ""))
    if not ranked:
        lines.append("No job records in this window.")
    return lines


@contextmanager
def capture(path):
    """The ring is destructive. Refuse to take over an enabled session."""
    enable = path / "enable"
    with (path / "stream").open("rb", buffering=0) as stream:
        fcntl.flock(stream, fcntl.LOCK_EX | fcntl.LOCK_NB)
        if int(enable.read_text(), 0):
            raise ValueError("counters already enabled; stop the other capture first")
        cols = perf.columns(str(path))
        while stream.read(perf.RECORD.size * 512):
            pass
        try:
            perf.put(enable, str(perf.MASK_JOB | perf.MASK_CLOCK))
            yield stream, cols
        finally:
            perf.put(enable, "0")


@contextmanager
def screen(interactive):
    if not interactive:
        yield
        return
    old = termios.tcgetattr(sys.stdin)
    try:
        tty.setcbreak(sys.stdin)
        print("\033[?1049h\033[?25l", end="", flush=True)
        yield
    finally:
        termios.tcsetattr(sys.stdin, termios.TCSADRAIN, old)
        print("\033[?25h\033[?1049l", end="", flush=True)


def display(lines, interactive):
    # Never interpret control characters from process names or a CSV as commands.
    lines = ["".join(c if c.isprintable() else "?" for c in line).rstrip() for line in lines]
    if not interactive:
        print("\n".join(lines), end="\n\n", flush=True)
        return
    width, height = shutil.get_terminal_size()
    lines = lines[:max(0, height - 1)] + ["q quit   |   Busy covers reported job intervals only"]
    print("\033[H" + "\033[K\n".join(line[:width-1] for line in lines) + "\033[J", end="", flush=True)


def now():
    # Same time base as pvr_fw_update_time_corr() in the kernel.
    return time.clock_gettime_ns(time.CLOCK_MONOTONIC_RAW)


def live(args):
    path = args.device.resolve() if args.device else Path(perf.find_dir())
    interactive = (sys.stdout.isatty() and sys.stdin.isatty() and not args.plain
                   and args.count is None and os.environ.get("TERM") != "dumb")
    with capture(path) as (stream, cols), screen(interactive):
        names = [name for _, name, _ in cols]
        initial = int((path / "dropped").read_text())
        sample = Sample(names, now())
        frames = 0
        while True:
            # Drain frequently, even when the display refresh is slow.
            for _ in range(8):
                data = stream.read(perf.RECORD.size * 512)
                if not data:
                    break
                sample.binary(data, cols)
            end = now()
            left = args.interval - (end - sample.start) / NS
            if left <= 0:
                sample.end = end
                lost = (int((path / "dropped").read_text()) - initial) % (1 << 32)
                display(dashboard(sample, f"DRI {path.parent.name}", lost, args.limit, True),
                        interactive)
                frames += 1
                if frames == args.count:
                    return
                sample = Sample(names, end, sample.hz)
                continue
            delay = min(left, 0.02) if not data else 0
            if interactive:
                if select.select([sys.stdin], [], [], delay)[0]:
                    if os.read(sys.stdin.fileno(), 1) in (b"q", b"Q", b""):
                        return
            else:
                time.sleep(delay)


def stop(_sig, _frame):
    raise KeyboardInterrupt


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    source = parser.add_mutually_exclusive_group()
    source.add_argument("--device", type=Path, help="debugfs pvr_perf directory")
    source.add_argument("--csv", type=Path, help="summarize a saved capture instead of monitoring live")
    parser.add_argument("-i", "--interval", type=float, default=1, help="seconds per refresh (default 1)")
    parser.add_argument("-n", "--count", type=int, help="print N snapshots and exit")
    parser.add_argument("--limit", type=int, default=10, help="maximum process rows (default 10)")
    parser.add_argument("--plain", action="store_true", help="print snapshots without terminal controls")
    args = parser.parse_args()
    if (not math.isfinite(args.interval) or args.interval <= 0 or args.limit < 1
            or (args.count is not None and args.count < 1)):
        parser.error("interval, count and limit must be positive")
    try:
        if args.csv:
            display(dashboard(read_csv(args.csv), "CSV", "n/a", args.limit, False), False)
        else:
            signal.signal(signal.SIGTERM, stop)
            signal.signal(signal.SIGHUP, stop)
            live(args)
    except KeyboardInterrupt:
        pass
    except (OSError, ValueError, csv.Error, struct.error) as exc:
        parser.exit(1, f"pvr-top: {exc}\n")


if __name__ == "__main__":
    main()
