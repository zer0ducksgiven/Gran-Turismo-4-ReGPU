#!/usr/bin/env python3
"""The computer's drivers in the game (docs/AI-DRIVERS.md): that they see the player and each other, race on wet and white roads, and
leave GT4's own as they were where those are asked for.

  tools/dev test ai      tools/dev test TestWhiteRoad      python3 tests/ai/test_drivers_e2e.py -v [Class…]
"""
import math
import os
import shutil
import struct
import sys
import tempfile
import time
import unittest
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1] / "rygar")]
from common import Track, launch, ready, run, still  # noqa: E402
from race_report import SPORT, report, show  # noqa: E402
import gt4_auto  # noqa: E402
import gt4_env  # noqa: E402


def spec(cars, course="autumn", **more):
    return {"course": course, "car": "nsx_r_02", "race": "am_sunday_0001", "opponents": [SPORT[i % len(SPORT)] for i in range(cars - 1)], "grid_cars": cars, "laps": 9, "skip_countdown": True, **more}


def game(cars=2, course="autumn", ini=("rygar = true", "rygar_off = weather"), env=None, hz=60, **more):
    return launch(direct_race=spec(cars, course, **more), hidden=True, speed=1.0, width=320, height=240, physics_hz=hz, clock_seed=42, ini_extra=list(ini),
                  extra_env={"GT4_RYGAR_SEED": "7", "GT4_RYGAR_TIME": "3", **(env or {})}, startup_timeout=60)


def points(g):
    line = g.get_ai_line()
    step = g.get_race_state()["course_length"] / len(line)
    return [dict(zip(("x", "z", "y", "minus", "plus", "curve"), p), s=i * step) for i, p in enumerate(line)]


def put_lane6(g, spline, pts, length, s, d_right, speed, car):
    """Place car at station s with offset d_right to the right of lane 6, aligned with lane 6."""
    s = s % length
    sp = min(spline, key=lambda p: abs(p["d"] - s))
    step = length / len(pts)
    i = int(s / step) % len(pts)
    p, q = pts[i], pts[(i + 1) % len(pts)]
    dx, dz = q["x"] - p["x"], q["z"] - p["z"]
    n = math.hypot(dx, dz) or 1.0
    rx, rz = -dz / n, dx / n
    g.teleport_car(car=car, distance=s, speed=0)
    g.step(1)
    y = g.get_race_state()["cars"][car]["pos"][1]
    g.teleport_car(car=car, x=p["x"] + rx * d_right, y=y, z=p["z"] + rz * d_right, heading=sp["heading"], speed=speed)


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


class TestInsideTurn(unittest.TestCase):
    """Side by side with the player on the inside of a turn: the computer's driver holds the outside instead of turning in."""

    def test_leaves_inside_room(self):
        with game(2, "autumn", opponents=["nsx_r_02"]) as g:
            still(g, 2)
            g.step(60 * 5)
            pts = points(g)
            length = g.get_race_state()["course_length"]
            spline = g.sample_course_spline(lane=6, step_m=5.0)["points"]
            # A clear left turn with room on both entry and outside (Autumn Ring's s ~ 713 bend)
            corner = next(p for p in pts if p["s"] > 550 and p["curve"] > .015 and p["minus"] + p["plus"] > 10)
            s_start = (corner["s"] - 55.0) % length
            put_lane6(g, spline, pts, length, s_start, -2.5, 26.0, car=0)
            put_lane6(g, spline, pts, length, s_start, 0.0, 26.0, car=1)
            g.step(2)
            before = g.get_race_state()["ai"]["contact_count"]
            g.set_spline(spline, car=0, max_speed=40.0, max_lat_accel=8.0, max_brake_decel=7.5)
            max_ai_out = 0.0
            for _ in range(45):
                g.step(6)
                st = g.get_race_state()
                max_ai_out = max(max_ai_out, st["ai"]["cars"][1]["d"])
            hits = [h for h in st["ai"]["contacts"][before:] if 0 in (h["a"], h["b"])]
            self.assertEqual(hits, [], f"bumped the inside player through the turn: {hits}")
            self.assertGreater(max_ai_out, 2.0, f"did not open an outside line (max d {max_ai_out:.2f} m)")
            self.assertEqual(st["rygar"]["penalties"], 0)


