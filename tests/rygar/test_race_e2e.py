#!/usr/bin/env python3
"""Rygar Edition's rules in the running game: penalties, track limits, disqualification, the cups' starts.

  python3 tests/rygar/test_race_e2e.py [-v] [Test...]     (each class has a game of its own: they can run side by side)
"""
import math
import struct
import time
import unittest

from common import CONE, CONTACT, IMPACT, LIMITS, NONE, WALL, Track, logged, race, ready, run, still


class Race(unittest.TestCase):
    settings = {}
    cars = 2

    @classmethod
    def setUpClass(cls):
        cls.inst = race(cars=cls.cars, **cls.settings)
        cls.g = cls.inst.client
        cls.start = still(cls.g, cls.cars)
        cls.track = Track(cls.g)

    @classmethod
    def tearDownClass(cls):
        cls.inst.close()

    def state(self):
        return self.g.get_race_state()["rygar"]

    def settle(self, d=100.0):
        """In the middle of the road, any penalty over."""
        self.track.put(d, 0, 0)
        run(self.g, 700, lambda s: s["rygar"]["reason"] == NONE)
        self.assertEqual(self.state()["reason"], NONE)
        return self.state()["penalties"]


class TestLimits(Race):
    settings = {"hz": 60}

    def test_1_the_cup_stands_and_has_its_rules(self):
        self.assertEqual(self.start["start_type_used"], 2)
        self.assertEqual((self.state()["penalty_s"], self.state()["dq_tenths"]), (5, 60))
        self.assertGreater(self.state()["road_triangles"], 0)

    def test_2_on_the_road_nothing(self):
        n = self.settle()
        for d in range(100, 2900, 200):
            self.track.put(d, 0, 10)
            self.g.step(20)
        self.assertEqual(self.state()["penalties"], n)

    def test_3_four_wheels_out_once_until_one_is_back(self):
        n = self.settle(200)
        self.track.put(200, 13, 12)
        st = run(self.g, 60, lambda s: s["rygar"]["reason"])
        self.assertEqual(st["rygar"]["reason"], LIMITS)
        self.assertEqual(st["rygar"]["penalties"], n + 1)
        self.track.put(200, 13, 3)
        run(self.g, 420, step=30)  # still out there when it is over: no second one
        self.assertEqual(self.state()["reason"], NONE)
        self.assertEqual(self.state()["penalties"], n + 1)
        self.track.put(200, 0, 3)
        self.g.step(20)
        self.track.put(200, 13, 3)
        run(self.g, 60, lambda s: s["rygar"]["reason"])
        self.assertEqual(self.state()["penalties"], n + 2)

    def test_4_the_penalty_lasts_its_seconds(self):
        self.settle(200)
        self.track.put(200, 13, 5)
        run(self.g, 60, lambda s: s["rygar"]["reason"], step=1)
        frames = 0
        while self.state()["reason"] and frames < 400:
            self.g.step(5)
            frames += 5
        self.assertAlmostEqual(frames, 300, delta=10)

    def test_5_a_push_from_behind(self):
        n = self.settle(100)
        self.track.put(108, 0, 0, car=1)
        self.track.put(100, 0, 9)
        st = run(self.g, 90, lambda s: s["rygar"]["penalties"] > n, step=1)
        self.assertEqual(st["rygar"]["last_reason"], CONTACT)
        self.assertEqual(self.state()["out"], 0)

    def test_6_a_wall(self):
        n = self.settle(300)
        self.track.put(300, 0, 20, turn=1.2)
        seen = []
        run(self.g, 400, lambda s: seen.append(s["rygar"]["last_reason"]) or s["rygar"]["out"], step=5)
        self.assertIn(WALL if WALL in seen else LIMITS, seen)  # (the run-off comes first; the wall counts when that is over)
        self.assertGreater(self.state()["penalties"], n)


class TestLimits360(TestLimits):
    settings = {"hz": 360}


class TestPylons(Race):
    """A pylon costs time once: the first time it is hit, and nothing when another car has knocked it onto the road before (a player's
    report from Infineon: seconds lost on the later laps for what the computer's cars had left there)."""
    settings = {"course": "infineon_nascar", "race": "am_spider_0003", "hz": 60}

    def pylons(self):
        """Where each of the course's movable objects is by now (RigidBodyManager: its first body; a body: the next one, its place at +0x10)."""
        word = lambda at: struct.unpack("<I", self.g.read_mem(at, 4))[0]  # noqa: E731
        out, body = {}, word(word(word(0x6D6060) + 12) + 8)
        while body:
            raw = self.g.read_mem(body, 0x1C)
            out[body], body = struct.unpack_from("<3f", raw, 0x10), struct.unpack_from("<I", raw)[0]
        return out

    def nearest(self, at):
        return min(self.track.points, key=lambda p: math.hypot(p["x"] - at[0], p["z"] - at[2]))

    def hit(self, pylon, car=0):
        """The car drives into it, wherever it lies, from 5 m before it (they stand 10 m apart); the penalties after that."""
        was = self.pylons()[pylon]
        p = self.nearest(was)
        q = self.track.points[self.track.points.index(p) + 1]
        h = math.atan2(q["x"] - p["x"], q["z"] - p["z"])
        self.g.teleport_car(car=car, x=was[0] - math.sin(h) * 5, y=p["y"], z=was[2] - math.cos(h) * 5, heading=p["heading"], speed=8)
        now = was
        for _ in range(60):
            self.g.step(1)
            was, now = now, self.pylons()[pylon]
            if math.dist(now, was) > 0.06:  # (in a frame; one that still rolls is slower)
                break
        else:
            self.fail(f"the car missed the pylon at {was}")
        self.g.step(2)
        n = self.state()["penalties"]
        self.track.put(100 if car else 300, 0, 0, car=car)  # (out of the way, on the road)
        self.g.step(180)  # (it comes to rest)
        return n

    def row(self):
        """Three that stand beside the road, from the row's end: what is knocked on does not reach another. (The last one stands before a wall)"""
        beside = sorted((self.nearest(at)["d"], k) for k, at in self.pylons().items() if math.dist(at, [self.nearest(at)[c] for c in "xyz"]) < 4)
        return [k for _, k in beside[-2:-5:-1]]

    def test_once_each(self):
        self.track.put(100, 0, 0, car=1)
        n = self.settle(300)
        first, second, third = self.row()
        self.assertEqual(self.hit(first, car=1), n)  # the computer's car knocks it over
        self.assertEqual(self.hit(first), n)  # and the player drives over it
        self.assertEqual(self.hit(second), n + 1)  # one that still stands
        self.assertEqual(self.state()["last_reason"], CONE)
        self.assertEqual(self.settle(300), n + 1)
        self.assertEqual(self.hit(second), n + 1)  # a lap later
        self.assertEqual(self.settle(300), n + 1)
        self.assertEqual(self.hit(third), n + 2)
        self.assertEqual(self.state()["out"], 0)


