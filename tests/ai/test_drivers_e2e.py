#!/usr/bin/env python3
"""The computer's drivers in the game (docs/AI-DRIVERS.md): that they see the player and each other, race on wet and white roads, and
leave GT4's own as they were where those are asked for.

  tools/dev test ai      tools/dev test TestWhiteRoad      python3 tests/ai/test_drivers_e2e.py -v [Class…]
"""
import os
import struct
import sys
import tempfile
import time
import unittest
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1] / "rygar")]
from common import Track, launch, ready, run, still  # noqa: E402
from race_report import SPORT, report, show  # noqa: E402


def spec(cars, course="autumn", **more):
    return {"course": course, "car": "nsx_r_02", "race": "am_sunday_0001", "opponents": [SPORT[i % len(SPORT)] for i in range(cars - 1)], "grid_cars": cars, "laps": 9, "skip_countdown": True, **more}


def game(cars=2, course="autumn", ini=("rygar = true", "rygar_off = weather"), env=None, hz=60, **more):
    return launch(direct_race=spec(cars, course, **more), hidden=True, speed=1.0, width=320, height=240, physics_hz=hz, clock_seed=42, ini_extra=list(ini),
                  extra_env={"GT4_RYGAR_SEED": "7", "GT4_RYGAR_TIME": "3", **(env or {})}, startup_timeout=60)


def points(g):
    line = g.get_ai_line()
    step = g.get_race_state()["course_length"] / len(line)
    return [dict(zip(("x", "z", "y", "minus", "plus", "curve"), p), s=i * step) for i, p in enumerate(line)]


class Races(unittest.TestCase):
    """A race watched for a minute of its time. The player's car follows the line at 0.8 of a good pace and looks at nobody."""

    def race(self, hard=1, hits=5, off=6, spins=1, **how):
        r = report(**{"seconds": 60, "pace": .8, "drivers": 0, **how})
        show(r)
        for h in r["contacts"]:
            print("   ", h)
        self.assertEqual(r["strength"], 100)
        self.assertEqual(r["by_them_hard"], 0, "the player was run into")
        self.assertLessEqual(r["hard"] - sum(h["amount"] >= .2 and 0 in (h["a"], h["b"]) for h in r["contacts"]), hard, "hard contacts among the computer's cars")
        self.assertLessEqual(r["hits"], hits)
        self.assertLessEqual(max(r["off"]), off, "part of the time beside the road")
        self.assertLessEqual(sum(r["spins"]), spins)
        self.assertEqual(max(r["stopped"]), 0)
        self.assertLessEqual(r["penalties"], sum(0 in (h["a"], h["b"]) for h in r["contacts"]) - r["by_them"])
        return r


class TestDry(Races):
    def test_a_slow_player(self):
        r = self.race(course="autumn")
        self.assertEqual(r["order"][0], 6, "they went by")


class TestDryFast(Races):
    def test_a_fast_course(self):
        self.race(course="suzuka")


class TestWetRoad(Races):
    def test_a_wet_road(self):
        self.race(course="trialmt", sky=3, spins=2)


class TestWhiteRoad(Races):
    """GT4's own drivers on a white Autumn Ring: 21 contacts and 22 spins in 90 seconds."""

    def test_a_white_road(self):
        r = self.race(course="autumn", sky=5, spins=2, off=8)
        self.assertGreater(min(r["kmh"][1:]), 45)


class TestBigGrid(Races):
    def test_sixteen(self):
        self.race(course="grandvalley", cars=16, seconds=40, hard=2, hits=8)


