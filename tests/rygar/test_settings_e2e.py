#!/usr/bin/env python3
"""Rygar Edition's pages on the game's own Options screen, and its one-time tips.

  python3 tests/rygar/test_settings_e2e.py -v [Class…]      (tests/rygar/side_by_side.sh runs the classes two at once)
"""
import re
import shutil
import sys
import tempfile
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gone_wrong, gt4_auto, gtmode  # noqa: E402
from common import Track, run  # noqa: E402
from test_career_e2e import Game  # noqa: E402
from gtmode import CONFIRM_BUTTONS  # noqa: E402

SAMPLE_MOD = gtmode.ROOT / "docs" / "sample-mod" / "Longer Sundays"


class Options(Game):
    def options(self):
        """From GT Mode's map out to the title, and to its Options."""
        s = self.s
        for _ in range(5):  # (the map takes no button while it comes in)
            s.press("triangle", settle=0.8)
            if s.focus(s.ui()) in CONFIRM_BUTTONS:
                break
        s.press("cross", settle=0.5)
        s.wait_for(lambda ui: s.focus(ui) == "GTmode", "the title", 30)
        for _ in range(5):
            if s.focus(s.ui()) == "Option":
                break
            s.press("down", settle=0.35)
        s.press("cross", settle=0.5)
        s.wait_page("OptionRoot", focus="Item")

    def leave(self):
        """Out of the Options, back to GT Mode's map."""
        s = self.s
        s.press("triangle", settle=0.6)
        s.press("cross", settle=0.5)
        s.wait_for(lambda ui: s.focus(ui) == "Option", "the title", 30)
        s.press("up", settle=0.3)
        s.press("up", settle=0.3)
        s.boot_to_map()

    def tile(self, name, page):
        """Opens the tile of that name: the cursor goes over them all, reading the line at the bottom."""
        s = self.s
        ui = s.ui()
        at = next(w for w in ui["words"] if w["words"].strip() == name)
        item = next(w["text"] for w in ui["widgets"] if w["addr"] == at["parent"])
        s.move_focus_to(item)
        s.press("cross", settle=0.8)
        s.wait_page(page)

    def choose(self, row, steps):
        """The row's pull-down opened, `steps` down in it (up: negative), chosen; the cursor back on the first row."""
        s = self.s
        for _ in range(row):
            s.press("down", settle=0.15)
        s.press("cross", settle=0.4)
        for _ in range(abs(steps)):
            s.press("down" if steps > 0 else "up", settle=0.15)
        s.press("cross", settle=0.4)
        for _ in range(row):
            s.press("up", settle=0.15)

    def ok(self):
        for _ in range(20):  # down over the rows, however many
            self.s.press("down", settle=0.15)
            ui = self.s.ui()
            if self.s.focus(ui) in ("Cancel", "OK"):
                break
        if self.s.focus(ui) != "OK":
            self.s.press("right", settle=0.2)
        self.assertEqual(self.s.focus(self.s.ui()), "OK")
        self.s.press("cross", settle=0.8)
        self.s.wait_page("OptionRoot")

    def file(self):
        text = next(Path(self.s.inst.work_dir).rglob("gt4.ini")).read_text(encoding="utf-8")
        return dict(re.findall(r"^[ \t]*(\w+)[ \t]*=[ \t]*(.*?)[ \t\r]*$", text, re.M))


def ok(self, rows=None, to=Options.ok):  # (however many rows a test counts, it goes to the button)
    to(self)


Options.ok = ok


