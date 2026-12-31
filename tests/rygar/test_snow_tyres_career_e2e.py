#!/usr/bin/env python3
"""Rygar Edition's snow tyres in GT Mode, through the game's menus: bought for a car that GT4 sells none for, into a race on them, off
and on again in its pits, and what becomes of them on a game without the feature.

  tools/dev test TestSnowTyresInGTMode      python3 tests/rygar/test_snow_tyres_career_e2e.py -v [Class…]
"""
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gtmode, patches, rich  # noqa: E402
from common import ROOT, Track  # noqa: E402
from test_career_e2e import Game, TestReplay  # noqa: E402
from test_snow_tyres_e2e import SNOW, Pits  # noqa: E402
import gt4_auto  # noqa: E402

CAR = "BMW 120i `04"  # GT4 has neither dirt nor snow tyres for it, and Z-tune adds none
N3, S2 = 2, 4
NAME = {N3: "Road (N3)", S2: "Medium (S2)"}


SNOWFALL = {"GT4_RYGAR_SEED": "5", "GT4_RYGAR_TIME": "3", "GT4_RYGAR_SKY": "5"}  # noon, and the road white from the start


class Shop(Pits, Game):
    asks = True  # the shop asks whether to put new parts on; with every mod it does it at once
    own = S2  # what the car came with
    card = staticmethod(rich)
    env = {**patches("[event:am_sunday]\nlaps = 9\ncourse = grandvalley\n"), **SNOWFALL}

    def label(self, what):
        return any(t["words"].strip() == what for t in self.s.ui()["words"])

    def maker(self):
        s = self.s
        s.open_map_icon("DealerGerman", "NationRoot")
        s.move_focus_to("bmw")
        s.press("cross", settle=2.0)
        s.wait_page("DealerRoot", focus="New")

    def buy_car(self):
        """The maker's first new car, and into it."""
        s = self.s
        self.maker()
        s.press("cross", settle=2.0)
        s.wait_page("BuyCarRoot", focus="CarItem")
        self.assertIn(CAR, s.words("Name"))
        s.press("cross", settle=1.5)
        s.wait_page("BuyCarRoot", focus="ColItem")
        s.press("cross", settle=1.5)
        s.wait_page("BuyCarRoot", focus="Buy")
        s.press("cross", settle=1.5)
        s.wait_page("BuyCarDialog", focus="Cancel")
        s.press("right", settle=0.6)
        s.press("cross", settle=2.0)
        s.wait_page("GetCarRoot", focus="Yes", timeout=20)
        s.press("cross", settle=2.0)
        s.wait_page("GetCarRoot", focus="OK", timeout=20)
        s.press("cross", settle=2.0)
        s.wait_page("BuyCarRoot", focus="CarItem", timeout=20)
        s.press("triangle", settle=1.5)
        s.wait_page("DealerRoot")

    def tyres(self):
        """From the maker's page to its tuning shop's last tyres; their price, "--" when the car can't have them."""
        s = self.s
        s.move_focus_to("Tuner")
        s.press("cross", settle=2.0)
        s.wait_page("TuningRoot")
        s.move_focus_to("Tire")
        s.press("cross", settle=2.0)
        s.wait_page("TuningApplyRoot")
        for _ in range(16):
            if self.label("Snow Tires"):
                break
            s.press("right", settle=0.4)
        self.assertTrue(self.label("Snow Tires"))
        s.screenshot("snow_tyres")
        return next(t["words"].strip() for t in s.ui()["words"] if t["words"].strip().startswith(("Cr. 2", "--")))

    def buy_tyres(self):
        s = self.s
        self.assertEqual(self.tyres(), "Cr. 22,500")
        s.press("cross", settle=1.5)
        s.wait_page("TuningDialog", focus="Cancel")
        s.press("right", settle=0.6)
        s.screenshot("buy")
        s.press("cross", settle=2.0)
        if self.asks:
            s.wait_page("ConfirmDialog", focus="Yes")  # equip them now?
            s.press("cross", settle=2.0)
            s.wait_page("ConfirmDialog", focus="OK")
            s.press("cross", settle=1.5)
        s.wait_for(lambda ui: s.focus(ui) == "Item11", "the tyres in the shop again")
        s.screenshot("bought")

    def enter(self):
        """The Sunday Cup's first race. What the game says of the car's tyres on the way in, or ""."""
        s = self.s
        s.open_map_icon("BeginnerHall", "EventHallRoot")
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.press("cross", settle=1.5)
        s.wait_page("EventCourseRoot", focus="CourseItem")
        s.press("cross", settle=1.5)
        s.wait_page("EventCourseRoot", focus="ModeItem")
        s.press("cross", settle=2.0)
        ui = s.wait_for(lambda ui: s.page(ui) == "RaceEventRoot" or (s.page(ui) == "ConfirmDialog" and s.focus(ui) == "OK"), "the race's page", 60)
        said = ""
        if s.page(ui) == "ConfirmDialog":
            said = " ".join(s.words("message", ui=ui))
            s.press("cross", settle=2.0)
        s.wait_page("RaceEventRoot", focus="Start", timeout=60)
        s.look(1.0)
        return said

    def race(self):
        """Started, stepped from now on, and the car in the player's hands: the harness leaves it to the B-Spec driver."""
        s = self.s
        s.press("cross", settle=1.0)
        s.c.wait_for_race(timeout=60, min_cars=6)
        self.g = s.c
        s.look(1.0)
        self.g.pause()
        self.g.set_car_ai(car=0, mode="human")
        self.track = Track(self.g)


