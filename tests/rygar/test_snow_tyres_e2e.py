#!/usr/bin/env python3
"""Rygar Edition's snow tyres (docs/RYGAR-EDITION-PLAN.md): what they hold, the pit stop that changes to them and back, and when the
computer's drivers choose them. Buying them and entering a race on them: test_snow_tyres_career_e2e.py.

  tools/dev test TestSnowTyreGrip      python3 tests/rygar/test_snow_tyres_e2e.py -v [Class…]
"""
import re
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import logged  # noqa: E402
from test_weather_e2e import Race, sky  # noqa: E402

SPORTS, SNOW = 4, 12  # GT4's kinds: sports medium, and snow
WHITE, DRY = sky(3, 5), sky(3, 1)
BODY = 0x104


class Pits:
    """A race's tyres and pit lane, read from its bytes: for a test with the game's client g and the course as track."""

    def read(self, addr, form):
        return struct.unpack("<" + form, self.g.read_mem(addr, struct.calcsize("<" + form)))

    def at(self, car=0):
        return self.g.get_race_state()["cars"][car]["addr"]

    def fitted(self, car=0):
        conductor, = self.read(self.at(car) + 4, "I")
        return self.read(conductor + 0xFB20 + car * 2, "BB")

    def in_the_pits(self, car=0):
        """0: racing; 2 the way in, 3 its box, 4 the way out."""
        return self.read(self.at(car) + BODY + 0x467, "B")[0]

    def laps(self, n):
        """The race's length: GT4's Sunday Cup has two."""
        race, = self.read(self.read(self.at() + 4, "I")[0], "I")
        self.g.write_mem(race, struct.pack("<i", n))

    def grip(self):
        """What the car's tyres hold where it stands, along and across, the four wheels' mean."""
        car = self.at()
        self.track.put(300, 0, 20)
        self.g.step(20)
        return sum(sum(self.read(car + 0x164 + w * 0xEC + 0x54, "ff")) for w in range(4)) / 8


    def lane(self):
        """A place in the pit lane before its gate, as a computer driver's car comes through there."""
        g, ai = self.g, self.at(1)
        g.write_mem(ai + BODY + 0x4B1, bytes([12]))  # (it wants to come in)
        self.track.put(4200, 0, 30, car=1)
        for _ in range(500):
            g.step(4)
            if self.read(ai + BODY + 0x4B1, "B")[0] & 16:
                g.step(8)
                place = g.get_race_state()["cars"][1]
                g.step(600)  # (it is out of the way)
                return place
        self.fail("no car in the pit lane")

    def key(self, *buttons):
        for b in buttons:
            self.g.set_input(buttons=[b], replace=True)
            self.g.step(4)
            self.g.clear_inputs()
            self.g.step(12)

    def stop_for(self, place, *keys):
        """In at that place, the menu's front and rear tyres by these keys each, and out of the box again."""
        g = self.g
        g.teleport_car(car=0, x=place["pos"][0], y=place["pos"][1], z=place["pos"][2], heading=place["yaw"], speed=22)
        for _ in range(300):  # (its box can be the last)
            g.step(5)
            if self.read(self.at() + BODY + 0x4B8, "H")[0] & 16:  # it waits for the order
                break
        else:
            self.fail("no pit stop menu")
        g.step(60)
        self.key("up", "up", "up", "up", *keys, "down", *keys, "down", "down", "down", "cross")
        g.step(20)
        order = self.read(self.at() + BODY + 0x64E, "BB")
        for _ in range(300):
            g.step(10)
            if self.in_the_pits() == 4:
                break
        else:
            self.fail(f"not out of its box: {self.in_the_pits()}")
        return order


class Tyres(Pits, Race):
    """A race whose cars all start on one kind of tyre (GT4_RYGAR_TYRES)."""
    ini = ("rygar = true", "rygar_off = penalties,disqualification")


class TestSnowTyreGrip(unittest.TestCase):
    """Far more on snow than sports tyres, and less on tarmac: what the wheels hold, and the metres to a standstill."""

    def on(self, kind, weather):
        class One(Tyres):
            settings, env = {"car": "m3_04"}, {**weather, "GT4_RYGAR_TYRES": str(kind)}
        One.setUpClass()
        try:
            race = One()
            race.lap()
            self.assertEqual(race.fitted(), (kind, kind), "the tyres are not on")
            return race.grip(), race.stop()
        finally:
            One.doClassCleanups()

    def test_snow_and_tarmac(self):
        (hold, stop), (hold_snow, stop_snow) = self.on(SPORTS, WHITE), self.on(SNOW, WHITE)
        print(f"on snow: sports {hold:.3f}, {stop} frames to a stop; snow tyres {hold_snow:.3f}, {stop_snow}")
        self.assertGreater(hold_snow, hold * 1.3)
        self.assertLess(stop_snow, stop * .85)
        (hold, stop), (hold_snow, stop_snow) = self.on(SPORTS, DRY), self.on(SNOW, DRY)
        print(f"dry: sports {hold:.3f}, {stop} frames to a stop; snow tyres {hold_snow:.3f}, {stop_snow}")
        self.assertLess(hold_snow, hold * .95)
        self.assertGreater(stop_snow, stop * 1.1)


