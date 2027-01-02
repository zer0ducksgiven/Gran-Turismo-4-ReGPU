#!/usr/bin/env python3
"""Regression test for disc images without the second layer: report 171, a black screen for ever at the start.

GT4's disc has two layers. The second holds one file, GT4L1.VOL: the films (the opening, the courses' in Arcade) and the still
pictures of Arcade's courses. Images of a single layer ("DVD5") leave it out, or have it beside GT4.VOL.

The bug (to 1.0.0): the game mounts both archives before it draws anything, and asks the drive where the second layer starts
until it has one. On such an image it asked for ever: no picture, and 90,000 lines a minute in gt4.log.

The journeys, with the pad. In each: the opening film left to end by itself, the title, Arcade's courses and cars, a race.
  1. No mods, on an image without the films; on one with both layers' files in one file system, where the films play; and on
     the disc as it is.
  2. Z-tune, Spec II's image, Rygar Edition and an installed mod, on the image without films: the mod's car made a favorite,
     Spec II's Valencia among the courses, and the card saved.
  3. That card on the same image without any of them: they are gone, and the game goes on.

Usage:
  python3 tests/regression/test_single_layer_disc.py -v
"""
from __future__ import annotations

import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from typing import List, Optional, Sequence

from PIL import Image, ImageStat

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402
from single_layer import single_layer  # noqa: E402
from test_arcade_added import LAST, MOD, MOD_CAR, VALENCIA, Arcade, card_of  # noqa: E402

NO_FILMS, MOVED = "no films (GT4L1.VOL)", "the films (GT4L1.VOL) are in the first"
FILM = "starts 00 00 01 BA"  # a film's first bytes, in the log as one is opened


