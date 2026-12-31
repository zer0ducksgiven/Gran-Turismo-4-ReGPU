#!/usr/bin/env python3
"""Regression test for what Z-tune, Spec II and mods add, in Arcade mode: report 150, Valencia and the added cars' pictures missing there.

The bug (to 0.11.7): Spec II's Valencia was only in GT Mode's World Circuits. And Arcade takes a car's small picture and its nameplate from
its maker's pack, which has those of the disc's own cars: every car added to the list had an empty place there, and under the
maker's logo nothing.

The journeys, with the pad, through Single Race's courses to the cars:
  1. No mods: the World Circuits end with the disc's last; the cars have their pictures, from packs nobody touched.
  2. Z-tune without the image: the same courses; the cars it brings back have their pictures.
  3. With the image, also with Rygar Edition and a mod that adds cars: Valencia is last, open on a new save too (whose Time Trial
     there calls it by its name, and not tt_valencia); every added car
     has its picture and nameplate; one of them is made a favorite, and Valencia raced to its end with the mod's.
  4. That save again without the image and the mod, and without Z-tune: Valencia and the cars are gone, the rest works. Favorites,
     which the save keeps, crashed there when its car was gone. Saved like that, and with all of it back: the favorites are too.

Usage:
  python3 tests/regression/test_arcade_added.py -v
"""
from __future__ import annotations

import shutil
import sys
import tempfile
import time
import unittest
from pathlib import Path
from typing import List, Optional, Sequence

from PIL import Image, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402

LAST, VALENCIA = "Sarthe II", "Valencia"  # (as the page of courses calls them)
CHEATS = "[cheats]\narcade_unlock=1\n"
MOD_CAR = "Arcade Picture Test"
MOD = {"mod.ini": "name = Arcade Pictures\n",
       "cars/test_arcade.ini": f"[car]\nlabel = test_arcade\nname = {MOD_CAR}\nmaker = %s\nyear = 2024\nprice = 20000\ndonor = r34_gtr_v2_nur_02\n"
                               "[dealer]\nfor_sale = yes\n"}
SPECII_CAR = "Hyundai Click Type-R `04"


def edges(picture: Image.Image, box: Sequence[int]) -> float:
    """How much of that part of the screen is an edge of something, in percent: the ground behind the car, however lit, has none."""
    cut = picture.convert("L").crop(tuple(box)).filter(ImageFilter.FIND_EDGES)
    seen = cut.crop((1, 1, cut.width - 1, cut.height - 1)).histogram()  # (the filter leaves the border as it was)
    return 100.0 * sum(seen[25:]) / sum(seen)


def pointer(picture: Image.Image) -> Optional[int]:
    """Where the yellow pointer's tip is, along the row of small pictures: the middle of the chosen one."""
    px = picture.convert("RGB").load()
    for y in range(338, 362):
        for x in range(30, 600):
            if all((c := px[x + d, y + 3 + 2 * d])[0] > 190 and c[1] > 140 and c[2] < 90 for d in range(3)):
                return x
    return None


