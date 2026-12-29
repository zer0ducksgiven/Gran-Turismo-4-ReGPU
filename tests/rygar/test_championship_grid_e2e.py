#!/usr/bin/env python3
"""A championship with Extended Grid, left after its first round and taken up another day: the whole field is there again,
with its points. (It came back with GT4's six cars: the memory card has room for no more.)

  python3 tests/rygar/test_championship_grid_e2e.py -v [Class…]      (side_by_side.sh runs the classes two at once)

Without mods, with them, and with mods that are gone since. Needs a build and the disc; Spec II's image for some.
"""
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_career_e2e as career  # noqa: E402
from test_start_e2e import off_the_boxes  # noqa: E402
from career import Career, gone_wrong, gt4_auto, gtmode, patches, rich  # noqa: E402

CARS = 12
AWARDS = [10, 6, 4, 3, 2, 1] + [0] * (CARS - 6)
PLAIN = ("rygar = false",)
RYGAR = ("rygar = true", "rygar_off = qualifying")
SHORT = patches("[event:pr_compact]\nlaps = 1\ncourse = tsukuba\n[event:ex_gtallstar]\nlaps = 1\ncourse = tsukuba\n")


class Left(career.Compact):
    """A championship's first round (the World Compact Car Race), left; then another day, with these settings."""
    hall, down, item = "ProfessionalHall", 6, "EventItem5"
    ini, env, card = (*PLAIN, f"grid_cars = {CARS}"), SHORT, staticmethod(rich)
    variant, later, later_ini, later_cars = "original", None, None, CARS

    def setUp(self):
        for v in (self.variant, self.later):
            if v == "ztune_specii" and gtmode.specii_image() is None:
                self.skipTest("no Spec II image")
        super().setUp()

    def info(self):
        s = self.s
        s.open_map_icon(self.hall, "EventHallRoot")
        for _ in range(self.down):
            s.press("down", settle=0.35)
        self.assertEqual(s.focus(s.ui()), self.item)
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.look(1.0)

    def field(self):
        """The cars of the race that started last, the player's first: as many as the log's line has room for."""
        starts = [m[1] for l in self.s.game_log() if (m := re.search(r"race: starts: \d+ cars: (.+)", l))]
        print(type(self).__name__, starts[-1], *self.s.logged("championship: goes on"), sep="\n  ", flush=True)
        return starts[-1].split()

    def kept(self, card):
        """What is kept beside the card of the drivers past the sixth."""
        file = card / "rygar.ini"
        text = file.read_text() if file.is_file() else ""
        section = re.search(r"^\[grid\]\r?\n((?:[^\[].*\n?)*)", text, re.M)
        return dict(l.split("=", 1) for l in section[1].split()) if section else {}

    def drivers(self, card):
        """Those drivers: (car, paint), and their points."""
        rows = [v.split(",") for k, v in sorted(self.kept(card).items()) if k.startswith("driver")]
        return [tuple(r[:2]) for r in rows], [int(r[2]) for r in rows]

    def leave(self, name):
        """Exit from the page before or after a round, to the map; the card then."""
        s = self.s
        s.move_focus_to("Exit")
        s.press("cross", settle=1.5)
        s.wait_page("ConfirmDialog", focus="Yes")
        s.press("cross", settle=1.5)
        s.wait_page("TopRoot", timeout=40)
        s.look(3.0)
        return s.save_card(s.artifacts / name)

    def points(self, *columns):
        """Read the score columns by place, including the rows reached with the shoulder buttons."""
        scores = {}
        for button, end in (("l1", 1), ("r1", CARS)):
            for _ in range(CARS):
                ui = self.s.ui()
                rows = self.s.rows(ui)
                for i, (place, _, _) in enumerate(rows, 1):
                    scores[place] = tuple(int(self.s.words(column, f"Grid{i}", ui)[0]) for column in columns)
                if any(place == end for place, _, _ in rows):
                    break
                self.s.press(button, settle=0.3)
        self.assertEqual(sorted(scores), list(range(1, CARS + 1)))
        return [scores[i] for i in sorted(scores)]

    def check_points(self, rounds):
        scores = self.points("Point", "Total")
        with self.subTest(rounds=rounds):
            self.assertEqual([race for race, _ in scores], AWARDS)
            # Subtract this race to recover the previous round's scores, even if the order changed.
            self.assertCountEqual([total - race for race, total in scores], AWARDS if rounds == 2 else [0] * CARS)

    def first_day(self):
        self.info()
        self.enter()
        self.assertEqual(self.race()["car_count"], CARS)
        first = self.field()
        self.s.screenshot("after")
        self.check_points(1)
        return first, self.leave("card")

    def another_day(self, card, name="2"):
        """The game started anew with that card, and the series gone on with; its page before the next round."""
        self.s.close(gone_wrong(self))
        self.s = s = Career.start(type(self).__name__ + name, self.later or self.variant, ini=self.later_ini or self.ini, card=card, env=self.env)
        s.boot_to_map()
        self.go_in()

    def go_in(self):
        s = self.s
        s.open_map_icon(self.hall, "ConfirmDialog")  # (GT4 asks to go on with the series under way)
        s.press("cross", settle=1.0)
        s.wait_page("ChampionshipRoot", focus="Start", timeout=60)
        s.look(1.0)
        s.screenshot("again")

    def same(self, first, again):
        self.assertGreater(len(again), 6 if self.later_cars > 6 else 5)
        self.assertEqual(again, first[:self.later_cars])

    def go_on(self, first, card):
        self.another_day(card)
        if self.later_cars == CARS:
            with self.subTest(page="ChampionshipRoot"):
                self.assertCountEqual([p for p, in self.points("Point")], AWARDS)
        self.assertEqual(self.race()["car_count"], self.later_cars)
        if self.later_cars == CARS:
            self.check_points(2)
        self.same(first, self.field())
        return self.leave("card2")