class TestStaysOnTheRoad(unittest.TestCase):
    """Side by side with the player into the turns of Autumn Ring, on either side of them: it leaves them room, but it doesn't leave the road for it.
    The drivers of 0.10.12 were over the edge for 6 % of the time, by up to 4 m."""
    ini = ("rygar = true", "rygar_off = weather,disqualification")

    def env(self):
        return {}

    def test_beside_the_player(self):
        with game(2, "autumn", opponents=["nsx_r_02"], laps=99, ini=self.ini, env=self.env()) as g:
            still(g, 2)
            g.step(60 * 5)
            pts = points(g)
            length = g.get_race_state()["course_length"]
            step = length / len(pts)
            spline = g.sample_course_spline(lane=6, step_m=5.0)["points"]
            looks, over, worst = 0, 0, (0.0,)
            for turn in (240, 601, 653, 1354, 2255, 2547):  # (where each begins)
                start = int((turn - 70) / step)
                room = pts[start - 1:start + 4]
                left, right = max(-p["minus"] for p in room) + 1.2, min(p["plus"] for p in room) - 1.2
                # as fast as both can still slow down for what comes
                speed = min(45.0, *(math.sqrt(9 * min(1 / max(abs(pts[start + n]["curve"]), 1e-4), 900) + 12 * n * step) for n in range(60)))
                for side in (-1, 1):  # the player's, of it
                    middle = min(max(.1 * side, left + 1.45), right - 1.45)
                    put_lane6(g, spline, pts, length, start * step, middle + side * 1.45, speed, car=0)
                    put_lane6(g, spline, pts, length, start * step, middle - side * 1.45, speed, car=1)
                    g.step(1)
                    g.set_spline(g.offset_spline(spline, side * .8), car=0, max_speed=60, max_lat_accel=8.8, max_brake_decel=8.0)
                    for look in range(100):
                        g.step(4)
                        if look < 15:
                            continue  # (it has just been put there)
                        me = g.get_race_state()["ai"]["cars"][1]
                        at = pts[int(me["s"] / step) % len(pts)]
                        out = max(-at["minus"] - (me["d"] - .9), me["d"] + .9 - at["plus"])
                        looks, over, worst = looks + 1, over + (out > .3), max(worst, (round(out, 2), turn, side))
                    g.clear_spline(0)
            print(f"over the edge in {over} of {looks} looks, at most by {worst[0]} m (the turn at {worst[1:]})")
            self.assertLess(over, looks * .02)
            self.assertLess(worst[0], 1.2)


class TestStaysOnTheRoadNoMods(TestStaysOnTheRoad):
    """The same with no mod but these drivers: the track's limits, which Rygar Edition judges by, are there for them all the same."""
    ini = ("rygar = false", "vspec = false", "ai_drivers = modern")


class WithMods:
    """With all of them: Rygar Edition, Z-tune with Spec II's content, and an installed mod."""

    def setUp(self):
        image = gt4_env.specii()[0]
        if image is None:
            self.skipTest("no Spec II 1.10 image")
        self.mods = Path(tempfile.mkdtemp(prefix="gt4_ai_mods."))
        self.addCleanup(shutil.rmtree, self.mods, True)
        for path, text in {"mod.ini": "name = Grid Cup\nformat = 2\n[feature:cup]\nname = A cup\nevents = events\n",
                           "events/gridcup.ini": "[event]\ntitle = Grid Cup\nleague = beginner\n[race1]\ncourse = tsukuba\nlaps = 1\n"}.items():
            file = self.mods / "Grid Cup" / path
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text)
        self.ini = ("rygar = true", "rygar_off = weather,disqualification", "vspec = true", f"specii_image = {gt4_auto.to_wine_path(image)}")

    def env(self):
        return {"GT4_MODS_DIR": gt4_auto.to_wine_path(self.mods)}


class TestStaysOnTheRoadMods(WithMods, TestStaysOnTheRoad):
    """And with every mod."""


