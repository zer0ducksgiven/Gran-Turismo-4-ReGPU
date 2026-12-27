#!/usr/bin/env python3
"""Rygar Edition's starts: two files at 30 km/h, everyone accelerating together, the merge after the line.

  python3 tests/rygar/test_start_e2e.py [-v] [Test...]     (tests/rygar/side_by_side.sh runs the classes one or two at once)
"""
import math
import unittest

from career import gtmode
from common import FAST, logged, race

ROLLS, STANDS = "am_spider_0001", "am_kcar_0001"


class Start(unittest.TestCase):
    """The run-up of one race, 0.25 s apart, until every rival is 500 m past the line."""
    course, race, cars, more, files, front = "autumn", ROLLS, 6, {}, (-2.25, 2.25), -120
    ends = True  # watched until the field has merged

    @classmethod
    def setUpClass(cls):
        # The race runs while the test waits for it: not so fast that the first look comes late.
        cls.inst = race(course=cls.course, race=cls.race, cars=cls.cars, skip_countdown=False, autodrive=True, speed=min(4, FAST), **cls.more)
        g = cls.g = cls.inst.client
        try:
            g.wait_for_race(timeout=60, min_cars=cls.cars)
            g.pause()
            g.set_speed(FAST)
            cls.first = st = g.get_race_state()
            cls.length = length = st["course_length"]
            points = g.sample_course_spline(step_m=max(2.0, length / 4000))["points"]
            near = [p for p in points if p["d"] < 700 or p["d"] > length - 800]

            def beside(car):  # metres to the right of the course line
                x, _, z = car["pos"]
                i = min(range(len(near)), key=lambda k: (near[k]["x"] - x) ** 2 + (near[k]["z"] - z) ** 2)
                p, q = near[i - 1] if i else near[i], near[min(i + 1, len(near) - 1)]
                h = math.atan2(q["x"] - p["x"], q["z"] - p["z"])
                return (x - near[i]["x"]) * math.cos(h) - (z - near[i]["z"]) * math.sin(h)
            cls.seen = []
            for _ in range(240):
                cls.seen.append([{"at": c["course_v"] - (length if c["lap"] == 0 else 0), "beside": beside(c), "kmh": c["speed"] * 3.6, "lap": c["lap"],
                                  "auto": c["auto_mode"], "gas": c["throttle"]} for c in st["cars"][:cls.cars]])
                at = [c["at"] for c in cls.seen[-1]]
                if min(at[1:]) > (500 if cls.ends else 0) or (not cls.ends and max(at) > 0):
                    break
                st = g.step(15, include_state=True).get("state") or g.get_race_state()
            cls.rank = [c["rank"] for c in cls.first["cars"]]
        except BaseException:
            cls.inst.close()
            raise

    @classmethod
    def tearDownClass(cls):
        cls.inst.close()

    def run_up(self):
        """The moments before anyone is 30 m from the line."""
        return [s for s in self.seen if max(c["at"] for c in s) < -30]


