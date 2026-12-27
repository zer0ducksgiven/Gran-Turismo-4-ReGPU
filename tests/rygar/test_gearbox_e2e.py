#!/usr/bin/env python3
"""Rygar Edition's real gearboxes in the running race (docs/GEARBOX.md): a driver with a clutch pedal and an H-shifter on the
Test Course's straight, one frame at a time.

  python3 tests/rygar/test_gearbox_e2e.py -v [Class…]      (tests/rygar/side_by_side.sh runs the classes two at once)
"""
import array
import math
import os
import shutil
import sys
import tempfile
import time
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image, ImageChops

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gone_wrong  # noqa: E402
from common import FAST, Track, race, ready, run, still  # noqa: E402
import test_circuit_e2e as circuit  # noqa: E402
import gt4_auto  # noqa: E402  (tools/)
import gtmode  # noqa: E402  (tests/regression/)
import phys_trace  # noqa: E402  (tools/)

H, SEQUENTIAL, PADDLES = 1, 2, 3  # src/game/include/gearbox.h
UP, DOWN = 1 << 29, 1 << 28  # the wheel's paddles
NEUTRAL, REVERSE = -1, 0
S2000, MCLAREN, CSL = "s2000_a_99", "mclaren_f1_gtr_long_97", "m3_csl_03"  # one of each
ON, OFF = ("rygar = true", "rygar_on = gearbox"), ("rygar = true",)
QUIET = ("start_type = standing", "rygar_off = weather,qualifying,disqualification,penalties,ai")


def alone(car, ini=ON, hz=360, course="testcourse", **more):
    return race(course=course, car=car, cars=1, hz=hz, ini=(*ini, *QUIET), **more)


class Driver:
    """Hands and feet: what isn't said stays as it was. Every frame's car is kept."""

    def __init__(self, g, rig=True):
        self.g, self.rig, self.hold, self.seen = g, rig, {}, []
        self.st = g.get_race_state()

    @property
    def car(self):
        return self.st["cars"][0]

    @property
    def box(self):
        return self.car["gearbox"]

    @property
    def kmh(self):
        return self.car["speed"] * 3.6

    @property
    def says(self):
        return self.st["rygar"]["gearbox_says"]

    def frame(self, **hands):
        self.hold.update(hands)
        self.g.set_wheel(**({"rig": True} if self.rig else {}), **self.hold)
        self.g.step(1)
        self.st = self.g.get_race_state()
        self.seen.append(self.st)

    def run(self, frames, until=None, **hands):
        """Whether until() came true, or the frames are over."""
        for _ in range(frames):
            self.frame(**hands)
            if until and until():
                return True
        return not until

    def pull(self, way, n=1):
        """A paddle, or the sequential lever: a twentieth of a second."""
        for _ in range(n):
            self.run(3, buttons=way)
            self.run(3, buttons=0)

    def rest(self, track, at=100.0):
        """Standing on the straight, out of gear, the engine running."""
        self.hold = {}
        track.put(at, 0, 0)
        self.run(10, clutch=1, lever=int(self.box["kind"] == H), throttle=0, brake=1)  # (first's synchroniser stops what still turns in the gearbox)
        self.run(20, lever=0)
        while self.box["kind"] == SEQUENTIAL and self.box["gear"] != NEUTRAL:
            self.pull(UP if self.box["gear"] == REVERSE else DOWN)
        self.run(600, lambda: not self.box["stalled"] and self.kmh < 0.5 and self.box["rpm"] < self.car["rpm_idle"] * 1.3)
        self.run(5, brake=0)
        self.seen = []

    def launch(self, revs=4500, seconds=0.8, throttle=0.8, lever=1):
        self.run(20, clutch=1, lever=lever)
        self.run(90, lambda: self.box["rpm"] > revs, throttle=0.6)
        n = int(seconds * 60)
        for i in range(n):
            self.frame(clutch=0.75 - 0.6 * i / n, throttle=throttle)
        self.frame(clutch=0, throttle=1)

    def shift(self, to, throttle=1.0, gate=3, blip=0.0):
        """Pedal down, through neutral into the gate, pedal up."""
        self.run(5, clutch=1, throttle=0)
        self.run(gate, lever=0, throttle=blip)
        entered = self.run(30, lambda: self.box["gear"] == to, lever=to)
        for i in range(8):
            self.frame(clutch=0.7 - 0.7 * i / 8, throttle=throttle * i / 8)
        self.frame(clutch=0, throttle=throttle)
        return entered

    def most(self, key):
        return max(s["cars"][0]["gearbox"][key] for s in self.seen)

    def said(self):
        return {s["rygar"]["gearbox_says"] for s in self.seen} - {""}


