#!/usr/bin/env python3
"""Installed mods with switches and options (docs/MODS.md, "Switches and options") in the game: the sample mod, docs/sample-mod.
The launcher's side, which installs and sets them: tests/launcher.

  python3 tests/rygar/test_mods_e2e.py -v [Class…]
"""
import json
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import common  # noqa: E402
from career import Career, gt4_auto  # noqa: E402

SAMPLE = common.ROOT / "docs" / "sample-mod" / "Longer Sundays"
SHORTER = {"mod.ini": "name = Shorter Sundays\npriority = {0}\nformat = 2\n[feature:one]\npatches = one.ini\n", "one.ini": "[event:am_sunday]\nlaps = 1\n[event:am_monday]\nlaps = 1\n"}
PRIZE = 600  # what GT4 pays for the Sunday Cup's first race, won


class Game(unittest.TestCase):
    """The Beginner hall and the Sunday Cup's first race, with these mods and choices."""
    variant, ini, choices, others = "ztune", (), "", {}

    def setUp(self):
        self.dir = Path(tempfile.mkdtemp(prefix="gt4_rygar_mods."))
        self.addCleanup(shutil.rmtree, self.dir, True)
        shutil.copytree(SAMPLE, self.dir / "mods" / "Longer Sundays")
        for name, files in self.others.items():
            for path, text in files.items():
                file = self.dir / "mods" / name / path
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_text(text)
        (self.dir / "options.ini").write_text(self.choices)
        self.s = Career.start(type(self).__name__, self.variant, ini=self.ini, env={
            "GT4_MODS_DIR": gt4_auto.to_wine_path(self.dir / "mods"), "GT4_MODS_OPTIONS": gt4_auto.to_wine_path(self.dir / "options.ini"), "GT4_PATCHES_LOG": "1"})
        self.addCleanup(lambda: self.s.close(bool(self._outcome and getattr(self._outcome, "success", True) is False)))
        self.s.boot_to_map()

    def log(self, what):
        return [l.strip() for l in self.s.game_log() if what in l]

    def row(self):
        """The bytes of the Sunday Cup's first race that the patches changed: offset, value."""
        rows = [l for l in self.log("patches: RACE 0x")]
        return [dict((int(a), int(b)) for a, b in re.findall(r"@(\d+):u8=(\d+)", l)) for l in rows]

    def hall(self):
        """The names of the Beginner hall's events, all of the list."""
        s, seen = self.s, []
        s.open_map_icon("BeginnerHall", "EventHallRoot")
        s.look(0.5)
        still = 0
        while still < 3:
            new = [t["words"].strip() for t in s.ui()["words"] if t["words"].strip() and t["words"].strip() not in seen]
            seen += new
            still = 0 if new else still + 1
            s.press("down", settle=0.25)
        s.back_to_map()
        return seen


class TestSample(Game):
    """As its author made it."""

    def test_it(self):
        s = self.s
        self.assertTrue(self.log("mods: Longer Sundays: on: laps (bonus = 150%), events; off: none"), self.log("mods:"))
        self.assertTrue(self.log("patches: Longer Sundays/laps.ini: 10 changes"), self.log("patches:")[:4])
        self.assertEqual(len(self.log('events: Longer Sundays/sunday_')), 2, self.log("events:"))
        self.assertFalse(json.loads(next(Path(s.inst.work_dir).rglob("mods_status.json")).read_text()).get("mod:Longer Sundays"))
        rows = self.row()
        self.assertEqual(len(rows), 5)
        self.assertTrue(all(0x43 in r and 0x20 in r for r in rows), rows)  # laps, and the first prize
        words = self.hall()
        self.assertIn("Sunday Sprint", words)
        self.assertIn("Sunday Finale", words)
        s.enter_sunday_cup()
        s.press("cross", settle=1.0)
        self.assertEqual(s.c.wait_for_race(timeout=90.0, min_cars=2)["total_laps"], self.laps)
    laps = 4


class TestSampleOriginal(TestSample):
    variant = "original"


class TestChosen(Game):
    """What the player chose: more money, no events. And one race of it won, to the prize."""
    choices = "[longer sundays]\noff = events\noption.bonus = 200%\n"
    ini = ("rygar = false",)

    def test_it(self):
        s = self.s
        self.assertTrue(self.log("mods: Longer Sundays: on: laps (bonus = 200%); off: events"), self.log("mods:"))
        had = s.credits()
        self.assertNotIn("Sunday Sprint", self.hall())
        s.enter_sunday_cup()
        self.assertEqual(s.run_race(win=True, fast=16.0)["total_laps"], 4)
        s.prize_screen()
        self.assertEqual(s.credits() - had, 2 * PRIZE)  # (the page shows all the player has)


class TestNone(Game):
    """Both its switches off: the game as it was."""
    choices = "[longer sundays]\noff = laps, events\n"

    def test_it(self):
        self.assertTrue(self.log("mods: Longer Sundays: on: none; off: laps, events"), self.log("mods:"))
        self.assertEqual(self.log("patches: ") + self.log("events: Longer"), [])
        self.s.enter_sunday_cup()
        self.s.press("cross", settle=1.0)
        self.assertEqual(self.s.c.wait_for_race(timeout=90.0, min_cars=2)["total_laps"], 2)


class TestConflict(Game):
    """Two mods for the same races: the one with the higher priority is used, and the launcher is told of the other."""
    others = {"Shorter": {k: t.replace("{0}", "5") for k, t in SHORTER.items()}}

    def test_it(self):
        self.assertTrue(self.log("mods: Longer Sundays: its switches are left out: it can't be used with Shorter Sundays"), self.log("mods:"))
        self.assertTrue(self.log("patches: Shorter/one.ini: there is no am_monday"), self.log("patches:")[:4])
        said = json.loads(next(Path(self.s.inst.work_dir).rglob("mods_status.json")).read_text())
        self.assertEqual(said["mod:Longer Sundays"]["notApplied"], dict.fromkeys(("laps", "events"), "it can't be used together with Shorter Sundays"))
        self.assertEqual(said["mod:Shorter"]["notApplied"], {"one": "there is no am_monday"})
        self.s.enter_sunday_cup()
        self.s.press("cross", settle=1.0)
        self.assertEqual(self.s.c.wait_for_race(timeout=90.0, min_cars=2)["total_laps"], 1)


if __name__ == "__main__":
    unittest.main(verbosity=2)