class TestNoMods(Left):
    """GT4 as it was; the points go on from where they were, and a third day has the field too."""

    def test_it(self):
        first, card = self.first_day()
        cars, before = self.drivers(card)
        card = self.go_on(first, card)
        again, after = self.drivers(card)
        print("  points past the sixth:", before, after, flush=True)
        self.assertEqual(len(cars), CARS - 6)
        self.assertEqual(again, cars)
        self.assertTrue(all(b >= a for a, b in zip(before, after)), (before, after))
        self.another_day(card, "3")
        self.assertEqual(self.race()["car_count"], CARS)
        self.same(first, self.field())


class TestSameDay(Left):
    """Left and gone on with, the game still running."""

    def test_it(self):
        s = self.s
        first, _ = self.first_day()
        s.back_to_map()
        self.go_in()
        self.assertEqual(self.race()["car_count"], CARS)
        self.same(first, self.field())


class TestMods(Left):
    """Z-tune with Spec II's content (its rivals are in the disc's events too) and Rygar Edition."""
    variant, ini = "ztune_specii", (*RYGAR, f"grid_cars = {CARS}")

    def test_it(self):
        first, card = self.first_day()
        self.assertEqual(self.drivers(self.go_on(first, card))[0], self.drivers(card)[0])


class TestModsGone(TestMods):
    """Gran Turismo All Stars, where half of the rivals Spec II's content gives are its own, and the next day no mod is there:
    every place is filled, that of a car that is gone by one of the event's own."""
    hall, down, item = "ExtremeHall", 0, "EventItem"
    later, later_ini = "original", (*PLAIN, f"grid_cars = {CARS}")

    def same(self, first, again):
        """Those whose car is there have it, the others another each."""
        self.assertGreater(len(again), 5)
        self.assertEqual(again[0], first[0])
        self.assertNotIn("?", again)
        self.assertEqual(len(set(again)), len(again))
        gone = int(re.search(r"(\d+) of them in another car", self.s.logged("championship: goes on")[-1])[1])
        self.assertGreater(gone, 0)
        self.assertLessEqual(sum(a != b for a, b in zip(first, again)), gone)

    def test_it(self):
        first, card = self.first_day()
        card2 = self.go_on(first, card)
        self.assertEqual(len(self.drivers(card2)[0]), CARS - 6)


