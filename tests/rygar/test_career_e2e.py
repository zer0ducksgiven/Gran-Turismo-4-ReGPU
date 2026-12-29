#!/usr/bin/env python3
"""Rygar Edition in GT Mode, through its menus: qualifying, the grid, what a race pays.

  python3 tests/rygar/test_career_e2e.py -v [Class…]      (tests/rygar/side_by_side.sh runs the classes two at once)
"""
import json
import re
import sys
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gone_wrong, licensed, patches, rich  # noqa: E402
from common import Track, run  # noqa: E402
from test_start_e2e import off_the_boxes  # noqa: E402
import gt4_auto  # noqa: E402

PLAYER = "Honda CIVIC 1500 3door 25i `83"  # the car on the test's card
NO_LAP = "--'--.---"


def ms(lap):
    m = re.fullmatch(r"(\d+)'(\d\d)\.(\d{3})", lap)
    return int(m[1]) * 60000 + int(m[2]) * 1000 + int(m[3]) if m else None


class Game(unittest.TestCase):
    variant, ini, card, env, autodrive, hz = "ztune", ("rygar = true",), staticmethod(lambda: True), {}, True, 60

    def setUp(self):
        self.s = Career.start(type(self).__name__, self.variant, ini=self.ini, card=self.card(), env=self.env, autodrive=self.autodrive, hz=self.hz)
        self.addCleanup(lambda: self.s.close(gone_wrong(self)))
        self.s.boot_to_map()

    def sunday_cup(self):
        self.s.enter_sunday_cup()

    def status(self):
        """What the game tells the launcher of the mod's features."""
        return json.loads(next(Path(self.s.inst.work_dir).rglob("mods_status.json")).read_text())["rygar"]

    def session(self, laps=1):
        s = self.s
        page = s.page(s.ui())
        s.press("cross", settle=1.0)
        for _ in range(3):  # (a press can be missed with the clock sped up: the page is still there, no race on its way)
            time.sleep(3)
            ui = s.ui()
            if s.c.status()["in_race"] or s.page(ui) != page or s.focus(ui) is None:
                break
            s.press("cross", settle=1.0)
        if laps:
            s.laps(laps)
        else:
            s.c.wait_for_race(timeout=60, min_cars=2)
            s.look(2.0)  # (no pause menu before it has begun)
        s.leave_session()

    def places(self):
        """The player's place on the page's grid, 1 first."""
        cars = [car for car, _ in self.s.grid()]
        self.assertIn(PLAYER, cars)
        return cars.index(PLAYER) + 1

    def start_last(self):
        s = self.s
        self.assertIn("Qualifying", s.tip())
        s.screenshot("qualifying")
        s.press("right", settle=0.6)
        self.assertEqual(s.focus(s.ui()), "RaceNow")
        self.assertEqual(s.tip(), "Race (start last)")
        s.screenshot("wheel")
        s.press("cross", settle=1.0)
        st = s.c.wait_for_race(timeout=60, min_cars=6)
        self.assertGreater(st["total_laps"], 0)
        self.assertEqual(st["cars"][0]["rank"], len(st["cars"]))
        self.assertFalse(s.logged("qualifying: "))


class TestRaceNow(Game):
    def test_from_last(self):
        self.sunday_cup()
        self.start_last()


class TestSingleEvent(Game):
    """Sunday Cup: the session, the grid by its times, the race, the prize, Retry, B-Spec."""

    def test_the_weekend(self):
        s = self.s
        self.sunday_cup()
        self.assertEqual(self.places(), 6)
        self.assertEqual([t for _, t in s.grid()], [""] * 6)
        self.assertIn("Qualifying", s.tip())
        s.screenshot("before")

        self.session()
        s.wait_page("RaceEventRoot", focus="Start", timeout=40)
        s.look(1.5)
        grid = s.grid()
        laps = [ms(t) for _, t in grid]
        self.assertEqual(len(grid), 6, grid)
        self.assertNotIn(None, laps, grid)
        self.assertEqual(laps, sorted(laps), grid)
        place = self.places()
        self.assertIn(grid[place - 1][1], s.tip())
        self.assertRegex(s.tip(), r"^Race: you start \d\w\w\. ")
        s.press("right", settle=0.5)
        self.assertEqual(s.focus(s.ui()), "Spectator")
        s.press("left", settle=0.5)
        self.assertEqual(s.focus(s.ui()), "Start")
        s.screenshot("qualified")

        # the race: the cars stand as the session put them
        s.press("cross", settle=1.0)
        st = s.c.wait_for_race(timeout=60, min_cars=6)
        self.assertEqual(st["cars"][0]["rank"], place, [c["rank"] for c in st["cars"]])
        self.assertEqual(st["total_laps"], 2)
        car = {}
        s.c.set_speed(16)
        for rival in range(1, 6):
            s.c.set_car_control(car=rival, throttle=0.0, brake=1.0, steer=0.0)
        s.wait_page("PrizeRoot", timeout=150, focus="OK")
        s.c.clear_inputs()
        s.c.set_speed(s.speed)
        s.screenshot("prize")
        s.press("cross", settle=1.5)
        for _ in range(4):  # (a win can bring more pages: a prize car, a message)
            if s.page(s.ui()) == "AfterRoot":
                break
            s.press("cross", settle=1.5)
        s.wait_page("AfterRoot", timeout=30)

        # Retry: a new attempt, with its own session; left without a lap, the player starts last
        s.look(1.0)
        s.move_focus_to("Start")
        s.press("cross", settle=1.0)
        s.wait_page("RaceEventRoot", focus="Start", timeout=40)
        s.look(1.0)
        self.assertIn("Qualifying", s.tip())
        self.assertEqual({t for _, t in s.grid()}, {""})
        self.session(0)
        s.wait_page("RaceEventRoot", focus="Start", timeout=40)
        s.look(1.5)
        self.assertEqual(self.places(), 6)
        self.assertEqual(s.grid()[5][1], NO_LAP)
        self.assertIn("last", s.tip())
        s.screenshot("no_lap")
        self.assertEqual(self.status(), {"on": True, "notApplied": {}})


