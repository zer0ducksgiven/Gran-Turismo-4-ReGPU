"""What Rygar Edition's live tests share: a race of an event with the mod on, driven through tools/gt4_auto.py."""
import fcntl
import math
import os
import re
import signal
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import gt4_auto  # noqa: E402

NONE, CONTACT, WALL, CONE, LIMITS, IMPACT = range(6)  # src/game/runtime/rygar_race.c


FAST = float(os.environ.get("GT4_TEST_SPEED", "12"))  # times real time, wherever a test doesn't need to look closer
GAMES = int(os.environ.get("GT4_TEST_GAMES", "2"))  # at once, over all the tests running on this computer


def stop(*_):
    raise KeyboardInterrupt  # (unittest takes a SystemExit for one more failed test and goes on)


signal.signal(signal.SIGTERM, stop)  # a test stopped by its time limit closes its game too


def running():
    """The folders of the test games alive now, whoever started them (Wine shows a game's path with backslashes)."""
    out = subprocess.run(["pgrep", "-af", r"gt4_auto_[^/\\\\]+.bin.gt4pc\.exe"], capture_output=True, text=True).stdout
    return set(re.findall(r"gt4_auto_[^/\\]+(?=[/\\]bin[/\\]gt4pc\.exe)", out))


def mine():
    """Those of them started by these tests (watch below gives them their owner's number)."""
    out = set()
    for p in subprocess.run(["pgrep", "-f", r"gt4_auto_[^/\\]+.bin.gt4pc\.exe"], capture_output=True, text=True).stdout.split():
        try:
            if b"GT4_TEST_OWNER=" in Path(f"/proc/{p}/environ").read_bytes():
                out |= set(re.findall(r"gt4_auto_[^/\\]+(?=[/\\]bin[/\\]gt4pc\.exe)", Path(f"/proc/{p}/cmdline").read_text(errors="replace")))
        except OSError:
            pass
    return out


def room():
    """Whether one more game may start: GAMES in all; beside somebody else's games one of ours, while memory is plentiful."""
    n = len(running())
    if n < GAMES:
        return True
    free = int(re.search(r"MemAvailable:\s+(\d+)", Path("/proc/meminfo").read_text()).group(1)) / 1e6
    return n < GAMES + 2 and not mine() and free > 16 and os.getloadavg()[0] < 1.25 * (os.cpu_count() or 1)


def slot():
    """Waits for one of the GAMES places; the open file is the place, given back when it closes or this process ends."""
    folder = Path("/tmp/gt4_rygar_slots")
    folder.mkdir(exist_ok=True)
    while True:
        for i in range(GAMES):
            f = open(folder / str(i), "w")
            try:
                fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
                if room():  # (a game left behind by a killed test counts too)
                    return f
            except OSError:
                pass
            f.close()
        time.sleep(0.5)


def watch():
    """Ends every game this process leaves behind, however it ends (also killed while a game starts): they carry its number."""
    if os.environ.get("GT4_TEST_OWNER") == str(os.getpid()):
        return
    me = os.environ["GT4_TEST_OWNER"] = str(os.getpid())
    subprocess.Popen(["env", "-u", "GT4_TEST_OWNER", "sh", "-c", f"""while kill -0 {me} 2>/dev/null; do sleep 1; done
        for round in 1 2 3; do for p in $(pgrep -f "gt4pc[.]exe"); do
            tr '\\0' '\\n' < /proc/$p/environ 2>/dev/null | grep -qx GT4_TEST_OWNER={me} && kill -9 $p; done; sleep 1; done"""],
                     stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True, close_fds=True)


def launch(**how):
    """tools/gt4_auto.py's launch at low priority, in turn with the other tests' games; the game never outlives this process."""
    place = slot()
    watch()
    if os.nice(0) < 10:
        os.nice(10)
    how["extra_env"] = {"GT4_RYGAR_TIPS": "0", **(how.get("extra_env") or {})}  # (the tips have their own test)
    inst = gt4_auto.GT4Instance.launch(**how)
    inst.place = place
    close = inst.close

    def closed():
        close()
        place.close()
    inst.close = closed
    return inst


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


def logged(g, what="rygar"):
    return [str(l) for l in g.get_logs(2000) if what in str(l)]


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
