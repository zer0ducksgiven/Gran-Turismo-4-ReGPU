#!/usr/bin/env python3
"""The page before a championship's round with the laps of the qualifying session on it: no name reaches its time. (A name such
as "Mitsubishi Lancer Evolution VI Rally Car `99" ran into it.) And without a session there are no times.

  python3 tests/rygar/test_grid_page_e2e.py -v [Class…]      (side_by_side.sh runs the classes two at once)

Needs a build and the disc; Spec II's image for one.
"""
import shutil
import struct
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_championship_grid_e2e as grids  # noqa: E402
from career import rich  # noqa: E402

INK = 170  # brighter than anything behind the rows' dark glass, darker than their words
LONGEST = "trueno_gt_apex_shigeno_00, r34_skyline_gtr_sc_mp3_00, lancer_evo6_tommi_gsr_00, _190e_evo2_dtm_92, fairlady_z_aero_02"


class Page(grids.Left):
    hall, down, item, cars = "ExtremeHall", 0, "EventItem", 6  # Gran Turismo All Stars

    def begin(self):
        self.info()
        self.enter()

    def times(self, ui):
        """The boxes of the lap times on the page, by row."""
        rows = {w["addr"]: w["text"] for w in ui["widgets"] if w.get("visible") and str(w.get("text")).startswith("Grid")}
        return {rows[w["parent"]]: w for w in ui["widgets"] if w.get("text") == "Time" and w["parent"] in rows}

    def widths(self, ui):
        """How wide each name is written, 1 being GT4's own."""
        face = lambda t, at: struct.unpack("<f", self.s.c.read_mem(t["addr"] + at, 4))[0]
        return [round(face(t, 0xCC) / face(t, 0xD4), 3) for t in ui["words"] if t["name"] == "CarName"]

    def look(self, label):
        """The page as it is, with a picture."""
        ui = self.s.wait_for(lambda ui: len(self.s.grid(ui)) == 6 and ui, "the page's six rows", 10)
        path = self.s.screenshot(label)
        print(type(self).__name__, label, *zip(self.s.grid(ui), self.widths(ui)), sep="\n  ", flush=True)
        return path, ui

    def as_gt4(self, label):
        """No times, and every name as wide as GT4 writes it."""
        _, ui = self.look(label)
        self.assertEqual({t for _, t in self.s.grid(ui)}, {""})
        self.assertEqual(set(self.widths(ui)), {1.0})
        return [car for car, _ in self.s.grid(ui)]

    def timed(self, label):
        """Every time is there, and nothing is written where its box begins (the time is in the middle of it).
        The names' widths."""
        rows_at = lambda path: Image.open(path).convert("L").point(lambda v: 255 * (v >= INK)).crop((0, 135, 640, 320)).tobytes()
        path, ui = self.look(label)
        for _ in range(20):  # (the rows slide in from the right, longer than a moment on a slow PC)
            before = rows_at(path)
            self.s.look(0.5)
            path = self.s.screenshot(label)
            if rows_at(path) == before:
                break
        picture, boxes, rows = Image.open(path).convert("L"), self.times(ui), self.s.grid(ui)
        sx, sy = picture.width / 640, picture.height / 480
        for i, (car, time) in enumerate(rows, 1):
            with self.subTest(page=label, car=car):
                self.assertNotEqual(time, "")
                box = boxes[f"Grid{i}"]
                strip = picture.crop([round(v) for v in ((box["x"] - 2) * sx, box["y"] * sy, (box["x"] + 2) * sx, (box["y"] + box["h"]) * sy)])
                self.assertLess(strip.getextrema()[1], INK, "the name reaches the time")
        return self.widths(ui)

    def qualified(self):
        """Into the championship and through its first session; the names before it."""
        s = self.s
        self.begin()
        self.assertIn("Qualifying", s.tip())
        before = self.as_gt4("before")
        self.session()
        s.wait_page("ChampionshipRoot", focus="Start", timeout=40)
        s.look(1.0)
        return before

    def off(self, cars=None):
        """That championship gone on with, Rygar Edition no longer there: the column itself is gone, and the race is run."""
        self.assertNotIn("Qualifying", self.s.tip())
        self.assertEqual(self.times(self.s.ui()), {})
        names = self.as_gt4("off")
        if cars:
            self.assertCountEqual(names, cars)
        self.assertEqual(self.race()["car_count"], self.cars)