class Live(unittest.TestCase):
    car, ini, hz, kind = S2000, ON, 360, None

    @classmethod
    def setUpClass(cls):
        cls.inst = alone(cls.car, cls.ini, cls.hz)
        cls.addClassCleanup(cls.inst.close)
        cls.g = cls.inst.client
        still(cls.g, 1)
        cls.track = Track(cls.g, 20)

    def setUp(self):
        self.d = Driver(self.g)
        self.d.run(2, clutch=1, lever=0)
        if self.kind:
            self.assertEqual(self.d.box["kind"], self.kind)
            self.d.rest(self.track)


class TestHPattern(Live):
    kind = H

    def test_n_in_the_gear_window(self):
        """An N, and only that: GT4's font draws its whole texture, down to the picture's edge, for a letter it hasn't."""
        d, shots = self.d, {}
        d.run(240, clutch=1, lever=0)  # (the panel fades in after the start)
        with tempfile.TemporaryDirectory(prefix="gt4-gear-") as at:
            for name, lever in (("n", 0), ("1", 1)):
                d.run(30, clutch=1, lever=lever)
                self.assertEqual(d.st["rygar"]["gear_shown"], name.upper())
                self.g.screenshot(f"{at}/{name}.png")
                with Image.open(f"{at}/{name}.png") as i:
                    shots[name] = i.convert("L")
        w, h = shots["n"].size
        changed = ImageChops.difference(shots["n"], shots["1"]).point(lambda v: 255 * (v > 24))
        window = changed.crop((int(w * .78), int(h * .87), int(w * .83), int(h * .94)))
        under = changed.crop((int(w * .60), int(h * .97), w, h))
        self.assertGreater(sum(window.histogram()[1:]), 20, "the letter in the window changed")
        self.assertEqual(sum(under.histogram()[1:]), 0, "and nothing under it")

    def test_drive(self):
        """Pulled away and through the gears: nothing grinds, stalls or is hurt, and the numbers are a Honda S2000's."""
        d = self.d
        self.assertEqual((d.box["gear"], d.st["rygar"]["gear_shown"]), (NEUTRAL, "N"))
        d.launch()
        frames = 0
        for gear in range(1, 5):
            self.assertTrue(d.run(900, lambda: d.box["rpm"] > 8800))
            self.assertEqual((d.box["gear"], d.st["rygar"]["gear_shown"]), (gear, str(gear)))
            self.assertTrue(d.shift(gear + 1), f"gear {gear + 1} went in")
            frames += 1
        speeds = [s["cars"][0]["speed"] * 3.6 for s in d.seen]
        to100 = next(i for i, v in enumerate(speeds) if v > 100) - next(i for i, v in enumerate(speeds) if v > 0.5)
        self.assertTrue(5.0 < to100 / 60 < 8.0, to100 / 60)
        self.assertEqual((d.most("grind"), d.most("stalled"), d.most("clutch_wear"), d.most("engine_wear")), (0, 0, 0, 0))
        self.assertLess(d.most("heat"), 180)
        self.assertGreater(d.most("heat"), 95)  # (the launch)
        self.assertFalse(d.said())

    def test_locked_is_gt4s(self):
        """In gear, its clutch closed, the engine turns with the wheels by the gear's ratio."""
        d = self.d
        d.launch()
        d.run(400, lambda: d.box["rpm"] > 7000)
        self.assertEqual(d.box["locked"], 1)
        d.run(30, throttle=0.4)
        for s in d.seen[-30:]:
            self.assertAlmostEqual(s["cars"][0]["gearbox"]["rpm"], s["cars"][0]["gearbox"]["shaft"], delta=2)

    def test_dumped_clutch_stalls(self):
        d = self.d
        d.run(20, lever=1)
        self.assertEqual(d.box["gear"], 1)
        self.assertTrue(d.run(40, lambda: d.box["stalled"], clutch=0, throttle=0), "the engine died")
        self.assertTrue(d.run(30, lambda: d.says == "gearbox.stall"))
        d.run(60)
        self.assertLess(d.box["rpm"], 50)
        self.assertLess(d.kmh, 3)
        d.run(60, throttle=1)
        self.assertLess(d.kmh, 3, "a dead engine doesn't pull")
        # the clutch on the floor starts it again
        self.assertTrue(d.run(120, lambda: not d.box["stalled"], clutch=1, throttle=0), "it starts again")
        d.run(60)
        self.assertAlmostEqual(d.box["rpm"], d.car["rpm_idle"], delta=60)
        self.assertEqual(d.says, "")

    def test_too_high_a_gear(self):
        d = self.d
        d.run(20, lever=5)
        for i in range(40):
            d.frame(clutch=0.75 - 0.75 * i / 40, throttle=0.1)
        self.assertTrue(d.run(30, lambda: d.box["stalled"], clutch=0))

    def test_stopped_in_gear_stalls(self):
        d = self.d
        d.launch()
        d.run(200, lambda: d.kmh > 40)
        self.assertTrue(d.run(300, lambda: d.box["stalled"], throttle=0, brake=0.8))
        # and with the clutch down in time it doesn't
        d.rest(self.track)
        d.launch()
        d.run(200, lambda: d.kmh > 40)
        d.run(300, lambda: d.kmh < 0.5, throttle=0, brake=0.8, clutch=1)
        d.run(30)
        self.assertEqual(d.most("stalled"), 0)

    def test_neutral(self):
        """Out of gear the engine turns freely, against its limiter, and the car rolls."""
        d = self.d
        d.run(240, throttle=1, clutch=0)
        self.assertLess(d.kmh, 0.5)
        self.assertTrue(8500 < d.most("rpm") < 10200, d.most("rpm"))
        self.assertEqual(d.st["rygar"]["gear_shown"], "N")
        self.track.put(300, 0, 30)
        d.run(60, throttle=0, lever=0)
        self.assertGreater(d.kmh, 100)

    def test_no_clutch_grinds(self):
        """The lever without the pedal, under power: the next gear grinds and stays out; matched revs let it in."""
        d = self.d
        d.launch()
        d.run(400, lambda: d.kmh > 55)
        d.run(3, lever=0)
        d.run(20, lever=2)
        self.assertGreater(d.most("grind"), 0.3)
        self.assertEqual(d.box["gear"], NEUTRAL)
        # the throttle let go, the revs fall to the gear's: in it goes
        self.assertTrue(d.run(120, lambda: d.box["gear"] == 2, throttle=0))
        d.run(30, throttle=0.5)
        self.assertEqual((d.box["locked"], d.box["stalled"]), (1, 0))

    def test_money_shift(self):
        """Second instead of fourth at speed: the wheels turn the engine past its red line, and it is weaker for it."""
        d = self.d
        d.launch()
        d.run(400, lambda: d.box["rpm"] > 8500)
        d.shift(2)
        d.run(600, lambda: d.box["rpm"] > 8800)
        d.shift(3)
        d.run(900, lambda: d.box["rpm"] > 8800)
        self.assertEqual(d.box["engine_wear"], 0)
        d.shift(2, throttle=0)
        d.run(20)
        self.assertGreater(d.most("rpm"), d.car["rpm_max"] * 1.1)
        self.assertGreater(d.box["engine_wear"], 0)

    def test_riding_the_clutch(self):
        """Held at the bite under full throttle it heats up, says so, burns and slips for good."""
        d = self.d
        d.run(20, lever=1)
        d.run(60, throttle=1)
        self.assertTrue(d.run(1500, lambda: "gearbox.hot" in d.said(), clutch=0.52, brake=1))
        self.assertTrue(200 <= d.box["heat"] < 500)
        self.assertTrue(d.run(3000, lambda: d.box["clutch_wear"] > 0.02))
        self.assertIn("gearbox.burnt", d.said())

    def test_reverse(self):
        d = self.d
        d.launch(revs=2500, lever=-1, throttle=0.4)
        d.run(60, throttle=0.4)
        self.assertEqual((d.box["gear"], d.st["rygar"]["gear_shown"]), (REVERSE, "0"))  # (GT4 draws an R for it)
        self.assertLess(d.kmh, -5)
        # on the move forwards it only grinds
        d.rest(self.track)
        d.launch()
        d.run(200, lambda: d.kmh > 40)
        d.run(5, clutch=1, throttle=0)
        d.run(40, lever=-1)
        self.assertEqual(d.box["gear"], NEUTRAL)
        self.assertGreater(d.most("grind"), 0.1)

    def test_paddles_do_nothing(self):
        d = self.d
        d.launch()
        d.run(60)
        d.pull(UP, 2)
        self.assertEqual(d.box["gear"], 1)
        self.assertEqual(d.says, "gearbox.h")
        self.assertTrue(d.run(400, lambda: d.says == ""), "the message goes")

    def test_free_revs_when_the_clutch_is_in(self):
        """Pressed at speed, the engine leaves the wheels: it falls to idle while the car rolls on."""
        d = self.d
        d.launch()
        d.run(300, lambda: d.kmh > 55)
        d.run(240, clutch=1, throttle=0)
        self.assertLess(d.box["rpm"], 1200)
        self.assertGreater(d.kmh, 40)
        self.assertGreater(d.box["shaft"], 5000)