class TestSettings(Options):
    """Rules changed on the pages hold from the next race, the dealer from the next start; Cancel changes nothing."""

    def test_the_pages(self):
        s = self.s
        self.options()
        self.tile("Rygar Edition", "RegpuRygar")
        s.screenshot("switches")
        ok = next(w for w in s.ui()["widgets"] if w.get("text") == "OK")
        self.assertLessEqual(ok["y"] + ok["h"], 438, "the buttons are above the help line")
        self.choose(6, 1)  # Penalties: Off
        s.press("triangle", settle=0.8)  # left without OK
        s.wait_page("OptionRoot")
        self.assertNotIn("rygar_off", self.file())
        self.tile("Rygar Edition", "RegpuRygar")
        self.choose(2, 1)  # 3D track lamps: Off
        self.choose(3, -1)  # Real clutch and gearbox, which is off as shipped: On
        self.choose(6, 1)
        self.choose(10, 1)  # Used car dealer: Off
        self.ok()
        self.assertEqual(self.file()["rygar_off"], "lamps_3d, penalties, dealer")
        self.assertEqual(self.file()["rygar_on"], "gearbox")
        self.assertEqual(self.file()["rygar"], "true")
        self.tile("Rygar options", "RegpuRygarMore")
        self.choose(1, 2)  # Disqualification: 6 g -> 8 g
        self.choose(6, -1)  # Real gearboxes, wear: On -> Off
        self.choose(7, 1)  # Restart button: L3 -> R3
        self.choose(10, 1)  # Arcade, weather: Random -> Clear (the eleventh row: ten were kept)
        s.screenshot("options")
        self.ok()
        now = self.file()
        self.assertEqual((now["rygar_dq_g"], now["rygar_restart_button"]), ("8", "r3"))
        self.assertEqual(now["rygar_gearbox_wear"], "off")
        self.assertEqual(now.get("rygar_arcade_sky"), "clear")
        self.assertNotIn("rygar_payout", now, "a row left alone is not written")
        self.tile("Rygar options", "RegpuRygarMore")  # they show what was chosen
        self.assertLessEqual({"8 g", "Clear"}, {t["words"].strip() for t in s.ui()["words"]})
        s.press("triangle", settle=0.8)
        s.wait_page("OptionRoot")
        self.leave()
        s.open_map_icon("UsedCarUSA", "UsedCarRoot")
        self.assertTrue(s.words("CountryLabel"), "the dealer stays as it was until the next start")  # (then: test_dealer_e2e.py TestDealerOff)
        s.back_to_map()
        self.sunday_cup()
        self.assertIn("penalties 0 s, disqualification 8.0 g", s.logged("rygar: am_sunday_0001:")[-1])


class TestAsInstalled(Options):
    """A gt4.ini from before Rygar Edition, without its line: it is off, GT4 is as it was, and its page is there to turn it on."""
    ini = ("-rygar",)

    def test_the_page(self):
        s = self.s
        self.assertNotIn("rygar", self.file())
        self.assertFalse([w for w in s.ui()["widgets"] if w.get("text") == "RygarCircuit"], "no place on the map")
        self.options()
        names = {t["words"].strip() for t in s.ui()["words"]}
        self.assertIn("Rygar Edition", names)
        self.assertNotIn("Rygar options", names)
        self.leave()
        self.sunday_cup()
        self.assertFalse(s.logged("rygar: am_sunday_0001:"))
        self.assertNotIn("rygar", self.file())


class TestSwitchedOff(Options):
    """Off: its own page is there to turn it on, the numbers' is not."""
    ini = ()

    def test_the_page(self):
        s = self.s
        self.options()
        names = {t["words"].strip() for t in s.ui()["words"]}
        self.assertIn("Rygar Edition", names)
        self.assertNotIn("Rygar options", names)
        self.tile("Rygar Edition", "RegpuRygar")
        self.choose(0, -1)
        self.ok()
        self.assertEqual(self.file()["rygar"], "true")
        self.assertNotIn("rygar_off", self.file())


class TestTheLastRow(Options):
    """A page of more than ten rows is on the screen from its title to its buttons, and keeps its last one too."""

    def test_it_is_kept(self):
        s = self.s
        self.options()
        self.tile("Rygar Edition", "RegpuRygar")
        s.screenshot("switches")
        ui = s.ui()
        rows = sorted((w for w in ui["widgets"] if w.get("visible") and re.fullmatch(r"R\d+", w.get("text", ""))), key=lambda w: w["y"])
        self.assertGreater(len(rows), 10)
        self.assertGreaterEqual(rows[0]["y"], 24, "the title over the first row is cut off")
        self.choose(len(rows) - 1, 1)
        self.ok()
        self.assertEqual(self.file()["rygar_off"], "snow_tyres")


class TestTips(Game):
    """Each tip comes once, on a page; the penalty's and the night's after the race."""
    env = {"GT4_RYGAR_TIPS": "1", "GT4_RYGAR_TIME": "5"}

    def kept_text(self):
        path = self.s.inst.work_dir / "memcard" / "rygar.ini"
        return path.read_text(encoding="utf-8") if path.is_file() else ""

    def tip_now(self, words, picture):
        s = self.s
        ui = s.wait_page("ConfirmDialog", timeout=15)
        self.assertIn(words, " ".join(t["words"].replace("\n", " ") for t in ui["words"]))
        s.look(0.5)
        s.screenshot(picture)
        s.press("cross", settle=0.8)

    def open(self, icon, page, tip=None):
        s = self.s
        s.move_focus_to(icon)
        s.press("cross", settle=1.0)
        if tip:
            self.tip_now(tip, "tip_" + icon)
        s.look(0.8)
        self.assertEqual(self.s.logged("rygar: tip")[self.seen:], [] if not tip else self.s.logged("rygar: tip")[-1:])
        self.seen = len(s.logged("rygar: tip"))
        s.back_to_map()

    def test_once_each(self):
        s = self.s
        self.seen = 0
        self.open("RygarCircuit", "RygarCircuitRoot", "Win a cup in every sector")
        self.open("RygarCircuit", "RygarCircuitRoot")
        self.open("UsedCarUSA", "UsedCarRoot", "All used cars are on this one page")
        self.open("UsedCarEU", "UsedCarRoot")
        s.open_map_icon("BeginnerHall", "EventHallRoot")
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.press("cross", settle=1.0)
        self.tip_now("Your best lap sets your place", "tip_qualifying")
        s.wait_page("EventCourseRoot", focus="CourseItem")
        s.press("cross", settle=1.0)
        s.wait_page("EventCourseRoot", focus="ModeItem")
        s.press("cross", settle=2.0)
        s.wait_page("RaceEventRoot", focus="Start", timeout=60)
        self.session(0)  # the session given up: last on the grid
        s.wait_page("RaceEventRoot", focus="Start", timeout=40)
        s.look(1.5)
        s.press("cross", settle=1.0)
        s.c.wait_for_race(timeout=60, min_cars=2)
        self.assertEqual(len(s.logged("rygar: tip")), 3)


