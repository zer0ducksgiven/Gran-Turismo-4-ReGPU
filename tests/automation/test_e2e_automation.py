#!/usr/bin/env python3
"""End-to-end automated integration test suite for GT4 ReGPU (retail gt4pc.exe).

Exercises all autonomous agent capabilities against real compiled gt4pc.exe instances:
  1. Immediate direct-race launch (skipping menus) with custom opponents, grid size, standing start,
     multi-car state readback, and on-demand PNG screenshot verification.
  2. Live car control (throttle, steering, braking, and controlling AI cars).
  3. Moving / teleporting cars around the track (by track distance+lane+lateral AND world coords,
     with initial speed).
  4. Sampling GT4's course spline and following an arbitrary custom offset spline with bounded CTE.
  5. Deterministic pause, exact N-frame stepping, and instant DynamicsConductor snapshot save/restore.
  6. Free camera override + screenshot + hot race switching (launch_race without restarting exe).
  7. Autonomous closed-loop menu navigation using UI widget-tree introspection + live pad input.
  8. Parallel multi-instance spawn (2 isolated headless instances running simultaneously).
  9. A GPU too slow for the race costs pictures, not the race's speed or the controls' answer.
 10. A GPU that is stuck ends the game with a log that says where, instead of a game that stands still.

Usage:
  python3 tests/automation/test_e2e_automation.py [-v] [TestName...]
"""
import json
import math
import os
import re
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import gt4_auto  # noqa: E402


def lit_screenshot(gt4):
    """A picture of a race that is past its fade in from black (its first 30 steps)."""
    gt4.wait_until(lambda: gt4.get_race_state().get("race_step", 0) >= 40, timeout=20.0)
    return gt4.screenshot()


def assert_non_black_png(png_bytes: bytes) -> None:
    assert png_bytes[:8] == b"\x89PNG\r\n\x1a\n", "not a valid PNG header"
    assert len(png_bytes) > 5000, f"PNG unexpectedly tiny ({len(png_bytes)} bytes)"
    try:
        import io
        import numpy as np
        from PIL import Image

        im = Image.open(io.BytesIO(png_bytes)).convert("L")
        arr = np.asarray(im, dtype=float)
        mean_luma = float(arr.mean())
        assert mean_luma > 5.0, f"screenshot appears blank/black (mean luma {mean_luma:.2f})"
    except ImportError:
        pass


def pictures_apart(a: bytes, b: bytes) -> float:
    """The mean difference of two pictures' pixels, 0 to 255."""
    import io
    from PIL import Image, ImageChops, ImageStat

    one, two = (Image.open(io.BytesIO(p)).convert("L") for p in (a, b))
    return ImageStat.Stat(ImageChops.difference(one, two)).mean[0]


