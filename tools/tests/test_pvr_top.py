# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
"""Tests for pvr-top without debugfs or a GPU."""
import runpy
import tempfile
import unittest
from pathlib import Path

top = runpy.run_path(str(Path(__file__).resolve().parents[1] / "pvr-top.py"))
perf = top["perf"]


class MonitorTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = Path(folder.name)
        (self.path / "enable").write_text("0x0")
        (self.path / "select").write_text("1 0 0x0023001f\n4 2 0x9999\n")
        (self.path / "stream").touch()

    def test_binary_and_csv(self):
        cols = perf.columns(str(self.path))
        sample = top["Sample"]([name for _, name, _ in cols])
        data = bytearray()
        csv = self.path / "sample.csv"
        with csv.open("w") as f:
            f.write("type,dm,pid,ext_job,int_job,start_ns,end_ns,clock_hz,cycles,"
                    "finished,with,fragments,usc2\n")
            for dm, start, end, flags in [(3, 5, 10, 1 << 10), (2, 0, 15, 1 << 11 | 1)]:
                counters = [0] * 20
                counters[4], counters[18] = 20, 3
                data.extend(perf.RECORD.pack(1, dm, flags, 7, 1, 2, 800000000, 40,
                                             start, end, *counters))
                f.write(f"1,{perf.DMS[dm]},7,1,2,{start},{end},800000000,40,"
                        f"{1 - (flags & 1)},other,10,3\n")
            f.write("2,GP,0,0,0,20,20,300000000,0,1,,0,0\n")
        data.extend(perf.RECORD.pack(2, 0, 0, 0, 0, 0, 300000000, 0, 20, 20, *([0] * 20)))
        sample.binary(data, cols)
        sample.start = 0
        self.assertEqual(sample.values, [20, 6])
        self.assertEqual(sample.gpu.busy(20), 75)
        self.assertEqual(sample.gpu.partial, 1)
        self.assertEqual(sample.concurrent, 2)
        self.assertEqual(sample.changes, 1)
        self.assertEqual(sample.hz, 300000000)
        self.assertEqual(top["dashboard"](sample, "CSV", "n/a", 5, False),
                         top["dashboard"](top["read_csv"](csv), "CSV", "n/a", 5, False))

    def test_live_window(self):
        s = top["Sample"]([], 10)
        for pid, start, end in [(1, 0, 9), (2, 5, 15), (3, 12, 18)]:
            s.add(1, "CDM", pid, start, end, 100, 50, True, False, [])
        self.assertEqual(s.clipped, 1)
        self.assertEqual(s.gpu.busy(10), 80)
        self.assertEqual(s.processes[2]["CDM"].busy(10), 50)
        self.assertNotIn(1, s.processes)

    def test_cleanup_and_active_capture(self):
        enable = self.path / "enable"
        with self.assertRaises(KeyboardInterrupt):
            with top["capture"](self.path):
                self.assertEqual(enable.read_text(), "3")
                raise KeyboardInterrupt
        self.assertEqual(enable.read_text(), "0")
        enable.write_text("0x1")
        with self.assertRaises(ValueError):
            with top["capture"](self.path):
                self.fail("took over another reader")
        self.assertEqual(enable.read_text(), "0x1")