class TestSnowTyresInGTMode(Shop):
    """GT4 and Rygar Edition alone."""
    variant, ini, gone = "original", ("rygar = true", "rygar_off = qualifying,penalties,disqualification"), ("original", ("rygar = false",))

    def journey(self):
        s = self.s
        self.buy_car()
        self.buy_tyres()
        s.back_to_map(max_presses=8)
        self.card_with = ROOT / "build" / f"rygar_card_{type(self).__name__}"
        shutil.rmtree(self.card_with, ignore_errors=True)
        self.addCleanup(shutil.rmtree, self.card_with, True)
        s.save_card(self.card_with)
        self.assertEqual(self.enter(), "", "the car was not let in as it is")
        self.race()
        self.assertEqual(self.fitted(), (SNOW, SNOW))
        self.assertEqual({self.fitted(i) for i in range(1, 6)}, {(SNOW, SNOW)}, "the others on a white grid")

    def pits(self):
        """Its pits: of what a car can have there are the tyres in the garage, the ones it came with and these."""
        self.g.step(300)  # (the countdown)
        place = self.lane()
        self.assertEqual(self.stop_for(place, "left"), (self.own, self.own))
        self.assertEqual(self.fitted(), (self.own, self.own))
        self.assertEqual(self.stop_for(place, "right"), (SNOW, SNOW))
        self.assertEqual(self.fitted(), (SNOW, SNOW))

    def without(self):
        """The same card on a game without the feature: the car is there, GT4 sells it no such tyres and puts its own on it."""
        self.s.close(False)
        variant, ini = self.gone
        self.s = s = Career.start(type(self).__name__ + "_gone", variant, ini=ini, card=self.card_with, env=patches("[event:am_sunday]\nlaps = 9\ncourse = grandvalley\n"))
        s.boot_to_map()
        self.assertTrue(self.label(CAR), "the car is gone")
        self.maker()
        self.assertEqual(self.tyres(), "--", "the feature is not gone")
        s.back_to_map(max_presses=8)
        self.assertIn(NAME[self.own], self.enter())
        self.race()
        self.assertEqual(self.fitted(), (self.own, self.own))

    def test_from_the_shop_to_the_pits(self):
        self.journey()
        self.pits()
        self.without()


@unittest.skipUnless(gtmode.specii_image(), "needs Spec II's image (GT4_SPECII_IMAGE)")
class TestSnowTyresWithEveryMod(TestSnowTyresInGTMode):
    """With Z-tune, Spec II's cars and an installed mod; then without any of them."""
    variant, asks, own = "ztune", False, N3

    def setUp(self):
        mods = Path(tempfile.mkdtemp(prefix="gt4_snow_mods."))
        self.addCleanup(shutil.rmtree, mods, True)
        shutil.copytree(ROOT / "docs" / "sample-mod", mods / "sample-mod")
        self.env = {**self.env, "GT4_MODS_DIR": gt4_auto.to_wine_path(mods)}
        self.ini = (*self.ini, f"specii_image = {gt4_auto.to_wine_path(gtmode.specii_image())}")
        super().setUp()


