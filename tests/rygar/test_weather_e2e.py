#!/usr/bin/env python3
"""Rygar Edition's weather and night in the running game: its clock, the grip, the noises, the picture, the menus' forecast.

  python3 tests/rygar/test_weather_e2e.py [-v] [Test...]     (tests/rygar/side_by_side.sh runs the classes two at once)
"""
import math
import re
import struct
import sys
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import career  # noqa: E402
import test_career_e2e as menus  # noqa: E402
from common import ROOT, Track, logged, race, ready, run, still  # noqa: E402
import gt4_env  # noqa: E402
from gt4_auto import to_wine_path  # noqa: E402

DAWN, MORNING, NOON, DUSK, NIGHT = range(1, 6)  # GT4_RYGAR_TIME and _SKY (src/game/include/rygar_weather.h)
CLEAR, CLOUDS, RAIN, STORM, SNOW, FOG = range(1, 7)
# (a folder for each class that runs by itself, as tools/dev test has them: two at a time, some with pictures of one name)
SHOTS = ROOT / "build" / "rygar" / "weather" / "_".join(a for a in sys.argv[1:] if a.startswith("Test"))


def sky(time_=0, sky_=0, seed=5, **more):
    return {"GT4_RYGAR_SEED": str(seed), "GT4_RYGAR_TIME": str(time_), "GT4_RYGAR_SKY": str(sky_), **more}


