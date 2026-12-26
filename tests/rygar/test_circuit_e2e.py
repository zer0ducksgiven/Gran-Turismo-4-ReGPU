#!/usr/bin/env python3
"""Rygar Edition's Circuit Experience through the game's menus: its pages, trials, cups, credits, prize cars and records.

  python3 tests/rygar/test_circuit_e2e.py -v [Class…]      (tests/rygar/side_by_side.sh runs the classes two at once)

TestEvery0…3 drive every trial of every open circuit, about 25 minutes in all.
"""
import math
import re
import shutil
import sys
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gt4_auto, rich, saved  # noqa: E402
from common import ROOT  # noqa: E402
from test_career_e2e import Game, ms  # noqa: E402

DATA = (ROOT / "src/hal/rygar/circuit_data.h").read_text(encoding="utf-8")
NUMBER = r"[-\d.e+]+"


class Circuit:
    def __init__(self, m):
        self.id, self.course, self.name, self.car, self.licence, self.length, self.open = \
            int(m[1]), m[2], m[3], m[4], int(m[5]), float(m[6]), m[7] == "true"
        self.trials = []


class Trial:
    def __init__(self, m):
        self.code, self.circuit, self.full, self.start, self.goal = int(m[1]), CIRCUITS[int(m[2])], m[3] == "true", float(m[4]), float(m[5])
        self.times = [int(v) for v in m[6].split(",")]  # platinum, gold, silver, bronze
        self.n = len(self.circuit.trials)
        self.circuit.trials.append(self)
        kinds = [[int(v) for v in re.search(name + r"\[5\] = \{ (.*?) \}", DATA)[1].split(",")] for name in ("kSectorPrize", "kLapPrize")]
        self.prize = kinds[self.full][self.circuit.licence]


CIRCUITS = [Circuit(m) for m in re.finditer(rf'^    {{ (\d+), "(\w+)", "([^"]*)", "(\w+)", "\w+", (\d), \'\w\', ({NUMBER})f, \d+, \d+, \d+, (true|false) }}', DATA, re.M)]
TRIALS = [Trial(m) for m in re.finditer(rf"^    {{ (\d+), (\d+), (true|false), ({NUMBER})f, ({NUMBER})f, {{[^}}]*}}, {{ ([\d, ]+) }} }}", DATA, re.M)]
NAMED = {c.course: c for c in CIRCUITS}
ASIDE = {"paris_rally": -1.5}  # metres off the middle at the goal: its finish gate stands to one side of the road
ROWS = []  # the hall: three circuits a row, each licence's from a new one
for licence in range(5):
    of = [c for c in CIRCUITS if c.licence == licence]
    ROWS += [of[i:i + 3] for i in range(0, len(of), 3)]


def card(records="", base=rich, name="circuit"):
    """A card with these records of trials: "301=3,FFF0," is a gold cup already paid on trial 301, without its time."""
    new = ROOT / "build" / ("rygar_card_" + name)
    shutil.rmtree(new, ignore_errors=True)
    shutil.copytree(base(), new)
    if records:
        (new / "rygar.ini").write_text("[circuit]\n" + "\n".join(records.split()) + "\n")
    return new