class TestSnowTyresInAReplay(Game):
    """The computer's drivers change tyres again in a replay, in the same laps, and every car is where it was: from memory, from the
    memory card, and from there with Rygar Edition gone."""
    variant, ini = "original", ("rygar = true", "rygar_off = qualifying,penalties,disqualification")
    env = {**patches("[event:am_sunday]\nlaps = 6\ncourse = autumnring\n"), "GT4_RYGAR_TYRES": "4", **SNOWFALL}
    UNTIL = 340000  # ms of the race's clock: they have been in

    def changes(self):
        return [re.sub(r"^.*tyres: ", "", line) for line in self.s.logged("tyres: car")]

    def shown(self, driven, stops):
        """What is on the screen now is that race."""
        c = self.s.c
        self.s.wait_for(lambda ui: (st := c.get_race_state()).get("in_race") and st["run_mode"] == 2 and st["race_clock_ms"] < 10000, "the replay's own clock")
        before = len(self.changes()) if self.s is self.first else 0
        c.set_speed(16)
        seen = TestReplay.watch(self, 2, self.UNTIL)
        both = sorted(k for k in set(driven) & set(seen) if k > 0)
        print(f"{len(driven)} moments driven, {len(seen)} shown, {len(both)} the same", flush=True)
        self.assertGreater(len(both), 30)
        away = [(k, i, a, b) for k in both for i, (a, b) in enumerate(zip(driven[k][0], seen[k][0])) if a[0] != b[0] or abs(a[1] - b[1]) > 0.05 or abs(a[2] - b[2]) > 0.05]
        self.assertFalse(away[:3])
        self.assertEqual(self.changes()[before:][:len(stops)], stops)

    def test_the_same_stops(self):
        s = self.first = self.s
        self.sunday_cup()
        s.press("cross", settle=0.2)
        s.c.wait_for_race(timeout=60, min_cars=6)
        s.c.set_speed(16)
        driven = {k: v for k, v in TestReplay.watch(self, 0, self.UNTIL).items() if k <= self.UNTIL}
        stops = self.changes()
        print(*stops, sep="\n", flush=True)
        self.assertGreaterEqual(len([x for x in stops if "changes from 4 to 12" in x]), 3)
        s.wait_for(lambda ui: s.page(ui) == "AfterRoot" or (s.page(ui), s.focus(ui)) == ("PrizeRoot", "OK"), "the race's end", 120)
        s.c.set_speed(s.speed)
        for _ in range(5):
            if s.page(s.ui()) == "AfterRoot":
                break
            s.press("cross", settle=1.0)
        s.wait_page("AfterRoot")
        s.look(1.0)
        stops = [x for x in stops if "changes" in x or "comes in" in x]

        s.move_focus_to("Replay")
        s.press("cross", settle=0.1)
        self.shown(driven, stops)
        s.c.set_speed(s.speed)
        s.press("start", settle=0.6)
        s.wait_page("AfterRoot", timeout=30)
        s.look(1.0)
        s.move_focus_to(next(w["text"] for w in s.ui()["widgets"] if w.get("visible") and "Save" in w.get("text", "")))
        s.press("cross", settle=1.5)
        s.wait_page("SaveReplayRoot", timeout=30)
        for _ in range(4):  # a new file, its name, yes, saved
            s.press("cross", settle=1.5)
        s.press("triangle", settle=1.5)
        s.wait_page("AfterRoot", timeout=30)
        kept = ROOT / "build" / f"rygar_card_{type(self).__name__}"
        shutil.rmtree(kept, ignore_errors=True)
        self.addCleanup(shutil.rmtree, kept, True)
        s.save_card(kept)
        s.close(False)

        for label, ini in ("with", self.ini), ("gone", ("rygar = false",)):
            with self.subTest(label):
                self.s = s = Career.start(f"{type(self).__name__}_{label}", "original", ini=ini, card=kept, env=SNOWFALL | {"GT4_RYGAR_TYRES": "4"})
                try:
                    self.theatre()
                    self.shown(driven, stops)
                    self.assertEqual(self.status()["on"], label == "with")
                finally:
                    s.close(False)

    def theatre(self):
        """The Replay Theater's first replay on the card."""
        s = self.s
        s.boot_to_map()
        s.press("triangle", settle=1.5)
        s.wait_page("ConfirmDialog", focus="Yes")
        s.look(1.0)
        s.press("cross", settle=0.5)
        s.wait_for(lambda ui: s.focus(ui) == "GTmode", "the title", 30)
        s.look(1.0)
        for _ in range(5):
            if s.focus(s.ui()) == "ReplayTheater":
                break
            s.press("down", settle=0.35)
        s.press("cross", settle=2.0)
        s.wait_page("ReplayTheaterRoot", timeout=30)
        s.look(2.0)
        s.press("right", settle=2.0)
        s.press("cross", settle=2.0)
        s.press("right", settle=1.5)
        s.press("cross", settle=0.1)