class SingleLayerDisc(unittest.TestCase):
    def setUp(self) -> None:
        # (under build: on the same disk as the image most of the time, where a copy takes no room)
        (gtmode.ROOT / "build").mkdir(exist_ok=True)
        self.dir = Path(tempfile.mkdtemp(prefix="single_layer.", dir=gtmode.ROOT / "build"))
        self.addCleanup(shutil.rmtree, self.dir, True)
        self.disc = gtmode.gt4_auto.find_default_disc()

    def play(self, name: str, disc: Path, journey, variant: str = "original", card: Optional[Path] = None, mods: Optional[Path] = None,
             ini: Sequence[str] = ()) -> List[str]:
        """The journey on that image; gt4.log after it."""
        s = gtmode.GTModeSession.launch(f"single_layer_{name}", variant, memcard=card, mods=mods, ini=ini, disc=disc, movie_cut=8.0)
        failed = True
        try:
            journey(s, Arcade(self, s))
            log = s.game_log()
            failed = False
            return log
        finally:
            s.close(failed)

    def opening(self, s: gtmode.GTModeSession) -> None:
        """On a card without game data: through the questions to the opening film, which ends by itself, and the title."""
        for _ in range(12):
            ui = s.wait_for(lambda ui: s.focus(ui) in ("OK", "Yes", "Cancel", "No", "MovieRoot", *gtmode.TITLE_ITEMS), "the first questions", 60.0)
            if s.focus(ui) == "MovieRoot" or s.focus(ui) in gtmode.TITLE_ITEMS:
                break
            if s.focus(ui) in ("OK", "Yes"):  # (no game data: play without)
                s.move_focus_to("Cancel" if s.widget(ui, "Cancel") else "No") if s.widget(ui, "Cancel") or s.widget(ui, "No") else None
            s.press("cross", settle=1.2)
        s.wait_for(lambda ui: s.focus(ui) in gtmode.TITLE_ITEMS, "the title, after the film", 60.0)
        s.look(1.5)
        s.screenshot("title")

    def race(self, s: gtmode.GTModeSession, arcade: Arcade) -> None:
        """From Arcade's courses, the first of them: a car, and the race starts and runs."""
        arcade.makers()
        arcade.cars("honda")
        for _ in range(6):
            s.press("cross", settle=1.5)
            if s.page(s.ui()) == "ArcadeRoot":
                break
        s.wait_for(lambda ui: s.focus(ui) == "Start", "the race's menu", 60.0)
        s.press("cross", settle=1.0)
        s.c.wait_for_race(timeout=90.0, min_cars=2)
        s.look(5.0)
        s.screenshot("race")

    def courses(self, s: gtmode.GTModeSession, arcade: Arcade) -> None:
        """Arcade's courses, each with its film behind the page."""
        arcade.open()
        s.look(2.0)
        s.screenshot("courses")
        for _ in range(3):
            s.press("right", settle=1.5)
        s.look(2.0)
        r, g, b = ImageStat.Stat(Image.open(s.screenshot("courses_later")).convert("RGB").crop((100, 150, 540, 230))).mean
        self.assertGreater(r + g + b, 40, "a film or the dark ground is behind the courses, not black with the pictures before it")

    def no_mods(self, name: str, disc: Path) -> List[str]:
        def journey(s, arcade):
            self.opening(s)
            self.courses(s, arcade)
            self.race(s, arcade)
        return self.play(name, disc, journey)

    def test_original_without_films(self) -> None:
        log = self.no_mods("none", single_layer(self.disc, self.dir / "one.iso"))
        self.assertEqual(len([l for l in log if NO_FILMS in l]), 1, "the log says what the image lacks, once")
        self.assertEqual([l for l in log if FILM in l], [], "no film was there to open")
        self.assertLess(len([l for l in log if "pdi: volume" in l]), 20, "the game doesn't ask for the second layer for ever")

    def test_original_films_in_the_first_layer(self) -> None:
        log = self.no_mods("moved", single_layer(self.disc, self.dir / "one.iso", films=True))
        self.assertEqual(len([l for l in log if MOVED in l]), 1)
        self.assertNotEqual([l for l in log if FILM in l], [], "the opening film plays")

    def test_original_both_layers(self) -> None:
        log = self.no_mods("both", self.disc)
        self.assertEqual([l for l in log if "no second layer" in l], [])
        self.assertNotEqual([l for l in log if FILM in l], [], "the opening film plays")

    def test_mods_and_gone(self) -> None:
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        disc = single_layer(self.disc, self.dir / "one.iso")
        for name, text in MOD.items():
            file = self.dir / "mods/Arcade Pictures" / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text % "Honda" if "%s" in text else text)
        raced = self.dir / "raced"

        def mods(s, arcade):
            arcade.open()
            self.assertIn(VALENCIA, arcade.last_course())
            arcade.makers()
            arcade.cars("honda")
            for _ in range(200):
                if arcade.words()[0] == MOD_CAR or not arcade.step(lambda: arcade.words()[0]):
                    break
            self.assertEqual(arcade.words()[0], MOD_CAR)
            arcade.favorite()
            for page in ("MakerRoot", "CourseRoot"):
                s.press("triangle", settle=1.5)
                s.wait_page(page)
            arcade.save(raced)
            self.assertTrue(gtmode.specii_was_read(s))
        # (a save from before, made on the whole disc)
        log = self.play("mods", disc, mods, "ztune_specii", card_of(self.dir, gtmode.existing_save_card(), cheat=True), self.dir / "mods", ("rygar = true",))
        self.assertTrue(any(NO_FILMS in l for l in log))
        self.assertTrue(any("rygar: Rygar Edition is on" in l for l in log))

        def without(s, arcade):
            arcade.open()
            names = arcade.last_course()
            self.assertIn(LAST, names)
            self.assertNotIn(VALENCIA, names, "Valencia is gone with its image")
            s.press("cross", settle=1.5)
            arcade.favorites([])  # (the mod's car, the only one, is gone)
            self.race(s, arcade)
            self.assertFalse(gtmode.specii_was_read(s))
        log = self.play("gone", disc, without, card=card_of(self.dir, raced, cheat=True))
        self.assertTrue(any(NO_FILMS in l for l in log))
        self.assertFalse(any("rygar: Rygar Edition is on" in l for l in log))


if __name__ == "__main__":
    unittest.main()