class TestParked(unittest.TestCase):
    """The player stands on the racing line: everybody goes round."""

    def test_nobody_hits_it(self):
        with game(6) as g:
            still(g, 6)
            line = points(g)
            g.step(60 * 6)
            st = g.get_race_state()
            g.set_car_control(car=0, brake=1.0)
            at = next(p for p in line[len(line) // 8:] if abs(p["curve"]) < .002 and min(p["minus"], p["plus"]) > 3)
            track = Track(g)
            track.put(at["s"])
            car = g.get_race_state()["cars"][0]
            g.teleport_car(car=0, x=at["x"], y=car["pos"][1], z=at["z"], heading=track.at(at["s"])[3], speed=0)
            before = st["ai"]["contact_count"]
            length = st["course_length"]
            st = run(g, 60 * 75, lambda s: min((c["lap"] - 1) * length + c["course_v"] for c in s["cars"][1:]) > at["s"] + 60, step=30)
            self.assertGreater(min((c["lap"] - 1) * length + c["course_v"] for c in st["cars"][1:]), at["s"] + 60, "they are all past")
            self.assertFalse([h for h in st["ai"]["contacts"][before:] if 0 in (h["a"], h["b"])])
            self.assertEqual(st["rygar"]["penalties"], 0)


class TestStuck(unittest.TestCase):
    """Capri backwards has a pocket at a hairpin's inner wall: GT4's driver backs off that wall and drives into it again for good."""

    def test_it_gets_out(self):
        with game(2, "r_capri", ini=("rygar = true",), env={"GT4_RYGAR_SKY": "5"}) as g:
            still(g)
            track = Track(g)
            g.step(60 * 5)
            for side, turn in ((1.5, .3), (3.0, 0.0), (3.0, .3), (0.0, .3)):
                with self.subTest(side=side, turn=turn):
                    track.put(208, side, 0, turn, car=1)
                    st = run(g, 60 * 40, lambda s: 250 < s["cars"][1]["course_v"] < 400, step=20)
                    self.assertGreater(st["cars"][1]["course_v"], 250, "it is still there")


class TestBlame(unittest.TestCase):
    """Whoever ran into the other has the penalty; what comes of being run into has none."""

    def test_whose_fault(self):
        with game(2) as g:
            still(g)
            track = Track(g)
            g.step(60 * 8)
            at = next(p["s"] for p in points(g) if abs(p["curve"]) < .001 and p["s"] > 60)
            # the computer's car comes 25 m/s faster and is put 3 m behind it: nobody could stop
            track.put(at, 0, 5)
            track.put(at - 7.5, 0, 35, car=1)
            st = run(g, 60, lambda s: s["ai"]["contact_count"], step=1)
            hit = st["ai"]["contacts"][-1]
            self.assertLess(hit["blame"] if hit["a"] == 0 else 1 - hit["blame"], .2, hit)
            st = run(g, 100, step=1)
            self.assertEqual((st["rygar"]["penalties"], st["rygar"]["out"]), (0, 0))
            # the player does the same to it
            g.step(60 * 4)
            n = g.get_race_state()["ai"]["contact_count"]
            track.put(at, 0, 5, car=1)
            track.put(at - 7.5, 0, 25)
            st = run(g, 60, lambda s: s["ai"]["contact_count"] > n, step=1)
            hit = st["ai"]["contacts"][-1]
            self.assertGreater(hit["blame"] if hit["a"] == 0 else 1 - hit["blame"], .8, hit)
            st = run(g, 5, step=1)
            self.assertEqual(st["rygar"]["penalties"], 1)


def trace(path, frames=1500, **how):
    """The race's cars, every frame, as they are in memory."""
    with game(**{**how, "env": {**how.get("env", {}), "GT4_PHYS_TRACE": str(path) if os.name == "nt" else "Z:" + str(path), "GT4_PHYS_TRACE_FRAMES": str(frames)}}) as g:
        ready(g, how.get("cars", 2))
        g.set_speed(12)
        g.set_speed(12)
        end = run_until(g, lambda s: s["race_step"] > frames + 60)
        strength, drives = end["ai"]["strength"], [c["drives"] for c in end["ai"]["cars"]]
    data, frame, out = path.read_bytes(), 0, []
    while frame < len(data):  # (src/hal/phys_trace.cpp; the rest of a car has pointers in it)
        n, size = struct.unpack_from("<II", data, frame + 8)
        first = frame + 0x110
        out.append([data[first + i * size + at:first + i * size + at + 16] for i in range(n) for at in (0x104, 0x640, 0x674, 0x48)])  # where, how fast, heading, pedals
        frame = first + n * size
    return out, strength, drives


def run_until(g, what, seconds=60):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        st = g.get_race_state()
        if what(st):
            return st
        time.sleep(.05)
    raise AssertionError("it took too long")


class TestSame(unittest.TestCase):
    """The same race is driven the same: on one core and on several, with the faster physics as well."""

    def test_on_any_cores(self):
        with tempfile.TemporaryDirectory() as folder:
            one, strength, _ = trace(Path(folder) / "one", cars=8, hz=120, env={"GT4_PHYS_THREADS": "1"}, ini=("rygar = true", "rygar_off = weather", "grid_cars = 8"))
            four, _, _ = trace(Path(folder) / "four", cars=8, hz=120, env={"GT4_PHYS_THREADS": "4"}, ini=("rygar = true", "rygar_off = weather", "grid_cars = 8"))
            self.assertEqual(strength, 100)
            self.assertEqual((len(one), len(four)), (1500, 1500))
            self.assertNotEqual(one[0], one[-1])
            self.assertIsNone(next((i for i, (a, b) in enumerate(zip(one, four)) if a != b), None), "the frame from which the two races differ")


class TestWho(unittest.TestCase):
    """Whose drivers a race has: ours with Rygar Edition, GT4's without it, and either when it is chosen."""

    def test_the_setting(self):
        for ini, ours in ((("rygar = false",), 0), (("rygar = false", "ai_drivers = modern", "ai_strength = 90"), 90)):
            with self.subTest(ini), game(3, ini=ini) as g:
                still(g, 3)
                g.step(60 * 6)
                ai = g.get_race_state()["ai"]
                self.assertEqual((ai["strength"], [c["drives"] for c in ai["cars"]]), (ours, [0] + [int(ours > 0)] * 2))

    def test_original(self):
        with game(3, ini=("rygar = true", "ai_drivers = original")) as g:
            still(g, 3)
            g.step(60 * 6)
            ai = g.get_race_state()["ai"]
            self.assertEqual((ai["strength"], [c["drives"] for c in ai["cars"]]), (0, [0, 0, 0]))


if __name__ == "__main__":
    os.chdir(Path(__file__).resolve().parents[2])
    unittest.main()