class TestSequential(Live):
    car, kind = MCLAREN, SEQUENTIAL

    def away(self):
        d = self.d
        d.pull(UP)
        self.assertEqual(d.box["gear"], 1)
        d.run(90, lambda: d.box["rpm"] > 4500, throttle=0.6)
        for i in range(60):
            d.frame(clutch=0.75 - 0.6 * i / 60, throttle=0.7)
        d.frame(clutch=0, throttle=1)

    def test_drive(self):
        """The pedal to pull away, then flat out: each pull a gear, none missed, no clutch."""
        d = self.d
        self.assertEqual(d.st["rygar"]["gear_shown"], "N")
        self.away()
        for gear in range(1, 5):
            self.assertTrue(d.run(900, lambda: d.box["rpm"] > d.car["rpm_max"] * 0.93))
            self.assertEqual(d.box["gear"], gear)
            at = len(d.seen)
            d.pull(UP)
            d.run(12)
            self.assertEqual(d.box["gear"], gear + 1)
            out = sum(s["cars"][0]["gearbox"]["torque"] <= 1 for s in d.seen[at:])
            self.assertLessEqual(out, 9, "frames without power")  # (0.15 s)
            self.assertEqual(d.box["stalled"], 0)
        self.assertEqual(d.most("grind"), 0)
        self.assertFalse(d.said())

    def test_down(self):
        d = self.d
        self.away()
        for _ in range(3):
            d.run(900, lambda: d.box["rpm"] > d.car["rpm_max"] * 0.93)
            d.pull(UP)
            d.run(12)
        for gear in (3, 2, 1):
            d.run(300, lambda: d.box["rpm"] < d.car["rpm_max"] * 0.5, throttle=0, brake=0.5)
            d.pull(DOWN)
            d.run(15, brake=0.2)
            self.assertEqual(d.box["gear"], gear)
            self.assertEqual((d.box["stalled"], d.box["locked"]), (0, 1))
        self.assertTrue(d.run(300, lambda: d.box["stalled"], brake=0.7), "without the clutch it stalls as it stops")
        # neutral and reverse are below first, for a car that stands
        d.run(120, clutch=1, brake=1)
        d.pull(DOWN)
        self.assertEqual(d.box["gear"], NEUTRAL)
        d.pull(DOWN)
        self.assertEqual(d.box["gear"], REVERSE)

    def test_lever_says_why(self):
        d = self.d
        self.away()
        d.run(10, lever=2)
        self.assertEqual((d.says, d.box["gear"]), ("gearbox.seq", 1))