class Pages(Game):
    records = ""
    base = staticmethod(rich)
    speed = 4.0

    def card(self):
        return card(self.records, self.base, type(self).__name__)

    def hall(self):
        self.s.open_map_icon("RygarCircuit", "RygarCircuitRoot")
        self.s.look(0.6)

    def at(self):
        """The circuit the hall's cursor is on."""
        tip = self.s.tip()
        return next((c for c in sorted(CIRCUITS, key=lambda c: -len(c.name)) if tip.startswith(c.name)), None)

    def circuit(self, course, page="RygarTrialRoot"):
        """From the hall onto a circuit's page."""
        want = NAMED[course]
        row = next(i for i, r in enumerate(ROWS) if want in r)
        for _ in range(40):
            now = self.at()
            if now is want:
                break
            here = next(i for i, r in enumerate(ROWS) if now in r)
            self.s.press("down" if here < row else "up" if here > row else "right" if ROWS[row].index(now) < ROWS[row].index(want) else "left", settle=0.2)
        self.assertIs(self.at(), want)
        self.s.press("cross", settle=0.8)
        self.s.wait_page(page)

    def trial(self, n):
        """The cursor onto a circuit's trial."""
        for _ in range(8):
            now = int(self.s.focus(self.s.ui())[-1])
            if now == n:
                return
            self.s.press("right" if now < n else "left", settle=0.2)
        self.fail(f"the cursor does not reach trial {n}")

    def shown(self):
        """The page's trials: [(name, best time, prize)]."""
        ui = self.s.ui()
        return [tuple((self.s.words(k, f"Trial{i}", ui) or [""])[0] for k in ("Label", "Time", "Prize"))
                for i in range(7) if self.s.words("Label", f"Trial{i}", ui)]

    def credits(self):
        return int(re.sub(r"\D", "", self.s.words("label", "Money")[0]))

    def menu(self, settle=1.5):
        """Into the menu before the trial, once it takes keys."""
        self.s.press("cross", settle=0.3)
        self.s.wait_page("LicenseRoot", focus="Start")
        self.s.look(settle)

    def drive(self, t, over=None, ready=False):
        """From the menu before the trial: the run, over its goal after about `over` ms (None: as soon as it may be), and the
        result on the screen. How the car stood at first."""
        s, c = self.s, self.s.c
        if not ready:
            s.press("cross", settle=0.2)
        c.set_speed(1.0)
        c.wait_for_race(timeout=60, min_cars=1)
        length = t.circuit.length
        for _ in range(1200):  # (the race before may still be there)
            me = first = c.get_race_state()["cars"][0]
            if abs((me["course_v"] - (t.start - 120) + length / 2) % length - length / 2) < 45:
                break
            time.sleep(0.02)
        else:
            self.fail(f"{t.code}: the car does not stand before START: {me['course_v']:.0f} m, START at {t.start:.0f}")
        c.set_speed(s.speed)
        goal = min(t.goal, t.circuit.length - 8)
        until = max(2300, (over or 0) - 700)
        for _ in range(600):
            me = (c.step(5, include_state=True).get("state") or c.get_race_state())["cars"][0]
            if me["current_lap_ms"] > 100 and t.start <= me["course_v"] < t.start + 600:
                break
        else:
            self.fail(f"{t.code}: the car never passed START: {me}")  # (GT4's autopilot has it until there)
        self.assertGreater(me["speed"], 10, "its speed past START")
        c.set_car_ai(car=0, mode="ai")
        while me["current_lap_ms"] < until:
            if me["course_v"] > goal - 150 or (over or 0) > 9000:
                c.teleport_car(car=0, distance=goal - 90, speed=20)
            me = (c.step(5, include_state=True).get("state") or c.get_race_state())["cars"][0]
        c.teleport_car(car=0, distance=goal - 25, speed=35, lateral_offset=ASIDE.get(t.circuit.course, 0.0))
        c.set_car_ai(car=0, mode="human")
        c.set_car_control(car=0, throttle=0.8)
        c.resume()
        s.look(1.5)
        c.set_car_control(car=0, active=False)  # (it would hold in the next run too)
        return first

    def leave(self):
        """From the result back to the menu before the trial, past what it earned: the page of the new cup and its credits, then the
        car of a first platinum lap. self.passed: those pages in order, each with all it said."""
        s, self.passed = self.s, []
        s.look(3.0)  # (the result takes no keys while it comes in; a lost one would be RETRY)
        counting = False
        s.press("down", settle=0.5)
        s.press("cross", settle=0.5)
        for _ in range(150):
            ui = s.ui()
            page, focus = s.page(ui), s.focus(ui)
            if page == "LicenseRoot" and focus and focus != "OK":  # (OK: the page of the credits, which is only just opening)
                break
            if counting != (page == "RygarPrizeRoot" and focus != "OK"):  # a button held while the credits go over: some are many
                counting = not counting
                s.c.set_input(buttons=["square"], replace=True) if counting else s.c.clear_inputs()
            if page in ("RygarPrizeRoot", "PresentRoot"):
                if not self.passed or self.passed[-1][0] != page:
                    self.passed.append((page, set()))
                self.passed[-1][1].update(t["words"].strip() for t in ui["words"])
                if page == "PresentRoot" or focus == "OK":
                    s.c.screenshot(str(ROOT / f"build/rygar/earned_{page}{len(self.s.logged('rygar: circuit: usl0e'))}.png"))
                    s.press("cross", settle=1.2 if page == "PresentRoot" else 0.3)  # (one too many would start the trial again)
            s.look(0.2)
        else:
            self.fail(f"not back in the trial's menu: {page} {focus} {self.passed}")
        s.look(1.0)
        result = self.result()
        self.assertEqual([name for name, _ in self.passed], ["RygarPrizeRoot"] * bool(result and (result[1] or result[2])) + ["PresentRoot"] * bool(result and result[2]))

    def back(self):
        """From that menu to the circuit's page."""
        for _ in range(4):  # (the menu takes no keys while it comes in)
            self.s.press("triangle", settle=3.0)
            if self.s.page(self.s.ui()) != "LicenseRoot":
                break
        self.s.wait_page("RygarTrialRoot", timeout=40)

    def result(self):
        """What the last run brought, as the game logs it: (cup 0-3, credits, platinum)."""
        m = re.search(r"cup (\d), best \d, (\d+) credits(, platinum)?", self.s.logged("rygar: circuit: usl0e")[-1])
        return m and (int(m[1]), int(m[2]), bool(m[3]))

    def onto(self, what, button="left"):
        """The cursor to where the bottom line says `what`."""
        for _ in range(8):
            if what in self.tell():
                return
            self.s.press(button, settle=0.3)
        self.fail(f"no {what!r}: {self.tell()}")

    def tell(self):
        """What the menu before a trial says at the bottom."""
        return " ".join(t["words"].strip() for t in self.s.ui()["words"])