class TestPaintedGridModsGone(TestModsGone):
    """The same at Fuji, which paints a box for all twelve: they stand in them with the mods, and without them the next day."""
    env = patches("[event:ex_gtallstar]\nlaps = 1\ncourse = fisco\n")
    ini, later_ini = (*TestMods.ini, "start_type = standing"), (*TestModsGone.later_ini, "start_type = standing")

    def race(self):
        st = super().race()
        off = off_the_boxes(st["cars"])
        print("  off the boxes:", off, flush=True)
        self.assertLess(max(abs(side) for side, _ in off), 0.6, off)
        return st


class TestSixGone(TestModsGone):
    """GT4's own six, whose rivals are on the memory card."""
    ini, later_ini, later_cars = (*RYGAR, "grid_cars = 6"), PLAIN, 6

    def test_it(self):
        self.info()
        self.enter()
        self.assertEqual(self.race()["car_count"], 6)
        first, card = self.field(), self.leave("card")
        self.assertEqual(self.kept(card), {})
        self.go_on(first, card)


class TestInstalledMod(Left):
    """A championship of an installed mod, first in its hall; and when the mod has been removed since, the series is given up
    and the hall opens as ever."""
    hall, down, item = "BeginnerHall", 0, None
    MOD = {"mod.ini": "name = Grid Cup\nformat = 2\n[feature:cup]\nname = A cup\nevents = events\n",
           "events/gridcup.ini": "[event]\ntitle = Grid Cup\nleague = beginner\nchampionship = yes\n[field]\nopponents = civic_r_97, civic_sir2_95, "
                                 "_206cc_20_01, megane_20_ide_00, _106_s16_03\n[race1]\ncourse = tsukuba\nlaps = 1\n[race2]\ncourse = tsukuba\nlaps = 1\n[race3]\ncourse = tsukuba\nlaps = 1\n"}

    def setUp(self):
        self.mods = Path(tempfile.mkdtemp(prefix="gt4_rygar_grid."))
        self.addCleanup(shutil.rmtree, self.mods, True)
        for path, text in self.MOD.items():
            file = self.mods / "Grid Cup" / path
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text)
        self.env = {**SHORT, "GT4_MODS_DIR": gt4_auto.to_wine_path(self.mods)}
        super().setUp()

    def info(self):
        s = self.s
        s.open_map_icon(self.hall, "EventHallRoot")
        for _ in range(30):
            if any(t["words"].startswith("Grid Cup:") for t in s.ui()["words"]):
                break
            s.press("down", settle=0.35)
        else:
            self.fail("the mod's championship is not in the hall")
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.look(1.0)

    def test_it(self):
        first, card = self.first_day()
        self.go_on(first, card)
        card = self.s.artifacts / "card2"
        self.assertEqual(len(self.drivers(card)[0]), CARS - 6)
        self.s.close(gone_wrong(self))
        shutil.rmtree(self.mods / "Grid Cup")
        self.s = s = Career.start(type(self).__name__ + "3", self.variant, ini=self.ini, card=card, env=self.env)
        s.boot_to_map()
        s.open_map_icon(self.hall, "EventHallRoot")
        self.assertTrue(s.logged("given up"))


class TestSmallerGrid(Left):
    """The option turned down since: as many as a race holds now."""
    later_cars = 8
    later_ini = (*PLAIN, "grid_cars = 8")

    def test_it(self):
        first, card = self.first_day()
        self.go_on(first, card)


class TestFromBefore(Left):
    """A save without the rest of the field (made before it was kept, or its file is lost): six, as ever."""
    later_cars = 6

    def test_it(self):
        first, card = self.first_day()
        (card / "rygar.ini").unlink(missing_ok=True)
        self.go_on(first[:6], card)


if __name__ == "__main__":
    unittest.main(verbosity=2)