class TestPaddles(Live):
    car, kind = CSL, PADDLES

    def test_drive(self):
        """It works its clutch by itself: the throttle pulls away, a paddle changes gear."""
        d = self.d
        self.assertEqual(d.box["gear"], 1)
        d.run(3, throttle=1, clutch=0)
        for gear in range(1, 5):
            self.assertTrue(d.run(900, lambda: d.box["rpm"] > d.car["rpm_max"] * 0.93))
            at = len(d.seen)
            d.pull(UP)
            d.run(20)
            self.assertEqual(d.box["gear"], gear + 1)
            out = sum(s["cars"][0]["gearbox"]["bite"] < 0.95 for s in d.seen[at:])
            self.assertTrue(8 <= out <= 18, out)  # (a fifth of a second)
        self.assertEqual((d.most("grind"), d.most("stalled")), (0, 0))
        self.assertLess(d.most("heat"), 180)
        # braked to a stop it goes down by itself, and doesn't stall
        self.assertTrue(d.run(900, lambda: d.kmh < 0.3, throttle=0, brake=1))
        d.run(60)
        self.assertEqual((d.box["gear"], d.most("stalled")), (1, 0))

    def test_pedal_is_not_connected(self):
        d = self.d
        d.run(3, throttle=1, clutch=0)
        d.run(200, lambda: d.kmh > 40)
        d.run(30, clutch=1)
        self.assertEqual((d.box["locked"], d.box["pedal"]), (1, 0))

    def test_lever_says_why(self):
        d = self.d
        d.run(200, lambda: d.kmh > 40, throttle=1)
        d.run(10, lever=3)
        self.assertEqual((d.says, d.box["gear"]), ("gearbox.paddles", 1))

    def test_no_over_rev(self):
        d = self.d
        d.run(900, lambda: d.box["rpm"] > 7400, throttle=1)
        d.pull(UP)
        d.run(400, lambda: d.box["rpm"] > 7400)
        d.pull(DOWN)
        d.run(20)
        self.assertEqual(d.box["gear"], 2, "it doesn't take that")


