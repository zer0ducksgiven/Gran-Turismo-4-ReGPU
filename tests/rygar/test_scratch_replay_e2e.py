#!/usr/bin/env python3
"""Car damage's scratches in a race's replay: from memory straight after it, and saved to the card and loaded again.

The scratches aren't in the replay: they form again from the same scrapes. So every scrape the game logs must come again in the
same order with the same numbers: along a wall, with damage that acts on driving and with the kind that is only seen, and
against another car. GT4_SCRATCH_SHOTS=folder keeps pictures of the car from four corners at the same race time.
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


class TooLittleContact(Exception):
    """The race was over before the car had scraped enough: nothing to look at in its replay."""


class TestScratchesInReplays(career.TestReplayAfterDemoAndSave):
    ini = ("rygar = true", "rygar_off = qualifying", "driving_aids = off", "damage_driving = true",
           "race_view_bumper = false", "race_view_bonnet = false")  # (the chase view: the others leave the player's own car out)
    env = {"GT4_RYGAR_START": "1", "GT4_DAMAGE_LOG": "1"}
    rubbed, enough, after = "a wall", 6, 4500
    mods_off = "the same"  # (damage that acts on driving is part of its replay whatever the mods are now)

    def setUp(self):
        os.environ["GT4_DAMAGE_LOG"] = "1"  # (the runs that load the saved replay start without self.env)
        self.scrapes, self.at, self.other, self.side, self.yaw, self.behind = {}, None, None, None, 0.0, False
        super().setUp()

    def rubs(self):
        """The scrapes logged since the last race or replay began."""
        lines = self.s.logged("damage: ")
        began = max((i for i, l in enumerate(lines) if "acts on driving" in l or "visual only" in l or l.rstrip().endswith("damage: off") or "damage: off (" in l), default=0)
        return [re.sub(r"^.*?damage: ", "", l).strip() for l in lines[began:] if " scrapes " in l]

    def pictures(self, name, mode):
        c = self.s.c
        c.pause()
        st = c.get_race_state()
        self.scrapes[name] = self.rubs()
        print(f"{name}: {len(self.scrapes[name])} scrapes by {st['race_clock_ms']} ms", flush=True)
        if SHOTS:
            shots_in = Path(SHOTS) / type(self).__name__
            shots_in.mkdir(parents=True, exist_ok=True)
            shots = [(0, *v) for v in (("RF", 1, 1), ("RB", 1, -1), ("LF", -1, 1), ("LB", -1, -1), ("L", -1, 0))]
            if self.other:
                shots += [(self.other, "other" + k, *v) for k, *v in (("RF", 1, 1), ("RB", 1, -1), ("LF", -1, 1), ("LB", -1, -1))]
            for car, corner, side, along in shots:
                q = st["cars"][car]
                (x, y, z), w = q["pos"], q["yaw"]
                fx, fz = -math.sin(w), -math.cos(w)
                far = 1.0 if mode == 0 else 3.4  # (a replay's own cameras are zoomed in, and keep their lens)
                ex, ez = x + (-fz * side * 3.4 + fx * along * 2.4) * far, z + (fx * side * 3.4 + fz * along * 2.4) * far
                c.set_camera([ex, y + .45 + 1.7 * far, ez], [x, y + .45, z], fov=50)
                c.step(2)
                time.sleep(.3)
                c.screenshot(path=str(shots_in / f"{name}_{corner}.png"))
            c.clear_camera()
        c.resume()

    def drive(self):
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
            st = self.drive() if mode == 0 else c.get_race_state()
            if st.get("in_race") and st["run_mode"] == mode:
                clock = st["race_clock_ms"]
                if mode == 0 and time.monotonic() - looked > 0.4:
                    looked = time.monotonic()
                    n = sum(l.startswith("car 0 scrapes " + self.rubbed) for l in self.rubs())
                    if n >= self.enough or n > 2 and clock > 22000:  # (the race may not last to the sixth)
                        self.at = self.at or clock + self.after  # (then off the wall, which would hide that side)
                if self.at is not None and clock > self.at:
                    self.pictures(name, mode)
                    break
                seen[clock] = [(car["lap"], round(car["pos"][0], 2), round(car["pos"][2], 2)) for car in st["cars"]], st["rygar"]["penalties"], st["cars"][0]["fuel_max"]
            elif seen:
                break
            time.sleep(0.005)
        if mode == 0 and name not in self.scrapes:
            raise TooLittleContact(f"{len(self.rubs())} scrapes by {max(seen, default=None)} ms")
        self.assertIn(name, self.scrapes, f"never got to {self.at} ms: {len(seen)} looks, the last {max(seen, default=None)}, {self.s.logged("damage: ")[-40:]}, {self.angles[::25]}")
        return seen

    def test_after_demo_and_saved_replay(self):
        for left in (2, 1, 0):  # (the driving is only the way there: again when it went wrong)
            try:
                super().test_after_demo_and_saved_replay()
                break
            except TooLittleContact as e:
                print("too little contact:", e, flush=True)
                if not left:
                    raise
                self.doCleanups()
                self.setUp()
        race = self.scrapes["race"]
        print("\n".join(race), flush=True)
        self.assertGreater(sum(l.startswith("car 0 scrapes " + self.rubbed) for l in race), 2, race[:5])
        for name, again in self.scrapes.items():
            if name == "saved_mods_off" and self.mods_off != "the same":
                if self.mods_off == "none":
                    self.assertEqual(again, [], name)
                continue
            n = min(len(race), len(again))  # (the pause comes a few frames sooner or later)
            print(name, n, "of", len(race), "same:", again[:n] == race[:n], flush=True)
            self.assertGreaterEqual(n, len(race) - 6, name)
            self.assertEqual(again[:n], race[:n], name)


class TestSeenOnlyScratchesInReplays(TestScratchesInReplays):
    """Damage as it comes, not acting on driving: its replay has the scratches too, and none with the mods gone."""
    ini = tuple("damage_driving = false" if k.startswith("damage_driving") else k for k in TestScratchesInReplays.ini)
    damage, mods_off = "visual only", "none"


class TestCarToCarScratchesInReplays(TestScratchesInReplays):
    """The player's car leans on another one."""
    rubbed, enough, after = "a car", 3, 1200
    mods_off = "others"  # (some rivals have other numbers without Z-tune: nothing to compare once they touch)

    def drive(self):
        c = self.s.c
        st = c.get_race_state()
        car, now = st["cars"][0], st["race_clock_ms"]
        (x, _, z), w = car["pos"], car["yaw"]
        fx, fz = -math.sin(w), -math.cos(w)

        def seen(px, pz):  # ahead, to the right
            return (px - x) * fx + (pz - z) * fz, -(px - x) * fz + (pz - z) * fx
        if self.at is None:
            near = {i: seen(q["pos"][0], q["pos"][2]) for i, q in enumerate(st["cars"]) if i}
            pick = min(near, key=lambda i: math.hypot(*near[i]) + (30 if near[i][0] < -4 else 0))
            if self.other is None or math.hypot(*near[self.other]) > math.hypot(*near[pick]) + 6:
                self.other = pick
        q = st["cars"][self.other]
        ahead, right = seen(q["pos"][0], q["pos"][2])
        if self.side is None or abs(ahead) > 6:
            self.side = 1 if right < 0 else -1  # (the side of it this car is on)
        if ahead < -3:
            self.behind = True
        elif ahead > -1.8:
            self.behind = False
        gap = self.side * (4.0 if self.at or self.behind else 1.9 if ahead > 4 else 0.2)  # (behind: out of its way, so that it comes by)
        chase = ahead > 9 or ahead < -60 or abs(right) > 9  # (too far to lean on it yet: along the road, and into them where they brake)
        if self.track is None:
            self.track = Track(c).points
        n = len(self.track)

        def road(px, pz, far):  # the road `far` metres on from there: a point and the way to its right
            k = min(range(n), key=lambda i: (self.track[i]["x"] - px) ** 2 + (self.track[i]["z"] - pz) ** 2)
            while True:
                p, k = self.track[k], (k + 1) % n
                dx, dz = self.track[k]["x"] - p["x"], self.track[k]["z"] - p["z"]
                step = max(0.05, math.hypot(dx, dz))
                far -= step
                if far <= 0:
                    return p["x"], p["z"], -dz / step, dx / step
        if chase:
            tx, tz, _, _ = road(x, z, 8 + 1.1 * car["speed"])
        else:  # beside it: as far from the road's middle as it is, less the gap
            ox, oz = q["pos"][0], q["pos"][2]
            mx, mz, sx, sz = road(ox, oz, 0)
            off = (ox - mx) * sx + (oz - mz) * sz
            if ahead < -6:
                self.side = 1 if off > 0 else -1
                gap = self.side * 4.0
            off -= gap
            tx, tz, sx, sz = road(x, z, 5 + 0.45 * car["speed"])
            tx, tz = tx + sx * off, tz + sz * off
        a, r = seen(tx, tz)
        aim = math.atan2(-r, max(a, 3.0))
        if self.angles and now > self.angles[-1][0]:
            d = (w - self.yaw + math.pi) % (2 * math.pi) - math.pi
            self.turning += 0.3 * (d * 1000 / (now - self.angles[-1][0]) - self.turning)
        if not self.angles or now > self.angles[-1][0]:
            self.angles.append((now, self.other, round(ahead, 1), round(right, 1), round(car["speed"], 1)))
            self.yaw = w
        left = 2.6 * aim - 0.4 * self.turning
        want = 99.0 if ahead > 9 else max(7.0, q["speed"] + (-4 if self.behind else 0.9 * (ahead + 0.3)))  # (beside it: its speed; never to a stop, it would stop too)
        if chase and abs(aim) * car["speed"] > 11:  # (more than the corner takes)
            want = min(want, 12.0)
        c.set_input(r2=max(0.0, min(1.0, 0.5 + 0.5 * (want - car["speed"]))), l2=max(0.0, min(0.7, 0.2 * (car["speed"] - want - 1.5))),
                    lx=-max(-0.9, min(0.9, left)), ly=0.0, replace=True)
        return st


if __name__ == "__main__":
    unittest.main(verbosity=2)