class TestPylonsWithoutTheMod(TestPylons):
    """GT4 lets pylons be."""
    settings = {**TestPylons.settings, "ini": ("rygar = false", "vspec = false")}

    def test_once_each(self):
        self.track.put(100, 0, 0, car=1)
        for pylon in list(self.row())[:2]:
            for _ in range(2):
                self.assertEqual(self.hit(pylon), 0)
        self.assertEqual((self.state()["penalty_s"], self.state()["last_reason"]), (0, NONE))


class TestDisqualified(Race):
    settings = {"hz": 60}

    def test_a_hard_wall(self):
        self.g.step(600)
        self.track.put(300, 0, 45, turn=1.2)
        st = run(self.g, 200, lambda s: s["rygar"]["out"], step=1)
        self.assertEqual(st["rygar"]["out"], 1)
        self.assertEqual(st["rygar"]["last_reason"], IMPACT)
        self.assertGreater(st["rygar"]["peak_cg"], 600)
        self.g.step(2)
        self.assertEqual([c["rank"] for c in self.g.get_race_state()["cars"]], [2, 1])
        self.g.step(170)
        events = self.g.get_events()
        self.assertEqual(self.g.get_race_state()["cars"][0]["rank"], 2)
        self.g.step(60)
        self.assertTrue(any("disqualified" in l for l in logged(self.g)), events)


class TestDisqualified360(TestDisqualified):
    settings = {"hz": 360}


class TestDisqualifiedBigGrid(TestDisqualified):
    settings = {"hz": 60, "ini": ("rygar = true", "grid_cars = 16")}
    cars = 16

    def test_a_hard_wall(self):
        self.g.step(600)
        self.track.put(300, 0, 45, turn=1.2)
        st = run(self.g, 200, lambda s: s["rygar"]["out"], step=1)
        self.assertEqual(st["rygar"]["out"], 1)
        self.g.step(2)
        ranks = [c["rank"] for c in self.g.get_race_state()["cars"]]
        self.assertEqual(ranks[0], 16)
        self.assertEqual(sorted(ranks), list(range(1, 17)))


class TestOptions(Race):
    settings = {"ini": ("rygar = true", "rygar_penalty_s = 9", "rygar_dq_g = 12", "rygar_off = start_types")}

    def test_numbers_and_switches(self):
        self.assertEqual((self.state()["penalty_s"], self.state()["dq_tenths"]), (9, 120))
        self.assertEqual(self.start["start_type_used"], 0)


class TestPlayersStart(Race):
    settings = {"start_type": "rolling"}

    def test_the_players_choice_wins(self):
        self.assertNotEqual(self.start["start_type_used"], 2)  # (0: Autumn Ring rolls by itself)


class TestOff(Race):
    settings = {"ini": ("rygar = false",)}

    def test_nothing(self):
        self.assertEqual(self.start["start_type_used"], 0)
        self.track.put(200, 13, 12)
        run(self.g, 60)
        self.track.put(300, 0, 45, turn=1.2)
        run(self.g, 200)
        st = self.state()
        self.assertEqual([st[k] for k in ("reason", "penalties", "out", "last_reason", "penalty_s", "dq_tenths", "road_triangles")], [0] * 7)
        self.assertEqual(logged(self.g), [])


class TestRally(Race):
    settings = {"course": "capri", "race": "rh_capri_e_0001"}

    def test_gt4s_own_rules(self):
        self.assertEqual((self.state()["penalty_s"], self.state()["dq_tenths"]), (0, 0))


class TestBeginnerWear(unittest.TestCase):
    """The Beginner hall's races burn no fuel; the Professional hall's do, and so do the Beginner's without the feature."""
    def burnt(self, event, *ini):
        inst = race(race=event, ini=("rygar = true", *ini), speed=8.0)
        g = inst.client
        try:
            ready(g)
            g.set_speed(8.0)
            g.set_car_control(car=0, throttle=1.0, brake=0.0, steer=0.0)
            time.sleep(4)  # (half a minute of the race)
            car = g.get_race_state()["cars"][0]
            return car["fuel_max"] - car["fuel"]
        finally:
            inst.close()

    def test_fuel(self):
        self.assertEqual(self.burnt("am_ff_0001"), 0)
        self.assertGreater(self.burnt("am_ff_0001", "rygar_off = beginner_wear"), 0)
        self.assertGreater(self.burnt("pr_clubman_0001"), 0)


if __name__ == "__main__":
    unittest.main()
