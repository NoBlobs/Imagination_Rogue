# SPDX-License-Identifier: GPL-3.0-or-later
"""Run with python3 -m unittest. Set PVR_LINUX_TREE for v7.4 replay tests."""

import csv
import importlib.util
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parent
SCRIPT = ROOT / "apply-patches.py"
spec = importlib.util.spec_from_file_location("apply_patches", SCRIPT)
app = importlib.util.module_from_spec(spec)
spec.loader.exec_module(app)

# Numbers are the last numbered folder, before board support is appended.
TREES = {
    "03": (26, "e282b0ac3b44d48a1febe914057b8b287ea6ffc5", "77bf86975bbb240f4509c889823a7106d56289e9"),
    "05": (30, "69ecd5ca5989ad003a0308ffaa569a2f4e452661", "a8aa20904c1ef7f7384f792b605c6f667d26d9e6"),
    "06": (34, "7eb702e3767bfbc8646277422a362cc1bb74fd76", "389777c0b2b0db34e068c4128b7173b010fb32d8"),
    "07": (35, "336494aede4ae5f6c2a548431064570f5929f6a7", "02c232696673aac546afe6fd00202d64b8ab05ce"),
    "08": (36, "b6894c445aab22b6c3e220f820eb9483fe044af6", "f28c0a30a7cd9d2afda6085d78e700d69526226d"),
}


class SeriesTests(unittest.TestCase):
    def dry(self, *args, invalid=False):
        result = subprocess.run([sys.executable, SCRIPT, "--dry-run", *args],
                                capture_output=True, text=True)
        if invalid:
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("error:", result.stderr)
            return
        self.assertEqual(result.returncode, 0, result.stderr)
        return [line.strip() for line in result.stdout.splitlines()[2:]]

    def test_profiles(self):
        full = self.dry("--until", "08")
        self.assertEqual(full, (ROOT / "series").read_text().splitlines())
        self.assertEqual(len(set(full)), 65)
        self.assertEqual(self.dry(), self.dry("--until", "07"))
        self.assertEqual(self.dry(), self.dry("--uapi", "1.3"))
        self.assertEqual(self.dry("--uapi", "1.2"), self.dry("--until", "05"))
        for stop, (count, _, _) in TREES.items():
            with self.subTest(stop=stop):
                self.assertEqual(self.dry("--until", stop, "--numbered-only"), full[:count])
                self.assertEqual(self.dry("--until", stop), full[:count] + full[36:])
        self.assertEqual(self.dry("--review"), full[:1] + full[13:25])
        self.assertFalse(any("unused/" in name or "/0016_" in name for name in full))

    def test_promotions(self):
        base = self.dry()
        for target, files in app.PROMOTIONS.items():
            added = [f"04-patches-supported/{name}" for name in files]
            self.assertEqual(self.dry("--supported", target), base[:26] + added + base[26:])
        self.dry("--review", "--supported", "k1", invalid=True)

    def test_inventory(self):
        full = self.dry("--until", "08")
        with (ROOT / "migration.tsv").open() as source:
            rows = list(csv.DictReader(source, delimiter="\t"))
        self.assertEqual([row["current"] for row in rows], full)
        self.assertEqual({int(row["id"]) for row in rows}, set(range(1, 67)) - {15})
        self.assertEqual(len({row["original"] for row in rows}), 65)
        for folder in (ROOT / "00-patches-community-pvr", ROOT / "EXTRA/community"):
            for series in folder.rglob("*.patches/series"):
                names = [line.split("#")[0].strip() for line in series.read_text().splitlines()]
                expected = [name for name in names if name and name !=
                            "0016_riscv_defconfig_spacemit_k3_enable_display_driver.patch"]
                actual = [Path(name).name for name in full if (ROOT / name).parent == series.parent]
                self.assertEqual(actual, expected)

    def test_incompatible(self):
        self.dry("--uapi", "1.3", "--until", "06", invalid=True)
        self.dry("--review", "--until", "05", invalid=True)
        self.dry("--review", "--uapi", "1.2", invalid=True)

    def test_manifest_errors(self):
        names = self.dry()
        with tempfile.TemporaryDirectory() as folder, patch.object(app, "HERE", Path(folder)):
            for bad in (names[:-1], [names[1], *names[1:]], names[::-1], names):
                (app.HERE / "series").write_text("\n".join(bad))
                with self.assertRaises(SystemExit):
                    app.collect_patches()

    @unittest.skipUnless(os.getenv("PVR_LINUX_TREE"), "set PVR_LINUX_TREE for Git replay")
    def test_replay(self):
        # No changes to the supplied checkout, branch or index.
        with tempfile.TemporaryDirectory() as repo:
            subprocess.run(["git", "clone", "-q", "--shared", "--no-checkout",
                            os.environ["PVR_LINUX_TREE"], repo], check=True)

            def git(*args):
                return subprocess.check_output(["git", "-C", repo, *args], text=True).strip()

            def apply(names):
                git("apply", "--cached", "--whitespace=nowarn", *(ROOT / n for n in names))
                return git("write-tree")

            git("read-tree", app.BASE)
            self.assertEqual(apply(self.dry("--review")), "fa22ba781d226ba12b28d677c2f0abdb33b3105c")
            full = self.dry("--until", "08")
            for target, expected in {
                "k1": "1f52ee2e1decdbb68cf5f66ed3dc7e8dd34d7d65",
                "k3": "08282c23d2c0d1c75fb882ab97612a4fe1ab4869",
                "both": "ce013731fcc7e3978991de2a42b5287edee50b42",
            }.items():
                with self.subTest(supported=target):
                    git("read-tree", app.BASE)
                    profile = self.dry("--supported", target)
                    end = 26 + len(app.PROMOTIONS[target])
                    self.assertEqual(apply(profile[:end]), expected)
                    for stop in ("05", "07", "08"):
                        git("read-tree", expected)
                        rest = self.dry("--supported", target, "--until", stop)[end:]
                        promoted = apply(rest)
                        reference = TREES[stop][2]
                        # Materialize the baseline in the disposable object store.
                        git("read-tree", app.BASE)
                        self.assertEqual(apply(self.dry("--until", stop)), reference)
                        changed = git("diff", "--name-only", reference, promoted)
                        self.assertEqual(changed.splitlines(), [
                            "drivers/gpu/drm/imagination/pvr_device.c",
                            "drivers/gpu/drm/imagination/pvr_drv.c",
                        ])
            previous = None
            for stop, (count, numbered, board) in TREES.items():
                with self.subTest(stop=stop):
                    git("read-tree", app.BASE)
                    self.assertEqual(apply(full[:count]), numbered)
                    self.assertEqual(apply(full[36:]), board)
                    if previous:
                        size, tree = previous
                        git("read-tree", tree)
                        self.assertEqual(apply(full[size:count]), numbered)
                    previous = count, numbered