class TestTwoFiles(Start):
    def test_1_the_grid(self):
        self.assertTrue(logged(self.g, "two files"))
        by_place = sorted(self.seen[0], key=lambda c: -c["at"])
        rows = len(by_place)
        gap = 16
        for i, c in enumerate(by_place):
            self.assertAlmostEqual(c["at"], self.front - i // 2 * gap - i % 2 * gap / 2, delta=5, msg=f"place {i + 1} of {rows}")
            self.assertAlmostEqual(c["beside"], self.files[i % 2], delta=0.5, msg=f"place {i + 1}")

    def test_2_the_run_up(self):
        up = self.run_up()
        self.assertGreater(len(up), 10)
        side = [self.files[0] if (c["beside"] > (self.files[0] + self.files[1]) / 2) == (self.files[0] > self.files[1]) else self.files[1] for c in up[0]]
        for moment in up:
            for i, c in enumerate(moment):
                self.assertTrue(26 < c["kmh"] < 34, (i, c))
                self.assertAlmostEqual(c["beside"], side[i], delta=0.6, msg=(i, c))
                self.assertEqual(c["auto"], 1)

    def test_3_they_go_together(self):
        k = next(k for k, s in enumerate(self.seen) if max(c["at"] for c in s) > -25)
        self.assertTrue(all(c["kmh"] < 40 for c in self.seen[k]), self.seen[k])
        later = self.seen[k + 4]  # a second
        self.assertTrue(all(c["kmh"] > self.seen[k][i]["kmh"] + 2 for i, c in enumerate(later)), (self.seen[k], later))

    def test_4_the_first_over_the_line_frees_all(self):
        over = next(s for s in self.seen if any(c["lap"] for c in s))
        self.assertEqual({c["auto"] for c in over}, {0})

    def test_5_the_merge(self):
        if not self.ends:
            self.skipTest("not watched so far")
        for moment in self.seen:
            for i, c in enumerate(moment[1:], 1):  # (nobody drives the player's car after the line)
                self.assertGreater(c["kmh"], 20, (i, c))
        self.assertGreater(min(c["at"] for c in self.seen[-1][1:]), 500)  # nobody left behind
        for i in range(1, self.cars):  # from its file to where GT4 drives, bit by bit
            way = [s[i]["beside"] for s in self.seen if 0 < s[i]["at"] < 60]
            self.assertLess(max(abs(b - a) for a, b in zip(way, way[1:])), 1.2, (i, way))


class TestTwoFiles360(TestTwoFiles):
    more = {"hz": 360}


class TestNoWheelspinAidsOff(unittest.TestCase):
    """Rolling start release keeps autopilot TCS active even when player driving aids are off, and never forces throttle past autopilot braking."""
    def test_autopilot_tcs_and_no_throttle_slam(self):
        inst = race(course="laguna", race=ROLLS, car="zonda_c12s_gmv_02", cars=6,
                    ini=("rygar = true", "vspec = true", "driving_aids = off"), hz=360,
                    skip_countdown=False, autodrive=True, speed=min(4, FAST))
        self.addCleanup(inst.close)
        g = inst.client
        g.wait_for_race(timeout=60, min_cars=6)
        g.pause()
        g.set_speed(FAST)
        st = g.get_race_state()
        length = st["course_length"]
        max_slip, max_rpm, rpm_max, max_eff_over_thr = 0.0, 0.0, 0.0, 0.0
        kmh_at_go, kmh_at_handover = None, None
        for _ in range(260):
            st = g.get_race_state()
            c0 = st["cars"][0]
            max_at = max(c["course_v"] - (length if c["lap"] == 0 else 0) for c in st["cars"][:6])
            if c0["auto_mode"] == 1 and max_at > -25:
                if kmh_at_go is None:
                    kmh_at_go = c0["speed"] * 3.6
                max_slip = max(max_slip, max(abs(w["slip_along"]) for w in c0["wheels"]))
                max_rpm = max(max_rpm, c0["rpm"])
                rpm_max = max(rpm_max, c0["rpm_max"])
                max_eff_over_thr = max(max_eff_over_thr, c0["throttle_effective"] - c0["throttle"])
            if c0["auto_mode"] == 0:
                kmh_at_handover = c0["speed"] * 3.6
                break
            g.step(5)
        self.assertIsNotNone(kmh_at_go)
        self.assertIsNotNone(kmh_at_handover)
        self.assertGreater(kmh_at_handover, kmh_at_go + 15, (kmh_at_go, kmh_at_handover))
        self.assertLess(max_slip, 2.5, f"rear wheels spun out during autopilot release (max_slip={max_slip:.2f}, max_rpm={max_rpm:.0f})")
        self.assertLess(max_rpm, rpm_max * 0.95, f"bounced off rev limiter during autopilot release (max_rpm={max_rpm:.0f}/{rpm_max:.0f})")
        self.assertLess(max_eff_over_thr, 0.02, f"throttle_effective exceeded autopilot throttle by {max_eff_over_thr:.2f}")


class TestBigGrid(TestTwoFiles):
    cars, more = 16, {"ini": ("rygar = true", "grid_cars = 16")}


class TestNarrow(TestTwoFiles):
    """Autumn Ring Mini reversed: its island leaves half a metre on one side."""
    course, files, front, ends = "r_mini", (-0.5, 4.0), -75, False


class TestTwoCars(TestTwoFiles):
    course, cars, files, front, ends = "r_capri", 2, (-0.5, 4.0), -99, False


class TestStandingCourse(TestTwoFiles):
    """High-Speed Ring has a standing grid of its own."""
    course = "highspeedring"


class TestWall(Start):
    """The Nordschleife's start: a wall 1.5 m beside the line. The field finds it and moves over."""
    course, ends = "nurburgring", False

    def test_they_move_over(self):
        said = logged(self.g, "beside the line")
        self.assertEqual(len(said), 1, said)
        near = [c["beside"] for s in self.seen[-3:] for c in s]
        self.assertLess(max(near), 4.6)
        self.assertGreater(min(near), -1.9)
        self.assertGreater(min(c["kmh"] for s in self.seen for c in s), 10)


class TestStands(Start):
    """A standing cup on a course that rolls."""
    race, ends = STANDS, False

    def test_on_the_grid(self):
        self.assertLess(max(abs(c["kmh"]) for c in self.seen[0]), 1)
        self.assertEqual(self.first["start_type_used"], 2)
        self.assertFalse(logged(self.g, "two files"))


class TestPlayersChoice(TestStands):
    """The player asked for standing starts: that comes before the cup's rule."""
    race, more = ROLLS, {"ini": ("rygar = true", "start_type = standing")}


class TestOff(Start):
    """Without the mod GT4 rolls as it always did: one file, 80 km/h."""
    more, ends = {"ini": ("rygar = false",)}, False

    def test_gt4s_own(self):
        for c in self.seen[0]:
            self.assertAlmostEqual(c["kmh"], 80, delta=2)
        self.assertLess(max(abs(c["beside"]) for c in self.seen[0]), 0.6)
        self.assertFalse(logged(self.g, "two files"))


class TestFeatureOff(TestOff):
    more = {"ini": ("rygar = true", "rygar_off = start_types")}


def off_the_boxes(cars, bend=0.0):
    """How far each car stands from the box its place has, (sideways, along), first place first: the boxes go on straight back from
    GT4's six, two columns, but for a course that bends there (metres to the right, times the row behind the six squared)."""
    at = [(c["pos"][0], c["pos"][2]) for c in sorted(cars, key=lambda c: c["rank"])]
    off = []
    for place, (x, z) in enumerate(at):
        first, third = at[place % 2], at[place % 2 + 4]
        dx, dz = (third[0] - first[0]) / 2, (third[1] - first[1]) / 2
        row, k = math.hypot(dx, dz), place // 2
        ax, az = x - first[0] - k * dx, z - first[1] - k * dz
        off.append((round((ax * dz - az * dx) / row - bend * max(k - 2, 0) ** 2, 2), round((ax * dx + az * dz) / row, 2)))
    return off


class TestPaintedGrid(unittest.TestCase):
    """The courses that paint more boxes than GT4 has cars: those behind the sixth stand in them too, not beside them."""
    # course: the boxes there are (of 16 cars), the way they bend
    PAINTED = {"fisco": (16, 0), "new_fisco": (16, 0), "suzuka": (16, 0), "suzuka_east": (16, 0), "motegi": (16, 0), "motegi_east": (16, 0), "motegi_west": (16, 0),
               "grandvalley": (16, 0), "r_grandvalley": (16, 0), "montecarlo": (16, 0.088), "mini": (11, 0), "trialmt": (8, 0)}
    CARS, variant, mods = 16, "original", ("rygar = false",)

    def test_they_stand_in_the_boxes(self):
        if self.variant == "ztune_specii" and gtmode.specii_image() is None:
            self.skipTest("no Spec II image")
        inst = None
        try:
            for course, (boxes, bend) in self.PAINTED.items():
                if inst is None:
                    ini = (*gtmode.variant_ini(self.variant), *self.mods, f"grid_cars = {self.CARS}", "start_type = standing")
                    inst = race(course=course, race=STANDS, cars=self.CARS, skip_countdown=False, ini=ini, speed=4)
                    inst.client.wait_for_race(timeout=60, min_cars=self.CARS)
                else:
                    inst.client.resume()
                    inst.client.launch_race(course=course, race=STANDS, car="ka_01", opponents=["today_g_85"] * (self.CARS - 1), grid_cars=self.CARS,
                                            start_type="standing", wait=True)
                inst.client.pause()
                cars = inst.client.get_race_state()["cars"]
                with self.subTest(course=course):
                    self.assertEqual(len(cars), self.CARS)
                    off = off_the_boxes(cars, bend)[:boxes]
                    print(f"{type(self).__name__} {course}: {off[6:]}", flush=True)
                    self.assertLess(max(abs(side) for side, _ in off), 0.6, off)
                    self.assertLess(max(abs(along) for _, along in off), 1.5, off)
        finally:
            if inst:
                inst.close()


class TestPaintedGridMods(TestPaintedGrid):
    """With Z-tune, Spec II's content and Rygar Edition."""
    variant, mods = "ztune_specii", ("rygar = true",)


if __name__ == "__main__":
    unittest.main(verbosity=2)