class TestCars(unittest.TestCase):
    """Which gearbox a car has: the disc's own, those the disc hides, and a mod's, which has its donor's."""
    CARS = {"n360_67": H, "coupe_27_v6_01": H, "esso_supra_01": SEQUENTIAL, "altezza_as200_98": None, "prius_g_02": None}
    MODDED = {"test_stick_26": (S2000, H), "test_race_26": (MCLAREN, SEQUENTIAL), "test_smg_26": (CSL, PADDLES), "test_auto_26": ("db9_03", None)}

    def test_cars(self):
        with tempfile.TemporaryDirectory() as folder:
            cars = Path(folder) / "mods/Test Cars/cars"
            cars.mkdir(parents=True)
            for label, (donor, _) in self.MODDED.items():
                (cars / f"{label}.ini").write_text(f"[car]\nlabel = {label}\nname = {label}\ndonor = {donor}\n")
            wanted = {**self.CARS, **{label: kind for label, (_, kind) in self.MODDED.items()}}
            with alone(S2000, env={"GT4_MODS_DIR": gt4_auto.to_wine_path(cars.parents[1])}) as g:
                still(g, 1)
                for label, kind in wanted.items():
                    with self.subTest(car=label):
                        g.clear_inputs()
                        g.resume()
                        g.launch_race(course="testcourse", car=label, race="am_sunday_0001", grid_cars=1, start_type="standing", skip_countdown=True, wait=True)
                        still(g, 1)
                        d = Driver(g)
                        d.run(3, clutch=1, lever=0)
                        d.run(5, lever=2)
                        self.assertEqual(d.car.get("gearbox", {}).get("kind"), kind)
                        if kind is None:
                            self.assertEqual(d.says, "gearbox.auto")


def traced(folder, name, ini, car=S2000, hz=360, **hands):
    """Twelve seconds of a race flat out with GT4's own automatic: every car's memory after each step. (The hands don't move:
    a change comes a step sooner in one run than in the other.)"""
    path = Path(folder) / name
    env = {"GT4_PHYS_TRACE": str(path) if os.name == "nt" else "Z:" + str(path), "GT4_PHYS_TRACE_FRAMES": "720"}
    with alone(car, ini, hz, env=env) as g:
        g.set_wheel(throttle=1, steer=0.004, **hands)  # (before the race is there)
        ready(g, 1)
        g.set_speed(FAST)
        g.wait_until(lambda: g.get_race_state()["race_step"] > 740, timeout=60)
        me = g.get_car(0)
        assert "gearbox" not in me and me["gear"] > 2, me["gear"]
    return phys_trace.load(path)


class TestSame(unittest.TestCase):
    """GT4's own gearbox stays GT4's, bit for bit: with the feature off, and with it on for who hasn't got both a clutch and an
    H-shifter."""

    def test_same(self):
        with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(2) as two:
            runs = {"off": {"ini": OFF}, "on, no clutch or lever": {"ini": ON}, "off, with both": {"ini": OFF, "rig": True, "clutch": 1.0, "lever": 3}}
            off, *others = two.map(lambda way: traced(folder, way[0].replace(" ", "_"), **way[1]), runs.items())
        for how, other in zip(list(runs)[1:], others):
            self.assertEqual([f[0] for f in off], [f[0] for f in other])
            self.assertGreater(len(off), 700)
            for a, b in zip(off, other):
                for where, size in ((0x544, 0x100), (0x888, 12), (0xA28, 12)):  # the drivetrain's state, where and how fast
                    self.assertEqual(a[1][0][where:where + size], b[1][0][where:where + size], (how, a[0], hex(where)))