class TestOvertakes(unittest.TestCase):
    """Four faster cars behind a player who holds the racing line of Suzuka at 85 % of a good pace, from five places of the course: within a minute
    most of them are by, without running into the player. Of 0.10.12's drivers 4 of the 20 were."""
    ini = ("rygar = true", "rygar_off = weather,disqualification")

    def env(self):
        return {}

    def test_a_slower_player(self):
        with game(5, "suzuka", laps=99, ini=self.ini, env=self.env()) as g:
            still(g, 5)
            g.step(60 * 5)
            length = g.get_race_state()["course_length"]
            spline = g.sample_course_spline(lane=6, step_m=5.0)["points"]
            past, hits = [], 0
            for start in range(5):
                g.clear_spline(0)
                for i in range(5):
                    put_lane6(g, spline, spline, length, 300 + start * length / 5 - 16 * i, 0, 22, car=i)
                g.set_spline(spline, car=0, max_speed=75 * .85, max_lat_accel=8.5 * .85, max_brake_decel=7 * .85)
                g.step(1)
                state = g.get_race_state()
                touches = state["ai"]["contact_count"]
                where = [car["course_v"] for car in state["cars"]]
                ahead = [(v - where[0] + length / 2) % length - length / 2 for v in where]  # of the player, in metres
                for _ in range(60):
                    g.step(60)
                    state = g.get_race_state()
                    now = [car["course_v"] for car in state["cars"]]
                    went = [(a - b + length / 2) % length - length / 2 for a, b in zip(now, where)]
                    ahead, where = [a + w - went[0] for a, w in zip(ahead, went)], now
                past.append(sum(a > 0 for a in ahead[1:]))
                new = state["ai"]["contact_count"] - touches
                hits += sum(0 in (c["a"], c["b"]) for c in state["ai"]["contacts"][-new:]) if new else 0
            print(f"by after a minute: {past} of 4 each, {hits} touches with the player")
            self.assertGreaterEqual(sum(past), 8)
            self.assertLessEqual(hits, 4)


class TestOvertakesNoMods(TestOvertakes):
    """The same with no mod but these drivers."""
    ini = ("rygar = false", "vspec = false", "ai_drivers = modern")


class TestOvertakesMods(WithMods, TestOvertakes):
    """And with every mod."""


class TestOldReplays(unittest.TestCase):
    """Races with each of the drivers there have been: a replay from then has to find them (GT4_AI_VERSION)."""

    def test_each_has_its_own(self):
        with tempfile.TemporaryDirectory() as folder:
            raced = [trace(Path(folder) / f"v{v}", frames=900, cars=4, env={"GT4_AI_VERSION": str(v)}) for v in (1, 2, 3)]
        self.assertEqual([(strength, drives) for _, strength, drives in raced], [(100, [0, 1, 1, 1])] * 3)
        self.assertEqual(len({b"".join(map(b"".join, cars)) for cars, _, _ in raced}), 3, "two of them drove the same race")


class TestYieldFaster(unittest.TestCase):
    """A faster player approaching from behind: the slower AI moves smoothly off the racing line."""

    def test_yields_racing_line(self):
        with game(2, "suzuka", opponents=["today_g_85"]) as g:
            still(g, 2)
            g.step(60 * 5)
            pts = points(g)
            length = g.get_race_state()["course_length"]
            spline = g.sample_course_spline(lane=6, step_m=5.0)["points"]
            straight = next(pts[i]["s"] for i in range(50, len(pts) - 60)
                            if all(abs(pts[i + k]["curve"]) < .002 and pts[i + k]["minus"] + pts[i + k]["plus"] > 9 for k in range(55)))
            put_lane6(g, spline, pts, length, straight + 50.0, 0.0, 22.0, car=1)
            put_lane6(g, spline, pts, length, straight, 0.0, 40.0, car=0)
            g.step(2)
            before = g.get_race_state()["ai"]["contact_count"]
            g.set_spline(spline, car=0, max_speed=55.0, max_lat_accel=8.5, max_brake_decel=8.0)
            max_ai_d, passed = 0.0, False
            for _ in range(50):
                g.step(6)
                st = g.get_race_state()
                a0, a1 = st["ai"]["cars"][0], st["ai"]["cars"][1]
                ds = a1["s"] - a0["s"]
                if ds > length * .5:
                    ds -= length
                if ds < -length * .5:
                    ds += length
                max_ai_d = max(max_ai_d, abs(a1["d"]))
                if ds < -10.0:
                    passed = True
                    break
            hits = [h for h in st["ai"]["contacts"][before:] if 0 in (h["a"], h["b"])]
            self.assertTrue(passed, "the faster player did not get past")
            self.assertGreaterEqual(max_ai_d, 2.0, f"AI stayed on the racing line (max |d| {max_ai_d:.2f} m)")
            self.assertEqual(hits, [], f"contact while yielding: {hits}")
            self.assertEqual(st["rygar"]["penalties"], 0)