class TestSnowTyresInArcade(Pits, Game):
    """Arcade's own choice of tyres before a race: snow tyres after the last of the car's group, for a road car and a racing car, and
    on it in the race."""
    variant, ini, env, card = "original", ("rygar = true",), SNOWFALL, staticmethod(rich)
    offered = True

    def choices(self):
        """The popup's tyres, opened from the car's driving options and closed again on the last."""
        s = self.s
        for _ in range(8):  # (the four options have one name: up from OK to the difficulty's slider, and one further)
            if s.focus(s.ui()) == "slider":
                break
            s.press("up", settle=0.4)
        s.press("up", settle=0.4)
        s.press("cross", settle=1.0)
        self.assertTrue(s.focus(s.ui()).startswith("tire_type_"))
        kinds = [w["text"] for w in s.ui()["widgets"] if w.get("visible") and w.get("text", "").startswith("tire_type_")]
        for _ in range(8):
            s.press("down", settle=0.3)
        last = s.focus(s.ui())
        s.screenshot(f"{len(kinds)}_kinds")
        s.press("cross", settle=1.0)
        return sorted(set(kinds), key=lambda k: int(k.split("_")[-1])), last

    def car(self, maker, kind):
        """That maker's first car of this kind (what its page says: NORMAL, RACING), to its driving options."""
        s = self.s
        s.move_focus_to(maker)
        s.press("cross", settle=1.6)
        s.wait_page("CarRoot", focus="SelectBox")
        for _ in range(60):
            if self.says(kind):
                break
            s.press("right", settle=0.3)
        else:
            self.fail(f"no {kind} car")
        s.press("cross", settle=1.6)
        s.wait_page("CarRoot", focus="ColItem")
        s.press("cross", settle=1.6)
        s.wait_page("SettingPopup", focus="OK")

    def says(self, what):
        return any(t["words"].strip() == what for t in self.s.ui()["words"])

    def test_the_choice(self):
        s = self.s
        s.press("triangle", settle=1.5)
        s.wait_page("ConfirmDialog", focus="Yes")
        s.look(1.0)
        s.press("cross", settle=0.5)
        s.wait_for(lambda ui: s.focus(ui) == "GTmode", "the title", 30)
        s.look(1.0)
        s.press("up", settle=0.4)
        s.press("cross", settle=1.5)
        for page in "GameRoot", "CategoryRoot", "CourseRoot", "MakerRoot":  # single race, the first course, by manufacturer
            s.wait_page(page)
            s.press("cross", settle=1.6)
        more = ["tire_type_12"] if self.offered else []
        self.car("toyota", "RACING")
        kinds, last = self.choices()
        self.assertEqual(kinds, [f"tire_type_{i}" for i in range(6, 11)] + more)
        self.assertEqual(last, kinds[-1])
        for page in "CarRoot", "CarRoot", "MakerRoot":
            s.press("triangle", settle=1.2)
        self.car("toyota", "NORMAL")
        kinds, last = self.choices()
        self.assertEqual(kinds, [f"tire_type_{i}" for i in range(6)] + more)
        self.assertEqual(last, kinds[-1])
        for _ in range(3):  # (over the difficulty, which has no way out sideways)
            if s.focus(s.ui()) == "OK":
                break
            s.press("down", settle=0.4)
        s.press("cross", settle=2.0)
        s.wait_page("ArcadeRoot", focus="Start", timeout=30)
        s.press("cross", settle=1.0)
        s.c.wait_for_race(timeout=60, min_cars=2)
        self.g = s.c
        self.assertEqual(self.fitted(), (SNOW, SNOW) if self.offered else (5, 5))


class TestSnowTyresOffInArcade(TestSnowTyresInArcade):
    ini, offered = ("rygar = true", "rygar_off = snow_tyres"), False


class TestSnowTyresOff(Shop):
    """The feature alone switched off: the shop is GT4's."""
    variant, ini = "original", ("rygar = true", "rygar_off = snow_tyres")

    def test_the_shop(self):
        self.buy_car()
        self.assertEqual(self.tyres(), "--")


if __name__ == "__main__":
    unittest.main(verbosity=2)
