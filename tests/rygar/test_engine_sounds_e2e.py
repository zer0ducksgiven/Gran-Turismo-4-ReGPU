#!/usr/bin/env python3
"""Z-tune's simulated engine (src/hal/engine_synth.cpp) is as loud as GT4's own: on the car and from behind it, as sold and tuned. Switched off,
or without Z-tune, GT4's recordings are what is heard.

  python3 tests/rygar/test_engine_sounds_e2e.py -v

The game measures both itself (GT4_ENGINE_LOG): its recording of the car's engine, which the simulated one takes the place of, and what is
played there, every second and weighted as the ear hears. So these games run at the speed of time.
"""
import re
import time
import unittest

from common import race

SECOND = re.compile(r"GT4's (-[\d.]+) dB.* played (-[\d.]+) dB.* turned down (\d+),.* rpm (\d+), bangs (\d+), pops (\d+).* eye ([\d.]+) m")
BUMPER, CHASE = 0, 2
# A V12, a small four, a turbocharged six and a race car: GT4's recordings are up to 10 dB apart from car to car, so it is their middle that counts
CARS = "zonda_c12s_gmv_02", "civic_sir2_95", "supra_rz_97", "impreza_wrc_03"


def drive(car, view, parts=None, seconds=14):
    """[(GT4's dB, what is played, how often it was turned down, the eye's distance)], a second each, without those with a bang in them"""
    env = {"GT4_ENGINE_LOG": "1", "GT4_ENGINE_ANY": "1", **({"GT4_ENGINE_PARTS": str(parts)} if parts is not None else {})}
    inst = race(course="tsukuba", car=car, cars=1, ini=("rygar = true", "vspec = true"), env=env, speed=1.0, camera=view, laps=3)
    with inst as g:
        g.wait_for_race(timeout=60, min_cars=1)
        g.set_car_ai(0, mode="ai")
        time.sleep(seconds)
        log = inst.log_path.read_text(errors="replace")
    found = [tuple(map(float, m.groups())) for m in map(SECOND.search, log.splitlines()) if m]
    return [(gt4, played, down, eye) for gt4, played, down, rpm, bangs, pops, eye in found[1:] if not bangs + pops and rpm > 2500]


class Loudness:
    VIEW = CHASE

    def test_as_loud_as_gt4s(self):
        apart = {}
        for car in CARS:
            with self.subTest(car=car):
                s = drive(car, self.VIEW)
                self.assertGreater(len(s), 5, "seconds of the engine heard")
                self.assertTrue(all((eye < 3) == (self.VIEW == BUMPER) for *_, eye in s), "the view asked for")
                apart[car] = sum(played - gt4 for gt4, played, *_ in s) / len(s)
                self.assertLess(abs(apart[car]), 4, f"{car}: dB from GT4's own")
        print({k: round(v, 1) for k, v in apart.items()}, flush=True)
        self.assertEqual(len(apart), len(CARS))
        self.assertLess(abs(sum(apart.values()) / len(apart)), 1.5, f"dB from GT4's own, all cars together: {apart}")


class TestOnTheCar(Loudness, unittest.TestCase):
    VIEW = BUMPER


class TestFromBehind(Loudness, unittest.TestCase):
    VIEW = CHASE


class TestTuned(unittest.TestCase):
    def test_no_quieter_than_as_sold(self):
        """A racing exhaust's sharp pulses must not have it turned down below the car as sold"""
        level = {}
        for parts in (0, 3):
            s = drive("supra_rz_97", BUMPER, parts)
            self.assertGreater(len(s), 5)
            level[parts] = sum(played - gt4 for gt4, played, *_ in s) / len(s)
        print({k: round(v, 1) for k, v in level.items()}, flush=True)
        self.assertGreater(level[3], level[0] - 0.5)


class TestSwitchedOff(unittest.TestCase):
    def test_gt4s_own(self):
        for ini in (("rygar = false", "vspec = false"), ("rygar = true", "vspec = true", "evo_off = engine_sounds")):
            with self.subTest(ini=ini):
                inst = race(course="tsukuba", car="civic_sir2_95", cars=1, ini=ini, env={"GT4_ENGINE_LOG": "1"}, speed=4.0)
                with inst as g:
                    g.wait_for_race(timeout=60, min_cars=1)
                    time.sleep(3)
                    log = inst.log_path.read_text(errors="replace")
                self.assertIn("sound: a car's engine is", log)
                self.assertNotIn("engine synth", log)


if __name__ == "__main__":
    unittest.main()