class TestTimes(Page):
    """A season of Z-tune's Championship Builder with the longest names, six cars as GT4 has them; then the same save with
    Rygar Edition switched off: the page is GT4's again."""
    hall, variant, env = "Championship", "ztune", {}
    ini, later_ini = ("rygar = true", "rygar_weather_odds = 0"), grids.PLAIN

    def card(self):
        folder = Path(tempfile.mkdtemp(prefix="gt4_rygar_season."))
        self.addCleanup(shutil.rmtree, folder, True)
        shutil.copytree(rich(), folder, dirs_exist_ok=True)
        (folder / "champ").mkdir(exist_ok=True)
        (folder / "champ.ini").write_text("slot=1\n")
        (folder / "champ/season1.ini").write_text(
            "rounds=2\nround1=tsukuba\nround2=tsukuba\nlaps=1\nlevel=3\ntheme=0\nseason_rounds=2\nseason_courses=tsukuba,tsukuba\n"
            "season_laps=1\nseason_level=3\nseason_rivals=gt4sample_evo6_wrc_99,gt4sample_lancer_wrc_03,gt4sample_d_trueno_gt_apex_shigeno_00,"
            "gt4sample__190e_evo2_dtm_92,gt4sample_fairlady_z_aero_02\n")
        return folder

    def begin(self):
        s = self.s
        s.open_map_icon(self.hall, "ChampSeasons")
        s.wait_page("ChampSeasons", focus="Slot1")
        s.press("cross", settle=1.5)
        if s.page(s.ui()) == "ChampSeasons" and s.focus(s.ui()) == "Slot1":
            s.press("cross")
        s.wait_page("ChampMenu", focus="Continue")
        s.press("cross")
        s.wait_page("ChampionshipRoot", focus="Start", timeout=60)
        s.look(1.0)

    def test_it(self):
        before = self.qualified()
        self.assertLess(min(self.timed("times")), 1.0)  # (or no name was long enough to test anything)
        self.assertCountEqual([car for car, _ in self.s.grid()], before)
        self.assertEqual(self.race()["car_count"], 6)
        s = self.s
        s.move_focus_to("Exit")
        s.press("cross", settle=1.5)
        s.wait_page("ConfirmDialog", focus="Yes")
        s.press("cross", settle=1.5)
        s.wait_page("ChampMenu", focus="Continue", timeout=60)
        s.back_to_map()
        s.look(3.0)
        self.another_day(s.save_card(s.artifacts / "card"))
        self.off(before)


class TestTimesMods(Page):
    """Gran Turismo All Stars with Spec II's content and twelve cars, whose rows scroll; then with no mod at all."""
    variant, later, cars = "ztune_specii", "original", 12
    ini, later_ini = ("rygar = true", "rygar_weather_odds = 0", "grid_cars = 12"), (*grids.PLAIN, "grid_cars = 12")

    def test_it(self):
        s, widths = self.s, []
        self.qualified()
        for button in ("l1", "r1"):
            for _ in range(self.cars - 6):
                s.press(button, settle=0.3)
            widths += self.timed(button)
        self.assertLess(min(widths), 1.0)
        self.assertEqual(self.race()["car_count"], self.cars)
        self.another_day(self.leave("card"))
        self.off()


class TestNoSession(Page, grids.TestInstalledMod):
    """An installed mod's championship has no session, so no times either (twelve cars had 0'00.000 each, over the names)."""
    hall, down, item = "BeginnerHall", 0, None
    variant, ini, cars = "original", ("rygar = true", "rygar_weather_odds = 0", "grid_cars = 12"), 12
    MOD = {k: "\n".join(f"opponents = {LONGEST}" if l.startswith("opponents") else l for l in v.split("\n")) for k, v in grids.TestInstalledMod.MOD.items()}

    def test_it(self):
        self.info()
        self.enter()
        self.assertNotIn("Qualifying", self.s.tip())
        self.assertEqual(len(self.times(self.s.ui())), 6)
        self.as_gt4("mod")


class TestNoSessionSix(TestNoSession):
    ini, cars = ("rygar = true", "rygar_weather_odds = 0"), 6


if __name__ == "__main__":
    unittest.main(verbosity=2)