class Arcade:
    """Arcade mode's menus, driven with the pad."""

    def __init__(self, test: unittest.TestCase, s: gtmode.GTModeSession):
        self.test, self.s = test, s

    def words(self) -> List[str]:
        return [t["words"].strip() for t in self.s.ui()["words"]]

    def open(self) -> None:
        """From the title to the World Circuits (Single Race, the first of the kinds of course)."""
        s = self.s
        s.boot_to_map(title=True)
        if s.on_map(s.ui()):  # (a card that has been in GT Mode starts there: "Back to the title?")
            s.press("triangle", settle=1.5)
            s.wait_page("ConfirmDialog", focus="Yes")
            s.press("cross", settle=1.5)
            s.wait_for(lambda ui: s.focus(ui) in gtmode.TITLE_ITEMS, "the title screen", 60.0)
        s.move_focus_to("Arcade")
        for page in ("GameRoot", "CategoryRoot", "CourseRoot"):
            s.press("cross", settle=1.5)
            s.wait_page(page)

    def step(self, at) -> bool:
        """One to the right; whether there was one. (A busy computer can miss a tap: the end is where presses do nothing.)"""
        before = at()
        for wait in (0.5, 1.5, 4.0):
            self.s.press("right", settle=wait)
            if at() != before:
                return True
        return False

    def last_course(self) -> List[str]:
        """Along the row to its end: the names of the courses on screen there."""
        s = self.s
        for _ in range(40):
            if not self.step(lambda: s.focus(s.ui())):
                s.look(1.0)
                s.screenshot("last_course")
                return self.words()
        raise AssertionError("the row of courses has no end")

    def makers(self) -> None:
        """With the course in focus to the makers."""
        s = self.s
        s.press("cross", settle=1.5)
        s.wait_page("MakerRoot", focus="Maker")
        s.press("cross", settle=1.0)

    def cars(self, maker: str) -> None:
        self.s.move_focus_to(maker)
        self.s.press("cross", settle=2.0)
        self.s.wait_page("CarRoot")
        self.s.look(1.5)

    def look_at(self, only: Sequence[str] = ()) -> List[str]:
        """Along the maker's cars: their names. Each (or these) must have its small picture, and never an empty corner: the maker's
        logo and the car's nameplate take turns there."""
        s, names, missing = self.s, [], []
        while True:
            name = self.words()[0]
            names.append(name)
            if not only or name in only:
                least = small = 100.0
                for _ in range(14):
                    picture = Image.open(s.screenshot("car"))
                    x = pointer(picture)
                    self.test.assertIsNotNone(x, "the pointer is on a car")
                    small = min(small, edges(picture, (x - 26, 328, x + 26, 344)))
                    least = min(least, edges(picture, (365, 35, 605, 120)))
                    s.wait(0.35)
                s.log(f"{name}: small picture {small:.1f}, corner {least:.1f}")
                missing += [f"{name}: {what}" for what, seen in (("small picture", small), ("nameplate", least)) if seen < 1.0]
            if not self.step(lambda: self.words()[0]):
                break
        self.test.assertEqual(missing, [], "added cars without their pictures")
        return names

    def go_to(self, car: str) -> None:
        for _ in range(60):
            if self.words()[0] == car:
                return
            self.s.press("left", settle=0.5)
        raise AssertionError(f"{car} isn't in the list")

    def favorite(self) -> None:
        """The chosen car among the favorites, which the save keeps."""
        s = self.s
        s.press("up", settle=1.0)
        s.wait_page("ConfirmDialog", focus="Yes")
        s.press("cross", settle=1.5)
        s.wait_for(lambda ui: s.focus(ui) == "SelectBox", "the cars again")

    def time_trial(self, maker: str) -> None:
        """From the cars to Arcade's Time Trial, and there out on Valencia."""
        s = self.s
        for page in ("MakerRoot", "CourseRoot", "CategoryRoot", "GameRoot"):
            s.press("triangle", settle=1.5)
            s.wait_page(page)
        s.move_focus_to("TimeTrial")
        for page in ("CategoryRoot", "CourseRoot"):
            s.press("cross", settle=1.5)
            s.wait_page(page)
        self.test.assertIn(VALENCIA, self.last_course())
        self.makers()
        self.cars(maker)
        for _ in range(6):
            s.press("cross", settle=1.5)
            if s.page(s.ui()) == "TimeTrialRoot":
                break
        s.wait_for(lambda ui: s.focus(ui) == "Start", "the time trial's menu", 60.0)
        s.look()
        s.screenshot("time_trial")
        self.test.assertIn("Comunitat Valenciana", self.words())
        s.press("cross", settle=1.0)
        self.test.assertEqual(s.c.wait_for_race(timeout=90.0, min_cars=1)["course_code"], "tt_valencia")

    def favorites(self, cars: Sequence[str]) -> None:
        """From the makers' page, the Favorites: these cars and no others, or GT4's word that there are none."""
        s = self.s
        s.wait_page("MakerRoot", focus="Maker")
        s.move_focus_to("Favorite")
        self.test.assertIn({0: "--", 1: "1 car"}.get(len(cars), f"{len(cars)} cars"), self.words(), "how many favorites there are")
        s.press("cross", settle=2.0)
        s.look()
        s.screenshot("favorites")
        if cars:
            s.wait_page("CarRoot")
            self.test.assertEqual(sorted(self.look_at()), sorted(cars))
            s.press("triangle", settle=1.5)
        else:
            s.wait_page("ConfirmDialog", focus="OK")
            self.test.assertIn("There are no cars in your Favorites list.", " ".join(self.words()))
            s.press("cross", settle=1.5)
        s.wait_for(lambda ui: s.focus(ui) == "Favorite", "the makers' page again")
        s.press("triangle", settle=1.5)
        s.wait_page("CourseRoot")

    def save(self, to: Path) -> None:
        """Out of Arcade to GT Mode's Home, which saves: the card then."""
        s = self.s
        for _ in range(6):
            if s.focus(s.ui()) in gtmode.TITLE_ITEMS:
                break
            s.press("triangle", settle=1.5)
        s.boot_to_map()
        s.move_focus_to("Home")
        s.press("cross", settle=1.5)
        s.wait_page("HomeRoot")
        s.look()
        s.move_focus_to("Save")
        s.press("cross", settle=1.5)
        for _ in range(4):
            s.look(1.0)
            s.screenshot("saving")
            if s.focus(s.ui()) not in gtmode.CONFIRM_BUTTONS:
                break
            s.press("cross", settle=1.5)
        s.save_card(to)

    def race(self) -> None:
        """The chosen car's colour and settings, the race's page, and the race to its end."""
        s = self.s
        for _ in range(6):
            s.press("cross", settle=1.5)
            if s.page(s.ui()) == "ArcadeRoot":
                break
        s.wait_for(lambda ui: s.focus(ui) == "Start", "the race's menu", 60.0)
        s.look()
        s.screenshot("race_menu")
        self.test.assertIn("Comunitat Valenciana", self.words())
        s.press("cross", settle=1.0)
        st = s.c.wait_for_race(timeout=90.0, min_cars=2)
        self.test.assertEqual(st["course_code"], "tt_valencia")
        s.c.set_speed(16.0)
        end, lap = time.monotonic() + 200, 0
        while lap <= st["total_laps"] and time.monotonic() < end:
            s.alive()
            now = s.c.get_race_state()
            if now.get("cars"):
                lap = now["cars"][0]["lap"]
            time.sleep(0.1)
        s.c.set_speed(s.speed)
        s.screenshot("race_end")
        self.test.assertGreater(lap, st["total_laps"], "the race is driven to its end")
        for _ in range(12):  # the results, the replay, and Start out of it
            if s.focus(s.ui()) == "Start":
                break
            s.press("start" if s.steps[-1] == "press cross" else "cross", settle=1.5)
        s.wait_for(lambda ui: s.focus(ui) == "Start", "the race's menu again")
        s.move_focus_to("Exit")
        s.press("cross", settle=1.5)
        s.wait_page("CategoryRoot", timeout=60.0)