def light(path):
    """The mean light of a picture's upper and lower half, 0..255."""
    from PIL import Image
    im = Image.open(path).convert("L")
    w, h = im.size
    def mean(box):
        hist = im.crop(box).histogram()
        return sum(i * n for i, n in enumerate(hist)) / sum(hist)
    return mean((0, int(h * .12), w, h // 3)), mean((0, int(h * .55), w, int(h * .85)))


def shaders(g, meanwhile=lambda: None):
    """Waits for the light's shaders: after a change to them each game compiles them, 7 s alone and longer beside another."""
    end = time.monotonic() + 45
    while time.monotonic() < end and not logged(g, "envlight: shaders"):
        meanwhile()
        time.sleep(0.2)


class Race(unittest.TestCase):
    settings, env, cars = {}, {}, 2

    @classmethod
    def setUpClass(cls):
        # (the unattended car hits walls: that must not end its race)
        cls.inst = race(cars=cls.cars, env=cls.env, **{"ini": ("rygar = true", "rygar_off = penalties,disqualification"), **cls.settings})
        cls.addClassCleanup(cls.inst.close)
        cls.g = cls.inst.client
        cls.start = still(cls.g, cls.cars)
        cls.track = Track(cls.g)

    def weather(self):
        return self.g.get_race_state()["weather"]

    def lap(self):
        """Over the line: the clock of the weather starts there."""
        if self.g.get_race_state()["cars"][0]["lap"] < 1:
            self.track.put(self.track.length - 15, 0, 30)
            run(self.g, 180, lambda s: s["cars"][0]["lap"] >= 1)

    def wait(self, seconds):
        for _ in range(seconds // 10):
            self.g.step(600)

    def stop(self, d=100.0, off=0.0):
        """Frames from 40 m/s to a standstill, all brakes on."""
        self.g.set_car_control(0, throttle=0, brake=1.0)
        self.track.put(d, off, 40)
        n = 0
        while self.g.get_race_state()["cars"][0]["speed"] > 2 and n < 900:
            self.g.step(5)
            n += 5
        self.g.clear_inputs()
        return n

    def shaders(self):
        """Waits for the picture's: before them it is GT4's own, without a shadow."""
        end = time.monotonic() + 60  # (after a change to them they are compiled first: 15 s on a computer that is busy)
        while not logged(self.g, "envlight: shaders"):
            self.assertLess(time.monotonic(), end, "the picture's shaders are not ready")
            self.g.step(1)
            time.sleep(0.2)

    def picture(self, name, d=740.0):
        """The course there, once the picture's shaders are ready."""
        self.shaders()
        self.lap()
        self.g.step(120)  # (the screen has faded in)
        if self.cars > 1:
            self.track.put(d + 25, 2, 10, car=1)
        self.track.put(d, 0, 10)
        self.g.step(12)
        SHOTS.mkdir(parents=True, exist_ok=True)
        self.g.screenshot(str(SHOTS / f"{name}.png"))
        return light(SHOTS / f"{name}.png")

    def brightest(self, d, box):
        from PIL import Image
        self.picture(f"mast_{d}", d)
        return Image.open(SHOTS / f"mast_{d}.png").convert("L").resize((640, 448)).crop(box).getextrema()[1]


class TestStorm(Race):
    env = sky(NIGHT, STORM)

    def test_1_it_storms_from_the_grid(self):
        w = self.start["weather"]
        self.assertEqual((w["on"], w["lamps"], w["seed"], w["where"]), (1, 1, 5, 0))
        self.assertGreater(w["rain"], 600)
        self.assertGreater(w["road_triangles"], 0)
        self.assertEqual(w["wet_noise"], 1)

    def test_2_the_clock_runs_from_the_line(self):
        a = self.weather()["ms"]
        if self.g.get_race_state()["cars"][0]["lap"] < 1:
            self.g.step(60)
            self.assertEqual(self.weather()["ms"], a)
            self.assertEqual(a, 0)
        self.lap()
        a = self.weather()["ms"]
        self.g.step(120)
        self.assertAlmostEqual(self.weather()["ms"] - a, 2000, delta=20)

    def test_3_the_tyres_throw_the_water(self):
        self.track.put(300, 0, 25)
        self.g.step(20)
        self.assertEqual(self.weather()["splash"], 4)

    def test_4_it_takes_longer_to_stop(self):
        self.lap()
        self.wait(120)  # (the water gathers)
        n = self.stop()
        self.assertGreater(n, 200, n)  # (dry: 170, TestClear)
        self.assertLess(n, 300, n)

    def test_5_the_wet_road_grips_less_as_it_fills(self):
        self.lap()
        self.wait(20)
        self.assertGreaterEqual(self.weather()["wet"], 600)


class TestStorm360(TestStorm):
    settings = {"hz": 360}


class TestClear(Race):
    env = sky(NOON, CLEAR)

    def test_1_dry(self):
        w = self.start["weather"]
        self.assertEqual((w["on"], w["lamps"], w["rain"], w["wet"], w["snow"], w["wet_noise"]), (1, 0, 0, 0, 0, 0))

    def test_2_it_stops_as_gt4_does(self):
        self.lap()
        self.assertAlmostEqual(self.stop(), 170, delta=6)
        self.assertEqual(self.weather()["splash"], 0)


class TestSnow(Race):
    env = sky(MORNING, SNOW)

    def test_the_road_is_white(self):
        self.lap()
        self.wait(180)
        w = self.weather()
        self.assertGreater(w["snow"], 0)
        self.assertGreater(w["white"], 300)
        n = self.stop()
        self.assertGreater(n, 230, n)
        self.assertLess(n, 420, n)
        # it is GT4's own snow under the wheels: its noise and its spray
        self.track.put(300, 0, 25)
        self.g.step(20)
        w = self.weather()
        self.assertGreaterEqual(w["on_snow"], 3)
        self.assertEqual((w["snow_noise"], w["splash"]), (1, 0))


class TestDryHands(Race):
    """What a DualSense's triggers, the rumble and a wheel are told of the road (hal/iop_pad.cpp gt4_pad_feel)."""
    env, waits = sky(NOON, CLEAR, GT4_PSPAD_LOG="1"), 0

    def feel(self, throttle, brake, speed=30, slipping=False):
        """The last of a second and a half on the course so (or the last with the wheels spinning): the road, how much of it is snow,
        both triggers' effects."""
        before = len(logged(self.g, "pad: feel"))
        self.g.set_car_control(0, throttle=throttle, brake=brake)
        self.track.put(100, 0, speed)
        self.g.step(90)
        lines = [x for x in logged(self.g, "pad: feel")[before if slipping else 0:] if "brake" in x and not (slipping and re.search(r"slip \S+ \(0\.00\)", x))]
        self.assertTrue(lines, "nothing felt")
        line = lines[-1]
        self.g.clear_inputs()
        road, snow, *effect = map(float, re.search(r"road (\S+) snow (\S+),.*brake (\d+) (\d+) (\d+), throttle (\d+) (\d+) (\d+)", line).groups())
        return road, snow, effect[:3], effect[3:]

    def test_the_triggers(self):
        self.lap()
        self.wait(self.waits)
        self.told(*self.feel(0.3, 0))

    def told(self, road, snow, brake, throttle):
        self.assertEqual((road, snow), (0, 0))
        self.assertEqual((brake[:2], throttle[0]), ([1, 51], 5))  # (as without the mod: firm past a fifth, the throttle free)
        self.assertGreater(brake[2], 140)


class TestWetHands(TestDryHands):
    env, waits = sky(NOON, STORM, GT4_PSPAD_LOG="1"), 60

    def told(self, road, snow, brake, throttle):
        self.assertGreater(road, 0.5)
        self.assertEqual(snow, 0)
        self.assertGreater(brake[1], 80)
        self.assertLess(brake[2], 110)
        self.assertEqual(throttle[:2], [6, 60])  # (it flutters)
        _, _, _, slips = self.feel(1, 0, 4, slipping=True)
        self.assertEqual(slips[:2], [6, 60])
        self.assertLess(slips[2], 19)  # (the finger can hold it anywhere: lighter than a dry road's 19)


class TestDrizzle(Race):
    """A light rain wets the road and floods nothing: easier to drive in than the one wet road there was, on GT4's own wet tyres."""
    env = sky(seed=58, GT4_RYGAR_KIND="3", GT4_RYGAR_MINUTES="14", GT4_RYGAR_MONTH="7", GT4_RYGAR_DAY="5")  # (dry at the start, then a front)

    LEAST, MOST = .55, .85

    def grip(self):
        """What the road has left of a dry one's grip, the mean of a few places on both sides of it."""
        seen = []
        for d in (100, 400, 700, 1000, 1300, 1600):
            for off in (-2, 2):
                self.track.put(d, off, 25)
                self.g.step(2)
                w = self.weather()
                self.assertLessEqual(abs(w["here_off"]), 4)  # (the tyre's place on the lap is the game's own, to some metres)
                seen.append(w["here_grip"] / 1000)
        return sum(seen) / len(seen), max(seen) - min(seen)

    def test_the_road_gets_wet_little_by_little(self):
        self.lap()
        first, _ = self.grip()
        self.assertGreater(first, .99)
        story, apart = [(first, 0)], []
        while self.weather()["ms"] < 300000:
            self.wait(20)
            grip, places = self.grip()
            story.append((grip, self.weather()["film"]))
            apart.append(places)
        grips = [grip for grip, _ in story]
        self.assertLess(min(grips), self.MOST, story)  # (it does fall)
        self.assertGreater(min(grips), self.LEAST, story)
        between = [grip for grip in grips if .75 < grip < .97]
        self.assertGreaterEqual(len(between), 4, story)  # (it was dry or wet, with a few seconds between the two)
        for a, b in zip(grips, grips[1:]):
            self.assertLess(abs(a - b), .20, story)  # (20 seconds apart)
        self.assertGreater(max(apart), .05)  # (nor is it the same all over)


class TestFallingSnow(TestDrizzle):
    """A winter's front: the road whitens little by little, the ground beside it first."""
    env = sky(seed=142, GT4_RYGAR_KIND="3", GT4_RYGAR_MINUTES="14", GT4_RYGAR_MONTH="1", GT4_RYGAR_DAY="5")
    LEAST, MOST = .28, .82


class TestSleet(Race):
    """Around one degree both fall at once."""
    env = sky(seed=100, GT4_RYGAR_KIND="3", GT4_RYGAR_MINUTES="14", GT4_RYGAR_MONTH="1", GT4_RYGAR_DAY="5")

    def test_both(self):
        self.lap()
        both = 0
        for _ in range(12):
            self.wait(20)
            w = self.weather()
            both += w["rain"] > 20 and w["snow"] > 20
        self.assertGreaterEqual(both, 3)
        self.assertTrue(-10 <= self.weather()["degrees"] <= 40)  # (tenths)
        self.assertGreater(self.weather()["film"], 50)  # (it melts on the road, which gets wet)


class TestDryLine(Race):
    """After the rain the cars drive their line dry."""
    env, cars = sky(seed=40, GT4_RYGAR_KIND="3", GT4_RYGAR_MINUTES="14", GT4_RYGAR_MONTH="7", GT4_RYGAR_DAY="5"), 6

    def test_the_line_dries_first(self):
        self.lap()
        drier, wet = [], 0
        while self.weather()["ms"] < 420000 and len(drier) < 6:
            self.wait(20)
            if self.weather()["rain"] or not self.weather()["film"]:
                continue
            wet += 1
            on, off = [], []
            for d in range(100, int(self.track.length) - 100, 250):
                self.track.put(d, 0, 20)
                self.g.step(1)
                aside = self.weather()["here_line"] / 100
                sign = -1 if aside > 0 else 1
                for to, films in ((-aside, on), (sign * 4, off)):  # (4 m further from the line than here)
                    self.track.put(d, to, 20)
                    self.g.step(1)
                    w = self.weather()
                    if abs(w["here_line"]) < 150 or abs(w["here_line"]) > 300:
                        films.append((abs(w["here_line"]) / 100, w["here_film"]))
            line, beside = [f for a, f in on + off if a < 1.5], [f for a, f in on + off if a > 3]
            self.assertTrue(line and beside, (on, off))
            drier.append((sum(line) / len(line)) / max(1, sum(beside) / len(beside)))
        self.assertTrue(drier, "it never stopped raining")
        self.assertLess(min(drier), .8, drier)


class TestTheWetRoadSeen(Race):
    """The picture has the water where the tyres have it: a shower over a part of the lap, its film drawn as red (GT4_ENV_DEBUG=1)."""
    env, cars = sky(seed=320, GT4_RYGAR_KIND="3", GT4_RYGAR_MINUTES="14", GT4_RYGAR_MONTH="7", GT4_RYGAR_DAY="5", GT4_ENV_DEBUG="1"), 1

    def test_the_same_water(self):
        from PIL import Image
        self.shaders()
        self.lap()
        while self.weather()["film"] < 200 and self.weather()["ms"] < 600000:  # (the mean of the lap; until the shower is there)
            self.wait(10)
        SHOTS.mkdir(parents=True, exist_ok=True)
        felt, seen = [], []
        for k in range(24):
            self.track.put(self.track.length * k / 24, 0, 5)
            self.g.step(3)
            felt.append(self.weather()["here_film"] / 1000)
            self.g.screenshot(str(SHOTS / "mask.png"))
            im = Image.open(SHOTS / "mask.png").convert("RGB").resize((160, 112)).crop((50, 84, 110, 110))
            road = [r for r, _, b in im.getdata() if b > 200]
            seen.append(sum(road) / len(road) / 255 if road else None)
        pairs = [(a, b) for a, b in zip(felt, seen) if b is not None]
        self.assertGreater(len(pairs), 12)
        dry, wet = [b for a, b in pairs if a < .01], [b for a, b in pairs if a > .3]
        self.assertTrue(dry and wet, pairs)  # (nothing is so all round the lap)
        self.assertLess(max(dry), .15, pairs)
        self.assertGreater(min(wet), .25, pairs)


class TestSnowyHands(TestDryHands):
    env, waits = sky(MORNING, SNOW, GT4_PSPAD_LOG="1"), 180

    def told(self, road, snow, brake, throttle):
        self.assertGreater(road, 0.7)
        self.assertGreater(snow, 0.7)
        self.assertGreater(brake[1], 90)
        self.assertLess(brake[2], 90)
        self.assertEqual(throttle[0], 6)


class TestTunnel(Race):
    """High Speed Ring's tunnel in a storm: outside the road is wet and it pours, inside it is dry and nothing falls."""
    env, cars, wheels = sky(NOON, STORM), 1, "splash"
    settings = {"course": "highspeedring", "race": "am_sunday_0003", "scale": 2.0}
    INSIDE, OUTSIDE = (2620, 2650), (2300, 3100)

    def falls(self, d):
        """The part of the picture's middle that changes in a moment while the car stands there: the drops, the flakes."""
        from PIL import Image, ImageChops
        self.track.put(d, 0, 0)
        self.g.set_car_control(0, throttle=0, brake=1.0)
        self.g.step(90)
        seen = []
        for i in range(2):
            path = SHOTS / f"{type(self).__name__}_{d}_{i}.png"
            self.g.screenshot(str(path))
            im = Image.open(path).convert("L")
            w, h = im.size
            seen.append(im.crop((w // 5, h * 3 // 10, w * 4 // 5, h * 11 // 20)))
            self.g.step(4)
        self.g.clear_inputs()
        return sum(ImageChops.difference(*seen).histogram()[25:]) / (seen[0].width * seen[0].height)

    def test_1_the_road(self):
        for d in (*self.INSIDE, *self.OUTSIDE):
            self.track.put(d, 0, 25)
            self.g.step(14)
            self.assertEqual(self.weather()[self.wheels], 4 if d in self.OUTSIDE else 0, d)
        self.assertTrue(logged(self.g, "of its road under a roof"))

    def test_2_the_air(self):
        self.picture(type(self).__name__, 2300.0)  # (its shaders are ready)
        out, inside = [self.falls(d) for d in self.OUTSIDE], [self.falls(d) for d in self.INSIDE]
        self.assertGreater(min(out), .001, (out, inside))
        self.assertLess(sum(inside), sum(out) / 4, (out, inside))

    def test_3_no_curtain(self):
        """The rain and the mist outside do not hang in there, seen from within."""
        self.picture(type(self).__name__, 2640)
        ceiling, wall = mean(SHOTS / f"{type(self).__name__}.png", (20, 20, 600, 80), (60, 200, 120, 230))
        self.assertLess(ceiling, 32)  # (18; 48 with a curtain)
        self.assertLess(wall, 58)  # (37; 83)


class TestTunnelInTheSnow(TestTunnel):
    env, wheels = sky(NOON, SNOW), "on_snow"


class TestVault(Race):
    """Grand Valley East's tunnel is a vault: no snow lies along its walls and none is blown through them."""
    settings, env, cars = {"course": "grandvalley_east"}, sky(NOON, SNOW), 1

    def test_no_snow_in_it(self):
        self.picture("vault", 1866)
        left, right, road = mean(SHOTS / "vault.png", (10, 180, 150, 330), (540, 120, 630, 250), (330, 235, 420, 270))
        self.assertLess(max(left, right, road), 60)  # (snow is over 150)
        self.track.put(300, 0, 10)
        self.g.step(20)
        self.assertGreaterEqual(self.weather()["on_snow"], 3)


class TestTunnelBesideAWall(Race):
    """Route 5's ceiling reaches past the ground's end: a wall all the same, and no snow lies along it."""
    settings, env, cars = {"course": "route5"}, sky(NOON, SNOW), 1

    def test_no_snow_along_it(self):
        self.picture("route5", 440)
        self.assertLess(max(mean(SHOTS / "route5.png", (30, 330, 130, 400))), 130)  # (lamps light it; snow is over 170)


class TestLowCeiling(Race):
    """Monaco's tunnel has nothing over its ceiling: no flakes are in the air right under it."""
    settings, env, cars = {"course": "montecarlo"}, sky(NOON, SNOW), 1

    def test_no_flakes(self):
        from PIL import Image
        self.picture("monaco", 1670)
        ceiling = Image.open(SHOTS / "monaco.png").convert("L").resize((640, 448)).crop((270, 118, 480, 175))
        self.assertLess(ceiling.getextrema()[1], 90)


class TestCarOnTheWetRoad(Race):
    """A car far away through a long lens stands on the wet road, down to its tyres: none of it is taken for the road."""
    env = sky(NOON, STORM, GT4_ENV_DEBUG="1")  # (the picture is the road's mask: red where it is wet, blue where it is road)
    settings = {"course": "highspeedring", "race": "am_sunday_0003", "scale": 2.0}

    def test_none_of_it_is_road(self):
        from PIL import Image
        self.picture(type(self).__name__, 300.0)
        d, away = 300.0, 110.0
        self.track.put(2000.0, 0, 0, car=1)
        self.track.put(d, 0, 0)
        self.g.set_car_control(0, throttle=0, brake=1.0)
        self.g.step(120)
        x, y, z, _ = self.track.at(d)
        ex, ey, ez, _ = self.track.at(d + away)
        self.g.set_camera((ex, ey + 2, ez), (x, y, z), fov=4)
        self.g.step(4)
        path = SHOTS / f"{type(self).__name__}.png"
        self.g.screenshot(str(path))
        im = Image.open(path).convert("RGB")
        w, h = im.size
        # the hole it leaves in the road: as wide as the car, and at its foot two tyres with the road between them
        rows = [sum(max(im.getpixel((c, r))) < 60 for c in range(w * 2 // 5, w * 3 // 5)) for r in range(h * 2 // 5, h * 3 // 5)]
        wide, foot = max(rows), [n for n in rows if n][-3:]
        self.assertGreater(wide, w // 20, rows)
        self.assertTrue(all(0 < n < wide * .5 for n in foot), rows)


class TestSpray(Race):
    """What the tyres throw up on a course GT4 has no rain or snow on: a light mist, no black blots and no brown dust."""
    env, place = sky(NOON, STORM), 1500.0
    settings = {"course": "highspeedring", "race": "am_sunday_0003", "scale": 1.0}

    def test_it_is_light(self):
        from PIL import Image, ImageChops
        self.picture(type(self).__name__, 300.0)
        d = self.place
        self.track.put(300.0, 0, 0, car=1)
        ex, ey, ez, _ = self.track.at(d + 10, 9)
        x, y, z, _ = self.track.at(d + 10)
        seen = []
        self.g.step(400)  # (the race's title goes)
        self.g.set_car_control(0, throttle=1.0, brake=0.0)
        self.track.put(d - 20, 0, 45)
        self.g.set_camera((ex, ey + 3, ez), (x, y + .5, z), fov=35)
        for i in range(2):  # a car has gone over it; then the road alone, the car standing a little further
            self.g.step(500 if i else 50)
            path, still = SHOTS / f"{type(self).__name__}_{i}.png", None
            for _ in range(5):  # (the darkest of a few: without what falls)
                self.g.step(2)
                self.g.screenshot(str(path))
                im = Image.open(path).convert("RGB")
                w, h = im.size
                im = im.crop((w * 3 // 10, h * 3 // 10, w * 8 // 10, h * 3 // 4))
                still = ImageChops.darker(still, im) if still else im
            seen.insert(0, still)
            self.g.set_car_control(0, throttle=0, brake=1.0)
        self.g.clear_camera()
        size = seen[0].width * seen[0].height
        lighter = sum(ImageChops.subtract(seen[1], seen[0]).convert("L").histogram()[8:]) / size
        darker = sum(ImageChops.subtract(seen[0], seen[1]).convert("L").histogram()[24:]) / size
        self.assertGreater(lighter, .03, darker)  # (5 to 36 % of the picture, a twentieth of a percent without spray; none of it blacker)
        self.assertLess(darker, lighter / 20, lighter)


class TestSprayOfSnow(TestSpray):
    env = sky(NOON, SNOW)


class Pictures(Race):
    """The light of every hour, on a course painted at noon."""
    expect = None

    def test_the_light(self):
        self.assertEqual(self.start["weather"]["on"], 1)
        up, down = self.picture(type(self).__name__)
        lo, hi, dlo, dhi = self.expect
        self.assertTrue(lo <= up <= hi, f"sky and trees {up:.0f}, road {down:.0f}")
        self.assertTrue(dlo <= down <= dhi, f"sky and trees {up:.0f}, road {down:.0f}")
        self.assertFalse(logged(self.g, "envlight: error"))


class TestNoon(Pictures):
    env, expect = sky(NOON, CLEAR), (88, 110, 54, 70)  # (GT4's own: 97 and 62, TestOff)


class TestNight(Pictures):
    env, expect = sky(NIGHT, CLEAR), (8, 70, 8, 80)


def mean(path, *boxes):
    """The mean light of each part of a picture of 640 x 448, 0..255."""
    from PIL import Image
    im = Image.open(path).convert("L").resize((640, 448))
    out = []
    for box in boxes:
        hist = im.crop(box).histogram()
        out.append(sum(i * n for i, n in enumerate(hist)) / sum(hist))
    return out


class TestBeams(Race):
    """A clean car's headlights light the road well ahead at night. The dirtier the car, the weaker they are, down to a third of it and no
    further; each car's by its own dirt."""
    settings, env, cars, D = {"course": "grandvalley"}, sky(NIGHT, CLEAR), 2, 2200
    DIRT = 0x6DC + 0xC  # of an entrant: its wear, and there the dirt, 0 to .8

    def beam(self, name, own, other=0.0):
        """The light on the road left and right of the car, once the cars are that dirty."""
        cars = self.g.get_race_state()["cars"]
        for car, dirt in zip(cars, (own, other)):
            self.g.write_mem(car["addr"] + self.DIRT, struct.pack("<f", dirt))
        self.track.put(self.D + 25, 2, 10, car=1)
        self.track.put(self.D, 0, 10)
        self.g.step(12)
        SHOTS.mkdir(parents=True, exist_ok=True)
        self.g.screenshot(str(SHOTS / f"beam_{name}.png"))
        return sum(mean(SHOTS / f"beam_{name}.png", (130, 250, 225, 290), (420, 250, 520, 290))) / 2

    def test_dirt(self):
        self.shaders()
        self.lap()
        self.g.step(240)  # (the screen has faded in)
        clean, some, worse, worst, other = (self.beam(*of) for of in (("clean", 0), ("some", .3), ("worse", .6), ("worst", .8), ("other", 0, .8)))
        seen = dict(clean=clean, some=some, worse=worse, worst=worst, other=other)
        self.assertGreater(clean, 55, seen)  # (67; 34 before)
        self.assertLess(some, clean * .92, seen)  # (57)
        self.assertLess(worse, some * .9, seen)  # (42)
        self.assertGreater(worst, 32, seen)  # (42: no weaker than all were)
        self.assertLess(abs(worst - worse), 2, seen)
        self.assertGreater(other, clean * .93, seen)  # (the one ahead is dirty, not this)


class TestACarIsRoundInABeam(Race):
    """A car in the headlights of the one behind it is lit as the round body it is (report 149: "very blocky"). Each flat triangle of its mesh
    was lit by itself: bright patches with straight edges, and where the light ends a row of dashes."""
    NSX = "takata_dome_nsx_03"
    settings, env, cars = {"course": "new_fisco", "car": NSX, "opponents": [NSX], "scale": 2.0}, sky(NIGHT, CLEAR), 2
    TOLD = "the cars' own directions"

    def quarter(self, name):
        """Its rear corner, where the light ends, at 1280 x 896: how many points differ from the next but one by more than the light of a
        round body does, and how bright it is there and on the tail."""
        from PIL import Image
        self.track.put(400, 2, 10, car=1)
        self.track.put(409, 0, 10)
        self.g.step(6)
        (x, y, z), a, b = self.g.get_race_state()["cars"][0]["pos"], self.track.at(400), self.track.at(420)
        long_ = math.hypot(b[0] - a[0], b[2] - a[2])
        dx, dz = (b[0] - a[0]) / long_, (b[2] - a[2]) / long_
        self.g.set_camera((x - dx * 5 - dz * 2.2, y + 1.6, z - dz * 5 + dx * 2.2), (x, y + .4, z), fov=30)
        self.g.step(3)
        SHOTS.mkdir(parents=True, exist_ok=True)
        path = SHOTS / f"{type(self).__name__}_{name}.png"
        self.g.screenshot(str(path))
        self.g.clear_camera()
        im = Image.open(path).convert("L")
        self.assertEqual(im.size, (1280, 896))
        part = im.crop((690, 560, 780, 660))
        p, (w, h) = part.load(), part.size
        return sum(abs(p[i + 2, k] - p[i, k]) > 12 for k in range(h) for i in range(w - 2)), part.getextrema()[1], mean(path, (100, 250, 280, 300))[0]

    def test_1_its_rear_corner(self):
        self.shaders()
        self.g.step(300)
        steps, most, tail = seen = self.quarter("beam")
        self.assertGreater(tail, 60, seen)  # (the lamps behind do shine on it)
        self.assertGreater(most, 12, seen)  # (25: and round its corner)
        self.assertLess(steps, 15, seen)  # (0; it was 148)
        self.assertTrue(logged(self.g, self.TOLD))
        self.assertFalse(logged(self.g, "envlight: error"))


class TestACarIsRoundInABeamWithMods(TestACarIsRoundInABeam):
    """The same with all else that there is: Z-tune, Spec II where its image is, and an installed mod."""
    SPECII = gt4_env.specii()[0]
    settings = {**TestACarIsRoundInABeam.settings, "ini": ("rygar = true", "vspec = true", "rygar_off = penalties,disqualification", *([f"specii_image = {to_wine_path(SPECII)}"] if SPECII else []))}
    env = {**TestACarIsRoundInABeam.env, "GT4_MODS_DIR": to_wine_path(ROOT / "docs" / "sample-mod")}

    def test_0_they_are_there(self):
        for what in ("mods: longer sundays: on", *(("specii",) if self.SPECII else ())):
            self.assertTrue([l for l in self.g.get_logs(3000) if what in str(l).lower()], what)


class TestACarInABeamOfGT4(TestACarIsRoundInABeam):
    """Without Rygar Edition there is no such light, and nothing is drawn for it."""
    settings = {**TestACarIsRoundInABeam.settings, "ini": ("rygar = false", "vspec = false")}

    def test_1_its_rear_corner(self):
        self.g.step(300)
        self.assertGreater(self.quarter("gt4")[2], 60)  # (102: it is day there)
        self.assertFalse(logged(self.g, self.TOLD))
        self.assertFalse(logged(self.g, "envlight"))


class TestFarTrees(Race):
    """GT4 draws far trees over the sky without a depth: the sky must not show through them."""
    settings, env, cars = {"course": "tsukuba"}, sky(NOON, CLOUDS), 1

    def test_they_are_whole(self):
        self.picture("far_trees", 1500)
        trees, = mean(SHOTS / "far_trees.png", (20, 150, 190, 170))
        self.assertLess(trees, 65)  # (49 as in GT4's own picture; 93 half see-through)


class TestPaintedHills(Race):
    """Mid-Field's hills are painted in the photograph of its sky, without a mark: they stay when the sky changes."""
    settings, env, cars = {"course": "midfield"}, sky(NOON, CLOUDS), 1

    def test_they_are_there(self):
        self.picture("painted_hills", self.track.length * .62)
        hill, above, trees, below = mean(SHOTS / "painted_hills.png", (544, 134, 632, 142), (544, 98, 632, 110), (560, 152, 632, 160), (560, 168, 632, 176))
        self.assertLess(hill, above * .55)
        self.assertGreater(trees, below * .6)  # (no step at the horizon, no black)
        self.assertLess(trees, below * 1.5)


class TestMastInTheWetRoad(Race):
    """A floodlight mast mirrored in the wet road is a pale streak, not a white sheet beside the car."""
    settings, env, cars = {"course": "tsukuba"}, sky(DAWN, RAIN, seed=7), 1

    def test_no_white_sheet(self):
        from PIL import Image
        name = type(self).__name__
        self.picture(name, 112.0)
        hist = Image.open(SHOTS / f"{name}.png").convert("L").resize((640, 448)).crop((420, 210, 640, 397)).histogram()
        self.assertLess(sum(hist[170:]) / sum(hist), .03)  # (it was .24)


class TestTripleScreen(Race):
    """The side screens look another way than the camera (hal/triple.h): the lit ground goes on over their edges."""
    env, cars = sky(NIGHT, CLEAR), 1
    settings = {"course": "tsukuba", "ini": ("rygar = true", "rygar_off = penalties,disqualification", "triple = true")}

    def test_it_goes_on(self):
        from PIL import Image
        shaders(self.g, lambda: self.g.step(1))
        self.g.step(120)
        self.track.put(200, 0, 10)
        self.g.set_speed(1)  # (a set of screens is shown only while the race runs)
        self.g.resume()
        time.sleep(.5)
        path = SHOTS / f"{type(self).__name__}.png"
        SHOTS.mkdir(parents=True, exist_ok=True)
        self.g.screenshot(str(path), source="window")
        self.g.pause()
        im = Image.open(path).convert("L").resize((1920, 360))
        def ground(x):
            hist = im.crop((x, 230, x + 50, 350)).histogram()
            return sum(i * n for i, n in enumerate(hist)) / sum(hist)
        for edge in (640, 1280):
            side, middle = sorted((ground(edge - 55), ground(edge + 5)))
            self.assertGreater(side, middle * .7)


class TestSunByDay(Race):
    """GT4's sun, its rays and its shine on the road: at Motegi the road runs right at it (the player's picture of 22:03)."""
    settings, env, cars = {"course": "motegi"}, sky(NOON, CLEAR), 1

    def views(self):
        """The sky where the sun is, and the road below it."""
        def word(at):
            return int.from_bytes(self.g.read_mem(at, 4), "little")
        scene = word(word(word(0x6D6060) + 4) + 0x80)
        self.assertTrue(word(scene + 0x10) & 0x400)  # (the course has one)
        up, round_ = (math.radians(a) for a in struct.unpack("<2f", self.g.read_mem(scene + 0x9DC, 8)))
        way = -math.sin(round_) * math.cos(up), math.sin(up), math.cos(round_) * math.cos(up)
        self.picture("sun_road", 4545)
        x, y, z = self.g.get_race_state()["cars"][0]["pos"]
        out = []
        for name, high, aim in (("sun_sky", 25, way), ("sun_road", 1.2, (way[0], 0, way[2]))):
            eye = x + way[0] * 3, y + high, z + way[2] * 3
            self.g.set_camera(eye, [e + a * 100 for e, a in zip(eye, aim)], fov=60)
            self.g.set_speed(1)  # (the rays want a race that runs: stepped, they blink, as GT4's test of what hides them comes late)
            self.g.resume()
            time.sleep(1)
            self.g.screenshot(str(SHOTS / f"{type(self).__name__}_{name}.png"))
            self.g.pause()
            box = (300, 204, 340, 244) if high > 2 else (120, 250, 520, 400)
            out += mean(SHOTS / f"{type(self).__name__}_{name}.png", box)
        return out

    def test_the_sun(self):
        sun, road = self.views()
        self.assertGreater(sun, 220)
        self.assertGreater(road, 80)


class TestNoSunAtNight(TestSunByDay):
    env = sky(NIGHT, CLEAR)

    def test_the_sun(self):
        sun, road = self.views()
        self.assertLess(sun, 100)
        self.assertLess(road, 25)  # (13; with the shine 41)


class TestNoSunBehindClouds(TestNoSunAtNight):
    """And none behind a storm by day."""
    env = sky(NOON, STORM)

    def test_the_sun(self):
        self.assertLess(self.views()[0], 200)


class TestSeattleAtNight(Race):
    """A night is dark, the headlights lay a pool of light on the road and not a grey sheet up to its edges, and the shadows GT4 has
    painted for its sun are gone (the player's pictures of 23:00)."""
    settings, env, cars = {"course": "seattle"}, sky(NIGHT, CLEAR), 1

    def test_1_the_sky(self):
        up, _ = self.picture("night_street", 300)
        self.assertLess(up, 45)  # (30; it was 60)
        self.assertGreater(up, 12)  # (but not black)

    def test_2_the_road(self):
        self.picture("night_viaduct", 3500)
        path = SHOTS / "night_viaduct.png"
        far, near, side = mean(path, (130, 240, 190, 252), (200, 240, 300, 250), (560, 285, 630, 300))
        self.assertLess(far, 47)  # (40; 18 with weaker beams, and once 57, as light as in the middle)
        self.assertGreater(near, 1.35 * far)  # (1.6; it was 1.15)
        self.assertGreater(near, 5 * side)
        above, shadow, below = mean(path, (140, 268, 160, 273), (140, 282, 160, 287), (140, 298, 160, 303))
        self.assertGreater(shadow, (above + below) / 2)  # (a stripe of the viaduct's shadow lay there)

    def test_3_the_painted_shadows(self):
        self.assertTrue(logged(self.g, "painted shadows are taken away"))


class TestShadowsOfTheSun(Race):
    """Real shadows by day: the grandstand's lies on the left of the main straight in the morning, on the right at noon."""
    settings, cars = {"course": "seattle"}, 1
    WHEN = ROOT / "build" / "rygar" / "weather" / "minute.txt"  # (the picture's hour alone)
    env = sky(NOON, CLEAR, GT4_ENV_LIVE=to_wine_path(WHEN))

    @classmethod
    def setUpClass(cls):
        cls.hour(9)
        super().setUpClass()

    @classmethod
    def hour(cls, h):
        cls.WHEN.parent.mkdir(parents=True, exist_ok=True)
        cls.WHEN.write_text(f"{h * 60} 0 0 0 0")

    def test_they_go_round(self):
        sides = {}
        for h in (9, 12):
            self.hour(h)
            time.sleep(0.3)
            self.picture(f"shadow_{h}", 3780)
            left, right = mean(SHOTS / f"shadow_{h}.png", (60, 310, 150, 350), (480, 300, 580, 330))
            sides[h] = left / right
        self.assertLess(sides[9], 0.85, sides)  # (0.75; painted ones 1.4 at any hour)
        self.assertGreater(sides[12], 1.0, sides)  # (1.1)


class SunOf(Race):
    """A course with the hour of its picture set as the test wants it."""
    cars, COURSE, START = 1, "", 720
    ini, more, SPECII = ("rygar = true", "rygar_off = penalties,disqualification"), {}, gt4_env.specii()[0]

    @classmethod
    def setUpClass(cls):
        if not cls.COURSE:
            raise unittest.SkipTest("for others")
        cls.settings = {"course": cls.COURSE, "ini": cls.ini}
        cls.WHEN = ROOT / "build" / "rygar" / "weather" / f"minute_{cls.__name__}.txt"
        cls.env = {**sky(NOON, CLEAR, GT4_ENV_LIVE=to_wine_path(cls.WHEN)), **cls.more}
        cls.minute(cls.START)
        super().setUpClass()

    @classmethod
    def minute(cls, m):
        cls.WHEN.parent.mkdir(parents=True, exist_ok=True)
        cls.WHEN.write_text(f"{m} 0 0 0 0")

    def setUp(self):
        self.shaders()
        self.g.step(120)
        SHOTS.mkdir(parents=True, exist_ok=True)

    def road(self, name, d, m, high=2.5, ahead=25):
        """The course from over its road, its car far away."""
        self.minute(m)
        self.track.put(d + 400)
        self.g.step(4)
        (x, y, z, _), to = self.track.at(d), self.track.at(d + ahead)
        self.track.put(d - 8)
        self.g.set_camera((x, y + high, z), (to[0], to[1] + .5, to[2]), fov=65)
        self.g.step(6)
        path = SHOTS / f"{type(self).__name__}_{name}.png"
        self.g.screenshot(str(path))
        return path


class TestTheSunIsBehindTheHills(SunOf):
    """Mid-Field's hills are painted on its sky: a low sun shone in front of them, disc and rays (the player's: through the mountains)."""
    COURSE, START = "midfield", 386

    def at_the_sun(self, m):
        def word(at):
            return int.from_bytes(self.g.read_mem(at, 4), "little")
        self.minute(m)
        self.track.put(self.track.length * .5)
        self.g.step(4)
        up, round_ = (math.radians(a) for a in struct.unpack("<2f", self.g.read_mem(word(word(word(0x6D6060) + 4) + 0x80) + 0x9DC, 8)))
        x, y, z = self.g.get_race_state()["cars"][0]["pos"]
        eye = x, y + 60, z
        self.g.set_camera(eye, (x - math.sin(round_) * math.cos(up) * 100, eye[1] + math.sin(up) * 100, z + math.cos(round_) * math.cos(up) * 100), fov=30)
        self.g.set_speed(1)  # (as in TestSunByDay)
        self.g.resume()
        time.sleep(.7)
        path = SHOTS / f"hills_{m}.png"
        self.g.screenshot(str(path))
        self.g.pause()
        return mean(path, (308, 212, 332, 236))[0]

    def test_no_sun_before_them(self):
        seen = {m: self.at_the_sun(m) for m in (386, 1088, 430)}
        self.assertLess(max(seen[386], seen[1088]), 130, seen)  # (58 and 67; 250 through them)
        self.assertGreater(seen[430], 220, seen)  # (over them it is there)


class TestTheMountainsKeepTheSunAway(SunOf):
    """El Capitan's valley lies in the shade of its mountains, which stand beyond the course, until the sun is over them: at 07:25 it was as
    light, with long shadows of its trees."""
    COURSE, START = "yosemite", 445

    def test_the_valley(self):
        early, late = (mean(self.road(m, 2000, m), (60, 330, 580, 400))[0] for m in (445, 720))
        self.assertLess(early / late, .9, (early, late))  # (.80; 1.04 in a sun that shone through them)


class TestACarIsInTheSunItself(SunOf):
    """A car's light and its shadow go by the sun that is in the sky, not by the shade that GT4 has painted on the road for its own: at
    Seattle at noon it was dark in the sun and bright in the shade."""
    COURSE = "seattle"

    def shadow(self, d):
        """How strong its shadow is: .5 in the shade, 1.5 in the sun there."""
        self.g.clear_camera()
        self.track.put(d)
        self.g.step(30)
        return struct.unpack("<f", self.g.read_mem(0x8465C0, 4))[0]

    def test_1_its_shadow(self):
        seen = {d: self.shadow(d) for d in (900, 3300, 3440, 3500)}
        self.assertGreater(min(seen[900], seen[3300]), 1.3, seen)  # (900 was .5)
        self.assertLess(max(seen[3440], seen[3500]), .7, seen)  # (3440 was 1.28)

    def light(self, name, d, m):
        """How light its tail is."""
        self.minute(m)
        self.g.clear_camera()
        self.track.put(d)
        self.g.step(30)
        self.g.screenshot(str(SHOTS / f"{name}.png"))
        return mean(SHOTS / f"{name}.png", (270, 345, 370, 365))[0]

    def test_2_its_light(self):
        """In the sun, and under a bridge by night, where no sun is that it could be in the shade of."""
        self.assertGreater(self.light("car_in_the_sun", 900, 720), 39)  # (43; 35)
        self.assertGreater(self.light("car_by_night", 640, 1380), 2.5)  # (4.6; .7)


class TestACarIsInTheSunItselfWithMods(TestACarIsInTheSunItself):
    """The same with all else that there is: Z-tune, Spec II where its image is, and an installed mod."""
    @classmethod
    def setUpClass(cls):
        cls.ini = ("rygar = true", "vspec = true", "rygar_off = penalties,disqualification", *([f"specii_image = {to_wine_path(cls.SPECII)}"] if cls.SPECII else []))
        cls.more = {"GT4_MODS_DIR": to_wine_path(ROOT / "docs" / "sample-mod")}
        super().setUpClass()

    def test_0_they_are_there(self):
        for what in ("mods: longer sundays: on", *(("specii",) if self.SPECII else ())):
            self.assertTrue([l for l in self.g.get_logs(3000) if what in str(l).lower()], what)


class TestACarOfGT4(SunOf):
    """Without Rygar Edition the shade that GT4 has painted on the road is a car's, as ever."""
    COURSE, ini = "seattle", ("rygar = false",)
    shadow, setUp = TestACarIsInTheSunItself.shadow, lambda self: self.g.step(120)

    def test_its_shadow(self):
        for d, was in ((900, .5), (3300, 1.5), (3440, 1.28)):
            self.assertAlmostEqual(self.shadow(d), was, delta=.03, msg=d)
        self.assertFalse(logged(self.g, "envlight"))


class TestATunnelIsAsPainted(SunOf):
    """GT4 has painted Trial Mountain's tunnels dark, with their lamps' light on road and walls: no shade of the sun's comes on top of
    that (the road had less than half its light left)."""
    COURSE = "trialmt"

    def test_the_road(self):
        seen = {d: mean(self.road(f"tunnel_{d}", d, 720), (120, 330, 520, 400))[0] for d in (1700, 1438)}
        self.assertGreater(seen[1700], 27, seen)  # (38; it was 16)
        self.assertGreater(seen[1438], 14, seen)  # (20; it was 7)


class TestTunnelsAtNight(Race):
    """Grand Valley Speedway's tunnels at night: their lamps burn and light the walls as they do by day, and the car's own beams light the road.
    The night darkened what GT4 has painted there, the lamps with it, and the black road threw no beam back. Outside it stays dark."""
    settings, env, cars = {"course": "grandvalley"}, sky(NIGHT, CLEAR), 2

    def at(self, d):
        self.picture(f"night_tunnel_{d}", d)
        from PIL import Image
        path = SHOTS / f"night_tunnel_{d}.png"
        lamp = Image.open(path).convert("L").resize((640, 448)).crop((500, 20, 550, 60)).getextrema()[1]
        return lamp, *mean(path, (440, 150, 600, 330), (130, 250, 225, 290))

    def test_1_inside(self):
        lamp, wall, road = self.at(2450)
        self.assertGreater(lamp, 230)  # (255; it was 13)
        self.assertGreater(wall, 22)  # (34; 1.7)
        self.assertGreater(road, 28)  # (40; 12)

    def test_2_the_gallery(self):
        _, wall, road = self.at(3450)  # (open on one side)
        self.assertGreater(wall, 22)  # (33; 1.6)
        self.assertGreater(road, 27)  # (36; 18)

    def test_3_outside(self):
        self.at(2300)
        rock, = mean(SHOTS / "night_tunnel_2300.png", (330, 122, 520, 150))  # (above what the car's beams light, however strong)
        self.assertLess(rock, 16)  # (12, as it was)


class TestTheWoodsAtNight(Race):
    """The leaves over Trial Mountain's road keep the sky out as a tunnel does, but have no lamps: they are as dark as the night."""
    settings, env, cars = {"course": "trialmt"}, sky(NIGHT, CLEAR), 1

    def test_they_are_dark(self):
        self.picture("night_woods", 2631)
        self.assertLess(max(mean(SHOTS / "night_woods.png", (180, 60, 420, 120), (60, 330, 200, 400))), 16)


class TestShadowsKeepTheirLight(Race):
    """A stretch of road in New York's shade is as bright from 26 m nearer: how dark the shadows are goes by the shade around the camera,
    and jumped with every crossing (a sort of flicker, all over the picture)."""
    settings, cars = {"course": "r_newyork"}, 1
    WHEN = ROOT / "build" / "rygar" / "weather" / "street.txt"
    env = sky(NOON, CLEAR, GT4_ENV_LIVE=to_wine_path(WHEN))

    @classmethod
    def setUpClass(cls):
        cls.WHEN.parent.mkdir(parents=True, exist_ok=True)
        cls.WHEN.write_text("681 0 0 0 0")
        super().setUpClass()

    def test_the_road(self):
        self.shaders()
        self.track.put(150)
        self.g.step(240)  # (the screen has faded in)
        def at(d):
            a, b, f = *(self.track.points[int(d // 5) + i] for i in (0, 1)), d % 5 / 5
            return [a[c] * (1 - f) + b[c] * f for c in "xyz"]
        x, y, z = at(254)
        seen = {}
        SHOTS.mkdir(parents=True, exist_ok=True)
        for d in (210, 236):
            eye, half = at(d), 700 // (254 - d)
            self.g.set_camera((eye[0], eye[1] + 1.6, eye[2]), (x, y + .05, z), fov=60)
            self.g.step(2)
            self.g.screenshot(str(SHOTS / f"street_{d}.png"))
            seen[d] = mean(SHOTS / f"street_{d}.png", (320 - half, 224 - half // 4, 320 + half, 224 + half // 4))[0]
        self.assertLess(seen[236], 70, seen)  # (it lies in the shade: 50; 90 in the sun)
        self.assertAlmostEqual(seen[210] / seen[236], 1, delta=.08, msg=seen)  # (1.00; 0.80 when it jumped)


class TestTheRoadAheadKeepsItsLight(Race):
    """A place on the road is as bright from afar as from near. The sun's shine on a dry road ended just below the horizon: the road past that
    looked as if it lay in a shade that was taken away ahead of the car (the player's picture of the old Fuji)."""
    settings, cars = {"course": "fisco"}, 1
    MINUTE, PLACES = 850, {3440: (40, 8)}  # where, and from how far: 77 and 125 there before
    WHEN = ROOT / "build" / "rygar" / "weather" / "ahead_fisco.txt"
    env = sky(NOON, CLEAR, GT4_ENV_LIVE=to_wine_path(WHEN))

    @classmethod
    def setUpClass(cls):
        cls.WHEN.parent.mkdir(parents=True, exist_ok=True)
        cls.WHEN.write_text(f"{cls.MINUTE} 0 0 0 0")
        super().setUpClass()

    def test_the_road(self):
        self.picture("ahead", min(self.PLACES) - 150)
        def at(d):
            a, b, f = *(self.track.points[int(d // 5) + i] for i in (0, 1)), d % 5 / 5
            return [a[c] * (1 - f) + b[c] * f for c in "xyz"]
        for d, ways in self.PLACES.items():
            self.track.put(d - 150)
            x, y, z = at(d)
            seen = []
            for way in ways:
                eye, half = at(d - way), min(500 // way, 40)
                self.g.set_camera((eye[0], eye[1] + 1.6, eye[2]), (x, y + .05, z), fov=60)
                self.g.step(4)
                shot = SHOTS / f"{type(self).__name__}_{d}_{way}.png"
                self.g.screenshot(str(shot))
                seen.append(mean(shot, (320 - half, 224 - max(half // 5, 1), 320 + half, 225 + max(half // 5, 1)))[0])
            with self.subTest(place=d):
                self.assertAlmostEqual(seen[0] / seen[1], 1, delta=.12, msg=seen)


class TestTheShadeAheadKeepsItsLight(TestTheRoadAheadKeepsItsLight):
    """The same at Trial Mountain: in the sun (33 and 61 before), and in the shade before a tunnel, which was lighter from more than 60 m
    away, where the map of what is overhead ended (18 and 13)."""
    settings = {"course": "trialmt"}
    MINUTE, PLACES = 660, {1970: (80, 40), 1710: (80, 40)}
    WHEN = ROOT / "build" / "rygar" / "weather" / "ahead_trialmt.txt"
    env = sky(NOON, CLEAR, GT4_ENV_LIVE=to_wine_path(WHEN))


class TestSunriseShadowsKeepTheirShape(Race):
    """At sunrise on Motorland, low-angle shadows from the wall, gantry and pine tree must already be there from afar — not appear
    or complete only when the car enters the near cascades."""
    settings, cars = {"course": "kashiwa"}, 1
    WHEN = ROOT / "build" / "rygar" / "weather" / "sunrise_kashiwa.txt"
    env = sky(MORNING, CLEAR, GT4_ENV_LIVE=to_wine_path(WHEN))

    @classmethod
    def setUpClass(cls):
        cls.WHEN.parent.mkdir(parents=True, exist_ok=True)
        cls.WHEN.write_text("420 0 0 0 0")
        super().setUpClass()

    def test_wall_and_tree_shadows_stay_from_afar(self):
        self.picture("sunrise_init", 1250)
        def at(d, lat=0.0):
            d = d % self.track.length
            idx = int(d // 5)
            a, b = self.track.points[idx % len(self.track.points)], self.track.points[(idx + 1) % len(self.track.points)]
            f = (d % 5) / 5
            x = a["x"] * (1 - f) + b["x"] * f
            y = a["y"] * (1 - f) + b["y"] * f
            z = a["z"] * (1 - f) + b["z"] * f
            dx, dz = b["x"] - a["x"], b["z"] - a["z"]
            l = math.hypot(dx, dz) or 1.0
            return x + lat * (-dz / l), y, z + lat * (dx / l)

        # (target d, back d along straight, lateral offset m; +lat is right on kashiwa)
        # d=1285 lat=+6.7: right concrete wall shadow beside the main straight
        # d=1312 lat=+2.6: right pine tree canopy shadow reaching across the right lane
        spots = [
            ("wall", 1285, 1185, 6.7),
            ("tree", 1312, 1212, 2.6),
        ]
        for label, d_target, d_back, lat in spots:
            self.track.put((d_target + 40) % self.track.length, 0, 0)
            tx, ty, tz = at(d_target, lat)
            bx, _, bz = at(d_back, lat)
            vx, vz = bx - tx, bz - tz
            L = math.hypot(vx, vz)
            ux, uz = vx / L, vz / L
            seen = {}
            for way in (180, 90, 15):
                eye = (tx + ux * way, ty + 0.5 + way * 0.25, tz + uz * way)
                self.g.set_camera(eye, (tx, ty + 0.05, tz), fov=50)
                self.g.step(3)
                shot = SHOTS / f"sunrise_{label}_{way}.png"
                self.g.screenshot(str(shot))
                half = max(1, min(6, 90 // way))
                seen[way] = mean(shot, (320 - half, 224 - max(half // 2, 1), 320 + half, 224 + max(half // 2, 1)))[0]
            with self.subTest(spot=label, seen=seen):
                self.assertLess(seen[15], 65, seen)  # actually in shadow close up
                self.assertAlmostEqual(seen[90] / seen[15], 1.0, delta=0.14, msg=seen)
                self.assertAlmostEqual(seen[180] / seen[15], 1.0, delta=0.15, msg=seen)


class TestSunriseShadowsLowQuality(TestSunriseShadowsKeepTheirShape):
    """The same at Low weather quality (1024 shadow maps) and with Z-tune on too."""
    settings = {"course": "kashiwa", "ini": ("rygar = true", "vspec = true", "rygar_off = penalties,disqualification", "rygar_weather_quality = low")}
    WHEN = ROOT / "build" / "rygar" / "weather" / "sunrise_kashiwa_low.txt"
    env = sky(MORNING, CLEAR, GT4_ENV_LIVE=to_wine_path(WHEN))


class TestACloudBeforeTheSun(Race):
    """As many clouds both times: the grandstand's shadow is there when the sun looks between them, and not when one is before it."""
    settings, cars = {"course": "seattle"}, 1
    NOW = ROOT / "build" / "rygar" / "weather" / "cloud.txt"  # (hour, clouds, fog, rain, wet, 0, how far the wind has carried the clouds)
    env = sky(NOON, CLEAR, GT4_ENV_LIVE=to_wine_path(NOW), GT4_RYGAR_WAY="4")  # (the wind these two were looked up with)

    @classmethod
    def setUpClass(cls):
        cls.drift(150)
        super().setUpClass()

    @classmethod
    def drift(cls, way):
        cls.NOW.parent.mkdir(parents=True, exist_ok=True)
        cls.NOW.write_text(f"720 .6 0 0 0 0 {way}")

    def test_the_shadow(self):
        sides = {}
        for way in (150, 32.5):
            self.drift(way)
            time.sleep(0.3)
            self.picture(f"cloud_{way}", 3780)
            left, right = mean(SHOTS / f"cloud_{way}.png", (60, 310, 150, 350), (480, 300, 580, 330))
            sides[way] = left / right
        self.assertGreater(sides[150], 1.05, sides)  # (1.11)
        self.assertLess(sides[32.5], 1.0, sides)  # (0.96)


class TestDryShaders(Race):
    """Where nothing falls and nothing lies on the ground, shaders without all of that draw the light: quicker, and the same picture."""
    settings, cars = {"course": "route5"}, 4
    LIVE = ROOT / "build" / "rygar" / "weather" / "dry.txt"  # (the picture's hour, clouds, fog, rain, wet; 1: the whole shaders)
    env = sky(NIGHT, CLEAR, GT4_ENV_LIVE=to_wine_path(LIVE))
    HOW = {110: "^$", 1110: "^$", 720: "^$"}

    @classmethod
    def setUpClass(cls):
        cls.now(110)
        super().setUpClass()

    @classmethod
    def now(cls, minute, wet=0, whole=0):
        cls.LIVE.parent.mkdir(parents=True, exist_ok=True)
        cls.LIVE.with_suffix(".new").write_text(f"{minute} 0 0 0 {wet} {whole}")
        cls.LIVE.with_suffix(".new").replace(cls.LIVE)

    def shot(self, *now):
        """The same moment each time, both of its fields."""
        from PIL import Image
        self.now(*now)
        self.g.load_snapshot("dry")
        both = []
        for n in (14, 1):
            self.g.step(n)
            time.sleep(0.1)
            self.g.screenshot(str(SHOTS / "dry.png"), source="window")
            both.append(Image.open(SHOTS / "dry.png").convert("RGB").resize((320, 180), Image.BOX).crop((205, 82, 320, 120)))  # (road without the HUD, which fades)
        return Image.blend(*both, 0.5)

    def apart(self, a, b):
        from PIL import ImageChops, ImageStat
        return sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3

    def used(self):
        found = re.search(r"the shaders of (\w+) weather(.*)", logged(self.g, "envlight: the shaders of")[-1])
        self.how = found[2]
        return found[1]

    def test_the_same_picture(self):
        self.picture("dry_first", 705)
        self.g.save_snapshot("dry")
        for minute in (110, 1110, 720):
            with self.subTest(minute=minute):
                self.shot(minute)
                dry = self.shot(minute)
                self.assertEqual(self.used(), "dry")
                self.assertRegex(self.how, self.HOW[minute])
                whole = self.shot(minute, 0, 1)
                self.assertEqual(self.used(), "wet")
                again = self.shot(minute)  # (last: the clouds move on, so this one is the further away)
                self.assertLess(self.apart(dry, whole), self.apart(dry, again) + 0.1)
                wet = self.shot(minute, 0.5)
                self.assertEqual(self.used(), "wet")
                self.assertGreater(self.apart(dry, wet), self.apart(dry, again) + 0.5)  # (or it couldn't tell)


class TestDryShadersHigh(TestDryShaders):
    """At the high quality every pixel has its own lamps: there are quick shaders for that too."""
    settings = {"course": "route5", "ini": ("rygar = true", "rygar_off = penalties,disqualification", "rygar_weather_quality = high")}
    LIVE = ROOT / "build" / "rygar" / "weather" / "dry_high.txt"
    env = sky(NIGHT, CLEAR, GT4_ENV_LIVE=to_wine_path(LIVE))
    HOW = {110: "^, every pixel by night$", 1110: "^, every pixel", 720: "^, every pixel$"}


class TestDayOverANightCourse(Race):
    """Route 5 is painted as a night: by day it has a blue sky, not a white one."""
    settings, env, cars = {"course": "route5"}, sky(NOON, CLEAR), 1

    def test_the_sky_is_blue(self):
        from PIL import Image, ImageStat
        self.picture("route5_day", 1500)
        red, _, blue = ImageStat.Stat(Image.open(SHOTS / "route5_day.png").convert("RGB").resize((640, 448)).crop((440, 140, 520, 170))).mean
        self.assertLess(red, 200)
        self.assertGreater(blue, red * 1.1)


class NightCourse(Race):
    """A course painted as a night, at an hour of the picture's own."""
    cars, minute = 1, 720

    @classmethod
    def setUpClass(cls):
        cls.when = ROOT / "build" / "rygar" / "weather" / f"{cls.__name__}.txt"  # (the picture's hour alone)
        cls.env = sky(NOON, CLEAR, GT4_ENV_LIVE=to_wine_path(cls.when))
        cls.hour(cls.minute)
        super().setUpClass()

    @classmethod
    def hour(cls, minute):
        cls.when.parent.mkdir(parents=True, exist_ok=True)
        cls.when.write_text(f"{minute} 0 0 0 0 0 1000")

    def look(self, part, minute=720, settle=12):
        """The picture so far round the lap: its parts' mean colours, and how bright the brightest is there."""
        from PIL import Image, ImageStat
        self.hour(minute)
        time.sleep(0.3)
        name = f"{type(self).__name__}_{part}_{minute}"
        self.picture(name, part * self.track.length)
        if settle > 12:  # (GT4's flares come up by and by: some time after the hour, and up to 30 frames after the car is put there)
            self.g.step(settle - 12)
            self.track.put(part * self.track.length - 3, 0, 10)
            self.g.step(30)
            self.g.screenshot(str(SHOTS / f"{name}.png"))
        im = Image.open(SHOTS / f"{name}.png").convert("RGB").resize((640, 448))
        return lambda *box: (ImageStat.Stat(im.crop(box)).mean, im.crop(box).convert("L").getextrema()[1])


class TestNightCourseByDay(NightCourse):
    """Clubman Stage Route 5 by day has a day's colours, its street lamps and its houses' windows are dark; its tunnel is lit as ever, and by
    night all of it is as it was. It was a grey veil over the night's picture, with every lamp on."""
    settings = {"course": "route5_club", "car": "nsx_95"}

    def test_1_its_colours(self):
        (red, _, blue), _ = self.look(.7)(430, 325, 500, 350)  # (the orange and grey beside the road)
        self.assertGreater(red, blue * 1.25, (red, blue))  # (1.5; it was 1.0)

    def test_2_its_lamps(self):
        for minute, lit in ((720, False), (1380, True)):
            see = self.look(.7, minute, 150)
            _, star = see(400, 40, 430, 80)
            house, _ = see(10, 180, 80, 215)
            with self.subTest(minute=minute):
                self.assertEqual(star > 185, lit, star)
                self.assertEqual(sum(house) / 3 < 60, lit, house)  # (black walls with lit windows, or concrete)

    def test_3_its_tunnel(self):
        (red, _, blue), _ = self.look(.2)(330, 230, 560, 300)
        self.assertGreater(red, blue * 1.3, (red, blue))  # (its lamps are yellow)
        self.assertLess(red, 90)

    def test_4_a_white_car(self):
        from PIL import Image
        self.look(.05)
        im = Image.open(SHOTS / f"{type(self).__name__}_0.05_720.png").convert("L").resize((640, 448)).crop((215, 330, 425, 420))
        n = sum(im.histogram()[245:]) / (im.width * im.height)
        self.assertLess(n, .15, n)  # (.11; it was .19)


class TestNightInParisByDay(NightCourse):
    """George V: the lamps of the avenue and the lights in its trees are out by day."""
    settings = {"course": "paris_rally"}

    def test_its_lamps(self):
        for minute, lit in ((720, False), (1380, True)):
            see = self.look(.1, minute, 150)
            (lamp, _, sky_), _ = see(140, 5, 170, 40)  # (it is orange, and so is the air round it)
            (red, green, _), _ = see(50, 40, 120, 130)  # (a tree)
            with self.subTest(minute=minute):
                self.assertGreater(lamp / sky_, 1.2) if lit else self.assertLess(lamp / sky_, .8)  # (by day .7; it was .93)
                self.assertEqual(red > green, lit, (red, green))


class TestNightCourseOfGT4(NightCourse):
    """Without the weather Route 5 is GT4's own night, whatever the hour: its lamps shine and its houses are dark."""
    settings = {"course": "route5_club", "ini": ("rygar = true", "rygar_off = weather,penalties,disqualification")}

    def shaders(self):
        pass

    def test_it_is_a_night(self):
        see = self.look(.7, 720, 150)
        self.assertGreater(see(400, 40, 430, 80)[1], 185)
        self.assertLess(sum(see(10, 180, 80, 215)[0]) / 3, 60)
        self.assertFalse(logged(self.g, "corners of a night"))


class TestNightCourseWithoutRygar(TestNightCourseOfGT4):
    settings = {"course": "route5_club", "ini": ("rygar = false", "vspec = false")}


class TestGlowBehindACar(Race):
    """The headlights of a car that is hidden by the one before it don't shine through that one: through a replay's long lens a lamp
    took the light of its neighbour (GT4_FLARE_LOG: what each lamp's glow is made of)."""
    settings, env, cars = {"course": "tsukuba"}, sky(NIGHT, CLEAR, GT4_FLARE_LOG="1"), 4

    def test_each_lamp_has_its_own(self):
        self.picture("glow", 300)
        d = 1380
        for i in range(4):
            self.track.put(d - 9 * i, (0, .7, -.7, 0)[i], 35, car=i)
        for k in range(45):
            self.g.step(1)
            _, y, z = at = self.g.get_race_state()["cars"][0]["pos"]
            q = self.track.at(d + k * 35 / 60 + 70, -1.2 + k * .05)
            self.g.set_camera((q[0], y + 1.2, q[2]), (at[0], y + .6, z), fov=7)
        self.g.screenshot(str(SHOTS / "glow.png"))
        rows = [m.groups() for line in logged(self.g, "flarelog") if (m := re.search(r"flarelog (\d+) k (\d+) key (\d+) at \S+ z (\d+) \| drawn (-?\d+) \S+ z (\d+) red (-?\d+) .*out (\d+)", line))]
        last = max(int(r[0]) for r in rows)
        rows = [r for r in rows if int(r[0]) > last - 40]
        lamp = {(int(k), z): key for _, k, key, z, *_ in rows}
        others = [r for r in rows if lamp.get((int(r[4]), r[5]), r[2]) != r[2]]
        self.assertFalse(others[:3])
        glow = [int(r[7]) for r in rows if int(r[0]) == last]
        self.assertGreaterEqual(len(glow), 8)
        self.assertGreaterEqual(glow.count(253), 4)  # (the first car's)
        self.assertGreaterEqual(glow.count(0), 3)  # (those behind it)


class TestPopUpHeadlights(Race):
    """The beams come from the headlights, not from the side lamps further out in the bumper: the NSX's pop-up ones stayed dark."""
    settings, env, cars = {"course": "autumn", "car": "nsx_95"}, sky(NIGHT, CLEAR), 1

    def test_the_raised_ones_shine(self):
        from PIL import Image
        self.picture("popup", 300)
        x, y, z = self.g.get_race_state()["cars"][0]["pos"]
        a, b = self.track.at(300), self.track.at(305)
        far = math.hypot(b[0] - a[0], b[2] - a[2])
        self.g.set_camera((x + (b[0] - a[0]) / far * 6, y + 1, z + (b[2] - a[2]) / far * 6), (x, y + .5, z), fov=28)
        self.g.step(3)
        self.g.screenshot(str(SHOTS / "popup.png"))
        left = Image.open(SHOTS / "popup.png").convert("L").resize((640, 448)).crop((0, 180, 230, 400))  # (beside the words in the middle)
        rows = [180 + n // 230 for n, v in enumerate(left.getdata()) if v > 250]
        self.assertGreater(len(rows), 50)
        self.assertLess(sum(rows) / len(rows), 280)  # (258; the side lamps' was 304)


class TestLampsWithoutTheirMasts(Race):
    """GT4 leaves out masts that are far or behind a corner: their lamps must not float in the dark."""
    settings, env, cars = {"course": "tsukuba"}, sky(NIGHT, CLOUDS), 1

    def test_they_are_dark(self):
        self.assertLess(self.brightest(1410, (455, 172, 490, 208)), 200)  # (it shone here, at 255)
        self.assertGreater(self.brightest(1140, (0, 100, 640, 230)), 230)  # (and here are some with their masts)


class TestStreetLamps(Race):
    """The street lamps beside Tsukuba's back straight, two heads on a mast, are lit, and at their heads: the glows hung on the arms, short
    of them (the players' pictures)."""
    settings, env, cars = {"course": "tsukuba"}, sky(NIGHT, CLOUDS), 1

    def test_they_shine_at_the_heads(self):
        from PIL import Image
        self.picture("street_lamps", 1330)
        im = Image.open(SHOTS / "street_lamps.png").convert("L").resize((640, 448))
        at = []
        for x in (465, 509):  # (the mast is at 509)
            spot = im.crop((x, 135, x + 44, 160))
            lit = [k % 44 for k, v in enumerate(spot.getdata()) if v > 230]
            self.assertTrue(lit, x)  # (28 without)
            at.append(x + sum(lit) / len(lit))
        self.assertGreater(at[1] - at[0], 49, at)  # (54; on the arms 43)


class TestLoudspeakersAreDark(Race):
    """The author's list hangs a light on the loudspeakers of Kashiwa's masts too: only the two lamps below them shine."""
    settings, env, cars = {"course": "kashiwa"}, sky(NIGHT, CLOUDS), 1

    def test_only_the_lamps_shine(self):
        self.assertGreater(self.brightest(465, (160, 132, 196, 158)), 230)
        self.assertLess(self.brightest(465, (160, 78, 196, 102)), 150)  # (they shone, at 255)


POLE_LAMP = 530.76, -.19, -487.96  # (one of Suzuka's, at its middle: src/hal/rygar/lamp_heads.h)


class Lamps(Race):
    """A lamp seen from close by: its picture, and how much of the middle of it is as bright, or as dark, as asked."""
    cars = 1

    def close(self, name, at, away, fov, d=100.0):
        """at: the lamp; away: the camera from there."""
        from PIL import Image
        self.shaders()
        self.g.step(120)  # (the screen has faded in)
        self.track.put(d, 0, 0)
        self.g.set_camera(tuple(a + b for a, b in zip(at, away)), at, fov=fov)
        self.g.step(8)
        SHOTS.mkdir(parents=True, exist_ok=True)
        self.g.screenshot(str(SHOTS / f"{name}.png"))
        return Image.open(SHOTS / f"{name}.png").convert("RGB").resize((640, 448))

    def road(self, at):
        """How far along the lap that is."""
        return min(self.track.points, key=lambda p: math.hypot(p["x"] - at[0], p["z"] - at[2]))["d"]


class TestGlassOfTheLamps(Lamps):
    """The lamps beside a track shine from their glass, not only around it (it stayed as dark as the night), also one that is a flat
    picture and leaves no depth, which had no light at all: Suzuka's on the poles of its power line. The loudspeakers on the fence, which the author's list
    has lights on, don't."""
    settings, env = {"course": "suzuka"}, sky(NIGHT, CLEAR)

    def white(self, name, at, away, fov=10):
        im = self.close(name, at, away, fov, self.road(at)).crop((220, 140, 420, 300))
        return sum(min(p) > 235 for p in im.get_flattened_data())

    def test_1_the_glass(self):
        self.assertGreater(self.white("pole_lamp", POLE_LAMP, (9, -3, -9)), 150)

    def test_2_a_loudspeaker(self):
        self.assertLess(self.white("loudspeaker", (377.56, -2.77, -528.20), (3, -1, 14)), 20)


class TestLampsWithABody(Lamps):
    """Suzuka's street lamps are flat pictures: from ahead, along the picture, there was nothing. Now they are models, by day as well."""
    settings, env, there = {"course": "suzuka"}, sky(NOON, CLEAR), True

    def test_from_ahead(self):
        im = self.close("body_ahead", POLE_LAMP, (0, -.5, -5), 10, self.road(POLE_LAMP))
        sky_ = im.getpixel((200, 200))
        there = sum(max(abs(a - b) for a, b in zip(p, sky_)) > 24 for p in im.crop((270, 180, 370, 250)).get_flattened_data())
        (self.assertGreater if self.there else self.assertLess)(there, 300)
        self.assertEqual(bool(logged(self.g, "lamps of the course are models now")), self.there)


class TestLampsWithoutTheWeather(TestLampsWithABody):
    """They have a switch of their own: they are there with GT4's own light too."""
    settings = {"course": "suzuka", "ini": ("rygar = true", "rygar_off = weather,penalties,disqualification")}

    def shaders(self):
        pass


class TestFlatLamps(TestLampsWithABody):
    """The switch off: as the disc has them."""
    settings, there = {"course": "suzuka", "ini": ("rygar = true", "rygar_off = lamps_3d,penalties,disqualification")}, False


class TestFlatLampsOfGT4(TestLampsWithoutTheWeather):
    settings, there = {"course": "suzuka", "ini": ("rygar = false",)}, False


class TestLampsOfACar(Lamps):
    """A car's lamps shine in the night as they are painted when they are lit: they were as dark as its body, with a light before them."""
    settings, env = {"course": "tsukuba", "car": "ka_01"}, sky(NIGHT, CLEAR)

    def test_its_tail_lamps(self):
        self.shaders()
        self.track.put(300, 0, 0)
        self.g.step(30)
        x, y, z = self.g.get_race_state()["cars"][0]["pos"]
        a, b = self.track.at(300), self.track.at(305)
        far = math.hypot(b[0] - a[0], b[2] - a[2])
        way = (b[0] - a[0]) / far, (b[2] - a[2]) / far
        im = self.close("tail_lamps", (x - way[0] * 2, y + .8, z - way[1] * 2), (-way[0] * 4, .3, -way[1] * 4), 26, 300)
        red = [n % 640 for n, p in enumerate(im.crop((0, 100, 640, 330)).get_flattened_data()) if p[0] > 150 and p[0] > 2 * max(p[1], p[2])]
        self.assertGreater(sum(k < 320 for k in red), 100)  # (one on each side)
        self.assertGreater(sum(k >= 320 for k in red), 100)


class TestLampsOfATower(Race):
    """A tower beside Motegi has rows of lamps, and one light in the author's list: each lamp shines by itself, and none is left out where
    a part of the picture has a hundred of them (there was room for 63)."""
    settings, env, cars = {"course": "motegi"}, {**sky(NIGHT, CLOUDS), "GT4_ENV_DEBUG": "0"}, 1

    def test_there_is_room_for_all(self):
        self.picture("tower")
        for k in range(45):
            self.track.put(k * self.track.length / 45, 0, 0)
            self.g.step(2)
        most, room = re.search(r"(\d+) lights in a tile, of \d+ \(room for (\d+)\)", logged(self.g, "lights in a tile")[-1]).groups()
        self.assertGreater(int(most), 63)  # (105)
        self.assertLess(int(most), int(room))


class TestShowerFromAfar(Race):
    """A shower over a part of the lap is seen before one drives into it, and it does not rain on the camera yet."""
    # (with the weather there was before, which a replay from then still has)
    settings, cars, SEED = {"course": "tsukuba", "race": "pr_clubman_0001"}, 1, 5815  # (from 620 m to 1700 m)
    env = sky(seed=SEED, GT4_RYGAR_WAY="4")

    def contrast(self, name):
        from PIL import Image, ImageStat
        self.picture(name, 500)
        far, near = [ImageStat.Stat(Image.open(SHOTS / f"{name}.png").convert("L").resize((640, 448)).crop(box)).stddev[0] for box in ((20, 150, 200, 200), (440, 150, 620, 200))]
        return far / near  # (the boards over there against the building on this side)

    def test_it_is_seen(self):
        self.assertLess(self.contrast("shower_afar"), 0.75)  # (0.61; without the rain 0.91)
        self.assertEqual(self.weather()["splash"], 0)
        self.track.put(900, 0, 25)
        self.g.step(20)
        self.assertEqual(self.weather()["splash"], 4)


class TestRainInTheWorld(Race):
    """The drops fall with the wind, as steep from a fast car as from one that stands: no star of streaks round the way ahead."""
    settings, env, cars = {"course": "highspeedring", "race": "am_sunday_0003"}, sky(NOON, STORM), 1

    def test_streaks_stand(self):
        from PIL import Image, ImageChops, ImageFilter, ImageStat
        self.picture("streaks", 1950)
        for speed in (0, 50):
            self.track.put(1950, 0, speed)
            for _ in range(16):  # (at the pace of a race: a streak was drawn along the camera's way)
                self.g.step(1)
                time.sleep(0.016)
            self.g.screenshot(str(SHOTS / "streaks.png"))
            sky = Image.open(SHOTS / "streaks.png").convert("L").resize((640, 448)).crop((330, 10, 630, 100))
            drops = ImageChops.subtract(sky, sky.filter(ImageFilter.GaussianBlur(8)))  # (without the clouds)
            along, across = [ImageStat.Stat(ImageChops.difference(drops, ImageChops.offset(drops, *by)).crop((8, 8, 292, 82))).mean[0] for by in ((0, 4), (4, 0))]
            self.assertLess(along, 0.9 * across, speed)


class TestBankedMirror(Race):
    """A wet road on banking mirrors along its own slope: as if it were level, a dark wedge lay across High Speed Ring's."""
    settings, env, cars = {"course": "highspeedring", "race": "am_sunday_0003"}, sky(NOON, STORM), 1

    def test_no_wedge(self):
        from PIL import Image, ImageChops
        self.picture("banked", 800)
        self.track.put(3300, 0, 0)
        self.g.set_car_control(0, throttle=0, brake=1.0)
        self.g.step(60)
        still_ = None
        for _ in range(7):  # (the darkest of them: without the drops)
            self.g.screenshot(str(SHOTS / "banked.png"))
            im = Image.open(SHOTS / "banked.png").convert("RGB")
            still_ = im if still_ is None else ImageChops.darker(still_, im)
            self.g.step(5)
        still_.save(SHOTS / "banked.png")
        for y in (260, 290):
            road = mean(SHOTS / "banked.png", *((x, y, x + 30, y + 20) for x in (460, 500, 540, 580, 610)))
            self.assertLess(max(road) / min(road), 1.4, road)  # (1.2; it was 1.8)


class TestLampsInEveryView(Race):
    """GT4 doesn't draw the player's car in the views from inside it: its beams are on the road all the same."""
    env = sky(NIGHT, CLEAR)

    def test_the_road_is_lit(self):
        self.picture("view")
        for k in range(4):
            self.track.put(765, 2, 10, car=1)
            self.track.put(740, 0, 10)
            self.g.step(12)
            path = SHOTS / f"view_{k}.png"
            self.g.screenshot(str(path))
            self.assertEqual((self.weather()["cars"], self.weather()["unlit"]), (2, 0))
            self.assertGreater(light(path)[1], 12, path)
            self.g.set_input(buttons=["select"])
            self.g.step(4)
            self.g.clear_inputs()
            self.g.step(4)


class TestDuskRain(Pictures):
    env, expect = sky(DUSK, RAIN), (30, 150, 20, 130)


class TestSeed(Race):
    """A seed is a weather: the same in every run, on any day the same number."""
    env = {"GT4_RYGAR_SEED": "77"}

    def test_the_same_again(self):
        keys = ("kind", "seed", "minute", "rain", "wet", "snow", "clouds", "fog", "lamps", "where")
        first = [self.start["weather"][k] for k in keys]
        other = race(cars=2, env=self.env, hz=120)
        try:
            again = ready(other.client, 2)["weather"]
        finally:
            other.close()
        self.assertEqual(first, [again[k] for k in keys])


class TestOff(Race):
    """The switch off: GT4's own race, picture and tyres."""
    settings = {"ini": ("rygar = true", "rygar_off = weather,penalties,disqualification")}
    env = sky(NIGHT, STORM)

    def test_nothing(self):
        self.assertFalse(any(v for k, v in self.start["weather"].items()), self.start["weather"])
        self.lap()
        self.assertAlmostEqual(self.stop(), 170, delta=6)
        self.track.put(740, 0, 10)
        self.g.step(12)
        SHOTS.mkdir(parents=True, exist_ok=True)
        self.g.screenshot(str(SHOTS / "off.png"))
        self.assertGreater(light(SHOTS / "off.png")[0], 90)
        self.assertFalse(logged(self.g, "envlight"))


class TestModuleOff(TestOff):
    settings = {"ini": ("rygar = false",)}


class TestFlames(Race):
    """Exhaust flames at night: as bright as they are, not darkened with the course, and their light is on the road."""
    ini = ("rygar = true", "rygar_off = penalties,disqualification")
    settings = {"ini": (*ini, "vspec = true")}
    env = sky(NIGHT, CLEAR, GT4_BACKFIRE_EVERY="250", GT4_BACKFIRE_KIND="3")
    fire = 150  # (what the brightest orange in the pictures reaches, 0..255)

    def test_they_shine(self):
        from PIL import Image
        self.picture(type(self).__name__)
        bright, road = [], []
        for i in range(14):
            self.g.step(3)
            path = SHOTS / f"{type(self).__name__}{i}.png"
            self.g.screenshot(str(path))
            im = Image.open(path).convert("RGB")
            w, h = im.size
            pipe = im.crop((int(w * .42), int(h * .84), int(w * .68), int(h * .97)))  # (below the rear lamps and the page's words)
            red = sorted(pipe.getchannel("R").tobytes())
            bright.append(red[-20])
            road.append(sum(red) / len(red))
        said = f"brightest {bright}, around {[round(v) for v in road]}"
        self.assertGreater(max(bright), self.fire, said)
        self.assertLess(min(bright), self.fire * .6, said + ": none between two flames")
        self.assertGreater(max(road), min(road) * 1.5, said + ": they light what is around them")


class TestFlamesOfGT4(TestFlames):
    """GT4's own, without Z-tune."""
    settings = {"ini": (*TestFlames.ini, "vspec = false")}


class TestFlamesInTheStorm(TestFlames):
    env = sky(NIGHT, STORM, GT4_BACKFIRE_EVERY="250", GT4_BACKFIRE_KIND="3")


class TestRally(Race):
    """A dirt course: weather in the air, GT4's own ground."""
    settings, env = {"course": "capri", "race": "rh_capri_e_0001"}, sky(DUSK, RAIN)

    def test_it_runs(self):
        self.g.step(120)
        self.assertIn(self.weather()["on"], (0, 1))


class TestMenus(menus.Game):
    """The forecast on the event's page is the weather of its race; Retry and the replay have the same."""
    ini, env = ("rygar = true", "rygar_off = qualifying,penalties"), sky(NIGHT, STORM)

    def icon(self, path, w):
        """The colour of an icon's plate, a little inside its left edge."""
        from PIL import Image
        im = Image.open(path).convert("RGB")
        return im.getpixel((int((w["x"] + 2.5) * im.width / 640), int((w["y"] + w["h"] / 2) * im.height / 448)))

    def test_the_forecast(self):
        s = self.s
        self.sunday_cup()
        s.look(1.0)
        self.assertEqual(s.words("Hour"), ["23:00"])
        face = {w["text"]: w for w in s.ui()["widgets"] if w.get("text") in ("RygarWeather", "Title", "Icon0", "Icon1", "Icon2")}
        self.assertEqual(face["RygarWeather"]["x"], 470)  # (sky and road; 418: with what is to come)
        self.assertLessEqual(face["Title"]["x"] + face["Title"]["w"], 418)  # the course's name is beside them
        shown = self.icon(s.screenshot("icons"), face["Icon0"]), self.icon(s.screenshot("icons"), face["Icon1"])
        for red, _, blue in shown:
            self.assertGreater(blue, red + 25, shown)  # a storm's and a wet road's plates are blue
        s.press("cross", settle=0.5)
        st = s.laps(1)["weather"]
        self.assertEqual((st["on"], st["seed"]), (1, 5))
        self.assertGreater(st["ms"], 0)
        s.leave_session()
        s.look(1.0)
        again = s.c.get_race_state()["weather"]
        self.assertEqual((again["on"], again["seed"]), (1, 5))


class TestTheMenusAroundARace(menus.Game):
    """The course behind the menus has the hour's light but no car's lamps, as GT4 shows no cars there; every picture gets its
    light, however fast they come (one without it is a flash of daylight), and so do the replay's."""
    ini = ("rygar = true", "rygar_off = qualifying,penalties,disqualification", "max_fps = 0", "vsync = false")
    env = {**menus.patches("[event:am_sunday]\nlaps = 1\n"), **sky(DUSK, CLEAR)}

    def seen(self, cars):
        end = time.monotonic() + 10
        while (w := self.s.c.get_race_state()["weather"])["cars"] != cars and time.monotonic() < end:
            time.sleep(0.2)
        self.assertEqual((w["on"], w["cars"], w["unlit"]), (1, cars, 0), logged(self.s.c, "envlight"))
        return w["pictures"]

    def test_the_lamps_go_with_the_cars(self):
        s = self.s
        self.sunday_cup()
        shaders(s.c)
        first = self.seen(0)
        s.look(1.0)
        self.assertGreater(self.seen(0), first + 50)
        s.press("cross", settle=0.5)
        s.c.wait_for_race(timeout=60, min_cars=2)
        self.seen(6)
        s.c.set_speed(16)
        s.wait_page("AfterRoot", timeout=60.0)
        s.c.set_speed(2)
        self.seen(0)
        s.press("right", settle=0.5)
        s.press("cross", settle=1.0)
        s.look(4.0)
        self.assertGreater(self.seen(6), first + 200)


class TestNothingMadeWhileDrawn(Race):
    """A first start, with no shader cache: every pipeline a race draws with was made at boot, not as it was first drawn (which
    holds the picture up). Which they are: src/host/renderer/pso_keys.h."""
    cars = 6
    settings = {"course": "route5"}
    env = sky(NIGHT, RAIN, GT4_SHADER_CACHE="0")

    def test_all_made_at_boot(self):
        for d in range(0, int(self.track.length), int(self.track.length / 8)):
            self.track.put(d, 0, 30)
            self.g.step(30)
        self.assertTrue(logged(self.g, "pipelines made ahead in"))
        self.assertEqual(logged(self.g, "made while drawing in") + logged(self.g, "made behind the drawing in"), [])


class TestNothingMadeWhileDrawnSharp(TestNothingMadeWhileDrawn):
    """The same with the settings that change every pipeline."""
    settings = {"course": "route5", "ini": ("rygar = true", "rygar_off = penalties,disqualification", "msaa = 4", "sharp_textures = true", "clarity = true")}


class TestNoPuddlesWithoutRain(Race):
    """A localized rain shower (RW_ALL with partial shower span) wets only the stretch where it rains, not the dry part of the lap."""
    settings, cars = {"course": "tsukuba", "race": "pr_clubman_0001"}, 1
    env = sky(seed=72, GT4_RYGAR_MONTH="5", GT4_RYGAR_DAY="1", GT4_RYGAR_WAY="4")  # shower [0.252..0.754]

    def test_dry_outside_shower(self):
        self.picture("localized_rain", self.track.length * .02)
        self.track.put(self.track.length * .02, 0, 25)
        self.g.step(20)
        self.assertEqual(self.weather()["splash"], 0)
        self.track.put(self.track.length * .50, 0, 25)
        self.g.step(20)
        self.assertEqual(self.weather()["splash"], 4)


class TestLocalizedSnow(Race):
    """A localized snow shower puts snow on the road only where it snows, keeping the rest of the lap dry."""
    settings, cars = {"course": "tsukuba", "race": "pr_clubman_0001"}, 1
    env = sky(seed=22, GT4_RYGAR_MONTH="1", GT4_RYGAR_DAY="15", GT4_RYGAR_WAY="4")  # shower [0.138..0.729]

    def test_dry_outside_snow_shower(self):
        self.picture("localized_snow", self.track.length * .93)
        self.track.put(self.track.length * .93, 0, 25)
        self.g.step(20)
        self.assertEqual(self.weather()["on_snow"], 0)
        self.track.put(self.track.length * .43, 0, 25)
        self.g.step(20)
        self.assertGreaterEqual(self.weather()["on_snow"], 3)


class TestWeatherGone(menus.Game):
    """A save made after a race with dynamic weather on still loads cleanly when Rygar Edition is switched off, keeping progress while weather is gone."""
    ini = ("rygar = true", "rygar_off = qualifying,penalties,disqualification")
    env = {**menus.patches("[event:am_sunday]\nlaps = 1\n"), **sky(NIGHT, STORM)}

    def test_save_without_weather(self):
        s = self.s
        self.sunday_cup()
        s.press("cross", settle=0.5)
        s.c.wait_for_race(timeout=60, min_cars=2)
        self.assertEqual(s.c.get_race_state()["weather"]["on"], 1)
        s.c.set_speed(16)
        s.wait_page("AfterRoot", timeout=60.0)
        s.c.set_speed(2)
        s.look(1.0)
        s.press("triangle", settle=1.5)
        s.back_to_map()
        cr = s.credits()
        card = s.save_card(s.artifacts / "card")
        s.close(False)
        self.s = s = career.Career.start("TestWeatherGone2", self.variant, ini=("rygar = false", "vspec = false"), card=card)
        s.boot_to_map()
        self.assertEqual(s.credits(), cr)
        self.sunday_cup()
        s.press("cross", settle=0.5)
        s.c.wait_for_race(timeout=60, min_cars=2)
        st2 = s.c.get_race_state()["weather"]
        self.assertEqual(st2["on"], 0)
        self.assertEqual((st2["rain"], st2["wet"], st2["snow"]), (0, 0, 0))
        s.leave_session()


class TestReplayOfAStorm(menus.TestReplayOfABigGrid):
    """Every car where it was, on the same flooded road: twelve of them, their first minute."""
    variant, ini = "ztune", ("rygar = true", "rygar_off = qualifying,penalties,disqualification,start_types", "grid_cars = 12", "start_type = standing")
    weather = sky(DUSK, STORM)
    SEEN = 65000

    @property
    def env(self):
        return {**menus.TestReplayOfABigGrid.env, **self.weather}

    def watch(self, mode, until=10 ** 9):
        seen = super().watch(mode, until)
        w = self.s.c.get_race_state()["weather"]
        self.assertGreater(w["film"], 100, (mode, w))  # (it did rain, and in the replay too)
        return seen


class TestReplayOfAFront(TestReplayOfAStorm):
    """The rain that begins as they drive, on the dry ground it finds: worked out again from the seed."""
    weather = sky(NOON, seed=503, GT4_RYGAR_KIND="3", GT4_RYGAR_MINUTES="14", GT4_RYGAR_MONTH="7", GT4_RYGAR_DAY="5")


class TestReplayFromBefore(menus.TestReplayAfterDemoAndSave):
    """A replay on the card from a race with the weather before version 5: read back without being told, it has that weather and that ground."""
    env = {**menus.TestReplayAfterDemoAndSave.env, "GT4_RYGAR_WAY": "4"}

    def watch(self, mode, until=10 ** 9):
        seen = super().watch(mode, until)
        if self.s.logged("rygar: weather of "):  # (with the mods gone there is none)
            self.assertRegex(self.s.logged("rygar: weather of ")[-1], r", \d+ rows; ")
        return seen


class TestFrontWithMods(unittest.TestCase):
    """The weather beside everything else that can be on (Z-tune with Spec II's content, an installed mod), then on that same card with all of it
    gone: the mod's event is lost, the money stays, and the road is GT4's own dry one."""
    env = sky(NOON, seed=503, GT4_RYGAR_KIND="3", GT4_RYGAR_MINUTES="14", GT4_RYGAR_MONTH="7", GT4_RYGAR_DAY="5")

    def race(self, s):
        s.enter_sunday_cup()
        s.press("cross", settle=0.5)
        return s.c.wait_for_race(timeout=60, min_cars=2)

    def test_with_and_without(self):
        import shutil
        import tempfile
        from test_mods_e2e import SAMPLE, Game as Mods
        mods = Path(tempfile.mkdtemp(prefix="gt4_rygar_front."))
        self.addCleanup(shutil.rmtree, mods, True)
        shutil.copytree(SAMPLE, mods / "mods" / "Longer Sundays")
        (mods / "options.ini").write_text("")
        env = {**self.env, "GT4_MODS_DIR": to_wine_path(mods / "mods"), "GT4_MODS_OPTIONS": to_wine_path(mods / "options.ini"), "GT4_PATCHES_LOG": "1"}
        variant = "ztune_specii" if career.gtmode.specii_image() else "ztune"
        self.s = s = career.Career.start("TestFrontWithMods", variant, ini=("rygar = true", "rygar_off = qualifying,penalties,disqualification"), env=env)
        self.addCleanup(lambda: self.s.close(career.gone_wrong(self)))
        s.boot_to_map()
        self.assertIn("Sunday Sprint", Mods.hall(self))
        had = s.credits()
        card = s.save_card(s.artifacts / "card")
        self.assertEqual(self.race(s)["weather"]["on"], 1)
        s.c.set_speed(16)
        end = time.monotonic() + 60
        while (w := s.c.get_race_state()["weather"])["ms"] < 90000 and time.monotonic() < end:
            time.sleep(0.05)
        self.assertGreater(w["film"], 200, w)
        s.close(False)

        self.s = s = career.Career.start("TestFrontWithoutMods", "original", ini=("rygar = false",), card=card, env=self.env)
        s.boot_to_map()
        self.assertEqual(s.credits(), had)
        self.assertNotIn("Sunday Sprint", Mods.hall(self))  # (what the mod brought is gone)
        self.race(s)
        s.look(5.0)
        w = s.c.get_race_state()["weather"]
        self.assertFalse(any(w.values()), w)


class TestNightWithModsGone(unittest.TestCase):
    """A card from a night's race with Z-tune, Spec II's content and an installed mod. On it with all of that gone the mod's event is lost and
    the money stays, and the cars are round in the beams with Rygar Edition alone; without it there is no such light."""
    env, OFF = sky(NIGHT, CLEAR), "rygar_off = qualifying,penalties,disqualification"

    def night(self, s, on):
        s.enter_sunday_cup()
        s.press("cross", settle=0.5)
        s.c.wait_for_race(timeout=60, min_cars=2)
        end = time.monotonic() + 45
        while on and not s.logged(TestACarIsRoundInABeam.TOLD) and time.monotonic() < end:
            time.sleep(0.2)
        s.look(3.0)
        self.assertEqual(s.c.get_race_state()["weather"]["on"], int(on))
        self.assertEqual(bool(s.logged(TestACarIsRoundInABeam.TOLD)), on)

    def test_with_and_without(self):
        import shutil
        import tempfile
        from test_mods_e2e import SAMPLE, Game as Mods
        mods = Path(tempfile.mkdtemp(prefix="gt4_rygar_night."))
        self.addCleanup(shutil.rmtree, mods, True)
        shutil.copytree(SAMPLE, mods / "mods" / "Longer Sundays")
        (mods / "options.ini").write_text("")
        env = {**self.env, "GT4_MODS_DIR": to_wine_path(mods / "mods"), "GT4_MODS_OPTIONS": to_wine_path(mods / "options.ini"), "GT4_PATCHES_LOG": "1"}
        variant = "ztune_specii" if career.gtmode.specii_image() else "ztune"
        self.s = s = career.Career.start("TestNightWithMods", variant, ini=("rygar = true", self.OFF), env=env)
        self.addCleanup(lambda: self.s.close(career.gone_wrong(self)))
        s.boot_to_map()
        self.assertIn("Sunday Sprint", Mods.hall(self))
        had = s.credits()
        card = s.save_card(s.artifacts / "card")
        self.night(s, True)
        s.close(False)
        for name, on, ini in (("TestNightRygarAlone", True, ("rygar = true", self.OFF)), ("TestNightNoMods", False, ("rygar = false",))):
            self.s = s = career.Career.start(name, "original", ini=ini, card=card, env=self.env)
            s.boot_to_map()
            self.assertEqual(s.credits(), had)
            self.assertNotIn("Sunday Sprint", Mods.hall(self))  # (what the mod brought is gone)
            self.night(s, on)
            s.close(False)


class TestQualifyingIsDry(menus.Game):
    """The session has the start's weather, standing still."""
    env = sky(NIGHT, STORM)

    def test_the_clock_stands(self):
        s = self.s
        self.sunday_cup()
        s.press("cross", settle=1.0)
        st = s.laps(1)["weather"]
        self.assertEqual((st["on"], st["ms"]), (1, 0))
        s.leave_session()


# (the classes these are made of have their own file)
def load_tests(loader, _tests, _pattern):
    suite = unittest.TestSuite()
    for thing in list(globals().values()):
        if isinstance(thing, type) and issubclass(thing, unittest.TestCase) and thing.__module__ == __name__ and thing.__name__.startswith("Test"):
            suite.addTests(loader.loadTestsFromTestCase(thing))
    return suite


if __name__ == "__main__":
    unittest.main()
