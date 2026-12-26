#!/usr/bin/env python3
"""Regression test for the courses' own page in GT Mode (World Circuits): report 131, Valencia had no Practice and crashed.

The bug (to 0.10.9): with the user's Spec II image, its Valencia is the last of the World Circuits. It was put in the page's
list of courses, but not in the one the page takes a course's sessions from. Chosen, it showed no buttons at all, and the
next press crashed the game. The races it opens now also have to call it by its name, and not tt_valencia.

The journeys, each with every course open (the Arcade cheat, as in the report):
  1. No mods, and Z-tune without the image: the row ends with the disc's last course, whose sessions are all there.
  2. With the image, also with Rygar Edition: Valencia's Practice, Track Meet, Photo Drive and Family Cup, there and back. The
     Family Cup is raced, so that the save has a result from Valencia.
  3. Without a car: Practice asks for one.
  4. That save again without the image (and without Z-tune): Valencia is gone from the row, the rest works.

Usage:
  python3 tests/regression/test_valencia.py -v
"""
from __future__ import annotations

import shutil
import sys
import tempfile
import time
import unittest
from pathlib import Path
from typing import List, Optional, Sequence

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402

VALENCIA = "The Ricardo Tormo Circuit of Valencia"  # (Spec II's own texts: the course page's, and the races')
RACED = {VALENCIA: "Comunitat Valenciana"}
LAST = "Circuit de la Sarthe II"                    # the disc's last of the World Circuits
SESSIONS = {"FreeRun": "Practice", "Practice": "Track Meet", "PhotoDrive": "Photo Drive", "RaceEvent": "Family Cup"}
CHEATS = "[cheats]\ninfinite_money=1\nall_licenses=1\narcade_unlock=1\n"


class CoursePage:
    """World Circuits, driven with the pad."""

    def __init__(self, test: unittest.TestCase, s: gtmode.GTModeSession):
        self.test, self.s = test, s

    def words(self, name: str) -> List[str]:
        return [t["words"].strip() for t in self.s.ui()["words"] if t["name"] == name]

    def open(self) -> None:
        # Not before the renderer's shaders are made: a page opened during it can be left without its thread, for want of
        # memory below 2 GB ("low memory: no thread with a stack"), and the game stands still. Not what is tested here.
        limit = time.monotonic() + 40
        while time.monotonic() < limit and not any("envlight: shaders ready" in line for line in self.s.game_log()):
            time.sleep(0.2)
        self.s.open_map_icon("RealCircuit", "CourseEntryRoot")

    def last_course(self) -> str:
        """Along the row to its end: the name of the course there."""
        s = self.s
        for _ in range(40):
            at = s.focus(s.ui())
            for _ in range(3):  # (a busy computer can miss a tap: the row's end is where presses do nothing)
                s.press("right", settle=0.4)
                if s.focus(s.ui()) != at:
                    break
            else:
                s.wait(0.5)
                return self.words("name")[0]
        raise AssertionError("the row of courses has no end")

    def choose(self) -> None:
        """The course in focus: its sessions, all four, the first in focus."""
        s = self.s
        s.press("cross", settle=1.5)
        s.screenshot("sessions")
        s.wait_for(lambda ui: s.focus(ui) == "FreeRun", "the course's sessions")
        labels = self.words("label")
        self.test.assertEqual([x for x in SESSIONS.values() if x not in labels], [], f"sessions without a button; there are {labels}")

    def enter(self, session: str, course: str) -> str:
        """Into a session, to its own menu: the page it is."""
        s = self.s
        s.move_focus_to(session)
        s.press("cross", settle=1.5)
        if session == "RaceEvent":  # the opponents' level first
            s.wait_page("SettingPopup")
            s.screenshot("family_level")
            s.press("down")  # (left and right are the level's)
            s.wait_for(lambda ui: s.focus(ui) == "OK", "the level's OK")
            s.press("cross", settle=1.5)
        s.wait_for(lambda ui: s.focus(ui) == "Start", f"the menu of {SESSIONS[session]}", 60.0)
        s.look()
        s.screenshot(session)
        self.test.assertIn(RACED.get(course, course), self.words("Title"), "the session's page names the course")
        return s.page(s.ui())

    def leave(self) -> None:
        """Back to the row of courses."""
        s = self.s
        s.move_focus_to("Exit")
        s.press("cross", settle=1.5)
        s.wait_page("CourseEntryRoot", timeout=60.0)


