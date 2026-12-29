#!/usr/bin/env python3
"""Z-tune's simulated engine (src/hal/engine_synth.cpp) is heard over the tyres, the wind and the rain as GT4's own is: a little louder, and with as
much over 2 kHz, where those are; on the car and from behind it, as sold and tuned. It stands in the course: walls on their side, a tunnel all round. Switched off, or without Z-tune, GT4's recordings are what is heard.

  python3 tests/rygar/test_engine_sounds_e2e.py -v

The game measures it itself (GT4_ENGINE_LOG): its recording of the car's engine, which the simulated one takes the place of, and what is
played there, every second and weighted as the ear hears. So these games run at the speed of time.
"""
import re
import time
import unittest

from common import Track, race

SECOND = re.compile(r"GT4's (-[\d.]+) dB peak.*?played (-[\d.]+) dB.* turned down (\d+),.* gas ([\d.]+) rpm (\d+), bangs (\d+), pops (\d+).* eye ([\d.]+) m(?:.* played (-[\d.]+) dB of the whole)?")
BUMPER, CHASE = 0, 2
# A V12, a small four, a turbocharged six and a race car: GT4's recordings are up to 10 dB apart from car to car, so it is their middle that counts
CARS = "zonda_c12s_gmv_02", "civic_sir2_95", "supra_rz_97", "impreza_wrc_03"


def drive(car, view, parts=None, seconds=18):
    """[(GT4's dB, what is played, the throttle, the eye's distance, what of it is over 2 kHz, dB)], a second each, without those with a bang in them"""
    env = {"GT4_ENGINE_LOG": "1", "GT4_ENGINE_ANY": "1", **({"GT4_ENGINE_PARTS": str(parts)} if parts is not None else {})}
    inst = race(course="tsukuba", car=car, cars=1, ini=("rygar = true", "vspec = true", "evo_on = engine_sounds"), env=env, speed=1.0, camera=view, laps=3)
    with inst as g:
        g.wait_for_race(timeout=60, min_cars=1)
        g.set_car_ai(0, mode="ai")
        time.sleep(seconds)
        log = inst.log_path.read_text(errors="replace")
    found = [tuple(float(x or -99) for x in m.groups()) for m in map(SECOND.search, log.splitlines()) if m]
    return [(gt4, played, gas, eye, over) for gt4, played, _, gas, rpm, bangs, pops, eye, over in found[1:] if not bangs + pops and rpm > 2500]


class Heard:
    VIEW = CHASE

    def test_heard_as_gt4s_is(self):
        apart, over = {}, {}
        for car in CARS:
            with self.subTest(car=car):
                s = drive(car, self.VIEW)
                self.assertGreater(len(s), 5, "seconds of the engine heard")
                self.assertTrue(all((eye < 3) == (self.VIEW == BUMPER) for *_, eye, _ in s), "the view asked for")
                apart[car] = sum(played - gt4 for gt4, played, *_ in s) / len(s)
                power = [o for _, _, gas, _, o in s[3:] if gas > .5]  # (its first seconds are to find out what it is short of)
                self.assertGreater(len(power), 2, "seconds under power")
                over[car] = sum(power) / len(power)
        print("louder, dB:", {k: round(v, 1) for k, v in apart.items()}, "over 2 kHz, dB:", {k: round(v, 1) for k, v in over.items()}, flush=True)
        self.assertEqual(len(apart), len(CARS))
        for car in CARS:
            self.assertTrue(-2 < apart[car] < 6, f"{car}: {apart[car]:.1f} dB louder than GT4's own")
            self.assertTrue(-16 < over[car] < -8, f"{car}: {over[car]:.1f} dB of it is over 2 kHz")
        self.assertTrue(0.5 < sum(apart.values()) / len(apart) < 4, f"dB louder than GT4's own, all cars together: {apart}")


class TestOnTheCar(Heard, unittest.TestCase):
    VIEW = BUMPER


class TestFromBehind(Heard, unittest.TestCase):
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


class TestItsPlace(unittest.TestCase):
    """High Speed Ring: what the course gives back of the engine (src/hal/engine_walls.h, engine_course.h; the tunnel: engine_space.h)"""
    PLACE = re.compile(r"played (-[\d.]+) dB peak.*roofed ([\d.]+),.*walls (-[\d.]+) dB, ([\d.]+) m x([\d.]+) and ([\d.]+) m x([\d.]+)")

    def test_walls_and_the_tunnel(self):
        inst = race(course="highspeedring", car="zonda_c12s_gmv_02", cars=1, ini=("rygar = true", "vspec = true", "evo_on = engine_sounds"), env={"GT4_ENGINE_LOG": "1", "GT4_ENGINE_ANY": "1"}, speed=1.0, camera=CHASE, laps=3)
        with inst as g:
            g.wait_for_race(timeout=60, min_cars=1)

            def heard():
                return [tuple(float(x) for x in m.groups()) for m in map(self.PLACE.search, inst.log_path.read_text(errors="replace").splitlines()) if m]

            track, at = Track(g), {}
            g.set_car_control(0, throttle=1.0, brake=1.0)
            for name, d, off in ("inside", 2660, 0), ("to the left", 2660, 3), ("to the right", 2660, -3), ("outside", 2300, 0):
                x, _, z, h = track.at(d, off)
                g.teleport_car(car=0, distance=d, speed=0)
                time.sleep(.2)
                y = g.get_race_state()["cars"][0]["pos"][1]
                g.teleport_car(car=0, x=x, y=y, z=z, heading=h, speed=0)
                n = len(heard())
                g.wait_until(lambda: len(heard()) >= n + 4, timeout=10, poll=.2, desc="four seconds there")
                at[name] = heard()[n + 3]
        print(at, flush=True)
        for name in ("inside", "to the left", "to the right"):
            self.assertGreater(at[name][1], .9, name)  # the roof: the tunnel's own echo, and the walls' none
            self.assertLess(at[name][2], at["outside"][2] - 10, name)
        self.assertLess(at["outside"][1], .1)
        self.assertTrue(-28 < at["outside"][2] - at["outside"][0] < -5, at["outside"])  # (a rail and a far wall)
        # three metres to a side: that wall is nearer by as much, the other farther
        self.assertLess(at["to the left"][3], at["to the right"][3] - 4)
        self.assertGreater(at["to the left"][5], at["to the right"][5] + 4)


class TestSwitchedOff(unittest.TestCase):
    def test_gt4s_own(self):
        for ini in (("rygar = false", "vspec = false"), ("rygar = true", "vspec = true"),
                    ("rygar = true", "vspec = true", "evo_on = engine_sounds", "evo_off = engine_sounds")):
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