class Every(Pages):
    """Every trial of a quarter of the open circuits: its menu, its start, its goal, its cup and what the page says then."""
    records = " ".join(f"{t.code}={3 if t.full else 0},{'FF90' if t.full else 'FFF0'}," for t in TRIALS if t.full and t.circuit.open)

    def test_trials(self):
        self.hall()
        wrong = []
        for c in [c for c in CIRCUITS if c.open][int(type(self).__name__[-1])::4]:
            self.circuit(c.course)
            self.assertEqual([name for name, _, _ in self.shown()], [f"Sector {i + 1}" for i in range(len(c.trials) - 1)] + ["Full lap"])
            for t in c.trials:
                try:
                    self.once(t)
                except AssertionError as e:
                    wrong.append(f"{c.name} {t.code}: {e}")
                    self.s.c.screenshot(str(ROOT / "build/rygar" / f"every_{t.code}.png"))
                    raise AssertionError("\n".join(wrong))  # (the menus are no longer where the next trial expects them)
            self.s.press("triangle", settle=0.8)
            self.s.wait_page("RygarCircuitRoot")
        for line in self.s.logged("rygar: circuit"):
            self.assertNotRegex(line, "no gates|no trial on it|damaged")

    def once(self, t):
        self.trial(t.n)
        self.menu()
        self.drive(t)
        self.leave()
        self.back()
        self.s.look(0.4)
        time_ = self.shown()[t.n][1]
        self.assertTrue(ms(time_) and 1500 < ms(time_) < 8000, f"its time is {time_}")
        self.assertEqual(int(self.s.focus(self.s.ui())[-1]), t.n, "the cursor is back on it")


class TestEvery0(Every):
    pass


class TestEvery1(Every):
    pass


class TestEvery2(Every):
    pass


class TestEvery3(Every):
    pass