class TestSound(unittest.TestCase):
    """What is heard, from the game's own mix written to a file (src/hal/rygar/gearbox_sound.h, gt4_gearbox_play)."""

    def test_heard(self):
        with tempfile.TemporaryDirectory(prefix="gt4-gear-") as at:
            wav = Path(at) / "race.wav"
            parts = {}
            with alone(S2000, env={"GT4_AUDIO_WAV": gt4_auto.to_wine_path(wav), "GT4_NO_MUSIC": "1"}) as g:
                ready(g, 1)

                def box():
                    return g.get_race_state()["cars"][0]["gearbox"]

                def hands(seconds, name="", **k):
                    g.set_wheel(rig=True, **k)
                    since = wav.stat().st_size
                    time.sleep(seconds)
                    if name:
                        parts[name] = since, wav.stat().st_size, box()

                hands(1, clutch=1, lever=0)
                hands(0.6, "idle", clutch=1, lever=0)
                hands(0.4, clutch=1, lever=1)
                hands(1.2, clutch=0, lever=1)
                hands(0.6, "dead", clutch=0, lever=1)
                hands(0.55, clutch=1, lever=1)
                hands(0.3, "starter", clutch=1, lever=1)
                hands(1, clutch=1, lever=1)
                hands(0.6, "idle again", clutch=1, lever=0)
                hands(1.2, clutch=0, lever=0, throttle=0.25)
                hands(0.6, "revs", clutch=0, lever=0, throttle=0.25)
                hands(0.2, clutch=0, lever=1, throttle=0.25)
                hands(0.6, "grinds", clutch=0, lever=1, throttle=0.25)
            data = array.array("h", wav.read_bytes()[44:])  # (left, right, at 48 kHz)

        def loud(name, high=False):
            a, b, _ = parts[name]
            x = data[(a - 44) // 4 * 2:(b - 44) // 4 * 2:2]
            if high:
                x = [p - 2 * q + r for p, q, r in zip(x, x[1:], x[2:])]
            return math.sqrt(sum(v * v for v in x) / max(len(x), 1))

        self.assertEqual([parts[n][2]["stalled"] for n in ("idle", "dead", "starter", "idle again")], [0, 1, 1, 0])
        self.assertGreater(parts["grinds"][2]["grind"], 0)
        self.assertGreater(loud("idle"), 600)
        self.assertLess(loud("dead"), loud("idle") * 0.05, "a dead engine is silent")
        self.assertGreater(loud("starter"), loud("dead") * 5 + 200)
        self.assertGreater(loud("idle again"), loud("idle") * 0.7)
        self.assertGreater(loud("grinds", True), loud("revs", True) * 2, "teeth on teeth")


class Kept(unittest.TestCase):
    """What a race with a real gearbox leaves: its replay."""
    FEATURES = "rygar_off = weather,qualifying,penalties,ai,tips"
    INI = ("rygar = true", "rygar_on = gearbox", FEATURES, "start_type = standing")

    def start(self, name, variant, ini, card=True, **more):
        s = Career.start(name, variant, ini=ini, card=card, autodrive=False, hz=360, **more)
        self.addCleanup(lambda: s.close(gone_wrong(self)))
        s.boot_to_map()
        return s

    @staticmethod
    def moment(st):
        c = st["cars"][0]
        b = c.get("gearbox", {})
        return [round(v, 2) for v in (c["pos"][0], c["pos"][2], c["speed"])], [round(b.get(k, -9), 1) for k in ("gear", "rpm", "heat", "stalled", "bite")]

    def shown(self, s, until):
        """The replay's player by its clock."""
        seen, end = {}, time.monotonic() + 60
        while time.monotonic() < end:
            st = s.c.get_race_state()
            if st.get("in_race") and st["run_mode"] == 2:
                if st["race_clock_ms"] > until:
                    break
                seen[st["race_clock_ms"]] = self.moment(st)
            elif seen:
                break
        return seen

    def same(self, driven, shown, what):
        both = sorted(k for k in set(driven) & set(shown) if k > 0)
        self.assertGreater(len(both), 30, what)
        self.assertGreater(max(both) - min(both), 8000, what)
        away = [(k, driven[k], shown[k]) for k in both if driven[k] != shown[k]]
        self.assertFalse(away[:3], (what, len(away), len(both)))


class TestReplay(Kept):
    variant, env = "original", None

    def ways(self):
        """What the card is put into later: (what is said of it, the game, gt4.ini, its environment, whether it plays as driven)"""
        return [("the feature off", "original", ("rygar = true", self.FEATURES), None, True), ("no mod", "original", ("rygar = false",), None, True)]

    def test_replay(self):
        """A race with a launch, shifts, a stall, the starter and reverse, shown again from memory, from the card, and from the
        card without the mod: every time what was driven, to the centimetre and the engine's revs."""
        s = self.start(type(self).__name__, self.variant, self.INI, env=self.env)
        s.enter_sunday_cup()
        s.press("cross", settle=0.5)
        s.c.wait_for_race(timeout=60, min_cars=6)
        s.c.set_wheel(rig=True, clutch=1, lever=1)
        s.c.pause()
        d = Driver(s.c)
        self.assertTrue(d.run(900, lambda: not d.car["active_hold"] and d.st["race_clock_ms"] > 0, clutch=1, lever=1))
        d.launch(revs=3500)
        self.assertEqual(d.box["kind"], H)
        d.run(200, lambda: d.box["rpm"] > 5500)
        d.shift(2)
        d.run(60)
        d.run(300, lambda: d.box["stalled"], throttle=0, brake=1)
        self.assertEqual(d.box["stalled"], 1)
        d.run(200, lambda: abs(d.kmh) < 0.5)
        d.run(100, clutch=1, brake=0)
        self.assertEqual(d.box["stalled"], 0)
        d.launch(revs=3000, lever=-1, throttle=0.5)
        d.run(60, throttle=0.4)
        self.assertLess(d.kmh, -3)
        driven = {q["race_clock_ms"]: self.moment(q) for q in d.seen if q["race_clock_ms"] > 0}
        # the race's end, by a wall
        Track(s.c).put(300, 0, 55, turn=1.5)
        run(s.c, 240, lambda q: q["rygar"]["out"], step=1)
        s.c.clear_inputs()
        s.c.resume()
        s.c.set_speed(s.speed)
        s.wait_page("AfterRoot", timeout=40, focus="Start")
        s.look(1.0)
        s.move_focus_to("Replay")
        s.press("cross", settle=0.2)
        self.same(driven, self.shown(s, max(driven)), "from memory")
        s.press("start", settle=0.6)
        s.wait_page("AfterRoot", timeout=30)
        s.look(1.0)
        save = next(w["text"] for w in s.ui()["widgets"] if w.get("visible") and "Save" in w.get("text", ""))
        s.move_focus_to(save)
        s.press("cross", settle=1.5)
        s.wait_page("SaveReplayRoot", timeout=30)
        for _ in range(4):  # new file, its name, yes, saved
            s.press("cross", settle=1.5)
        s.press("triangle", settle=1.5)
        s.wait_page("AfterRoot", timeout=30)
        with tempfile.TemporaryDirectory() as folder:
            card = Path(folder) / "card"
            s.save_card(card)
            s.close(False)
            ways = self.ways()
            with ThreadPoolExecutor(2) as two:
                shown = two.map(lambda w: self.theatre(f"{type(self).__name__}_{w[0].replace(' ', '_')}", *w[1:3], card, max(driven), env=w[3]), ways)
                for (what, *_, exact), seen in zip(ways, shown):
                    if exact:
                        self.same(driven, seen, what)
                    self.assertGreater(len(seen), 30, what)

    def theatre(self, name, variant, ini, card, until, **more):
        """The card's replay, in Replay Theater."""
        s = self.start(name, variant, ini, card, **more)
        for _ in range(4):  # (a press while the map still comes in is lost)
            s.press("triangle", settle=1.5)
            if s.page(s.ui()) == "ConfirmDialog":
                break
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
        seen = self.shown(s, until)
        s.close(False)
        return seen


class TestReplayMods(TestReplay):
    """The same with everything that touches a race: Z-tune, Spec II's image, an installed mod, the weather, modern drivers. Then
    with the mods there but the gearbox off, and with all of them gone."""
    variant = "ztune_specii" if gtmode.specii_image() else "ztune"
    INI = ("rygar = true", "rygar_on = gearbox", "rygar_off = qualifying,penalties", "start_type = standing", "ai_drivers = modern")

    def setUp(self):
        folder = Path(tempfile.mkdtemp(prefix="gt4-gear-"))
        self.addCleanup(shutil.rmtree, folder, True)
        shutil.copytree(Path(__file__).resolve().parents[2] / "docs/sample-mod/Longer Sundays", folder / "Longer Sundays")
        self.env = {"GT4_MODS_DIR": gt4_auto.to_wine_path(folder)}

    def start(self, name, variant, ini, card=True, env=None):
        s = super().start(name, variant, ini, card, env=env)
        self.assertEqual(bool(s.logged("mods: Longer Sundays: on")), env is not None, "the mods are there, or gone")
        return s

    def ways(self):
        without = tuple(line for line in self.INI if "gearbox" not in line)
        return [("the gearbox off", self.variant, without, self.env, True), ("no mods", "original", ("rygar = false",), None, False)]


class TestGhost(circuit.Pages):
    """The ghost of a trial driven with the clutch and the lever goes where its driver went, its engine turning as theirs did."""
    ini, autodrive, hz = ("rygar = true", "rygar_on = gearbox"), False, 360
    records, base = "", staticmethod(circuit.saved)
    FRAMES = 300

    def past_start(self, d, t):
        """Up to START, where the player gets the car, their feet and lever as the car is driven there."""
        d.run(1500, lambda: d.car["current_lap_ms"] > 0 and t.start <= d.car["course_v"] < t.start + 300 and "gearbox" in d.car, clutch=0, lever=2, throttle=1)
        self.assertIn("gearbox", d.car)

    @staticmethod
    def watch(d, who, frames, hands):
        seen = {}
        for i in range(frames):
            hands(i)
            c = d.st["cars"][who]
            seen[d.st["race_clock_ms"]] = [round(v, 2) for v in (c["pos"][0], c["pos"][2])], round(c["gearbox"]["rpm"], 1), c["gearbox"]["gear"]
        return seen

    def test_ghost(self):
        s, c = self.s, self.s.c
        t = circuit.NAMED["motegi_west"].trials[0]
        self.hall()
        self.circuit("motegi_west")
        self.trial(t.n)
        self.menu()
        s.press("cross", settle=0.2)
        c.set_speed(1.0)
        c.wait_for_race(timeout=60, min_cars=1)
        c.pause()
        c.set_speed(12)
        d = Driver(c)
        self.past_start(d, t)

        def hands(i):  # second to third and back, once without the clutch
            d.frame(clutch=1 if 60 <= i < 80 or 160 <= i < 180 else 0, lever=0 if 64 <= i < 68 or 164 <= i < 168 else 3 if 68 <= i < 164 else 2,
                    throttle=0 if 58 <= i < 80 or 150 <= i < 184 else 1)

        driven = self.watch(d, 0, self.FRAMES, hands)
        self.assertEqual({v[2] for v in driven.values()}, {NEUTRAL, 2, 3})
        goal = min(t.goal, t.circuit.length - 8)
        c.teleport_car(car=0, distance=goal - 60, speed=30)
        c.resume()
        s.look(1.0)
        c.clear_inputs()  # (the wheel's: the menus are worked by the pad)
        s.look(3.0)
        s.press("cross", settle=0.3)  # RETRY
        c.set_speed(1.0)
        s.wait_for(lambda _ui: len(c.get_race_state().get("cars", [])) == 2, "the ghost", 20)
        c.pause()
        c.set_speed(12)
        d = Driver(c)
        d.run(1500, lambda: d.st["race_clock_ms"] >= min(driven) - 20 and "gearbox" in d.st["cars"][1], clutch=0, lever=2, throttle=0.5)
        ghost = self.watch(d, 1, self.FRAMES - 30, lambda i: d.frame())
        both = sorted(set(ghost) & set(driven))
        self.assertGreater(len(both), 200)
        self.assertFalse([(k, driven[k], ghost[k]) for k in both if driven[k] != ghost[k]][:3])


if __name__ == "__main__":
    unittest.main()