class TestPitStopForSnowTyres(Tyres):
    """The player's own stop, in a car that GT4 has no snow tyres for: they are in the menu's lists after the last sports tyre, go on
    both axles, and come off again at the next stop."""
    settings = {"course": "grandvalley", "car": "m3_04", "ini": Tyres.ini}
    env = {**WHITE, "GT4_RYGAR_TYRES": str(SPORTS)}

    def test_there_and_back(self):
        self.lap()
        self.laps(9)
        self.assertEqual(self.fitted(), (SPORTS, SPORTS))
        place = self.lane()
        self.assertEqual(self.stop_for(place, "right", "right"), (SNOW, SNOW), "the menu's order")
        self.assertEqual(self.fitted(), (SNOW, SNOW))
        hold = self.grip()
        self.assertEqual(self.stop_for(place, "left", "left"), (SPORTS, SPORTS), "the menu begins at the last order")
        self.assertEqual(self.fitted(), (SPORTS, SPORTS))
        self.assertGreater(hold, self.grip() * 1.3)


class Drivers(Tyres):
    """The computer's own cars on a course with a pit lane, watched until somebody has been in or the time is over."""
    cars, count = 4, 9

    def race(self, seconds, until=lambda kinds: False):
        self.laps(self.count)
        kinds = [self.fitted(i) for i in range(self.cars)]
        self.first, self.visits, inside = list(kinds), [0] * self.cars, [False] * self.cars
        for _ in range(int(seconds * 60 / 120)):
            self.g.step(120)
            for i in range(1, self.cars):
                here = self.in_the_pits(i) in (2, 3, 4)
                self.visits[i] += here and not inside[i]
                inside[i] = here
                kinds[i] = self.fitted(i)
            if until(kinds) and not any(inside):
                break
        for line in logged(self.g, "tyres:"):
            print("   ", re.sub(r"^.*tyres:", "tyres:", line))
        return kinds


class TestDriversStopForSnow(Drivers):
    """All on sports tyres on a white road: each comes in once, and goes on on snow tyres."""
    settings = {"course": "grandvalley", "ini": Tyres.ini, "opponents": ["nsx_r_02"] * 3}
    env = {**WHITE, "GT4_RYGAR_TYRES": str(SPORTS)}

    def test_each_once(self):
        kinds = self.race(420, lambda k: all(a == (SNOW, SNOW) for a in k[1:]))
        self.assertEqual(self.first, [(SPORTS, SPORTS)] * 4)
        self.assertEqual(kinds[1:], [(SNOW, SNOW)] * 3)
        self.assertEqual(self.visits[1:], [1] * 3)
        self.assertEqual(kinds[0], (SPORTS, SPORTS), "nobody chooses for the player")
        self.race(60)
        self.assertEqual(self.visits[1:], [0] * 3, "in again with the right tyres on")


class TestDriversStopForTheDry(Drivers):
    """All on snow tyres on a dry road: they go back to the tyres they came with."""
    settings = {**TestDriversStopForSnow.settings}
    env = {**DRY, "GT4_RYGAR_TYRES": str(SNOW)}

    def test_each_once(self):
        kinds = self.race(420, lambda k: all(a != (SNOW, SNOW) for a in k[1:]))
        self.assertEqual(self.first, [(SNOW, SNOW)] * 4)
        self.assertTrue(all(a == b and a <= 5 for a, b in kinds[1:]), kinds)
        self.assertEqual(self.visits[1:], [1] * 3)


class TestDriversStayOut(Drivers):
    """The same white road with two laps to go: a stop costs more than it wins, and nobody comes in."""
    settings, env, count = TestDriversStopForSnow.settings, TestDriversStopForSnow.env, 2

    def test_nobody(self):
        kinds = self.race(300)
        self.assertEqual((kinds[1:], self.visits[1:]), ([(SPORTS, SPORTS)] * 3, [0] * 3))


class TestDriversStartOnSnowTyres(Drivers):
    """A road that is white from the start: they are on snow tyres on the grid, and the player on the car's own."""
    settings, env = TestDriversStopForSnow.settings, WHITE

    def test_the_grid(self):
        self.g.step(10)
        kinds = [self.fitted(i) for i in range(self.cars)]
        self.assertEqual(kinds[1:], [(SNOW, SNOW)] * 3)
        self.assertLessEqual(max(kinds[0]), 5)


class TestDriversStartOnTheirOwn(Drivers):
    """In the rain, and with the feature off in the snow: the tyres each car comes with."""
    settings, env = {**TestDriversStopForSnow.settings, "ini": ("rygar = true", "rygar_off = penalties,disqualification,snow_tyres")}, WHITE

    def test_the_grid(self):
        self.g.step(10)
        self.assertLessEqual(max(max(self.fitted(i)) for i in range(self.cars)), 5)


class TestDriversInTheRain(TestDriversStartOnTheirOwn):
    settings, env = TestDriversStopForSnow.settings, sky(3, 3)


if __name__ == "__main__":
    unittest.main(verbosity=2)