@unittest.skipIf(os.environ.get("GT4_TEST_HEADLESS") == "1" or os.environ.get("GT4_TEST_CPU") == "1", "about the GPU")
class TestSharpRoad(unittest.TestCase):
    """No white line down the middle of a far road: the sharp filter's wide samples took it from the picture's other end."""

    def road(self, course, eye, to, up=None, down=0.0, fov=0, ini=(), env=None):
        """Without `up`, as the player sees it (Rygar Edition leaves the free camera's pictures as GT4 draws them)."""
        from PIL import Image
        inst = gt4_auto.GT4Instance.launch(
            direct_race={"course": course, "car": "ka_01", "grid_cars": 1, "skip_countdown": True},
            hidden=True, render_scale=3, ini_extra=["sharp_textures = true", "clarity = true", "msaa = 4", "deflicker = false", *ini], extra_env=env)
        self.addCleanup(inst.close)
        self.inst = inst
        g = inst.client
        g.wait_for_race(timeout=60, min_cars=1)
        g.pause()
        g.step(90)  # past the fade from black
        p = g.sample_course_spline(step_m=5)["points"]
        a, b = p[eye // 5], p[to // 5]
        g.teleport_car(car=0, distance=eye if up is None else eye - 10, speed=0)
        g.step(2)
        if up is not None:
            g.set_camera((a["x"], a["y"] + up, a["z"]), (b["x"], b["y"] + down, b["z"]), fov=fov)
        g.step(60)
        path = Path(inst.work_dir) / "road.png"
        g.screenshot(str(path))
        road = Image.open(path).convert("L")
        self.assertEqual(road.size, (1920, 1344))
        return road

    def test_motegi_east(self):
        """The inside of the bend just past the underpass, seen down the straight: the coordinates are floats."""
        from PIL import ImageStat
        road = self.road("motegi_east", 1870, 1915, 1.4, .45, 43)
        # A patch alongside it must still be filtered (the GS sampler alone gives 2.0).
        patch = ImageStat.Stat(road.crop((940, 710, 1120, 755)))
        self.assertGreater(patch.mean[0], 30)
        self.assertLess(patch.stddev[0], 1.8)
        ridge = [(1136, 662), (1122, 663), (1110, 664), (1102, 665), (1093, 666), (1087, 667), (1081, 668)]

        def excess(x, y):
            return road.getpixel((x, y)) - (road.getpixel((x - 6, y)) + road.getpixel((x + 6, y))) / 2

        self.assertLess(abs(sum(excess(x, y) for x, y in ridge) / len(ridge)), 5)  # 12.8 with wrap

    def no_line(self, road, columns, rows):
        """How far the brightest line across the asphalt stands out from what is above and below it."""
        asphalt = road.getpixel((columns[0], rows[-1]))
        self.assertTrue(25 < asphalt < 90, asphalt)  # (not the grass or a wall)
        line = [max(road.getpixel((x, y)) - max(road.getpixel((x, y - 3)), road.getpixel((x, y + 3))) for y in rows) for x in columns]
        self.assertLess(sum(line) / len(line), 8)

    def test_suzuka_west(self):
        """The road coming back from the corner ahead, across the picture: whole numbers, right up to the picture's end."""
        road = self.road("suzuka_west", 1400, 1470, 1.2, .9, 0, ["vspec = false", "rygar = false"])
        self.no_line(road, range(1160, 1330), range(671, 680))  # 2.5; 26.8 with the line

    def test_suzuka_west_mods(self):
        """The same road with Z-tune, Spec II's content where its image is, Rygar Edition and an installed mod."""
        import gt4_env
        specii = gt4_env.specii()[0]
        ini = ["vspec = true", "specii_image = " + (gt4_auto.to_wine_path(specii) if specii else ""), "rygar = true", "rygar_weather_quality = high"]
        road = self.road("suzuka_west", 1400, 1470, ini=ini, env={
            "GT4_MODS_DIR": gt4_auto.to_wine_path(ROOT / "docs" / "sample-mod"),
            "GT4_RYGAR_SEED": "5", "GT4_RYGAR_TIME": "2", "GT4_RYGAR_SKY": "2"})  # (a morning with clouds)
        self.no_line(road, range(1200, 1430), range(694, 703))  # 2.9; 21 with the line
        self.assertEqual(self.inst.client.get_race_state()["weather"]["on"], 1)
        self.assertIn("mods: Longer Sundays: on", self.inst.log_path.read_text(errors="replace"))


class TestRaceAutomationE2E(unittest.TestCase):
    """Single shared hidden GPU instance for fast comprehensive race feature verification."""

    inst: gt4_auto.GT4Instance
    gt4: gt4_auto.GT4Client

    @classmethod
    def setUpClass(cls) -> None:
        cls.inst = gt4_auto.GT4Instance.launch(
            direct_race={
                "course": "tsukuba",
                "car": "ka_01",
                "opponents": ["today_g_85", "midget2_d_type_98"],
                "grid_cars": 3,
                "camera": 2,
                "start_type": "standing",
                "skip_countdown": True,
            },
            hidden=True,
            speed=4.0,
            physics_hz=60,
            render_scale=1.0,
            clock_seed=42,
        )
        cls.gt4 = cls.inst.client
        st = cls.gt4.wait_for_race(timeout=60.0, min_cars=3)
        # Drop back to real-time 1x once on the grid and wait for countdown to finish.
        cls.gt4.set_speed(1.0)
        assert st["car_count"] == 3, f"expected 3 cars, got {st['car_count']}"

    @classmethod
    def tearDownClass(cls) -> None:
        cls.inst.close()

    def tearDown(self) -> None:
        try:
            self.gt4.resume()
            self.gt4.clear_inputs()
            self.gt4.clear_camera()
        except Exception:
            pass

    def test_01_direct_race_telemetry_and_screenshot(self) -> None:
        st = self.gt4.get_race_state()
        self.assertTrue(st["in_race"])
        self.assertEqual(st["car_count"], 3)
        self.assertEqual(st.get("course_code"), "tsukuba")
        self.assertGreater(st["course_length"], 1800.0)
        self.assertLess(st["course_length"], 2300.0)
        self.assertGreater(st.get("conductor_addr", 0), 0x00100000)
        self.assertGreater(st.get("race_org_addr", 0), 0x00100000)
        self.assertGreater(st.get("race_base_addr", 0), 0x00100000)
        self.assertGreaterEqual(st.get("phys_div", 0), 1)
        for i, car in enumerate(st["cars"]):
            self.assertEqual(car["index"], i)
            self.assertGreater(car.get("addr", 0), 0x00100000)
            self.assertTrue(car.get("car_name"), f"car {i} missing car_name")
            self.assertEqual(len(car["pos"]), 3)
            self.assertIn("hold_timer", car)
            self.assertIn("auto_mode", car)
            self.assertIn("throttle_effective", car)
            self.assertIn("abs_level", car)
            self.assertIn("tcs_level", car)
            self.assertIn("v_long", car)
            self.assertIn("rpm_idle", car)
            self.assertTrue(any(w["ground"] for w in car["wheels"]), f"car {i} has no wheel on ground")
            for wh in car["wheels"]:
                self.assertIn("spin_speed", wh)
                self.assertIn("load", wh)
                self.assertIn("fx", wh)

        # Verify guest pointer readback works directly with read_mem()!
        car0_addr = st["cars"][0]["addr"]
        raw_speed = self.gt4.read_mem(car0_addr + 0x640, 4)
        self.assertEqual(len(raw_speed), 4)

        png, w, h = lit_screenshot(self.gt4)
        self.assertGreaterEqual(w, 320)
        self.assertGreaterEqual(h, 200)
        assert_non_black_png(png)

    def test_02_pause_step_and_snapshot_restore(self) -> None:
        # Teleport to a rolling state so cars are moving and countdown is irrelevant.
        self.gt4.teleport_car(car=0, distance=150.0, lane=-1, speed=20.0)
        self.gt4.pause()
        st0 = self.gt4.get_race_state()
        step0 = st0["race_step"]
        time.sleep(0.25)
        st_still = self.gt4.get_race_state()
        self.assertEqual(st_still["race_step"], step0, "race_step moved while paused")

        self.gt4.save_snapshot("snap_test")
        pos0 = list(st_still["cars"][0]["pos"])
        clock0 = st_still["race_clock_ms"]

        self.gt4.set_car_control(car=0, throttle=1.0, steer=0.0)
        st_after = self.gt4.step(30, include_state=True)
        self.assertEqual(st_after["race_step"], step0 + 30)
        pos_after = st_after["cars"][0]["pos"]
        moved = math.hypot(pos_after[0] - pos0[0], pos_after[2] - pos0[2])
        self.assertGreater(moved, 4.0, f"car barely moved over 30 stepped frames ({moved:.2f}m)")

        # Restore snapshot and verify state snaps back cleanly.
        self.gt4.load_snapshot("snap_test")
        st_restored = self.gt4.get_race_state()
        pos_r = st_restored["cars"][0]["pos"]
        err = math.hypot(pos_r[0] - pos0[0], pos_r[2] - pos0[2])
        self.assertLess(err, 0.05, f"snapshot restore position error too large ({err:.3f}m)")
        self.assertEqual(st_restored["race_clock_ms"], clock0)
        self.gt4.resume()

    def test_03_live_car_control(self) -> None:
        self.gt4.pause()
        self.gt4.teleport_car(car=0, distance=200.0, lane=-1, speed=12.0)
        self.gt4.teleport_car(car=1, distance=240.0, lane=-1, speed=15.0)

        # Accelerate car 0 straight and brake car 1 (an AI car!) to a halt.
        self.gt4.set_car_control(car=0, throttle=1.0, steer=0.0, brake=0.0)
        self.gt4.set_car_control(car=1, throttle=0.0, steer=0.0, brake=1.0)
        st1 = self.gt4.step(90, include_state=True)
        # Ford Ka (60 hp) accelerates from 12.0 m/s to ~14.3 m/s over 1.5s at full throttle.
        self.assertGreater(st1["cars"][0]["speed"], 13.8, "car 0 failed to accelerate under throttle")
        self.assertLess(st1["cars"][1]["speed"], 5.0, "AI car 1 failed to brake under override")

        # Steer car 0 right (+0.7) and confirm yaw turns negative (GT4 +yaw is CCW/left).
        yaw_before = st1["cars"][0]["yaw"]
        self.gt4.set_car_control(car=0, throttle=0.6, steer=0.7, brake=0.0)
        st2 = self.gt4.step(30, include_state=True)
        dyaw = math.atan2(math.sin(st2["cars"][0]["yaw"] - yaw_before), math.cos(st2["cars"][0]["yaw"] - yaw_before))
        self.assertLess(dyaw, -0.05, f"steering right (+0.7) should turn yaw negative (dyaw={dyaw:.3f})")

        # Brake car 0 and verify deceleration.
        v_before = st2["cars"][0]["speed"]
        self.gt4.set_car_control(car=0, throttle=0.0, steer=0.0, brake=1.0)
        st3 = self.gt4.step(45, include_state=True)
        self.assertLess(st3["cars"][0]["speed"], v_before - 4.0, "car 0 failed to brake")
        self.gt4.resume()

    def test_04_teleport_cars_track_and_world(self) -> None:
        course = self.gt4.sample_course_spline(lane=-1, step_m=10.0)
        pts = course["points"]
        self.assertGreater(len(pts), 150)

        # Teleport car 0 to d=500m and car 1 to d=530m with lateral offset +2.5m.
        self.gt4.pause()
        self.gt4.teleport_car(car=0, distance=500.0, lane=-1, speed=22.0)
        self.gt4.teleport_car(car=1, distance=530.0, lane=-1, lateral_offset=2.5, speed=18.0)
        st = self.gt4.step(2, include_state=True)

        p500 = min(pts, key=lambda p: abs(p["d"] - 500.0))
        c0 = st["cars"][0]
        d0 = math.hypot(c0["pos"][0] - p500["x"], c0["pos"][2] - p500["z"])
        self.assertLess(d0, 8.0, f"car 0 teleported too far from d=500m ({d0:.2f}m)")
        self.assertGreater(c0["speed"], 18.0)
        self.assertTrue(any(w["ground"] for w in c0["wheels"]))

        # World-coordinate teleport for car 2 using point at d=800m.
        p800 = min(pts, key=lambda p: abs(p["d"] - 800.0))
        self.gt4.teleport_car(car=2, x=p800["x"], y=p800["y"], z=p800["z"], heading=p800["heading"], speed=15.0)
        st2 = self.gt4.step(2, include_state=True)
        c2 = st2["cars"][2]
        d2 = math.hypot(c2["pos"][0] - p800["x"], c2["pos"][2] - p800["z"])
        self.assertLess(d2, 6.0, f"car 2 world teleport missed target ({d2:.2f}m)")
        self.gt4.resume()

    def test_05_custom_spline_following(self) -> None:
        course = self.gt4.sample_course_spline(lane=-1, step_m=10.0)
        custom_spline = self.gt4.offset_spline(course["points"], lateral_offset_m=1.2, speed=20.0)

        self.gt4.pause()
        self.gt4.teleport_car(car=0, distance=100.0, lane=-1, speed=14.0)
        # Park AI cars far away so they don't block car 0 on the spline test.
        self.gt4.teleport_car(car=1, distance=1200.0, lane=-1, speed=0.0)
        self.gt4.teleport_car(car=2, distance=1300.0, lane=-1, speed=0.0)
        self.gt4.set_spline(custom_spline, car=0, loop=True, max_speed=22.0, max_lat_accel=7.0)

        start_pos = self.gt4.get_car(0)["pos"]
        max_cte = 0.0
        for block in range(10):  # 300 frames = 5.0 seconds
            st = self.gt4.step(30, include_state=True)
            c0 = st["cars"][0]
            self.assertIn("spline", c0)
            self.assertTrue(c0["spline"]["active"])
            if block >= 2:  # after initial 1s merge onto the 1.2m offset
                max_cte = max(max_cte, abs(c0["spline"]["cte"]))

        end_pos = st["cars"][0]["pos"]
        traveled = math.hypot(end_pos[0] - start_pos[0], end_pos[2] - start_pos[2])
        self.assertGreater(traveled, 55.0, f"spline follower barely advanced ({traveled:.1f}m)")
        self.assertLess(max_cte, 3.5, f"spline lateral error too high ({max_cte:.2f}m)")
        self.gt4.clear_spline(0)
        self.gt4.resume()

    def test_05b_graphics_setting_on_a_race_that_stands_still(self) -> None:
        """set_setting: the picture is another, and as it was when it is changed back."""
        x, y, z = self.gt4.get_car(0)["pos"]
        self.gt4.pause()
        self.gt4.save_snapshot("setting")
        self.gt4.set_camera(eye=[x + 6.0, y + 8.0, z + 6.0], target=[x, y + 0.5, z], fov=55.0)
        def drawn(on: int) -> bytes:
            self.gt4.set_setting("ss_lighting", on)
            self.gt4.load_snapshot("setting")
            self.gt4.step(2)
            time.sleep(0.15)
            return self.gt4.screenshot()[0]
        off = drawn(0)
        for _ in range(20): # (what the snapshot doesn't hold comes to rest first)
            before, off = off, drawn(0)
            if pictures_apart(before, off) < 0.05:
                break
        on, again = drawn(1), drawn(0)
        lit, back = pictures_apart(off, on), pictures_apart(off, again)
        self.assertGreater(lit, 0.5)
        self.assertLess(back, lit / 4)
        with self.assertRaises(Exception):
            self.gt4.set_setting("msaa", 4)
        self.gt4.resume()

    def test_06_free_camera_and_hot_race_switch(self) -> None:
        c0 = self.gt4.get_car(0)
        x, y, z = c0["pos"]
        self.gt4.set_camera(eye=[x + 6.0, y + 8.0, z + 6.0], target=[x, y + 0.5, z], fov=55.0)
        for _ in range(20): # (it is there with the next picture)
            time.sleep(0.15)
            cam = self.gt4.get_camera()
            if abs(cam["eye"][0] - x - 6.0) < 0.5:
                break
        self.assertTrue(cam.get("override_active"))
        self.assertTrue(cam.get("has_view"))
        self.assertTrue(cam.get("has_proj"))
        self.assertAlmostEqual(cam["eye"][0], x + 6.0, delta=0.5)
        self.assertAlmostEqual(cam["eye"][1], y + 8.0, delta=0.5)
        self.assertAlmostEqual(cam["eye"][2], z + 6.0, delta=0.5)
        self.assertAlmostEqual(cam["fov_deg"], 55.0, delta=1.5)
        png, w, h = self.gt4.screenshot()
        assert_non_black_png(png)
        self.gt4.clear_camera()

        # Verify perf stats, structured events, kernel threads, lossless log cursor, input readback,
        # in-process flight recorder (ring + JSONL), and GT4Instance.collect_diagnostics()!
        perf = self.gt4.get_perf_stats()
        self.assertGreater(perf["render_frames"], 0)
        self.assertGreater(perf["phys_step_samples"], 0)
        self.assertGreater(perf["phys_step_mean_us"], 0.0)
        self.assertGreater(perf["output_width"], 0)
        self.assertGreater(perf["last_prims"], 0)

        evs = self.gt4.get_events()
        self.assertGreater(evs["next_seq"], 0)
        self.assertTrue(any(e["tag"] == "race" for e in evs["events"]), f"no 'race' event in {evs['events']}")

        thr = self.gt4.get_threads()
        self.assertGreater(len(thr["threads"]), 0)
        self.assertGreater(thr["vsyncs"], 0)

        lg1 = self.gt4.get_logs_since(since=0, lines=50, filter="race")
        self.assertGreater(lg1["next_seq"], 0)
        self.assertGreater(len(lg1["entries"]), 0)
        lg2 = self.gt4.get_logs_since(since=lg1["next_seq"], lines=50)
        self.assertTrue(all(e["seq"] > lg1["next_seq"] for e in lg2["entries"]))

        inp = self.gt4.get_input_state()
        self.assertIn("pad", inp)
        self.assertIn("mouse", inp)
        self.assertIn("wheel", inp)

        # Flight recorder: in-memory ring + JSONL file streaming
        rec_file = self.inst.work_dir / "trace.jsonl"
        self.gt4.pause()
        self.gt4.start_recording(path=rec_file, every_n=2, max_frames=20, ring_capacity=200, clear_ring=True)
        self.gt4.step(20, include_state=False)
        rec_stop = self.gt4.stop_recording()
        self.assertGreaterEqual(rec_stop["frames_written"], 8)
        self.assertTrue(rec_file.is_file())
        rec_lines = [json.loads(line) for line in rec_file.read_text(encoding="utf-8").splitlines() if line.strip()]
        self.assertGreaterEqual(len(rec_lines), 8)
        self.assertEqual(rec_lines[0]["course_code"], "tsukuba")
        hist = self.gt4.get_history(last_n=50, compact=True)
        self.assertGreaterEqual(hist["count"], 18)
        self.gt4.resume()

        diag = self.inst.collect_diagnostics(log_tail=20, include_history=5)
        self.assertIsNone(diag["returncode"])
        self.assertIn("perf", diag)
        self.assertIn("threads", diag)
        self.assertIn("events", diag)
        self.assertGreater(len(diag.get("log_tail", [])), 0)

        # Hot-switch to Autumn Ring Mini ("mini") without restarting gt4pc.exe!
        self.gt4.set_speed(4.0)
        st2 = self.gt4.launch_race(course="mini", car="ka_01", grid_cars=2, skip_countdown=True, wait=True, timeout=60.0)
        self.gt4.set_speed(1.0)
        self.assertTrue(st2["in_race"])
        self.assertEqual(st2["car_count"], 2)
        self.assertEqual(st2.get("course_code"), "mini")
        self.assertLess(st2["course_length"], 1600.0, f"expected Autumn Ring Mini (<1600m), got {st2['course_length']}")


class TestAutonomousMenuNavigationE2E(unittest.TestCase):
    """Boots normally into menus (no direct_race), inspects UI tree, and navigates autonomously to a race."""

    def test_navigate_menus_to_race(self) -> None:
        with gt4_auto.GT4Instance.launch(
            hidden=True,
            speed=2.0,
            movie_cut=3.0,
            physics_hz=60,
            clock_seed=7,
        ) as gt4:
            # Wait for the first UI screen (CheckRoot / EntryRoot) to appear with named widgets.
            ui = gt4.wait_for_ui(timeout=30.0, min_widgets=3)
            self.assertTrue(ui.get("ui_active"), "UI never became active")
            named = [w["text"] for w in ui.get("widgets", []) if w.get("text")]
            self.assertGreater(len(named), 0, "expected named GT4 UI widgets in get_ui_state()")

            # Closed-loop autonomous navigation from brand-new save boot all the way into a live race:
            #   CheckRoot -> EntryRoot (enter driver name via focus/pad) -> ExplainRoot -> MovieRoot
            #   -> TopRoot (Arcade -> SingleRace) -> CategoryRoot -> CourseRoot -> MakerRoot -> CarRoot
            #   -> ArcadeRoot (Start) -> Live Race!
            nav_deadline = time.monotonic() + 60.0
            entered_race = False
            typed_letter = False
            seen_screens = set()
            while time.monotonic() < nav_deadline:
                st = gt4.get_race_state()
                if st.get("in_race") and st.get("race_step", 0) >= 1 and st.get("car_count", 0) >= 1:
                    entered_race = True
                    break
                ui = gt4.get_ui_state()
                root = gt4.root_screen(ui)
                if root:
                    seen_screens.add(root)
                foc_w = gt4.focused_widget(ui)
                foc = foc_w.get("text") if foc_w else None

                if root == "EntryRoot":
                    if not typed_letter:
                        if foc == "key_enter":
                            gt4.tap("left", duration=0.05, wait=True)
                            time.sleep(0.1)
                        else:
                            gt4.tap("cross", duration=0.06, wait=True)
                            typed_letter = True
                            time.sleep(0.2)
                    else:
                        if foc != "key_enter":
                            ke = gt4.find_widgets(name="key_enter", visible=True, ui_state=ui)
                            if ke:
                                gt4.focus_widget(ke[0]["addr"])
                                time.sleep(0.12)
                                ui2 = gt4.get_ui_state()
                                fw2 = gt4.focused_widget(ui2)
                                if not fw2 or fw2.get("text") != "key_enter":
                                    gt4.tap("right", duration=0.05, wait=True)
                                    time.sleep(0.1)
                            else:
                                gt4.tap("right", duration=0.05, wait=True)
                                time.sleep(0.1)
                        else:
                            gt4.tap("cross", duration=0.06, wait=True)
                            time.sleep(0.35)
                    continue

                if root == "TopRoot":
                    arcade = gt4.find_widgets(name="Arcade", visible=True, ui_state=ui)
                    if arcade and foc not in ("Arcade", "SingleRace"):
                        gt4.focus_widget(arcade[0]["addr"])
                        time.sleep(0.1)

                gt4.tap("cross", duration=0.08, wait=True)
                time.sleep(0.22)

            self.assertTrue(entered_race, f"autonomous menu navigation did not reach a live race (saw {sorted(seen_screens)})")
            self.assertIn("TopRoot", seen_screens, f"expected to observe TopRoot (saw {sorted(seen_screens)})")
            self.assertIn("ArcadeRoot", seen_screens, f"expected to observe ArcadeRoot (saw {sorted(seen_screens)})")
            png, w, h = lit_screenshot(gt4)
            assert_non_black_png(png)


class TestParallelInstancesE2E(unittest.TestCase):
    """Spawns two isolated headless gt4pc.exe instances concurrently on distinct ephemeral ports."""

    def test_two_concurrent_headless_instances(self) -> None:
        inst1 = gt4_auto.GT4Instance.launch(
            direct_race={"course": "tsukuba", "car": "ka_01", "grid_cars": 2},
            headless=True,
            speed=6.0,
            clock_seed=101,
        )
        try:
            inst2 = gt4_auto.GT4Instance.launch(
                direct_race={"course": "mini", "car": "ka_01", "grid_cars": 2, "skip_countdown": True},
                headless=True,
                speed=6.0,
                clock_seed=202,
            )
            try:
                self.assertNotEqual(inst1.client.port, inst2.client.port)
                st1 = inst1.client.wait_for_race(timeout=60.0, min_cars=2)
                st2 = inst2.client.wait_for_race(timeout=60.0, min_cars=2)
                self.assertGreater(st1["course_length"], 1800.0)
                self.assertLess(st2["course_length"], 1600.0)
            finally:
                inst2.close()
        finally:
            inst1.close()


@unittest.skipIf(os.environ.get("GT4_TEST_HEADLESS") == "1" or os.environ.get("GT4_TEST_CPU") == "1", "about the GPU")
class TestCopiedRunsE2E(unittest.TestCase):
    """Special Stage Route 5 draws each car's reflections over a copy of the course's: that is copied, not drawn with the GS's shader."""

    def last(self, what: str, **env: str) -> str:
        inst = gt4_auto.GT4Instance.launch(direct_race={"course": "route5", "car": "ka_01", "grid_cars": 3, "skip_countdown": True}, extra_env=env)
        try:
            gt4 = inst.client
            gt4.wait_for_race(timeout=60.0, min_cars=3)
            return gt4.wait_until(lambda: ([str(line) for line in gt4.get_logs(4000) if re.search(what, str(line))] or [None])[-1], timeout=30.0)
        finally:
            inst.close()

    def test_copied(self) -> None:
        self.assertRegex(self.last(r"copied into FBP \d+, \d"), r"FBP \d+ copied into FBP \d+, \d+x\d+")

    def test_the_next_car_s_only_where_it_was_drawn_over(self) -> None:
        self.assertRegex(self.last("drawn over"), r"FBP \d+ copied into FBP \d+ again, only where it was drawn over")

    def test_the_copy_is_what_was_drawn(self) -> None:
        for how, name in (("2", "drawn"), ("3", "copied")):
            with self.subTest(name):  # (3: whole copies and those of a part in turn, 32 pictures each, one compared in 20)
                self.assertRegex(self.last(r"copied runs: ([5-9]|\d\d) compared", GT4_COPY_RUNS=how), r"[1-9]\d* compared, [1-9]\d+ bytes \([1-9]\d* not 0\), 0 differ")


@unittest.skipIf(os.environ.get("GT4_TEST_HEADLESS") == "1" or os.environ.get("GT4_TEST_CPU") == "1", "about the GPU")
class TestLampTestsE2E(unittest.TestCase):
    """Special Stage Route 5's lamps are tested against the depths together (FoldLampTests): which show, and how much, is the same."""

    def last(self, what: str, clarity: str, **env: str) -> str:
        inst = gt4_auto.GT4Instance.launch(
            direct_race={"course": "route5", "car": "ka_01", "grid_cars": 2, "skip_countdown": True}, extra_env=env, ini_extra=["clarity = " + clarity]
        )
        try:
            gt4 = inst.client
            gt4.wait_for_race(timeout=60.0, min_cars=2)
            gt4.teleport_car(car=0, distance=560.0, speed=0)  # (some twenty in sight, others' cars and walls before them)
            return gt4.wait_until(lambda: ([str(line) for line in gt4.get_logs(4000) if re.search(what, str(line))] or [None])[-1], timeout=30.0)
        finally:
            inst.close()

    def test_together(self) -> None:
        self.assertRegex(self.last("lamps' tests in", "false"), r"[1-9]\d* lamps' tests in \d+ rounds")

    def test_the_same_either_way(self) -> None:
        for clarity in ("false", "true"):
            with self.subTest(clarity=clarity):
                self.assertRegex(self.last(r"copied runs:.*\([1-9]", clarity, GT4_LAMP_TESTS="3"), r"[1-9]\d* not 0\), 0 differ")


@unittest.skipIf(os.environ.get("GT4_TEST_HEADLESS") == "1" or os.environ.get("GT4_TEST_CPU") == "1", "about the GPU")
class TestSceneLinesE2E(unittest.TestCase):
    """The cut to a race's start reads the scene's target through the GS's memory, which needs two lines to each column. The race then
    kept them for 600 pictures: 2.5 times the pixels at 21:9, 15 s at 40 pictures a second in the snow (a player's log)."""

    def test_the_scene_has_the_screens_lines_soon(self) -> None:
        with gt4_auto.GT4Instance.launch(
            direct_race={"course": "infineon_nascar", "car": "nsx_s_zero_97", "race": "am_sunday_0001", "opponents": ["today_g_85"] * 5, "grid_cars": 6, "skip_countdown": True},
            width=1280, height=536, render_scale=0, ini_extra=["rygar = true", "aspect = 0", "ultrawide = 1", "msaa = 1"],
            extra_env={"GT4_RYGAR_TIME": "4", "GT4_RYGAR_SKY": "5", "GT4_RYGAR_SEED": "5"},  # (snow at dusk: its flakes and lights are in the cut)
        ) as g:
            g.wait_for_race(timeout=60, min_cars=2)
            g.pause()
            for _ in range(5):
                g.step(50)
            grids = {}  # of each target, by its size: the lines a GS pixel it was given, one after the other
            for line in g.get_logs(8000):
                if m := re.search(r"a target of (\d+x\d+): [\d.]+ x ([\d.]+) samples a GS pixel from here on \([\d.]+ x ([\d.]+) before", str(line)):
                    grids.setdefault(m[1], [float(m[3])]).append(float(m[2]))
            screen = 536 / 448  # (a line of the screen for a line of the scene)
            scene = [lines for lines in grids.values() if any(abs(n - screen) < .02 for n in lines)]
            self.assertTrue(scene, f"250 pictures after the start no scene has the screen's lines: {grids}")
            self.assertTrue(any(max(lines) > 1.5 for lines in scene), f"the cut did not read the scene: {grids}")
            for lines in scene:
                self.assertAlmostEqual(lines[-1], screen, delta=.02, msg=str(grids))


@unittest.skipIf(os.environ.get("GT4_TEST_HEADLESS") == "1" or os.environ.get("GT4_TEST_CPU") == "1", "about the GPU")
class TestStuckGpuE2E(unittest.TestCase):
    """A GPU that never finishes a picture (it is made to wait, not hung) ends the game, whose log says where it was."""

    def test_a_stuck_gpu_ends_the_game(self) -> None:
        marker = gt4_auto.find_default_exe().parent / "gt4_gpu_hang"
        had = marker.exists()
        with mock.patch.dict(os.environ, GT4_TEST_GPU_GUARD="0"):  # (this is no fault of the driver's)
            inst = gt4_auto.GT4Instance.launch(
                direct_race={"course": "tsukuba", "car": "ka_01", "grid_cars": 2, "skip_countdown": True},
                extra_env={"GT4_TEST_GPU_STUCK": "300", "GT4_GPU_WAIT": "3", "GT4_DRAW_MARKS": "1"},
            )
        try:
            inst.proc.wait(timeout=60)
            log = inst.log_path.read_text(errors="replace")
            self.assertIn("the GPU has finished nothing for 3 s", log)
            self.assertRegex(log, r"the GPU began \d+ of its \d+ draws")
            self.assertIn("FATAL: the graphics driver stopped responding", log)
        finally:
            inst.close()
            if not had:
                marker.unlink(missing_ok=True)


@unittest.skipIf(os.environ.get("GT4_TEST_HEADLESS") == "1" or os.environ.get("GT4_TEST_CPU") == "1", "about the GPU")
class TestSlowGpuE2E(unittest.TestCase):
    """A GPU that needs 25 ms a picture where a step lasts 16.7 (GT4_TEST_GPU_SLOW): the pictures queued, and the controls
    were answered seconds late (report #113). The race waits for it: fewer pictures, the same speed, an answer at once."""

    def race(self, hz, *ini):
        inst = gt4_auto.GT4Instance.launch(
            direct_race={"course": "tsukuba", "car": "ka_01", "grid_cars": 2, "skip_countdown": True},
            physics_hz=hz, ini_extra=ini, extra_env={"GT4_TEST_GPU_SLOW": "25", "GT4_HFR_STATS": "1"},
        )
        with inst as gt4:
            line = re.compile(r"steps: (\d+) race steps in (\d+) VBLANKs, (\d+) drawn; .* at most (\d+); from a step to its picture (\d+) ms")
            # (the second: the first has the race's load in it)
            found = gt4.wait_until(lambda: (line.findall(inst.log_path.read_text(errors="replace")) + [None, None])[1], timeout=90)
        steps, vblanks, drawn, ahead, late = map(int, found)
        self.assertLess(drawn, vblanks * 0.8, "the GPU was not slow")
        self.assertLessEqual(ahead, 6)
        self.assertLess(late, 160, "ms from a step to its picture")
        self.assertGreater(steps, vblanks * 0.95, "the race ran slow")

    def test_uncapped(self) -> None:
        self.race(360)

    def test_triple_screen(self) -> None:
        self.race(360, "triple = true")


class TestSlowGpu60E2E(TestSlowGpuE2E):
    """The same with the physics at 60 Hz."""

    def test_uncapped(self) -> None:  # (one picture a step)
        self.race(60)

    def test_triple_screen(self) -> None:
        self.race(60, "triple = true")

    def test_frame_interpolation(self) -> None:
        self.race(60, "frame_interpolation = true")


if __name__ == "__main__":
    unittest.main(verbosity=2)
