#!/usr/bin/env python3
"""Regression test: an event's races with Spec II's changes, where Spec II dropped one of them. Report 159 (Clubman Stage
Route 5 twice in the Sunday Cup) and report 160 (High Speed Ring back without Spec II's changes).

The bug (to 0.11.7): Spec II's Sunday Cup has three races. It dropped High Speed Ring and put Clubman Stage Route 5, the disc's
fourth race, in its row. The changes went into the disc's third race by its name, the fourth stayed as it was: the same course
twice, High Speed Ring gone. Ten hard rallies, which Spec II runs in reverse only, had their reverse race twice the same way.

The journeys:
  1. No mods: the Sunday Cup's five races are the disc's.
  2. Mods: Z-tune, Spec II's image, Rygar Edition and an installed mod with Sunday Cup laps and events of its own: five courses,
     each once, Spec II's Grand Valley East among them. The fourth race is Clubman Stage Route 5, and is won.
  3. That card when all of those are gone: Grand Valley East and the mod's events are gone, the disc's five races are back, and
     the result is still the fourth race's.
  4. Spec II's image: every hard rally has its course both ways.

Usage:
  python3 tests/regression/test_dropped_races.py -v
"""
from __future__ import annotations

import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from typing import List, Optional, Sequence, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402

sys.path.insert(0, str(gtmode.ROOT / "tools"))
import specdb  # noqa: E402
import specii_save  # noqa: E402

DISC = [("Autumn Ring Mini Reverse", 2), ("Beginner Course Normal", 4), ("High-Speed Ring Normal", 2),
        ("Clubman Stage Route 5 Reverse", 2), ("Twin Ring Motegi - West Short Course", 3)]
SPECII = [DISC[0], ("Grand Valley East Normal", 2), *DISC[2:]]
RALLIES = ("Umbria Rally", "Capri Rally", "Grand Canyon Rally", "Whistler Ice Race", "Chamonix Rally", "George V Rally",
           "Swiss Alps Rally", "Tour of Tahiti", "Yosemite Rally I", "Yosemite Rally II")
CHEATS = "[cheats]\ninfinite_money=1\nall_licenses=1\n"
MOD = gtmode.ROOT / "docs" / "sample-mod" / "Longer Sundays"  # (the Sunday Cup's laps twice, and two events in its hall)


def raced(card: Path) -> List[int]:
    """The rounds of the Sunday Cup the career on that card has a result for."""
    data = specii_save.load_save(str(card), specii_save.ZTUNE).payload
    db = specdb.DB(str(gtmode.gt4_env.disc()[0]))
    order, ids = db.table("RACE").order, db.ids("RACE")
    at = specii_save.ZTUNE.race
    return [n for n in range(1, 6) if specii_save.u32(data, at + 4 * order.index(ids[f"am_sunday_{n:04}"])) != specii_save.NO_RESULT]


class Session:
    """GT Mode's halls: the races of an event, by what the page says of each."""

    def __init__(self, test: unittest.TestCase, name: str, variant: str, card: Path, ini: Sequence[str] = (), mods: Optional[Path] = None):
        self.test = test
        self.failed = True
        self.s = gtmode.GTModeSession.launch(f"dropped_races_{name}", variant, memcard=card, ini=ini, mods=mods)

    def __enter__(self) -> "Session":
        return self

    def __exit__(self, kind, value, trace) -> None:
        self.s.close(kind is not None)
        if kind:
            print(f"\n  artifacts: {self.s.artifacts}", file=sys.stderr)

    def said(self, name: str) -> str:
        return next((t["words"].strip() for t in self.s.ui()["words"] if t["name"] == name and t["words"].strip()), "")

    def races(self) -> List[Tuple[str, int]]:
        """From an event in focus in its hall to its races: the course and the laps of each. The last one is in focus then."""
        s = self.s
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.press("cross", settle=1.5)
        ui = s.wait_for(lambda ui: s.focus(ui) == ("OK" if s.page(ui) == "ConfirmDialog" else "CourseItem"), "the event's races")
        if s.page(ui) == "ConfirmDialog":  # (Rygar Edition, the first time: what qualifying is)
            s.press("cross", settle=1.5)
            s.wait_page("EventCourseRoot", focus="CourseItem")
        s.look(1.0)
        found: List[Tuple[str, int]] = []
        while True:
            course = self.said("tip").split("takes place on ")[-1].rstrip(".")
            found.append((course, int(self.said("spec").split(":")[1].split()[0])))
            before = self.said("tip"), self.said("spec")
            for _ in range(3):  # (a busy computer can miss a tap: the row's end is where presses do nothing)
                s.press("right", settle=0.5)
                if (self.said("tip"), self.said("spec")) != before:
                    break
            else:
                s.screenshot("races")
                return found