def card_of(folder: Path, card: Optional[Path], cheat: bool) -> Path:
    new = folder / "card"
    shutil.rmtree(new, ignore_errors=True)
    if card:
        shutil.copytree(card, new)
    else:
        new.mkdir()
    if cheat:
        (new / "cheats.ini").write_text(CHEATS)
    return new


def arcade_scenario(test: unittest.TestCase, variant: str, save: str, maker: str, added: Sequence[str] = (), mod: bool = False,
                    ini: Sequence[str] = (), then: Sequence[str] = ()) -> None:
    """added: cars of that maker which GT4 doesn't list. then: the games the save is started again in afterwards, without the
    image and the mod. A new save has only the courses and cars that are open from the start; the other has the Arcade cheat."""
    specii = variant == "ztune_specii"
    if specii and gtmode.specii_image() is None:
        test.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
    folder = Path(tempfile.mkdtemp(prefix="gt4_arcade."))
    test.addCleanup(shutil.rmtree, folder, True)
    if mod:
        for name, text in MOD.items():
            file = folder / "mods/Arcade Pictures" / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text % maker if "%s" in text else text)
    ini_name = "_rygar" if ini else ""

    def play(variant: str, name: str, card: Path, mods: Optional[Path], ini: Sequence[str], journey) -> None:
        s = gtmode.GTModeSession.launch(f"arcade_{name}", variant, memcard=card, mods=mods, ini=ini)
        failed = True
        try:
            arcade = Arcade(test, s)
            arcade.open()
            journey(s, arcade)
            test.assertEqual(gtmode.specii_was_read(s), variant == "ztune_specii", "Spec II's content")
            if variant == "original":
                test.assertEqual([line for line in s.game_log() if " arcade: " in line], [], "the disc's own packs are left alone")
            failed = False
        finally:
            s.close(failed)
            if failed:
                print(f"\n  artifacts: {s.artifacts}", file=sys.stderr)

    def visit(s, arcade):
        with test.subTest("the courses"):  # (and on to the cars, whatever is there)
            names = arcade.last_course()
            if save == "existing":
                test.assertIn(LAST, names)
            test.assertEqual(VALENCIA in names, specii, f"Valencia at the end of the World Circuits; there are {names}")
            if specii:
                test.assertTrue(any(w.startswith("Course length:2.49miles") for w in names), "Valencia's own length")
        arcade.makers()
        arcade.cars(maker)
        with test.subTest("the cars"):
            cars = arcade.look_at()
            test.assertEqual([c for c in added if c not in cars], [], f"cars missing; there are {cars}")
        if specii and save == "new":
            arcade.time_trial(maker)
        if then:
            arcade.go_to(SPECII_CAR)
            arcade.favorite()
            for _ in cars:  # (to the row's end: it is after or before the other)
                s.press("right", settle=0.35)
            arcade.go_to(MOD_CAR)
            arcade.favorite()
            arcade.race()
            arcade.save(folder / "raced")

    def without(s, arcade):
        names = arcade.last_course()
        test.assertIn(LAST, names)
        test.assertNotIn(VALENCIA, names, "Valencia is gone with its image")
        s.press("cross", settle=1.5)
        arcade.favorites([])
        arcade.makers()
        arcade.cars(maker)
        cars = arcade.look_at()
        test.assertEqual([c for c in added if c in cars], [], "the added cars are gone")
        arcade.save(folder / "raced")

    def back(s, arcade):
        test.assertIn(VALENCIA, arcade.last_course())
        s.press("cross", settle=1.5)
        arcade.favorites([SPECII_CAR, MOD_CAR])

    card = card_of(folder, gtmode.existing_save_card() if save == "existing" else None, save == "existing")
    play(variant, f"{variant}{ini_name}_{save}_save", card, folder / "mods" if mod else None, ini, visit)
    for other in then:  # (each saves what it was given)
        play(other, f"{variant}{ini_name}_then_{other}", card_of(folder, folder / "raced", True), None, () if other == "original" else ini, without)
    if then:
        play(variant, f"{variant}{ini_name}_back", card_of(folder, folder / "raced", True), folder / "mods", ini, back)


class ArcadeAdded(unittest.TestCase):
    def test_original_new_save(self) -> None:
        arcade_scenario(self, "original", "new", "hyundai")

    def test_original_existing_save(self) -> None:
        arcade_scenario(self, "original", "existing", "hyundai")

    def test_ztune_new_save(self) -> None:
        arcade_scenario(self, "ztune", "new", "hyundai")

    def test_ztune_existing_save(self) -> None:
        arcade_scenario(self, "ztune", "existing", "mini", ["Mini Cooper 1.3i `98", MOD_CAR], mod=True, ini=["rygar = true"])

    def test_ztune_specii_new_save(self) -> None:
        arcade_scenario(self, "ztune_specii", "new", "hyundai")


class ArcadeAddedGone(unittest.TestCase):
    """As the report was played, with Rygar Edition, and a mod; then that save without the image and the mod, without any, and with all."""

    def test_rygar_specii_existing_save(self) -> None:
        arcade_scenario(self, "ztune_specii", "existing", "hyundai", [SPECII_CAR, MOD_CAR], mod=True, ini=["rygar = true"], then=("ztune", "original"))


if __name__ == "__main__":
    unittest.main()
