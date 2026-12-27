"""What Rygar Edition's live tests share: a race of an event with the mod on, driven through tools/gt4_auto.py."""
import math
import os
import re
import signal
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import gt4_auto  # noqa: E402

NONE, CONTACT, WALL, CONE, LIMITS, IMPACT = range(6)  # src/game/runtime/rygar_race.c


FAST = float(os.environ.get("GT4_TEST_SPEED", "12"))  # times real time, wherever a test doesn't need to look closer


def stop(*_):
    raise KeyboardInterrupt  # (unittest takes a SystemExit for one more failed test and goes on)


signal.signal(signal.SIGTERM, stop)  # a test stopped by its time limit closes its game too


def launch(**how):
    """tools/gt4_auto.py's launch, without the tips (they have their own test)."""
    how["extra_env"] = {"GT4_RYGAR_TIPS": "0", **(how.get("extra_env") or {})}
    return gt4_auto.GT4Instance.launch(**how)


def race(course="autumn", race="am_sunday_0001", car="ka_01", cars=2, ini=("rygar = true",), hz=60, env=None, speed=FAST, scale=1.0, **more):
    spec = {"course": course, "car": car, "race": race, "opponents": ["today_g_85"] * (cars - 1), "grid_cars": cars, "skip_countdown": True, **more}
    return launch(direct_race=spec, hidden=True, speed=speed, render_scale=scale, physics_hz=hz, clock_seed=42, ini_extra=list(ini), extra_env=env, startup_timeout=60)


def ready(g, cars=2):
    st = g.wait_for_race(timeout=60, min_cars=cars)
    g.set_speed(1.0)
    return st


def still(g, cars=2):
    """The same, and the race stands: it goes on by step alone, as fast as the computer makes the frames."""
    st = ready(g, cars)
    g.pause()
    g.set_speed(FAST)
    return st


def matching_logs(lines, what):
    # Settings like rygar=0 and payout=1.5 say nothing about gameplay.
    # Only explicit diagnostics queries should see these records.
    diagnostics = what.startswith("diagnostics: ")
    return [line for line in lines if what in line and
            bool(re.match(r"^(?:\[ *[\d.]+\] )?diagnostics: ", line)) == diagnostics]


def logged(g, what="rygar"):
    return matching_logs(g.get_logs(2000), what)


class Track:
    """The course as points along its middle, to put cars beside it."""

    def __init__(self, g, step=5.0):
        self.g = g
        s = g.sample_course_spline(step_m=step)
        self.points, self.length = s["points"], s["course_length"]

    def at(self, d, off=0.0):
        p = min(self.points, key=lambda p: abs(p["d"] - d % self.length))
        q = self.points[(self.points.index(p) + 1) % len(self.points)]
        h = math.atan2(q["x"] - p["x"], q["z"] - p["z"])
        return p["x"] + math.cos(h) * off, p["y"], p["z"] - math.sin(h) * off, p["heading"]

    def put(self, d, off=0.0, speed=0.0, turn=0.0, car=0):
        """The car on the course at d metres, off metres to its left, pointing along it (+ turn, radians)."""
        x, _, z, h = self.at(d, off)
        self.g.teleport_car(car=car, distance=d, speed=0)  # (its lap distance and height are the course's there)
        self.g.step(1)
        y = self.g.get_race_state()["cars"][car]["pos"][1]
        self.g.teleport_car(car=car, x=x, y=y, z=z, heading=h + turn, speed=speed)


def run(g, frames, until=None, step=5):
    """Steps frames; the state when until(state) first holds, else the last."""
    st = None
    for _ in range(0, frames, step):
        g.step(step)
        st = g.get_race_state()
        if until and until(st):
            return st
    return st