class SundayCup(unittest.TestCase):
    def setUp(self) -> None:
        self.dir = Path(tempfile.mkdtemp(prefix="gt4_dropped_races."))
        self.addCleanup(shutil.rmtree, self.dir, True)
        self.card = self.dir / "card"
        shutil.copytree(gtmode.existing_save_card(), self.card)
        (self.card / "cheats.ini").write_text(CHEATS)
        shutil.copytree(MOD, self.dir / "mods" / MOD.name)
        (self.dir / "none").mkdir()

    def cup(self, name: str, variant: str, ini: Sequence[str] = (), mods: bool = False) -> Session:
        """That game, with the Sunday Cup in focus."""
        c = Session(self, name, variant, self.card, ini, self.dir / ("mods" if mods else "none"))
        try:
            c.s.boot_to_map()
            self.assertEqual(gtmode.specii_was_read(c.s), variant == "ztune_specii", "Spec II's content")
            self.assertEqual(any(f"events: {MOD.name}/" in line for line in c.s.game_log()), mods, "the installed mod's events")
            c.s.open_map_icon("BeginnerHall", "EventHallRoot")
        except BaseException:
            c.s.close(True)
            raise
        return c

    def test_no_mods(self) -> None:
        with self.cup("no_mods", "original") as c:
            self.assertEqual(c.races(), DISC)

    def test_ztune(self) -> None:
        with self.cup("ztune", "ztune") as c:
            self.assertEqual(c.races(), DISC)

    def test_changes_off(self) -> None:
        """Spec II's image, but GT4's events as they were (the launcher's switch, report 160)."""
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        with self.cup("changes_off", "ztune_specii", ["specii_event_changes = false"]) as c:
            self.assertEqual(c.races(), DISC)

    def test_mods_and_then_without(self) -> None:
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        self.assertEqual(raced(self.card), [])
        with self.cup("mods", "ztune_specii", ["rygar = true", "rygar_off = qualifying"], mods=True) as c:
            s = c.s
            # (the mod's laps are the disc's twice, also where Spec II changed them)
            self.assertEqual(c.races(), [(course, 2 * laps) for (course, _), (_, laps) in zip(SPECII, DISC)])
            s.press("left", settle=0.5)  # the fourth
            self.assertIn("Clubman Stage Route 5", c.said("tip"))
            s.press("cross", settle=1.5)
            s.wait_page("EventCourseRoot", focus="ModeItem")
            s.look(1.0)
            s.press("cross", settle=2.0)
            s.wait_page("RaceEventRoot", focus="Start", timeout=60.0)
            s.look(1.0)
            self.assertEqual(s.run_race(win=True).get("rank"), 1)  # (a lost one would offer Retry first)
            s.prize_screen()
            s.leave_event_to_map()
            s.look(3.0)
            shutil.rmtree(self.card)
            s.save_card(self.card)
        self.assertEqual(raced(self.card), [4])
        with self.cup("mods_gone", "original") as c:
            self.assertEqual(c.races(), DISC, "the disc's races are back, Grand Valley East and the mod's laps gone")
            c.s.back_to_map()
            c.s.look(2.0)
            shutil.rmtree(self.card)
            c.s.save_card(self.card)
        self.assertEqual(raced(self.card), [4], "the result is still the fourth race's")


class HardRallies(unittest.TestCase):
    def test_both_ways(self) -> None:
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        folder = Path(tempfile.mkdtemp(prefix="gt4_dropped_races."))
        self.addCleanup(shutil.rmtree, folder, True)
        shutil.copytree(gtmode.existing_save_card(), folder / "card")
        (folder / "card" / "cheats.ini").write_text(CHEATS)
        mod = folder / "mods" / "Any Tires"  # (half of them open their races only to a car on dirt or snow tires)
        mod.mkdir(parents=True)
        (mod / "mod.ini").write_text("name = Any Tires\nformat = 2\n[feature:any]\nname = Any tires\npatches = any.ini\n")
        (mod / "any.ini").write_text("[event:rh_*]\ntires = any\n")
        with Session(self, "rallies", "ztune_specii", folder / "card", mods=folder / "mods") as c:
            s, seen = c.s, {}
            s.boot_to_map()
            s.open_map_icon("Rally", "EventHallRoot")
            for _ in range(60):
                name = c.said("tip").split("(Hard)")[0].strip() if "(Hard)" in c.said("tip") else ""
                if name in RALLIES and name not in seen:
                    seen[name] = [course for course, _ in c.races()]
                    s.press("triangle", settle=0.8)
                    s.wait_page("EventHallRoot")
                    s.look(0.5)
                if len(seen) == len(RALLIES):
                    break
                s.press("down", settle=0.4)
            self.assertEqual(sorted(seen), sorted(RALLIES))
            for name, courses in seen.items():
                with self.subTest(rally=name):
                    self.assertEqual(len(courses), 2, courses)
                    self.assertEqual(len(set(courses)), 2, courses)


if __name__ == "__main__":
    unittest.main(verbosity=2)