class TestLoop(Pages):
    """From nothing to the platinum lap on Beginner Course, and all of it still there after the game starts again."""
    base = staticmethod(saved)

    def test_the_way_up(self):
        first, second, lap = NAMED["20r60r"].trials
        gold, silver, bronze = (first.times[i] for i in (1, 2, 3))
        self.hall()
        self.assertEqual(self.s.words("Count"), ["Cups 0 of 97"])
        self.circuit("20r60r")
        self.assertEqual([p for _, _, p in self.shown()], ["Cr.875", "Cr.875", "Cr.3,500"])
        money = self.credits()
        self.trial(2)  # the full lap waits for a cup in each sector
        self.assertIn("Win a cup in every sector", self.s.tip())
        self.s.press("cross", settle=0.8)
        self.assertIn("Win a cup in every sector", [t["words"].strip()[:25] for t in self.s.ui()["words"]][-2])
        self.s.press("cross", settle=0.8)
        self.trial(0)
        self.menu()
        paid = 0
        for time_, cup, now in ((bronze - 400, 1, 125), (silver - 350, 2, 250), (gold - 1500, 3, 500), (gold - 2500, 3, 0)):
            self.drive(first, time_)
            self.leave()
            paid += now
            self.assertEqual(self.result(), (cup, now, False))
            # the cursor waits on Next after a new cup, else on Start
            self.assertIn("Go on to: Sector 2." if now else "Start the trial.", self.tell())
            self.onto("Start the trial.")
        self.back()
        self.assertEqual(self.credits(), money + paid)
        self.assertEqual([p for _, _, p in self.shown()], ["", "Cr.875", "Cr.3,500"])
        self.trial(1)
        self.menu()
        self.drive(second)
        self.leave()
        self.assertEqual(self.result(), (3, 875, False))
        self.assertIn("Go on to: Full lap.", self.tell())
        self.s.press("cross", settle=2.0)  # open now
        self.s.wait_for(lambda ui: "Full lap" in " ".join(t["words"] for t in ui["words"] if "Go on" not in t["words"]), "the full lap's menu", 40)
        self.onto("Start the trial.")
        self.drive(lap, sum(lap.times[:2]) // 2 - 270)
        self.leave()
        self.assertEqual(self.result(), (3, 3500, False))
        self.onto("Start the trial.")
        self.drive(lap, 9000)
        self.leave()
        self.assertEqual(self.result(), (3, 0, True))
        self.assertIn("Beginner Course\nFull lap: platinum cup", self.passed[0][1])
        self.assertIn("For your platinum lap of Beginner Course.", " ".join(self.passed[-1][1]))
        best = self.s.words("besttime")
        self.assertTrue(best and 9000 <= ms(best[0]) < 12000, f"the menu's best after the car: {best}")
        self.back()
        self.s.look(0.5)
        self.assertEqual(self.credits(), money + 875 + 875 + 3500)
        shown = self.shown()
        self.assertEqual([p for _, _, p in shown], ["", "", ""])
        self.s.press("triangle", settle=0.8)
        self.s.wait_page("RygarCircuitRoot")
        self.assertEqual((self.s.words("Count"), self.s.words("Done")[0]), (["Cups 3 of 97"], "Laps 1 of 4"))
        self.s.back_to_map()
        self.s.look(3.0)  # GT4 saves by itself
        kept = ROOT / "build" / "rygar_card_loop"
        self.s.save_card(kept)
        cars = len(re.findall("401=|402=|403=", (kept / "rygar.ini").read_text()))
        self.assertEqual(cars, 3)
        self.s.close(False)
        self.s = Career.start("TestLoop_again", self.variant, ini=self.ini, card=kept)
        self.s.boot_to_map()
        self.hall()
        self.assertEqual(self.s.words("Count"), ["Cups 3 of 97"])
        self.circuit("20r60r")  # (no second car: the page opens, not the ceremony)
        self.assertEqual(self.shown(), shown)
        self.assertEqual(self.credits(), money + 5250)


PLACES = {"Info": (155, 56, 330, 44), "Money": (125, 335, 390, 25), "OK": (244, 368, 140, 32)}  # on GT4's page for a race's prize


class PrizePage:
    """How a page pays: TestRacePays has it from GT4's own after a race, TestTrialPays from the one after a trial."""

    def pays(self):
        """From the page's first picture to its OK in real time, a button held twice on the way: the credits it paid. All that it
        is measured by is in here, the same for both pages."""
        s, c = self.s, self.s.c
        rows, held, begun = [], [], time.monotonic()  # (when, the credits left as they stand there, the player's)
        until, down = begun + 40, None
        while time.monotonic() < until:
            ui = s.ui()
            now = time.monotonic() - begun
            left, mine = (s.words("Prize", None, ui) or [""])[0], (s.words("label", "Money", ui) or [""])[0]
            if not mine:
                continue
            if not rows or rows[-1][1:] != (left, mine):
                rows.append((now, left, mine))
            if s.focus(ui) == "OK" and len(rows) > 5:  # (it has it for a moment as the page opens too)
                break
            gone = self.number(mine) - self.number(rows[0][2])
            if down is None and (not held and gone >= 60 or held and now > held[0][1] + 0.6):
                c.set_input(buttons=["square" if held else "circle"], replace=True)  # (any button)
                down = now
            elif down is not None and not held and now > down + 0.25:
                c.clear_inputs()
                held.append((down, now))
                down = None
            time.sleep(0.004)
        else:
            self.fail(f"no OK: {rows[-3:]}")
        c.clear_inputs()
        s.look(0.3)
        c.screenshot(str(ROOT / f"build/rygar/{type(self).__name__}.png"))
        said = " ".join(f"{t:.2f}:{left}" for t, left, _ in rows)

        # the letters one by one, a while after each of them; two seconds and a half before the count
        letters = [r for r in rows if r[2] == rows[0][2] and r[1]]
        whole = letters[-1][1]
        amount = self.number(whole)
        self.assertEqual(whole, f"C.{amount:,}")
        self.assertGreater(len(letters), 2, said)  # (after a race the game may still be fast at the first ones)
        self.assertEqual([r[1] for r in letters], [whole[:i + 1] for i in range(len(whole))][-len(letters):], said)
        for (a, *_), (b, *_) in zip(letters, letters[1:]):
            self.assertTrue(0.06 < b - a < 0.62, said)
        count = [(t, self.number(left), self.number(mine)) for t, left, mine in rows[rows.index(letters[-1]):] if left]
        self.assertTrue(2.3 < count[1][0] - count[0][0] < 2.8, said)
        # each step takes from one what it gives to the other; tens, twenty a second
        steps = [(b[0], a[1] - b[1]) for a, b in zip(count, count[1:]) if a[1] != b[1]]
        for t, left, mine in count:
            self.assertEqual(left + mine, count[0][1] + count[0][2], said)
        slow = [(t, n) for t, n in steps if t < held[0][0]]
        self.assertEqual({n for _, n in slow}, {10}, said)
        self.assertTrue(0.04 < (slow[-1][0] - slow[0][0]) / (len(slow) - 1) < 0.062, said)
        # the button down: the most there is room for of 10, 100, 1000; up again: tens
        fast = max(n for t, n in steps if held[0][0] < t < held[0][1] + 0.1)
        self.assertEqual(fast, 10 ** (len(str(amount - 100)) - 1), said)
        self.assertEqual({n for t, n in steps if held[0][1] + 0.15 < t < held[0][1] + 0.5}, {10}, said)
        # OK a second after the last of them
        self.assertTrue(0.9 < now - count[-1][0] < 1.4, said)
        self.assertLess(now, 11, said)
        ui = s.ui()
        self.assertEqual({w["text"]: tuple(round(w[k]) for k in "xywh") for w in ui["widgets"] if w.get("text") in PLACES and w["visible"]}, PLACES)
        return amount

    @staticmethod
    def number(words):
        return int(re.sub(r"\D", "", words) or 0)


class TestRacePays(PrizePage, Game):
    """GT4's own page, after a race that was won."""
    variant, ini = "original", ()

    def test_the_prize(self):
        s = self.s
        self.sunday_cup()
        s.run_race(win=True, timeout=90)
        s.c.set_speed(1.0)
        self.assertGreater(self.pays(), 500)


class TestTrialPays(PrizePage, Pages):
    """The page after a trial pays the same way, and the player keeps the credits."""
    base = staticmethod(saved)
    records = "401=3,F991, 402=3,F991,"

    def test_the_cup(self):
        s, lap = self.s, NAMED["20r60r"].trials[2]
        self.hall()
        self.circuit("20r60r")
        self.trial(lap.n)
        had = self.credits()
        self.menu()
        self.drive(lap, sum(lap.times[:2]) // 2 - 270)
        s.look(3.0)
        s.press("down", settle=0.5)
        s.press("cross", settle=0)
        s.c.set_speed(1.0)
        s.wait_for(lambda ui: s.page(ui) == "RygarPrizeRoot", "the page of the credits")
        self.assertEqual(self.pays(), 3500)
        self.assertIn("Beginner Course\nFull lap: gold cup", s.words("label", "Info"))
        s.c.set_speed(s.speed)
        s.press("cross", settle=2.0)
        s.wait_for(lambda ui: s.page(ui) == "LicenseRoot" and s.focus(ui), "the trial's menu again")
        self.back()
        s.look(0.5)
        self.assertEqual(self.credits(), had + 3500)
        s.back_to_map()
        s.look(3.0)  # GT4 saves by itself
        kept = ROOT / "build" / f"rygar_card_paid_{type(self).__name__}"
        s.save_card(kept)
        s.close(False)
        # without the mod: no Circuit Experience, and the career goes on with those credits
        self.s = s = Career.start(type(self).__name__ + "_gone", "original", ini=("rygar = false",), card=kept)
        s.boot_to_map()
        self.assertFalse([w for w in s.ui()["widgets"] if w.get("text") == "RygarCircuit"])
        self.assertEqual(s.credits(), had + 3500)


class TestTrialPaysMods(TestTrialPays):
    """The same with Spec II's content and an installed mod."""
    variant = "ztune_specii"

    def setUp(self):
        import os
        if not os.environ.get("GT4_SPECII_IMAGE"):
            self.skipTest("GT4_SPECII_IMAGE is not set")
        type(self).env = {"GT4_SPECII_IMAGE": os.environ["GT4_SPECII_IMAGE"], "GT4_MODS_DIR": gt4_auto.to_wine_path(ROOT / "docs/sample-mod")}
        super().setUp()
        self.assertTrue(self.s.logged("mods: Longer Sundays: on: laps"))


class TestTrialMenu(Pages):
    """The rest of a trial's menu, which is a licence test's: its rankings, analyzer, options and best lap replays, by its own name."""
    base = staticmethod(saved)

    def page(self, item, page, words):
        """Opens one of the menu's pages: what it says."""
        s = self.s
        s.move_focus_to(item)
        s.press("cross", settle=2.0)
        s.wait_page(page)
        for w in words:
            s.wait_for(lambda ui: w in {t["words"].strip() for t in ui["words"]}, f"{w!r} on {page}")
        self.assertNotIn("License", self.tell().replace("License Center", ""))

    def test_it(self):
        s, first = self.s, NAMED["20r60r"].trials[0]
        self.hall()
        self.circuit("20r60r")
        self.menu()
        self.drive(first, 9000)
        self.leave()
        best = next(w for w in self.tell().split() if ms(w))
        self.page("Ranking", "RankingRoot", ("Beginner Course - Sector 1", "Circuit Experience", best))
        s.press("triangle", settle=1.5)
        self.page("SaveGhost", "SaveReplayRoot", ("Beginner Course", "Sector 1", best))
        for _ in range(4):  # a new file, its name, yes, saved
            s.press("cross", settle=1.5)
        s.press("triangle", settle=1.5)
        self.page("LoadGhost", "LoadReplayRoot", ("Beginner Course", "Sector 1", best))
        s.press("cross", settle=2.0)
        self.onto("Start the trial.", "right")
        self.page("Logger", "ProgressDialog", ("Beginner Course", "Sector 1"))
        s.wait_for(lambda ui: "Sector 1" in {t["words"].strip() for t in ui["words"]}, "the analyzer")
        s.c.screenshot(str(ROOT / "build/rygar/analyzer.png"))
        kept = ROOT / "build" / "rygar_card_replay"
        s.save_card(kept)
        s.close(False)
        for ini in (self.ini, ("rygar = false",)):  # the replay file, with Rygar Edition and without
            self.s = s = Career.start("TestTrialMenu_theater", self.variant, ini=ini, card=kept)
            s.boot_to_map()
            s.press("triangle", settle=0.6)
            s.press("cross", settle=0.5)
            s.wait_for(lambda ui: s.focus(ui) == "GTmode", "the title", 30)
            for _ in range(5):
                if s.focus(s.ui()) == "ReplayTheater":
                    break
                s.press("down", settle=0.35)
            s.press("cross", settle=2.0)
            s.wait_page("ReplayTheaterRoot")
            s.press("right", settle=1.0)
            self.assertIn("Sector 1", self.tell())
            s.press("cross", settle=1.0)
            s.press("right", settle=0.5)
            s.press("cross", settle=0.3)
            s.wait_for(lambda ui: s.c.get_race_state().get("cars"), "the replay", 30)
            s.wait_for(lambda ui: s.focus(ui) == "ReplayItem", "the theater after it", 60)
            s.close(False)


class TestTrialReplay(Pages):
    """A trial driven with the pad, shown again from its menu: the car is where it was, picture by picture."""
    base = staticmethod(saved)

    def lap(self, goal, line, top=11.0):
        """Round the course's middle with the pad, slowly, until past the goal: where the car was by the clock."""
        c, seen = self.s.c, {}
        for _ in range(3000):
            me = (c.step(2, include_state=True).get("state") or c.get_race_state())["cars"][0]
            x, z = me["pos"][0], me["pos"][2]
            seen[me["current_lap_ms"]] = x, z
            if goal + 2 < me["course_v"] < goal + 200 and me["current_lap_ms"] > 3000:
                break
            near = min(range(len(line)), key=lambda i: math.dist(line[i], (x, z)))
            to = line[(near + 3) % len(line)]
            ahead, go = (to[0] - x, to[1] - z), (me["vel"][0], me["vel"][2])
            turn = math.atan2(go[0] * ahead[1] - go[1] * ahead[0], go[0] * ahead[0] + go[1] * ahead[1]) if me["speed"] > 2 else 0.0
            c.set_input(buttons=["cross"] if me["speed"] < top else [], lx=max(-1.0, min(1.0, turn * 3)), replace=True)
        else:
            self.fail(f"not round: {me['course_v']:.0f} m")
        c.clear_inputs()
        c.resume()
        return seen

    def test_the_same_run(self):
        s, c, first = self.s, self.s.c, NAMED["20r60r"].trials[0]
        self.hall()
        self.circuit("20r60r")
        self.menu()
        s.press("cross", settle=0.2)
        c.wait_for_race(timeout=60, min_cars=1)
        driven = self.lap(first.goal, [(p["x"], p["z"]) for p in c.sample_course_spline(step_m=4.0)["points"]])
        s.look(3.0)
        self.leave()
        s.move_focus_to("Replay")
        s.press("cross", settle=0.2)
        shown, end = {}, time.monotonic() + 45
        while time.monotonic() < end and (not shown or max(shown) < max(driven)):
            st = c.get_race_state()
            if st.get("cars") and st["run_mode"] == 2:
                me = st["cars"][0]
                shown[me["current_lap_ms"]] = me["pos"][0], me["pos"][2]
            time.sleep(0.005)
        both = sorted(set(driven) & set(shown))
        self.assertGreater(len(both), 200)
        self.assertGreater(both[-1], max(driven) - 2000)
        self.assertFalse([(k, driven[k], shown[k]) for k in both if math.dist(driven[k], shown[k]) > 0.05][:3])


class TestGarageFull(Pages):
    """A platinum lap's car with no room for it: the circuit's page says it is kept, and nothing is lost."""
    records = "401=3,F991,, 402=3,F991,, 403=3,F991,,2D240000D0070101093134353739313939383236363331313334353836383236373938323536363332000000"
    env = {"GT4_RYGAR_GARAGE_FULL": "1"}

    def test_it_waits(self):
        self.hall()
        self.circuit("20r60r", "ConfirmDialog")
        self.s.look(0.6)
        self.s.c.screenshot(str(ROOT / "build/rygar/garage_full.png"))
        self.assertIn("Your garage is full.", " ".join(t["words"].replace("\n", " ") for t in self.s.ui()["words"]))
        self.s.press("cross", settle=0.8)
        self.s.wait_for(lambda ui: self.s.focus(ui) == "Trial0", "the circuit's page under the message")
        self.s.back_to_map()
        self.s.look(3.0)
        kept = ROOT / "build" / "rygar_card_full"
        self.s.save_card(kept)
        self.assertRegex((kept / "rygar.ini").read_text(), r"(?m)^403=3,")


class TestDealtCar(Pages):
    """With Z-tune's random prizes the platinum lap's car is one it deals: the same car for the same seed, handed over once.
    The lap was driven before: the car is there as GT Mode opens."""
    records = TestGarageFull.records
    ini = ("rygar = true", "random_prizes = true", "random_seed = rygar")

    def to_map(self, s):
        """Up to the map: the words of the prize pages on the way."""
        said, look = [], s.ui

        def ui():
            now = look()
            if s.page(now) == "PresentRoot":
                said.append(" ".join(t["words"] for t in now["words"]))
                if len(said) in (1, 8):
                    s.c.screenshot(str(ROOT / f"build/rygar/dealt_car_{len(said)}.png"))
            return now
        s.ui = ui
        s.boot_to_map()
        del s.ui
        return said

    def again(self, name, card, ini):
        self.s.close(False)
        self.s = Career.start(name, self.variant, ini=ini, card=card)
        return self.to_map(self.s)

    def dealt(self):
        return [re.search(r"platinum lap of Beginner Course: (\w+)", line)[1] for line in self.s.logged("rygar: circuit: the car for")]

    def test_it(self):
        self.assertEqual(len(first := self.dealt()), 1)  # (by the boot of setUp)
        self.assertNotEqual(first[0], NAMED["20r60r"].car)
        said = self.again("TestDealtCar_same", self.card(), self.ini)
        self.assertEqual(self.dealt(), first)
        self.assertTrue([w for w in said if "For your platinum lap of Beginner Course." in w], said[:3])
        self.hall()
        self.circuit("20r60r")
        self.s.back_to_map()
        self.s.look(3.0)
        kept = ROOT / "build" / "rygar_card_dealt"
        self.s.save_card(kept)
        self.assertRegex((kept / "rygar.ini").read_text(), r"(?m)^403=4,")
        self.assertFalse(self.again("TestDealtCar_kept", kept, self.ini))
        self.assertFalse(self.dealt())  # (once)
        self.again("TestDealtCar_other", self.card(), (*self.ini[:2], "random_seed = another"))
        self.assertNotIn(self.dealt()[0], (first[0], NAMED["20r60r"].car))


class TestRestart(Pages):
    """The held button starts the trial again, a tap does nothing; the ghost of the best run is there."""
    button, wrong = "l3", "r3"

    def press_to(self, button, n):
        for _ in range(n):
            self.s.press(button, settle=0.4)

    def held(self, button, seconds):
        self.s.c.tap(button, duration=seconds, wait=True)
        self.s.look(0.3)
        return self.s.c.get_race_state()["cars"]

    def test_restart(self):
        t = NAMED["mini"].trials[1]
        s, c = self.s, self.s.c
        self.hall()
        self.circuit("mini")
        self.trial(t.n)
        self.menu()
        s.press("cross", settle=0.2)
        c.set_speed(1.0)
        start = c.wait_for_race(timeout=60, min_cars=1)["cars"][0]["course_v"]
        c.set_car_ai(car=0, mode="ai")
        s.look(4.0)
        before = c.get_race_state()["cars"][0]["course_v"]
        self.assertGreater(before, start + 30)
        self.assertGreater(self.held(self.button, 0.25)[0]["course_v"], before)
        self.assertGreater(self.held(self.wrong, 0.8)[0]["course_v"], before)
        back = self.held(self.button, 0.8)
        self.assertLess(back[0]["course_v"], start + 25)
        self.assertEqual(len(back), 1)
        self.drive(t, ready=True)
        s.press("cross", settle=0.3)  # RETRY
        c.set_speed(1.0)
        s.look(1.0)
        c.wait_for_race(timeout=60, min_cars=1)
        self.assertEqual(len(c.get_race_state()["cars"]), 2)  # with the ghost
        c.set_car_ai(car=0, mode="ai")
        s.look(3.0)
        back = self.held(self.button, 0.8)
        self.assertEqual(len(back), 2)
        self.assertLess(back[0]["course_v"], start + 25)
        for _ in range(12):  # again and again
            s.look(0.2)
            self.held(self.button, 0.6)
        self.assertLess(c.get_race_state()["cars"][0]["course_v"], start + 40)
        s.press("start", settle=0.6)
        self.press_to("down", 2)  # Continue, Retry, Exit
        s.press("cross", settle=2.0)
        self.assertIn("Autumn Ring Mini", self.tell())


class TestRestartKey(TestRestart):
    """The same with the button the player has chosen."""
    ini = ("rygar = true", "rygar_restart_button = r3")
    button, wrong = "r3", "l3"


class TestFail(Pages):
    """Off the track the trial is over, and nothing is kept of it."""

    def test_fail(self):
        t = NAMED["20r60r"].trials[0]
        s, c = self.s, self.s.c
        self.hall()
        self.circuit("20r60r")
        self.menu()
        s.press("cross", settle=0.2)
        c.wait_for_race(timeout=60, min_cars=1)
        c.set_car_control(car=0, throttle=1.0, steer=1.0)
        s.look(6.0)
        c.set_car_control(car=0, throttle=0.0, steer=0.0)
        s.c.screenshot(str(ROOT / "build/rygar/trial_fail.png"))
        self.leave()
        self.assertIn("Start the trial.", self.tell())
        self.back()
        self.assertEqual(self.shown()[t.n], ("Sector 1", "--'--.---", "Cr.875"))


class TestLicences(Pages):
    """Without a licence only the first four circuits open; one in calibration says so."""
    base = staticmethod(saved)

    def test_what_opens(self):
        s = self.s
        self.hall()
        for course in ("autumn", "nurburgring", "yosemite_dirt"):
            want = NAMED[course]
            for _ in range(40):
                now = self.at()
                if now is want:
                    break
                here, row = (next(i for i, r in enumerate(ROWS) if x in r) for x in (now, want))
                s.press("down" if here < row else "up" if here > row else "right" if ROWS[row].index(now) < ROWS[row].index(want) else "left", settle=0.2)
            self.assertIs(self.at(), want)
            if not want.open:
                self.assertIn("In calibration", s.tip())
            s.press("cross", settle=1.0)
            self.assertNotEqual(s.page(s.ui()), "RygarTrialRoot", course)
            s.c.screenshot(str(ROOT / "build/rygar" / f"shut_{course}.png"))
            words = " ".join(t["words"].strip() for t in s.ui()["words"])
            self.assertIn("You must pass" if want.open else "opens in a later version", words)
            s.press("cross", settle=0.8)  # OK
            self.assertIs(self.at(), want)
            self.assertNotIn("Error", " ".join(t["words"] for t in s.ui()["words"]))


class TestLicenceTests(Pages):
    """GT4's own licence tests are as before beside the trials: names, no gates of ours, no restart by L3."""

    def test_a_test_after_a_trial(self):
        s, c = self.s, self.s.c
        self.hall()
        self.circuit("20r60r")
        self.menu()
        self.drive(NAMED["20r60r"].trials[0])
        self.leave()
        self.back()
        s.back_to_map()
        s.open_map_icon("License", "LicenseRoot")
        s.press("cross", settle=1.5)
        s.press("cross", settle=2.0)
        s.press("cross", settle=0.3)
        c.set_speed(1.0)
        c.wait_for_race(timeout=60, min_cars=1)
        c.set_car_control(car=0, throttle=1.0)
        for _ in range(100):
            if c.get_race_state()["cars"][0]["speed"] > 5:
                break
            s.look(0.2)
        at = c.get_race_state()["cars"][0]["course_v"]
        c.tap("l3", duration=0.8, wait=True)
        s.look(0.3)
        s.c.screenshot(str(ROOT / "build/rygar/licence_test.png"))
        self.assertGreater(c.get_race_state()["cars"][0]["course_v"], at)


class TestOff(Pages):
    """The feature switched off: no place on the map."""
    ini = ("rygar = true", "rygar_off = circuit")

    def test_no_icon(self):
        self.assertFalse([w for w in self.s.ui()["widgets"] if w.get("text") == "RygarCircuit"])


class TestLoopOriginal(TestLoop):
    variant = "original"


class TestLoopSpecII(TestLoop):
    variant = "ztune_specii"

    def setUp(self):
        import os
        if not os.environ.get("GT4_SPECII_IMAGE"):
            self.skipTest("GT4_SPECII_IMAGE is not set")
        type(self).env = {"GT4_SPECII_IMAGE": os.environ["GT4_SPECII_IMAGE"]}
        super().setUp()


if __name__ == "__main__":
    unittest.main()