def career(folder: Path, card: Optional[Path]) -> Path:
    """A copy of that card (or a new one) with every course open."""
    new = folder / "career"
    if card:
        shutil.copytree(card, new)
    else:
        new.mkdir()
    (new / "cheats.ini").write_text(CHEATS)
    return new


def valencia_scenario(test: unittest.TestCase, variant: str, save: str, ini: Sequence[str] = (), then: Sequence[str] = ()) -> None:
    """then: the games the save is started again in afterwards, without the image."""
    specii = variant == "ztune_specii"
    if specii and gtmode.specii_image() is None:
        test.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
    folder = Path(tempfile.mkdtemp(prefix="gt4_valencia."))
    test.addCleanup(shutil.rmtree, folder, True)
    card = career(folder, gtmode.existing_save_card() if save == "existing" else None)

    def play(variant: str, name: str, journey) -> None:
        s = gtmode.GTModeSession.launch(f"valencia_{name}", variant, memcard=card, ini=ini)
        failed = True
        try:
            s.boot_to_map()
            page = CoursePage(test, s)
            page.open()
            journey(s, page)
            test.assertEqual(gtmode.specii_was_read(s), variant == "ztune_specii", "Spec II's content")
            failed = False
        finally:
            s.close(failed)
            if failed:
                print(f"\n  artifacts: {s.artifacts}", file=sys.stderr)

    def visit(s, page):
        course = page.last_course()
        test.assertEqual(course, VALENCIA if specii else LAST)
        page.choose()
        if save == "new":
            s.press("cross", settle=1.0)
            s.wait_page("ConfirmDialog", focus="OK")  # get in a car first
            s.press("cross", settle=1.0)
            s.wait_for(lambda ui: s.focus(ui) == "FreeRun", "the sessions again")
            return
        for session in SESSIONS if specii else ["FreeRun"]:
            page.enter(session, course)
            if session == "RaceEvent":
                race = s.run_race(timeout=300.0)
                test.assertGreater(race["lap"], race["total_laps"], "the Family Cup is driven to its end")
                s.look(3.0)
                s.save_card(folder / "raced")
                return
            page.leave()
            if specii:  # (GT4 comes back to the row's first course)
                test.assertEqual(page.last_course(), course)
                page.choose()

    def without(s, page):
        test.assertEqual(page.last_course(), LAST, "Valencia is gone with its image")
        page.choose()
        page.enter("FreeRun", LAST)
        page.leave()

    ini_name = "_rygar" if ini else ""
    play(variant, f"{variant}{ini_name}_{save}_save", visit)
    for other in then:
        card = folder / "again"
        shutil.rmtree(card, ignore_errors=True)
        shutil.copytree(folder / "raced", card)
        ini = () if other == "original" else ini
        play(other, f"{variant}{ini_name}_then_{other}", without)


class Valencia(unittest.TestCase):
    def test_original_new_save(self) -> None:
        valencia_scenario(self, "original", "new")

    def test_original_existing_save(self) -> None:
        valencia_scenario(self, "original", "existing")

    def test_ztune_new_save(self) -> None:
        valencia_scenario(self, "ztune", "new")

    def test_ztune_existing_save(self) -> None:
        valencia_scenario(self, "ztune", "existing", ["rygar = true"])

    def test_ztune_specii_new_save(self) -> None:
        valencia_scenario(self, "ztune_specii", "new")

    def test_ztune_specii_existing_save(self) -> None:
        valencia_scenario(self, "ztune_specii", "existing")


class ValenciaGone(unittest.TestCase):
    """As the report was played, with Rygar Edition; then that save without the image, and without any mod."""

    def test_rygar_specii_existing_save(self) -> None:
        valencia_scenario(self, "ztune_specii", "existing", ["rygar = true"], then=("ztune", "original"))


if __name__ == "__main__":
    unittest.main()
