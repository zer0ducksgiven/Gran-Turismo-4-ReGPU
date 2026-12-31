#!/usr/bin/env python3
"""The garage's page in GT Mode, its keys and the ways in and out of it, whichever of Z-tune's features are off: the Quick Menu,
the Event Synthesizer and the Championship Builder all lean on marks of that page, which only "Garage from an event's page"
(event_garage) used to bring. Without it the first button pressed on the page closed the game (report 158).

  python3 tests/rygar/test_garage_e2e.py -v [Class…]
"""
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gone_wrong, gt4_auto, gtmode, rich, saved  # noqa: E402
import test_car_mods_e2e as car_mods  # noqa: E402

# what the player of the report had off: most of Z-tune, but not the Quick Menu, the Synthesizer or the Builder
OFF = ("extreme_b, refresher_price, power_limits, any_car_won, cylinder_rules, shorter_races, road_tyres, rally_tyres, random_lots, trade_in, sales, "
       "earned_prizes, title_logo, l1r1_jump, map_shortcuts, makers_az, garage_columns, owned_marks, descriptions, engine_names, car_names, gear_lines, "
       "home_week, home_car, prize_car, prize_paint, best_points, opponents, event_garage, licence_times, licence_prizes, next_prizes, cars_owned_count, "
       "confirm_theater, saved_courses, arcade_laps, secret_options, used_cars")
KEYS = ("right", "left", "down", "up", "r1", "l1", "down", "right")


class Garage(unittest.TestCase):
    def start(self, name, variant, ini, card, mods=None):
        if variant == "ztune_specii" and gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        env = {"GT4_MODS_DIR": gt4_auto.to_wine_path(mods)} if mods else None
        s = Career.start(name, variant, ini=ini, card=card, env=env)
        self.addCleanup(lambda: s.close(gone_wrong(self)))
        s.boot_to_map()
        return s

    def listed(self, s):
        """The garage's list is up, with its cars' count."""
        ui = s.wait_for(lambda ui: s.page(ui) == "GarageRoot" and s.words("cars", ui=ui), "the garage's list", 30)
        s.look(0.5)
        return s.words("cars", ui=ui)[0]

    def keys(self, s, quick):
        """Every button the page has something for; the game is there after each."""
        for key in KEYS:
            s.press(key, settle=0.25)
            self.assertEqual(s.page(s.ui()), "GarageRoot", key)
        s.press("select", settle=1.0)
        if quick:
            s.wait_page("QuickMenu", focus="Home", timeout=10)
            s.press("select", settle=1.0)
            s.wait_for(lambda ui: s.focus(ui) != "Home", "the garage after the Quick Menu")
        s.press("right", settle=0.25)

    def from_home(self, s, quick):
        """Home, the garage and its keys, and back Home; how many cars it says there are."""
        s.open_map_icon("Home", "HomeRoot")
        s.move_focus_to("Garage")
        s.press("cross", settle=0.5)
        cars = self.listed(s)
        self.keys(s, quick)
        s.press("triangle", settle=1.0)
        s.wait_for(lambda ui: s.focus(ui) == "Garage", "Home again")
        s.back_to_map()
        return cars


class TestNoMods(Garage):
    """GT4 as it was."""

    def test_it(self):
        s = self.start("garage_nomods", "original", ("rygar = false",), saved())
        self.from_home(s, quick=False)


class TestFeaturesOff(Garage):
    """The report's settings, with Spec II's content and an installed mod."""

    def test_it(self):
        mods = Path(tempfile.mkdtemp(prefix="gt4_garage."))
        self.addCleanup(shutil.rmtree, mods, True)
        car_mods.make(mods)
        s = self.start("garage_off", "ztune_specii", ("rygar = true", "evo_off = " + OFF), saved(), mods)
        self.assertTrue(s.logged("(event_garage is off)"))
        self.from_home(s, quick=True)


class TestFeaturesOn(Garage):
    """All of Z-tune."""

    def test_it(self):
        s = self.start("garage_on", "ztune", ("rygar = true",), saved())
        self.assertEqual(s.logged("(event_garage is off)"), [])
        self.from_home(s, quick=True)


class FromPage:
    """The Garage button of another page: the garage, and that page again after Back and after a car. (An event's page is in the hall.)"""
    icon, page, off = "", "", "event_garage"

    def way(self, s):
        s.wait_page(self.page)
        s.move_focus_to("Garage")
        s.press("cross", settle=1.0)
        self.listed(s)

    def test_it(self):
        s = self.start(f"garage_{self.page}_{self.off or 'on'}", "ztune", ("rygar = true", "evo_off = " + self.off), rich())
        s.buy_used_car(first_row=3)  # (a second car, to change to)
        s.back_to_map()
        s.open_map_icon(self.icon, "ChampSeasons" if self.page == "ChampMenu" else self.page)
        if self.page == "ChampMenu":
            s.press("cross", settle=1.5)
            if s.page(s.ui()) == "ChampSeasons":
                s.press("cross", settle=1.5)
        self.way(s)
        s.press("triangle", settle=1.0)
        self.way(s)
        for _ in range(6):  # (from the list's menus down to its cars)
            if str(s.focus(s.ui())).startswith("Line"):
                break
            s.press("down", settle=0.4)
        s.press("cross", settle=1.5)
        s.wait_page("CarViewRoot")
        s.screenshot("car")
        s.press("cross", settle=1.5)
        s.look(1.0)
        s.screenshot("after")
        s.wait_page(self.page)


class TestSynthesizer(FromPage, Garage):
    icon, page = "Synthesizer", "SynthMenu"


class TestChampionship(FromPage, Garage):
    icon, page = "Championship", "ChampMenu"


class TestSynthesizerOn(TestSynthesizer):
    off = ""


class TestChampionshipOn(TestChampionship):
    off = ""


class TestEvent(FromPage, Garage):
    """The Sunday Cup's info window, whose button comes with the feature."""
    icon, page, off = "BeginnerHall", "EventHallRoot", ""

    def way(self, s):
        s.wait_page("EventHallRoot", focus="EventItem")
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.move_focus_to("Garage")
        s.press("cross", settle=1.0)
        self.listed(s)


class TestModGone(Garage):
    """A mod's car is in the garage, and the mod is taken out: the page and its keys, with Z-tune's features off, and without Z-tune."""

    def test_it(self):
        folder = Path(tempfile.mkdtemp(prefix="gt4_garage."))
        self.addCleanup(shutil.rmtree, folder, True)
        mods, off = folder / "mods", ("rygar = true", "evo_off = " + OFF)
        car_mods.make(mods)
        s = self.start("garage_gone_with", "ztune", off, rich(), mods)
        car_mods.TestGone.buy(self, s)
        card = s.save_card(folder / "card")
        cars = self.from_home(s, quick=True)
        s.close(False)

        shutil.rmtree(mods / "Big Engines")
        for name, variant, ini in (("garage_gone_off", "ztune", off), ("garage_gone_original", "original", ("rygar = false",))):
            with self.subTest(name):
                s = self.start(name, variant, ini, card, mods)
                self.assertEqual(s.logged("mods: new car"), [])
                self.assertTrue(s.logged("mods: car test_big: its mod isn't there"), s.logged("mods: "))
                self.assertEqual(self.from_home(s, quick=variant != "original"), cars, "no car lost")
                s.close(False)


if __name__ == "__main__":
    unittest.main(verbosity=2)