class TestTipsAfter(TestTips):
    """After a race at night with a penalty: the hall says one, and the other the next time."""
    test_once_each = None
    autodrive = False

    def out(self):
        """From the menu after a race back to its hall."""
        s = self.s
        s.wait_for(lambda ui: s.focus(ui) and s.widget(ui, "Exit"), "the menu after the race", 40)
        s.look(1.0)
        self.assertEqual(len(s.logged("rygar: tip")), 1, "nothing yet")
        s.move_focus_to("Exit")
        s.press("cross", settle=1.0)
        s.wait_for(lambda ui: s.page(ui) in ("EventCourseRoot", "EventHallRoot", "ConfirmDialog"), "out of the event", 40)
        s.look(1.0)
        s.screenshot("out")
        if s.page(s.ui()) == "EventCourseRoot":
            s.press("triangle", settle=0.8)

    def test_back_in_the_hall(self):
        s = self.s
        s.open_map_icon("BeginnerHall", "EventHallRoot")
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.press("cross", settle=1.0)
        self.tip_now("Your best lap sets your place", "tip_qualifying")
        s.wait_page("EventCourseRoot", focus="CourseItem")
        s.press("cross", settle=1.0)
        s.wait_page("EventCourseRoot", focus="ModeItem")
        s.press("cross", settle=2.0)
        s.wait_page("RaceEventRoot", focus="Start", timeout=60)
        self.session(0)
        s.wait_page("RaceEventRoot", focus="Start", timeout=40)
        s.look(1.5)
        s.press("cross", settle=1.0)
        s.c.wait_for_race(timeout=60, min_cars=2)
        old = s.c.get_race_state()["cars"][0]["current_lap_ms"]  # (the session's, until the race is there)
        s.wait_for(lambda ui: 500 < s.c.get_race_state()["cars"][0]["current_lap_ms"] != old, "the race under way", 30)
        s.c.pause()
        track = Track(s.c)
        track.put(600, 10, 12)
        run(s.c, 60, lambda q: q["rygar"]["reason"])
        s.c.resume()
        self.assertTrue(s.logged("rygar: penalty"), s.rygar())
        s.c.set_speed(s.speed)
        s.look(1.0)
        s.leave_session()
        s.press("down", settle=0.4)  # (a race asks: Are you sure? Continue, Exit)
        s.press("cross", settle=1.0)
        self.out()
        self.tip_now("You had a time penalty", "tip_penalty")
        s.look(1.0)
        self.assertIn("penalty=", self.kept_text())
        s.back_to_map()
        s.move_focus_to("BeginnerHall")
        s.press("cross", settle=1.0)
        self.tip_now("with the lights on", "tip_night")
        s.look(1.0)
        self.assertIn("night=", self.kept_text())
        s.back_to_map()
        s.open_map_icon("BeginnerHall", "EventHallRoot")
        s.look(1.0)
        self.assertEqual(s.page(s.ui()), "EventHallRoot")
        self.assertEqual(len(s.logged("rygar: tip")), 3)