class TestPitEntry(unittest.TestCase):
    """A computer car coming in for a pit stop on Motegi Super Speedway lines up on the pit-entry side instead of yielding or
    swinging wide away from it, so it makes the pit entrance cleanly even with the player right behind."""
    ini = ("rygar = true", "rygar_off = weather,disqualification")

    def env(self):
        return {}

    def test_oval_pit_entry(self):
        BODY, PILOT = 0x104, 0x14
        with game(2, "oval", car="minolta_toyota_88cv_89", race="pr_gtworld_1002", opponents=["_787b_91"], laps=99,
                  ini=self.ini, env=self.env()) as g:
            still(g, 2)
            g.step(60 * 3)
            st = g.get_race_state()
            length = st["course_length"]
            pts = points(g)
            spline = g.sample_course_spline(lane=6, step_m=5.0)["points"]
            ai_addr = st["cars"][1]["addr"]
            p0_addr = st["cars"][0]["addr"]

            cases = [
                ("alone", 1300.0, 0.0, 80.0, None, 4.0),
                ("player_behind_s1675", 1675.0, 0.0, 72.0, (1659.0, -2.0, 82.0), 5.0),
                ("player_behind_s1750", 1750.0, 0.0, 72.0, (1738.0, -2.0, 80.0), 5.0),
                ("player_behind_s1850", 1850.0, 0.0, 72.0, (1838.0, -2.0, 80.0), None),
                ("wide_approach", 1700.0, 12.0, 70.0, None, 3.0),
                ("slow_player_ahead", 1650.0, 0.0, 75.0, (1680.0, -1.5, 50.0), 3.0),
            ]
            for name, s1, d1, v1, p0, max_gate_d in cases:
                with self.subTest(name):
                    g.clear_spline(0)
                    put_lane6(g, spline, pts, length, s1, d1, v1, car=1)
                    if p0 is None:
                        put_lane6(g, spline, pts, length, 100.0, 0.0, 0.0, car=0)
                        g.set_car_control(car=0, brake=1.0)
                    else:
                        ps, pd, pv = p0
                        put_lane6(g, spline, pts, length, ps, pd, pv, car=0)
                        g.write_mem(p0_addr + BODY + 0x4AC, struct.pack("<h", 2))
                        g.set_spline(g.offset_spline(spline, pd), car=0, max_speed=pv + 15.0, max_lat_accel=16.0, max_brake_decel=14.0)
                    g.write_mem(ai_addr + BODY + 0x467, bytes([0]))
                    g.write_mem(ai_addr + PILOT + 0x1C, bytes([6]))
                    g.write_mem(ai_addr + PILOT + 0x21, bytes([6]))
                    g.write_mem(ai_addr + PILOT + 0x2C, struct.pack("<f", 0.0))
                    g.write_mem(ai_addr + BODY + 0x4AC, struct.pack("<h", 1))
                    g.write_mem(ai_addr + BODY + 0x4B1, bytes([0x0C]))
                    before = g.get_race_state()["ai"]["contact_count"]
                    prev_ph, gate_d, entered, aborted = 0, None, False, False
                    for k in range(500):
                        g.step(2)
                        st = g.get_race_state()
                        ph = g.read_mem(ai_addr + BODY + 0x467, 1)[0]
                        fl = g.read_mem(ai_addr + BODY + 0x4B1, 1)[0]
                        if prev_ph == 0 and ph == 2:
                            gate_d = st["ai"]["cars"][1]["d"]
                        if prev_ph == 2 and ph == 0:
                            aborted = True
                            break
                        if ph == 3 or (ph == 2 and (fl & 0x10) and k > 15):
                            entered = True
                            break
                        prev_ph = ph
                    hits = [h for h in st["ai"]["contacts"][before:] if 0 in (h["a"], h["b"])]
                    self.assertFalse(aborted, f"{name}: aborted pit entry (gate_d={gate_d})")
                    self.assertTrue(entered, f"{name}: did not reach pit lane (gate_d={gate_d})")
                    self.assertEqual(hits, [], f"{name}: contact with player: {hits}")
                    if max_gate_d is not None:
                        self.assertIsNotNone(gate_d)
                        self.assertLess(gate_d, max_gate_d, f"{name}: too wide at pit gate (d={gate_d:.2f} m)")
            g.clear_spline(0)


class TestPitEntryNoMods(TestPitEntry):
    """The same with no mod but these drivers."""
    ini = ("rygar = false", "vspec = false", "ai_drivers = modern")


class TestPitEntryMods(WithMods, TestPitEntry):
    """And with every mod."""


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
