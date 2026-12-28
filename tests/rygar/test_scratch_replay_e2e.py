#!/usr/bin/env python3
"""Car damage's scratches in a race's replay: from memory straight after it, and saved to the card and loaded again.

The scratches aren't in the replay: they form again from the same scrapes. So every scrape the game logs must come again in the
same order with the same numbers. GT4_SCRATCH_SHOTS=folder keeps pictures of the car from four corners at the same race time.
"""
import math
import os
import re
import sys
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_career_e2e as career  # noqa: E402
from common import Track  # noqa: E402

SHOTS = os.environ.get("GT4_SCRATCH_SHOTS")


class TestScratchesInReplays(career.TestReplayAfterDemoAndSave):
    ini = ("rygar = true", "rygar_off = qualifying", "driving_aids = off", "damage_driving = true",
           "race_view_bumper = false", "race_view_bonnet = false")  # (the chase view: the others leave the player's own car out)
    env = {"GT4_RYGAR_START": "1", "GT4_DAMAGE_LOG": "1"}

    def setUp(self):
        os.environ["GT4_DAMAGE_LOG"] = "1"  # (the runs that load the saved replay start without self.env)
        self.scrapes, self.at = {}, None
        super().setUp()

    def rubs(self):
        """The scrapes logged since the last race or replay began."""
        lines = self.s.logged("damage: ")
        began = max((i for i, l in enumerate(lines) if "acts on driving" in l or "visual only" in l), default=0)
        return [re.sub(r"^.*?damage: ", "", l).strip() for l in lines[began:] if " scrapes " in l]

    def pictures(self, name, mode):
        c = self.s.c
        c.pause()
        st = c.get_race_state()
        self.scrapes[name] = self.rubs()
        print(f"{name}: {len(self.scrapes[name])} scrapes by {st['race_clock_ms']} ms", flush=True)
        if SHOTS:
            Path(SHOTS).mkdir(parents=True, exist_ok=True)
            q = st["cars"][0]
            (x, y, z), w = q["pos"], q["yaw"]
            fx, fz = -math.sin(w), -math.cos(w)
            for corner, side, along in (("RF", 1, 1), ("RB", 1, -1), ("LF", -1, 1), ("LB", -1, -1), ("L", -1, 0)):
                far = 1.0 if mode == 0 else 3.4  # (a replay's own cameras are zoomed in, and keep their lens)
                ex, ez = x + (-fz * side * 3.4 + fx * along * 2.4) * far, z + (fx * side * 3.4 + fz * along * 2.4) * far
                c.set_camera([ex, y + .45 + 1.7 * far, ez], [x, y + .45, z], fov=50)
                c.step(2)
                time.sleep(.3)
                c.screenshot(path=str(Path(SHOTS) / f"{name}_{corner}.png"))
            c.clear_camera()
        c.resume()

    def along_the_wall(self):
        """On the pad (what a replay keeps), at a small angle to the wall on the left: it slides along it."""
        c = self.s.c
        if self.track is None:
            self.track = Track(c).points
        st = c.get_race_state()
        car = st["cars"][0]
        x, _, z = car["pos"]
        k = min(range(len(self.track)), key=lambda i: (self.track[i]["x"] - x) ** 2 + (self.track[i]["z"] - z) ** 2)
        a, b, w = self.track[k], self.track[(k + 1) % len(self.track)], car["yaw"]
        rx, rz, fx, fz = b["x"] - a["x"], b["z"] - a["z"], -math.sin(w), -math.cos(w)
        off = math.asin(max(-1.0, min(1.0, (fx * rz - fz * rx) / math.hypot(rx, rz))))  # + the nose to the road's left
        now = st["race_clock_ms"]
        if self.angles and now > self.angles[-1][0]:
            self.turning += 0.3 * ((off - self.angles[-1][1]) * 1000 / (now - self.angles[-1][0]) - self.turning)
        if not self.angles or now > self.angles[-1][0]:
            self.angles.append((now, round(off, 3), round(car["speed"], 1)))
        left = 3.0 * ((0.13 if self.at is None else -0.35) - off) - 0.9 * self.turning  # (without the second part it swings from wall to wall). R2: the modern layout's throttle
        c.set_input(r2=1.0 if car["speed"] < 17 else 0.0, lx=-max(-0.9, min(0.9, left)), ly=0.0, replace=True)
        return st

    def watch(self, mode, until=10 ** 9):
        """As the race's own, to one race time, then the pictures: once the car has slid along the wall enough (much longer ends
        the race: Rygar Edition's penalties)."""
        c, seen, name, looked = self.s.c, {}, None, 0.0
        if mode == 0:
            name, self.at, self.track, self.angles, self.turning = "race", None, None, [], 0.0
            c.set_speed(1)
        else:
            name = next(n for n in ("replay", "saved", "saved_mods_off") if n not in self.scrapes)
        end = time.monotonic() + 90
        while time.monotonic() < end:
            st = self.along_the_wall() if mode == 0 else c.get_race_state()
            if st.get("in_race") and st["run_mode"] == mode:
                clock = st["race_clock_ms"]
                if mode == 0 and time.monotonic() - looked > 0.4:
                    looked = time.monotonic()
                    if sum(l.startswith("car 0 scrapes a wall") for l in self.rubs()) >= 6:
                        self.at = self.at or clock + 4500  # (then off the wall, which would hide that side)
                if self.at is not None and clock > self.at:
                    self.pictures(name, mode)
                    break
                seen[clock] = [(car["lap"], round(car["pos"][0], 2), round(car["pos"][2], 2)) for car in st["cars"]], st["rygar"]["penalties"], st["cars"][0]["fuel_max"]
            elif seen:
                break
            time.sleep(0.005)
        self.assertIn(name, self.scrapes, f"never got to {self.at} ms: {len(seen)} looks, the last {max(seen, default=None)}, {self.s.logged("damage: ")[-40:]}, {self.angles[::25]}")
        return seen

    def test_after_demo_and_saved_replay(self):
        super().test_after_demo_and_saved_replay()
        race = self.scrapes["race"]
        print("\n".join(race), flush=True)
        self.assertGreater(sum(l.startswith("car 0 scrapes a wall") for l in race), 2, race[:5])
        for name, again in self.scrapes.items():
            n = min(len(race), len(again))  # (the pause comes a few frames sooner or later)
            print(name, n, "of", len(race), "same:", again[:n] == race[:n], flush=True)
            self.assertGreaterEqual(n, len(race) - 6, name)
            self.assertEqual(again[:n], race[:n], name)


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], "TestScratchesInReplays", "-v"])