class TestBigGrid(Game):
    """Sixteen cars: they all run the session, and the list that scrolls through them has their laps."""
    ini = ("rygar = true", "grid = true", "grid_cars = 16")

    def rows(self):
        s, seen = self.s, {}
        for button, end in (("l1", 1), ("r1", 16)):  # (the list opens where the player is)
            for _ in range(20):
                seen.update({row[0]: row[1:] for row in s.rows()})
                if end in seen:
                    break
                s.press(button, settle=0.3)
                self.assertEqual(s.focus(s.ui()), "Start")
        return [seen[k] for k in sorted(seen)]

    def test_all_of_them(self):
        s = self.s
        self.sunday_cup()
        s.look(1.0)
        self.assertEqual([t for _, t in self.rows()], [""] * 16)
        self.session()
        s.wait_page("RaceEventRoot", focus="Start", timeout=60)
        s.look(1.5)
        s.screenshot("qualified")
        rows = self.rows()
        self.assertEqual(len(rows), 16, rows)
        laps = [ms(t) or 10 ** 9 for _, t in rows]
        self.assertEqual(laps, sorted(laps), rows)
        place = [car for car, _ in rows].index(PLAYER) + 1
        s.press("cross", settle=1.0)
        st = s.c.wait_for_race(timeout=60, min_cars=16)
        self.assertEqual(st["cars"][0]["rank"], place, rows)
        s.c.set_speed(16)
        s.wait_for(lambda ui: s.page(ui) == "AfterRoot" or (s.page(ui), s.focus(ui)) == ("PrizeRoot", "OK"), "the race's end", 180)
        s.c.clear_inputs()
        s.c.set_speed(s.speed)
        for _ in range(5):  # (a place that pays, and what comes with it)
            if s.page(s.ui()) == "AfterRoot":
                break
            s.press("cross", settle=1.0)
        s.wait_page("AfterRoot")
        s.look(1.0)
        s.screenshot("after")
        result = self.rows()
        print("session:", rows, "race:", result, sep="\n  ")
        self.assertGreater(ms(result[0][1]), ms(rows[0][1]) * 3 // 2, result)  # (two laps: the race's time, not the session's)


class TestBSpec(Game):
    """B-Spec has no session and starts last, also after the player took a good place."""

    def test_last(self):
        s = self.s
        self.sunday_cup()
        self.session()
        s.wait_page("RaceEventRoot", focus="Start", timeout=40)
        s.look(1.0)
        self.assertLess(self.places(), 6)  # (the game's driver beats some of the field in this car)
        s.move_focus_to("Spectator")
        s.look(0.5)
        self.assertIn("starts last", s.tip())
        s.press("cross", settle=1.0)
        st = s.c.wait_for_race(timeout=60, min_cars=6)
        self.assertEqual(st["cars"][0]["rank"], 6)


class TestQualifyingOff(Game):
    ini = ("rygar = true", "rygar_off = qualifying")

    def test_straight_to_the_race(self):
        s = self.s
        self.sunday_cup()
        self.assertNotIn("Qualifying", s.tip())
        self.assertIsNone(s.widget(s.ui(), "RaceNow"))
        self.assertEqual({t for _, t in s.grid()}, {""})
        s.press("cross", settle=1.0)
        s.c.wait_for_race(timeout=60, min_cars=6)
        self.assertFalse(s.logged("qualifying: "))
        self.assertGreater(s.c.get_race_state()["total_laps"], 0)


class TestTimeGap(Game):
    """At night the mountains stay while the time gap fades: GT4 marks what is scenery behind the course with the colour the
    HUD left, and with the gap's last, of no alpha, they were sky for a step (race func_00342470)."""
    ini = ("rygar = true", "rygar_off = qualifying,penalties", "width = 960", "height = 540", "ultrawide = false")
    env = {**patches("[event:am_sunday]\nlaps = 4\ncourse = 20r60r\n"), "GT4_RYGAR_SEED": "7", "GT4_RYGAR_TIME": "5", "GT4_RYGAR_SKY": "1"}

    def test_mountains_stay(self):
        from PIL import Image
        s, g = self.s, self.s.c
        self.sunday_cup()
        s.press("cross", settle=1.0)
        g.wait_for_race(timeout=60, min_cars=6)
        others = range(1, 6)
        for car in others:
            g.set_car_control(car=car, throttle=0.0, brake=1.0)
        g.set_speed(8.0)
        self.until(lambda c: c[0]["lap"] == 1 and 150 < c[0]["course_v"] < 500)  # (before the line at the start it is the lap's end)
        for car in others:
            g.set_car_control(car=car, active=False)
            g.set_car_ai(car, mode="ai")
        self.until(lambda c: c[0]["lap"] >= 2)
        g.set_speed(2.0)
        self.until(lambda c: max(c[car]["lap"] for car in others) >= 2)  # the gap to it is shown for three seconds
        g.pause()
        Track(g).put(215.0, 0, 5.0)  # the mountains ahead
        g.set_car_control(0, throttle=0.0, brake=1.0)
        path, strips, gap = str(Path(s.inst.work_dir) / "gap.png"), [], []
        g.step(130)  # (the car comes to rest, and the gap is still there)
        for _ in range(80):
            g.step(1)
            g.screenshot(path)
            with Image.open(path) as im:
                w, h = im.size
                grey = im.convert("L")
                strips.append(grey.crop((int(w * .45), int(h * .40), int(w * .80), int(h * .53))).tobytes())
                of = grey.crop((int(w * .38), int(h * .30), int(w * .62), int(h * .36)))
                gap.append(max(of.tobytes()) - min(of.tobytes()))
        self.assertGreater(gap[0], 60, "no gap is shown")
        self.assertLess(gap[-1], 40, "the gap is still shown")
        bright = [sum(b > max(a, c) + 5 for a, b, c in zip(*strips[i - 1:i + 2])) / len(strips[0]) for i in range(1, len(strips) - 1)]
        end = next(i for i, g in enumerate(gap) if g < 40)
        around = bright[max(end - 6, 0):end + 5]
        print("the gap's end at", end, "of the strip brighter for a step:", [round(b, 3) for b in around])
        self.assertLess(max(around), .03)

    def until(self, there, timeout=45.0):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if there(self.s.c.get_race_state()["cars"]):
                return
            time.sleep(0.02)
        self.fail(f"not in {timeout:.0f} s: {[(c['lap'], round(c['course_v'])) for c in self.s.c.get_race_state()['cars']]}")


class TestModuleOff(TestQualifyingOff):
    ini = ("rygar = false",)

    def test_straight_to_the_race(self):
        super().test_straight_to_the_race()
        self.assertFalse(self.s.logged("rygar"), self.s.logged("rygar")[:3])
        self.assertEqual(self.status(), {"on": False, "notApplied": {}})


class TestReplay(Game):
    """The replay of a race is the race: its start in two files, its penalties, every car where it was."""
    ini, env, autodrive = ("rygar = true", "rygar_off = qualifying"), {"GT4_RYGAR_START": "1"}, False

    def watch(self, mode, until=10 ** 9):
        """Every car's place on the course by the race's clock, while the race runs (mode 0) or is shown again (2)."""
        c, seen, end = self.s.c, {}, time.monotonic() + 70
        while time.monotonic() < end:
            st = c.get_race_state()
            if st.get("in_race") and st["run_mode"] == mode:
                clock = st["race_clock_ms"]
                if clock > until:
                    break
                seen[clock] = [(car["lap"], round(car["pos"][0], 2), round(car["pos"][2], 2)) for car in st["cars"]], st["rygar"]["penalties"], st["cars"][0]["fuel_max"]
            elif seen:
                break
            time.sleep(0.01)
        return seen

    def test_the_same_race(self):
        s = self.s
        self.sunday_cup()
        s.press("cross", settle=0.5)
        s.c.wait_for_race(timeout=60, min_cars=6)
        starts = len(s.logged("rolling start in two files"))
        self.assertGreater(starts, 0)
        s.c.set_speed(4)
        s.c.set_input(buttons=["cross"])  # (by the pad: what GT4 records)
        while not s.c.get_race_state()["cars"][0]["lap"]:
            time.sleep(0.05)
        s.c.set_input(buttons=["left", "cross"], replace=True)  # into the wall: a penalty, or the end of the race
        driven = self.watch(0, 60000)
        s.c.clear_inputs()
        self.assertGreater(max(n for _, n, _ in driven.values()), 0)
        if s.c.get_race_state().get("in_race") and not s.c.get_race_state()["rygar"]["out"]:  # (what follows isn't compared)
            s.c.pause()
            Track(s.c).put(300, 0, 55, turn=1.5)
            run(s.c, 240, lambda q: q["rygar"]["out"], step=1)
            s.c.resume()
        s.wait_page("AfterRoot", timeout=30, focus="Start")
        s.look(1.0)
        s.move_focus_to("Replay")
        s.press("cross", settle=0.2)
        shown = self.watch(2, max(driven) - 1000)
        self.assertGreater(len(s.logged("rolling start in two files")), starts)
        both = sorted(k for k in set(driven) & set(shown) if 0 < k < max(driven) - 1000)
        self.assertGreater(len(both), 30)
        away = [(k, i, a, b) for k in both for i, (a, b) in enumerate(zip(driven[k][0], shown[k][0])) if a[0] != b[0] or abs(a[1] - b[1]) > 0.05 or abs(a[2] - b[2]) > 0.05]
        self.assertFalse(away[:3])
        self.assertEqual([driven[k][1] for k in both], [shown[k][1] for k in both])
        self.assertEqual({v[2] for v in (*driven.values(), *shown.values())}, {0})  # (a Beginner race: no fuel, so none in the replay)


class TestReplayOfABigGrid(TestReplay):
    """Twelve cars standing on Fuji's painted grid: each is in its box, and there again in the replay."""
    variant, ini = "original", ("rygar = false", "grid_cars = 12", "start_type = standing")
    env, autodrive = patches("[event:am_sunday]\ncourse = fisco\nlaps = 1\n"), True
    SEEN = 20000  # so much of it by the race's clock

    def test_the_same_race(self):
        s = self.s
        self.sunday_cup()
        s.press("cross", settle=0.2)
        cars = s.c.wait_for_race(timeout=60, min_cars=12)["cars"]
        off = off_the_boxes(cars)
        self.assertLess(max(abs(side) for side, _ in off), 0.6, off)
        s.c.set_speed(4)
        driven = {k: v for k, v in self.watch(0, self.SEEN).items() if k <= self.SEEN}
        s.c.set_speed(16)
        s.wait_for(lambda ui: s.page(ui) == "AfterRoot" or (s.page(ui), s.focus(ui)) == ("PrizeRoot", "OK"), "the race's end", 120)
        s.c.set_speed(s.speed)
        for _ in range(5):
            if s.page(s.ui()) == "AfterRoot":
                break
            s.press("cross", settle=1.0)
        s.wait_page("AfterRoot")
        s.look(1.0)
        s.move_focus_to("Replay")
        s.press("cross", settle=0.1)
        s.wait_for(lambda ui: (st := s.c.get_race_state()).get("in_race") and st["run_mode"] == 2 and st["race_clock_ms"] < 10000, "the replay's own clock")
        s.c.set_speed(4)
        shown = self.watch(2, self.SEEN)
        both = sorted(set(driven) & set(shown))
        print(f"{len(driven)} moments driven, {len(shown)} shown, {len(both)} the same", flush=True)
        self.assertGreater(len(both), 30)
        self.assertEqual({len(shown[k][0]) for k in both}, {12})
        away = [(k, i, a, b) for k in both for i, (a, b) in enumerate(zip(driven[k][0], shown[k][0])) if abs(a[1] - b[1]) > 0.05 or abs(a[2] - b[2]) > 0.05]
        self.assertFalse(away[:3])


class TestReplayAfterDemoAndSave(Game):
    """After a licence demo (untagged pre-Vspec replay), a 360 Hz race with Z-tune, Rygar Edition, driving aids off,
    wet weather, rolling start and full damage must replay identically both immediately from memory and after saving
    to the memory card (including when loaded again with mods switched off)."""
    ini = ("rygar = true", "rygar_off = qualifying", "driving_aids = off", "damage_driving = true")
    env = {"GT4_RYGAR_START": "1", "GT4_RYGAR_SEED": "7", "GT4_RYGAR_TIME": "3", "GT4_RYGAR_SKY": "3"}
    hz, autodrive = 360, False
    damage = "acts on driving"

    def watch(self, mode, until=10 ** 9):
        return TestReplay.watch(self, mode, until)

    def assert_matches(self, driven, shown):
        both = sorted(k for k in set(driven) & set(shown) if 0 < k < max(driven) - 1000)
        self.assertGreater(len(both), 30, (len(driven), len(shown)))
        away = [(k, i, a, b) for k in both for i, (a, b) in enumerate(zip(driven[k][0], shown[k][0]))
                if a[0] != b[0] or abs(a[1] - b[1]) > 0.05 or abs(a[2] - b[2]) > 0.05]
        self.assertFalse(away[:3], away[:3])
        apart = [(k, driven[k][1], shown[k][1]) for k in both if driven[k][1] != shown[k][1]]
        self.assertLess(len(apart), 2, apart)  # (one look can fall between the clock's step and the penalty's)

    def test_after_demo_and_saved_replay(self):
        import shutil
        from common import ROOT
        s = self.s
        # 1. Load a licence test demo so gt4port_replay_rate_load sets replay_has_disc_cars = 1.
        s.open_map_icon("License", "LicenseRoot")
        # (a press while a page still comes in is lost: again until it has done something)
        for _ in range(8):
            if s.logged("from before Vspec"):
                break
            s.press("cross", settle=3.0)
        s.wait_for(lambda _ui: s.logged("from before Vspec"), "licence demo replay", 40)
        before_disc = len(s.logged("from before Vspec"))
        self.assertGreater(before_disc, 0)
        s.back_to_map(max_presses=10)

        # 2. Drive a 360 Hz race with Z-tune, Rygar rolling start, wet weather, driving aids off and full damage.
        self.sunday_cup()
        for _ in range(6):
            s.press("cross", settle=0.5)
            try:
                s.c.wait_for_race(timeout=10, min_cars=6)
                break
            except gt4_auto.GT4AutoError:
                print("no race yet:", s.page(s.ui()), s.focus(s.ui()), flush=True)
        s.c.wait_for_race(timeout=10, min_cars=6)
        self.assertTrue(s.logged("rolling start in two files"))
        self.assertTrue(s.logged("damage: " + self.damage))
        s.c.set_speed(4)
        s.c.set_input(buttons=["cross"])
        while not s.c.get_race_state()["cars"][0]["lap"]:
            time.sleep(0.05)
        s.c.set_input(buttons=["left", "cross"], replace=True)
        driven = self.watch(0, 25000)
        s.c.clear_inputs()
        self.assertGreater(len(driven), 40)
        if s.c.get_race_state().get("in_race") and not s.c.get_race_state()["rygar"]["out"]:
            s.c.pause()
            for d, speed in ((300, 55), (300, 70), (500, 70), (700, 80)):  # (a crash in the two seconds after another car shoved this one is let off)
                Track(s.c).put(d, 0, speed, turn=1.5)
                if run(s.c, 240, lambda q: q["rygar"]["out"], step=1)["rygar"]["out"]:
                    break
                print("not out yet, at", s.c.get_race_state()["rygar"]["peak_cg"] / 100, "g", flush=True)
            s.c.resume()
        s.wait_page("AfterRoot", timeout=30, focus="Start")
        s.look(1.0)

        # 3. Immediate post-race replay from memory: must NOT revert to disc car numbers and must match every car.
        s.move_focus_to("Replay")
        s.press("cross", settle=0.2)
        shown = self.watch(2, max(driven) - 1000)
        self.assertEqual(len(s.logged("from before Vspec")), before_disc, "post-race replay reverted to disc car numbers")
        self.assert_matches(driven, shown)

        # 4. Return to AfterRoot and save the replay to the memory card (writes both GT4PCDM and GT4PCRY).
        s.press("start", settle=0.6)
        s.wait_page("AfterRoot", timeout=30)
        s.look(1.0)
        ui = s.ui()
        save_btn = next((w["text"] for w in ui["widgets"] if w.get("visible") and "Save" in w.get("text", "")), None)
        self.assertIsNotNone(save_btn, [w.get("text") for w in ui["widgets"] if w.get("visible")])
        s.move_focus_to(save_btn)
        s.press("cross", settle=1.5)
        s.wait_page("SaveReplayRoot", timeout=30)
        for _ in range(4):  # new file, confirm name, yes, save complete
            s.press("cross", settle=1.5)
        s.press("triangle", settle=1.5)
        s.wait_page("AfterRoot", timeout=30)
        kept = ROOT / "build" / f"rygar_card_{type(self).__name__}"
        shutil.rmtree(kept, ignore_errors=True)
        s.save_card(kept)
        self.addCleanup(lambda: shutil.rmtree(kept, ignore_errors=True))
        s.close(False)

        # 5. Reload the saved replay in Replay Theater: first with mods on, then with mods gone.
        for label, variant, ini in (
            ("mods", "ztune", ("rygar = true", "damage_driving = true")),
            ("mods_gone", "original", ("rygar = false", "vspec = false", "damage_driving = false")),
        ):
            self.s = s = Career.start(f"{type(self).__name__}_{label}", variant, ini=ini, card=kept, autodrive=False)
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
            s.press("cross", settle=0.3)
            reloaded = self.watch(2, max(driven) - 1000)
            as_raced = self.damage if label == "mods" or self.damage == "acts on driving" else "off"  # (what is only seen goes with the mods)
            self.assertTrue(s.logged(f"damage: {as_raced} (a replay, as its race)"), (label, s.logged("damage:")))
            self.assertTrue(s.logged("rolling start in two files"), (label, s.logged("rygar")))
            self.assertTrue(s.logged("physics: replay at 360 Hz"), (label, s.logged("physics:")))
            if label == "mods":
                self.assertFalse(s.logged("from before Vspec"), "saved replay missing GT4PCVC tag")
                self.assert_matches(driven, reloaded)
            else:
                self.assertFalse(s.logged("rygar_active=1"), "mods_gone must have Rygar Edition off")
                self.assertGreater(len(reloaded), 30)
            s.close(False)


class TestReplayOfTheClubmanCup(TestReplayAfterDemoAndSave):
    """The same of the Clubman Cup's second race, whose course makes it roll and no rule of the cup's: in two files all the same, from
    memory, from the card, and from the card with the mods gone."""
    env = {k: v for k, v in TestReplayAfterDemoAndSave.env.items() if k != "GT4_RYGAR_START"}
    card = staticmethod(rich)

    def sunday_cup(self):
        s = self.s
        s.open_map_icon("ProfessionalHall", "EventHallRoot")
        s.press("cross", settle=1.5)
        s.wait_page("EventInfoDialog", focus="OK")
        s.press("cross", settle=1.5)
        s.wait_page("EventCourseRoot", focus="CourseItem")
        s.press("right", settle=1.0)
        s.press("cross", settle=1.5)
        s.wait_page("EventCourseRoot", focus="ModeItem")
        s.press("cross", settle=2.0)
        s.wait_page("RaceEventRoot", focus="Start", timeout=60)
        s.look(1.0)


class TestReplayNoMods(Game):
    """GT4 as it was (no mods): live B-Spec race and its replay match every car."""
    variant, ini, env, autodrive = "original", ("rygar = false", "vspec = false"), patches("[event:am_sunday]\nlaps = 1\n"), False

    def watch(self, mode, until=10 ** 9):
        return TestReplay.watch(self, mode, until)

    def test_no_mods_replay(self):
        s = self.s
        self.sunday_cup()
        s.move_focus_to("Spectator")
        s.press("cross", settle=0.5)
        s.c.wait_for_race(timeout=60, min_cars=6)
        self.assertFalse(s.logged("rolling start in two files"))
        s.c.set_speed(8)
        driven = self.watch(1, 25000)
        s.c.set_speed(16)
        s.wait_for(lambda ui: s.page(ui) in ("PrizeRoot", "AfterRoot"), "race finish", 120)
        for _ in range(5):
            if s.page(s.ui()) == "AfterRoot":
                break
            s.press("cross", settle=1.5)
        s.wait_page("AfterRoot", timeout=30)
        s.look(1.0)
        s.move_focus_to("Replay")
        s.press("cross", settle=0.2)
        s.c.set_speed(8)
        shown = self.watch(3, max(driven) - 1000)
        both = sorted(k for k in set(driven) & set(shown) if 0 < k < max(driven) - 1000)
        self.assertGreater(len(both), 30)
        away = [(k, i, a, b) for k in both for i, (a, b) in enumerate(zip(driven[k][0], shown[k][0]))
                if a[0] != b[0] or abs(a[1] - b[1]) > 0.05 or abs(a[2] - b[2]) > 0.05]
        self.assertFalse(away[:3], away[:3])


class TestDisqualified(Game):
    """An impact too hard ends the race: last, without a time or a prize."""
    ini, autodrive = ("rygar = true", "rygar_off = qualifying"), False

    def test_the_result(self):
        s = self.s
        self.sunday_cup()
        s.press("cross", settle=0.5)
        s.c.wait_for_race(timeout=60, min_cars=6)
        s.wait(3)  # (the countdown)
        s.c.pause()
        s.c.set_car_control(car=0, throttle=1.0)
        Track(s.c).put(300, 0, 55, turn=1.5)
        st = run(s.c, 240, lambda q: q["rygar"]["out"], step=1)
        self.assertEqual(st["rygar"]["out"], 1)
        s.screenshot("out")
        s.c.clear_inputs()
        s.c.resume()
        s.c.set_speed(s.speed)
        s.wait_page("AfterRoot", timeout=30, focus="Start")  # (no page for a prize)
        s.look(1.0)
        s.screenshot("result")
        grid = s.grid()
        self.assertEqual(len(grid), 6)
        self.assertEqual((grid[5][0], grid[5][1].replace("\x7f", "-")), (PLAYER, NO_LAP))  # (7F: the dash of GT4's time font)
        self.assertFalse(s.logged("payout"))


class Compact(Game):
    """Up to the first page of the World Compact Car Race, by a player with every licence."""
    card = staticmethod(rich)

    def info(self):
        s = self.s
        s.open_map_icon("ProfessionalHall", "EventHallRoot")
        for _ in range(6):
            s.press("down", settle=0.35)
        self.assertEqual(s.focus(s.ui()), "EventItem5")
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.look(1.0)

    def enter(self):
        s = self.s
        s.press("cross", settle=1.5)
        s.wait_page("EventCourseRoot", focus="CourseItem")
        # The course can have focus before the opening transition accepts a press.
        s.press("cross", settle=1.5)
        if s.focus(s.ui()) == "CourseItem":
            s.press("cross", settle=1.0)
        s.wait_page("EventCourseRoot", focus="ModeItem")
        s.press("cross", settle=1.0)
        s.wait_page("ChampionshipRoot", focus="Start", timeout=60)
        s.look(1.0)

    def race(self):
        s = self.s
        s.press("cross", settle=1.0)
        st = s.c.wait_for_race(timeout=60, min_cars=6)
        s.c.set_speed(16)
        try:
            s.wait_for(lambda ui: s.page(ui) == "AfterRoot" or (s.page(ui), s.focus(ui)) == ("PrizeRoot", "OK"), "the race's end", 180)
        except AssertionError:
            print("the race goes on:", s.c.get_race_state(), flush=True)
            raise
        s.c.clear_inputs()
        s.c.set_speed(s.speed)
        for _ in range(5):  # (a place that pays, and what comes with it)
            if s.page(s.ui()) == "AfterRoot":
                break
            s.press("cross", settle=1.0)
        s.wait_page("AfterRoot")
        s.look(1.0)
        return st


class TestChampionshipRaceNow(Compact):
    def test_from_last(self):
        self.info()
        self.enter()
        self.start_last()


class TestChampionship(Compact):
    """World Compact Car Race, by a player with every licence: what it pays, and a session before every round."""
    def test_rounds(self):
        s = self.s
        self.info()
        said = [t["words"] for t in s.ui()["words"]]
        for prize in ("11,300", "7,500", "3,800"):
            self.assertIn(prize, said)
        self.assertTrue(any("45,000" in w for w in said), said)
        self.enter()
        for round_ in (1, 2):
            self.assertIn("Qualifying", s.tip())
            if round_ == 2:
                break
            icons = {n: s.widget(s.ui(), n)["x"] for n in ("Start", "RaceNow", "Spectator", "Setting", "Abandon", "Option", "Exit")}
            self.assertEqual({b - a for a, b in zip(sorted(icons.values()), sorted(icons.values())[1:])}, {76.0}, icons)  # (GT4's Free Qualify isn't among them)
            self.session()
            s.wait_page("ChampionshipRoot", focus="Start", timeout=40)
            s.look(1.0)
            grid, place = s.grid(), self.places()
            laps = [ms(t) for _, t in grid]
            self.assertNotIn(None, laps, grid)
            self.assertEqual(laps, sorted(laps), grid)
            s.screenshot(f"round{round_}")
            self.assertEqual(self.race()["cars"][0]["rank"], place)
            s.screenshot("after")
            s.move_focus_to("Next")
            s.press("cross", settle=1.5)
            s.wait_page("ChampionshipRoot", focus="Start", timeout=60)
            s.look(1.0)
            self.assertEqual({t for _, t in s.grid()}, {""})


class TestSeasonRules(Compact):
    """A championship left after a round and taken up another day keeps the rules it began with; a new one has today's."""
    ini = ("rygar = true", "rygar_off = qualifying", "rygar_penalty_s = 3", "rygar_weather_odds = 0")

    def test_kept(self):
        s = self.s
        self.info()
        self.enter()
        self.assertEqual(self.race()["rygar"]["penalty_s"], 3)
        s.screenshot("after")
        s.move_focus_to("Exit")
        s.press("cross", settle=1.5)
        s.wait_page("ConfirmDialog", focus="Yes")
        s.screenshot("leaving")
        s.press("cross", settle=1.5)
        s.wait_page("TopRoot", timeout=40)
        s.look(3.0)
        card = s.save_card(s.artifacts / "card")
        kept = (card / "rygar.ini").read_text()
        self.assertIn("penalty_s=3", kept)
        self.assertIn("weather_tenths=0", kept)

        s.close()
        self.s = s = Career.start("TestSeasonRules2", self.variant, ini=("rygar = true", "rygar_penalty_s = 9", "rygar_weather_odds = 2"), card=card)
        s.boot_to_map()
        s.open_map_icon("ProfessionalHall", "ConfirmDialog")  # (GT4 asks to go on with the series under way)
        s.look(0.5)
        s.screenshot("going_on")
        s.press("cross", settle=1.0)
        s.wait_page("ChampionshipRoot", focus="Start", timeout=60)
        s.look(1.0)
        s.screenshot("again")
        self.assertNotIn("Qualifying", s.tip())
        s.press("cross", settle=1.0)
        st = s.c.wait_for_race(timeout=60, min_cars=6)
        self.assertEqual(st["rygar"]["penalty_s"], 3)


class TestSeasonFromBefore(Compact):
    """A championship under way in a save from before Rygar Edition: it goes on with it, a session before the next round."""
    ini = ("rygar = false",)

    def test_goes_on(self):
        s = self.s
        self.info()
        self.enter()
        self.assertNotIn("Qualifying", s.tip())
        self.assertEqual(self.race()["rygar"]["penalty_s"], 0)
        s.move_focus_to("Exit")
        s.press("cross", settle=1.5)
        s.wait_page("ConfirmDialog", focus="Yes")
        s.press("cross", settle=1.5)
        s.wait_page("TopRoot", timeout=40)
        s.look(3.0)
        card = s.save_card(s.artifacts / "card")
        (card / "rygar.ini").unlink(missing_ok=True)
        s.close(False)
        self.s = s = Career.start("TestSeasonFromBefore2", self.variant, card=card)
        s.boot_to_map()
        s.open_map_icon("ProfessionalHall", "ConfirmDialog")
        s.press("cross", settle=1.0)
        s.wait_page("ChampionshipRoot", focus="Start", timeout=60)
        s.look(1.0)
        self.assertIn("Qualifying", s.tip())
        self.session()
        s.wait_page("ChampionshipRoot", focus="Start", timeout=40)
        s.look(1.0)
        place = self.places()
        st = self.race()
        self.assertEqual((st["cars"][0]["rank"], st["rygar"]["penalty_s"]), (place, 5))


class TestPaid(Game):
    """A Sunday Cup race won pays what its page says: 600 by GT4, 900 with the mod."""
    ini, env, pays = ("rygar = true", "rygar_off = qualifying"), patches("[event:am_sunday]\nlaps = 1\n"), 900

    def test_the_prize(self):
        s = self.s
        had = s.credits()
        self.sunday_cup()
        s.run_race(win=True, fast=16.0)
        s.prize_screen()
        self.assertEqual(s.credits() - had, self.pays)


class TestPaidAsGT4(TestPaid):
    ini, pays = ("rygar = true", "rygar_off = qualifying,payouts"), 600


class TestPaidMore(TestPaid):
    ini, pays = ("rygar = true", "rygar_off = qualifying", "rygar_payout = 2.5"), 1500


class TestChampionshipPaid(Compact):
    """The World Compact Car Race won: five times the first prize, and the champion's."""
    ini, env, card = ("rygar = true", "rygar_off = qualifying,weather"), patches("[event:pr_compact]\nlaps = 1\ncourse = tsukuba\n"), staticmethod(licensed)

    def test_it_all(self):
        s, paid = self.s, []
        had = s.credits()
        self.info()
        self.enter()
        for round_ in range(1, 6):
            s.press("cross", settle=1.0)
            s.c.wait_for_race(timeout=60, min_cars=6)
            for car in range(1, 6):
                s.c.set_car_control(car=car, throttle=0.0, brake=1.0, steer=0.0)
            s.c.set_speed(24)
            s.wait_page("PrizeRoot", focus="OK", timeout=80)  # (the race is shown again first)
            s.c.clear_inputs()
            s.c.set_speed(s.speed)
            s.look(0.5)
            paid.append(s.credits() - had)
            print(f"round {round_}: {paid}", flush=True)
            s.press("cross", settle=1.0)
            if round_ == 5:
                break
            s.wait_page("AfterRoot", timeout=60)
            s.look(0.5)
            s.move_focus_to("Next")
            s.press("cross", settle=1.0)
            s.wait_page("ChampionshipRoot", focus="Start", timeout=60)
            s.look(1.0)
        self.assertEqual(paid, [11300 * n for n in range(1, 6)])
        s.look(3.0)
        s.wait_page("PrizeRoot", focus="OK", timeout=60)  # the champion's
        s.look(1.0)
        s.screenshot("champion")
        self.assertEqual(s.credits() - had, 5 * 11300 + 45000)


if __name__ == "__main__":
    unittest.main(verbosity=2)