class TestTipsSaved(TestTips):
    """Confirming a tip modal saves the game right away, so dismissed tips do not reappear in the next session, and the
    saved card still loads cleanly once Rygar Edition is turned off."""
    test_once_each = None

    def test_persists_across_sessions(self):
        s = self.s
        money = s.credits()

        s.move_focus_to("RygarCircuit")
        s.press("cross", settle=1.0)
        self.tip_now("Win a cup in every sector", "tip_saved_circuit")
        s.look(1.0)
        self.assertEqual(s.focus(s.ui()), "Card0")
        self.assertIn("circuit=", self.kept_text(), "circuit tip should be saved on OK")
        s.back_to_map()

        s.move_focus_to("UsedCarUSA")
        s.press("cross", settle=1.0)
        self.tip_now("All used cars are on this one page", "tip_saved_dealer")
        s.look(1.0)
        self.assertEqual(s.focus(s.ui()), "Card0")
        self.assertIn("dealer=", self.kept_text(), "dealer tip should be saved on OK")
        s.back_to_map()

        s.open_map_icon("BeginnerHall", "EventHallRoot")
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.press("cross", settle=1.0)
        self.tip_now("Your best lap sets your place", "tip_saved_qualifying")
        s.wait_page("EventCourseRoot", focus="CourseItem")
        s.look(1.0)
        self.assertIn("qualifying=", self.kept_text(), "qualifying tip should be saved on OK")

        # Quit directly from EventCourseRoot without returning to the map or racing.
        card_dir = Path(tempfile.mkdtemp(prefix="gt4_rygar_tips_card."))
        self.addCleanup(shutil.rmtree, card_dir, True)
        s.save_card(card_dir)
        s.close(False)

        # Next session on the same card: none of the dismissed tips reappear.
        self.s = s = Career.start(type(self).__name__ + "_again", self.variant, ini=self.ini, card=card_dir, env=self.env)
        s.boot_to_map()
        self.assertEqual(s.credits(), money)
        s.open_map_icon("RygarCircuit", "RygarCircuitRoot")
        s.look(0.8)
        self.assertEqual(s.page(s.ui()), "RygarCircuitRoot")
        s.back_to_map()
        s.open_map_icon("UsedCarUSA", "UsedCarRoot")
        s.look(0.8)
        self.assertEqual(s.page(s.ui()), "UsedCarRoot")
        s.back_to_map()
        s.open_map_icon("BeginnerHall", "EventHallRoot")
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.press("cross", settle=1.0)
        s.wait_page("EventCourseRoot", focus="CourseItem")
        self.assertEqual(s.logged("rygar: tip"), [])
        s.close(False)

        # Mods gone: the same card boots cleanly to GT Mode with Rygar Edition, Z-tune and any installed mods off.
        self.s = s = Career.start(type(self).__name__ + "_nomods", "original", ini=("rygar = false",), card=card_dir,
                                  env={"GT4_RYGAR_TIPS": "1"})
        s.boot_to_map()
        self.assertEqual(s.credits(), money)
        self.assertFalse([w for w in s.ui()["widgets"] if w.get("text") == "RygarCircuit"], "RygarCircuit icon must be gone")
        s.open_map_icon("UsedCarUSA", "UsedCarRoot")
        s.look(0.8)
        self.assertEqual(s.page(s.ui()), "UsedCarRoot")
        self.assertFalse(s.words("CountryLabel"), "unified dealer must be gone")
        self.assertEqual(s.logged("rygar: tip"), [])


class TestTipsNoMods(TestTips):
    """GT4 as it was (vspec off, rygar off, no mods): no Rygar modals, no rygar.ini written."""
    variant, ini = "original", ("rygar = false",)
    test_once_each = None

    def test_no_mods(self):
        s = self.s
        self.assertFalse([w for w in s.ui()["widgets"] if w.get("text") == "RygarCircuit"])
        s.open_map_icon("UsedCarUSA", "UsedCarRoot")
        s.look(0.8)
        self.assertEqual(s.page(s.ui()), "UsedCarRoot")
        self.assertFalse(s.words("CountryLabel"))
        s.back_to_map()
        s.open_map_icon("BeginnerHall", "EventHallRoot")
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.press("cross", settle=1.0)
        s.wait_page("EventCourseRoot", focus="CourseItem")
        self.assertEqual(self.kept_text(), "")
        self.assertEqual(s.logged("rygar: tip"), [])


@unittest.skipUnless(gtmode.specii_image(), "no Spec II image: set GT4_SPECII_IMAGE")
class TestTipsSavedSpecII(TestTipsSaved):
    """Same persistence check with the Spec II image enabled alongside Z-tune and Rygar Edition."""
    variant = "ztune_specii"

    def setUp(self):
        self.env = {**TestTipsSaved.env, "GT4_SPECII_IMAGE": gtmode.specii_image()}
        super().setUp()


class TestTipsSavedWithMod(TestTipsSaved):
    """Same persistence check with an installed mod (Longer Sundays) alongside Z-tune and Rygar Edition."""

    def setUp(self):
        self.mods_dir = Path(tempfile.mkdtemp(prefix="gt4_rygar_tips_mod."))
        self.addCleanup(shutil.rmtree, self.mods_dir, True)
        shutil.copytree(SAMPLE_MOD, self.mods_dir / "Longer Sundays")
        self.env = {**TestTipsSaved.env, "GT4_MODS_DIR": gt4_auto.to_wine_path(self.mods_dir)}
        super().setUp()


if __name__ == "__main__":
    unittest.main()
