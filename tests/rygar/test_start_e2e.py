#!/usr/bin/env python3
"""Rygar Edition's starts: two files at 30 km/h, everyone accelerating together, the merge after the line.

  python3 tests/rygar/test_start_e2e.py [-v] [Test...]     (tests/rygar/side_by_side.sh runs the classes one or two at once)
"""
import math
import os
import struct
import sys
import unittest

from career import gtmode
import gt4_env
from common import FAST, logged, race

ROLLS, STANDS = "am_spider_0001", "am_kcar_0001"


class Start(unittest.TestCase):
    """The run-up of one race, 0.25 s apart, until every rival is 500 m past the line."""
    course, race, cars, more, files, front = "autumn", ROLLS, 6, {}, (-2.25, 2.25), -120
    straight, apart = 999, 1  # metres before the line where the files go straight; further back they follow the road, so far apart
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
        self.assertTrue(logged(self.g, "rolling start in two files"))
        by_place = sorted(self.seen[0], key=lambda c: -c["at"])
        rows = len(by_place)
        gap = 16
        late = by_place[0]["at"] - self.front  # (the race went on until the first look)
        self.assertTrue(-1 < late < 5, late)
        for i, c in enumerate(by_place):
            self.assertAlmostEqual(c["at"], self.front + late - i // 2 * gap - i % 2 * gap / 2, delta=5, msg=f"place {i + 1} of {rows}")
            if c["at"] > -self.straight:
                self.assertAlmostEqual(c["beside"], self.files[i % 2], delta=0.5, msg=f"place {i + 1}")
            else:  # each still on its own side of the car before it
                self.assertGreater((c["beside"] - by_place[i - 1]["beside"]) * (1 if i % 2 else -1), self.apart, f"place {i + 1}")

    def test_2_the_run_up(self):
        up = self.run_up()
        self.assertGreater(len(up), 10)
        side = [self.files[0] if (c["beside"] > (self.files[0] + self.files[1]) / 2) == (self.files[0] > self.files[1]) else self.files[1] for c in up[0]]
        for moment in up:
            for i, c in enumerate(moment):
                self.assertTrue(26 < c["kmh"] < 34, (i, c))
                if c["at"] > -self.straight:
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


def road(g):
    """The points of the racing line that have road, where a field runs up: GT4 finds none under a crest that is far above the line's own height."""
    s = g.sample_course_spline(step_m=max(4.0, g.get_race_state()["course_length"] / 4000))  # (it gives 4096 points at most)
    return [p for p in s["points"] if p["point_id"] != -1 and (p["d"] < 700 or p["d"] > s["course_length"] - 1100)]


def off_the_road(cars, points, by=2.0):
    """The cars that aren't on it, above or below: (car, metres above it)."""
    off = []
    for i, c in enumerate(cars):
        x, y, z = c["pos"]
        p = min(points, key=lambda p: (p["x"] - x) ** 2 + (p["z"] - z) ** 2)
        if abs(y - p["y"]) > by:
            off.append((i, round(y - p["y"], 1)))
    return off


def run_up_on_the_road(test, g, over=8):
    """From where the cars are put to so many quarters of a second after the first has crossed the line: all on the road. Leaves the race
    paused, and says how far before the line they were put."""
    g.pause()
    points, st, left = road(g), g.get_race_state(), over
    length = st["course_length"]
    at = [round(c["course_v"] - (length if c["course_v"] > length / 2 else 0)) for c in st["cars"]]
    print(f"{type(test).__name__}: put at {at} m, {[round(c['pos'][1], 1) for c in st['cars']]} m high", flush=True)
    for moment in range(240):
        test.assertEqual(off_the_road(st["cars"], points), [], f"{moment / 4} s after the race began")
        if any(c["lap"] for c in st["cars"]):
            left -= 1
            if not left:
                return at
        st = g.step(15, include_state=True).get("state") or g.get_race_state()
    test.fail("nobody reached the line")


class TestCrest(unittest.TestCase):
    """Reverse Deep Forest runs up to its line over a crest that is further above the racing line's own height than GT4 looks for the
    road: three of the six cars were put under the hill."""
    ini, race, cars = ("rygar = true",), "jp_subaru_4wd_0504", 6  # (Stars of Pleiades, the fourth race)
    files = True

    def test_on_the_road(self):
        inst = race(course="r_deepforest", race=self.race, car="impreza_wg_sti_00", cars=self.cars, skip_countdown=False, autodrive=True, ini=self.ini, speed=2)
        self.addCleanup(inst.close)
        g = inst.client
        g.wait_for_race(timeout=60, min_cars=self.cars)
        at = run_up_on_the_road(self, g)
        self.assertEqual(bool(logged(g, "rolling start in two files")), self.files)
        if self.files:  # (else this shows nothing)
            self.assertTrue([d for d in at if -164 <= d <= -136], at)
            self.assertTrue(logged(g, "the line has no road at"))


class TestCrestArcade(TestCrest):
    """A single race in Arcade Mode."""
    race = "sample_entry_6"


class TestCrestBigGrid(TestCrest):
    ini, cars = ("rygar = true", "grid_cars = 24"), 24


class TestCrestNoMods(TestCrest):
    """GT4's own file, which is put down before the crest and drives over it."""
    ini, files = ("rygar = false", "vspec = false"), False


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
    """The last rows begin in the last corner."""
    straight = 190
    cars, more = 16, {"ini": ("rygar = true", "grid_cars = 16")}


class TestNarrow(TestTwoFiles):
    """Autumn Ring Mini reversed: its island leaves half a metre on one side."""
    course, files, front, ends, straight = "r_mini", (-0.5, 4.0), -75, False, 55


class TestTwoCars(TestTwoFiles):
    course, cars, files, front, ends = "r_capri", 2, (-0.5, 4.0), -99, False


class TestStandingCourse(TestTwoFiles):
    """High-Speed Ring has a standing grid of its own."""
    course = "highspeedring"


class TestClubmanCup(TestTwoFiles):
    """The Clubman Cup's second race: a cup without a rule for its start, on a course that rolls. The racing line is near the
    road's edge there: both files move over."""
    course, race, ends, straight, apart = "motegi_east", "pr_clubman_0002", False, 0, 3


class TestFamilyCup(TestTwoFiles):
    """A circuit's own Family Cup, which is in no hall."""
    course, race, ends, straight, apart = "motegi_east", "family", False, 0, 3


class TestOnAnyCore(unittest.TestCase):
    """While the files last a car's driver looks at the others, so the cars take turns; after them they run on several cores again. The
    race is the same with one core, with several, and with the cars' order turned round."""

    def drive(self, env):
        inst = race(course="motegi_east", race=ROLLS, cars=6, skip_countdown=False, autodrive=True, speed=4, env=env)
        try:
            g = inst.client
            g.wait_for_race(timeout=60, min_cars=6)
            g.pause()
            g.set_speed(FAST)
            st, seen = g.get_race_state(), []
            for _ in range(1500):  # (each tick, so that every run is looked at from the same one)
                if any(c["lap"] for c in st["cars"]):
                    break
                st = g.step(1, include_state=True).get("state") or g.get_race_state()
            for _ in range(45):
                seen.append([(c["lap"], round(c["course_v"], 3), round(c["pos"][0], 4), round(c["pos"][2], 4)) for c in st["cars"]])
                st = g.step(60, include_state=True).get("state") or g.get_race_state()
            return seen
        finally:
            inst.close()

    def test_the_same_race(self):
        several, one, backwards = (self.drive(env) for env in ({}, {"GT4_PHYS_PASSES": "0"}, {"GT4_PHYS_ORDER": "1"}))
        self.assertGreater(min(c[0] for c in several[-1]), 0)
        self.assertEqual(several, one)
        self.assertEqual(several, backwards)


class TestWall(Start):
    """The Nordschleife's start: a wall 1.5 m beside the line. The field's road is measured: it stands and drives clear of it."""
    course, ends = "nurburgring", False

    def test_they_move_over(self):
        self.assertEqual(logged(self.g, "beside the line"), [])  # (nobody had to find it by driving against it)
        near = [c["beside"] for s in self.seen[-3:] for c in s]
        self.assertLess(max(near), 4.6)
        self.assertGreater(min(near), -1.9)
        self.assertGreater(min(c["kmh"] for s in self.seen for c in s), 20)


def courses():
    """The disc's courses for a race of two or more, from its own tables: (name, the most cars, it rolls, its surface: 0 tarmac, 1 wet, 2 dirt, 3 snow)."""
    sys.path.insert(0, str(gtmode.ROOT / "tools"))
    import specdb
    db = specdb.DB(str(gt4_env.disc()[0]))
    rows, texts = db.table("COURSE").rows, db.raw("UnistrDB.sdb")
    count = struct.unpack_from("<I", texts, 4)[0]
    found = []
    for name, key in sorted(db.ids("COURSE").items()):
        row = rows.get(key)
        at = 16 + 4 * count + struct.unpack_from("<I", texts, 16 + 4 * struct.unpack_from("<I", row, 8)[0])[0] if row else 0
        # (no drag strips; and GT4 measures no way round its 100 m skid pad, which no event uses: nobody ever gets to a line there)
        if row and row[17] >= 2 and row[18] != 1 and str(name) != "testcourse_100m":
            found.append((str(name), row[17], texts[at + 2:at + 3] not in (b"0", b"\0"), row[16]))
    return found


class TestEveryCourse(unittest.TestCase):
    """The run-up and the first seconds on every course that has a rolling start: all reach the line, side by side, and drive on."""
    ini, asked, most, part, parts = ("rygar = true",), None, 6, 0, 3  # (in parts, which side_by_side.sh runs at once)

    def courses(self):
        return [(c, cars) for c, cars, rolls, _ in courses() if rolls][self.part :: self.parts]

    def test_it(self):
        only = os.environ.get("GT4_TEST_COURSES", "").split()
        inst = None
        try:
            for course, cars in self.courses():
                if only and course not in only:
                    continue
                cars = min(cars, self.most)
                spec = {"course": course, "race": "pr_clubman_0002" if cars > 2 else "rh_capri_e_0001", "car": "ka_01", "opponents": ["today_g_85"] * (cars - 1), "grid_cars": cars,
                        **({"start_type": self.asked} if self.asked else {})}
                if inst is None or inst.proc.poll() is not None:
                    inst = race(course=course, race=spec["race"], cars=cars, skip_countdown=False, autodrive=True, ini=self.ini, speed=4, **({"start_type": self.asked} if self.asked else {}))
                    inst.client.wait_for_race(timeout=60, min_cars=cars)
                else:
                    inst.client.resume()
                    inst.client.set_speed(4)
                    inst.client.launch_race(**spec, wait=True)
                g = inst.client
                g.pause()
                g.set_speed(FAST)
                with self.subTest(course=course):
                    self.one(g, course, cars)
        finally:
            if inst:
                inst.close()

    def one(self, g, course, cars):
        st = g.get_race_state()
        length = st["course_length"]

        def metres(c):  # from the line; the lap is counted a moment after the course's metres begin again
            return c["course_v"] - (length if c["lap"] == 0 and c["course_v"] > length / 2 else 0)

        self.assertEqual(len(st["cars"]), cars)
        self.assertGreater(min(c["speed"] for c in st["cars"]) * 3.6, 20)
        self.assertLess(max(c["speed"] for c in st["cars"]) * 3.6, 40)
        said = logged(g, "rygar: rolling start in two files")
        self.assertIn(f"two files: {cars} cars", said[-1])
        self.assertTrue(logged(g, "road measured"), "the road was not measured")
        walls = len(logged(g, "beside the line"))
        slow, over, points = [], None, road(g)
        for moment in range(200):
            if over is None:
                self.assertEqual(off_the_road(st["cars"], points), [], f"not on the road, {moment / 4} s after the race began")
                slow += [(moment, i, round(metres(c)), round(c["speed"] * 3.6)) for i, c in enumerate(st["cars"]) if c["auto_mode"] == 1 and c["speed"] * 3.6 < 20]
                if any(c["lap"] for c in st["cars"]):
                    over = moment
                    self.assertEqual({c["auto_mode"] for c in st["cars"]}, {0})
            elif moment >= over + 40:  # 10 s after the first
                break
            st = g.step(15, include_state=True).get("state") or g.get_race_state()
        end, kmh = [round(metres(c)) for c in st["cars"]], [round(c["speed"] * 3.6) for c in st["cars"]]
        met = [line.split("rygar: ")[-1] for line in logged(g, "beside the line")[walls:]]
        print(f"{type(self).__name__} {course}: over at {over}, then {end} m, {kmh} km/h, slow {slow[:3]} {met}", flush=True)
        self.assertIsNotNone(over, "nobody reached the line")
        self.assertEqual(slow, [])
        if course != "r_smtsouth":  # (a barrier that isn't in the course's mesh: found by driving)
            self.assertEqual(met, [], "a car met something that the measured road doesn't have")
        self.assertGreater(min(end[1:]), 0, "one never reached the line")  # (car 0 is the player's, whom nobody drives after it)


class TestEveryCourse2(TestEveryCourse):
    part = 1


class TestEveryCourse3(TestEveryCourse):
    part = 2


class TestEveryCourseAsked(TestEveryCourse):
    """The player asked for rolling starts in every race (start_type = rolling, the launcher's Enhancements): dirt, snow and the courses
    with a grid of their own as well."""
    ini, asked = ("rygar = true", "start_type = rolling"), "rolling"

    def courses(self):
        return [(c, cars) for c, cars, rolls, _ in courses() if not rolls][self.part :: self.parts]


class TestEveryCourseAsked2(TestEveryCourseAsked):
    part = 1


class TestEveryCourseAsked3(TestEveryCourseAsked):
    part = 2


class TestStands(Start):
    """A standing cup on a course that rolls."""
    race, ends = STANDS, False

    def test_on_the_grid(self):
        self.assertLess(max(abs(c["kmh"]) for c in self.seen[0]), 1)
        self.assertEqual(self.first["start_type_used"], 2)
        self.assertFalse(logged(self.g, "rolling start in two files"))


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
        self.assertFalse(logged(self.g, "rolling start in two files"))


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
