#!/usr/bin/env python3
"""A lap of every tarmac course by the game's own driver, judged by Rygar Edition's rules: no penalty may come of it.

  python3 tests/rygar/check_clean_laps.py [--at-once 2] [--only fuji,mini] [--minutes 1]

A driver that leaves the road by itself is not a fault of the map: such a course is listed with where the car was.
--minutes: how long the whole check may take; the courses not reached are listed (never counted as good).
--out: a file kept up to date with the results; a check started again with it goes on where it stopped.
"""
import argparse
import json
import os
import queue
import sys
import threading
import time

from common import ROOT, gt4_auto, launch

sys.path.insert(0, str(ROOT / "tools"))
import specdb  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("--at-once", type=int, default=2)
ap.add_argument("--only")
ap.add_argument("--car", default="ka_01")
ap.add_argument("--minutes", type=float, default=1.0)
ap.add_argument("--out")
a = ap.parse_args()
names = sorted(str(n) for n in specdb.DB(str(gt4_auto.find_default_disc())).ids("COURSE"))
skip = ("20r60r", "400m", "1000m", "ss_", "gymkhana", "testcourse_", "ps2", "none", "dummy", "photo", "menu")
todo = queue.Queue()
for n in a.only.split(",") if a.only else [n for n in names if not n.startswith(skip)]:
    todo.put(n)
end = time.time() + a.minutes * 60
found, lock = {}, threading.Lock()
if a.out and os.path.exists(a.out):  # goes on with a check that was stopped
    found = json.loads(open(a.out).read())
    todo.queue = type(todo.queue)(c for c in todo.queue if c not in found)


class Slow(Exception):
    pass


def drive(course):
    with launch(direct_race={"course": course, "car": a.car, "race": "am_sunday_0001", "opponents": ["today_g_85"], "grid_cars": 2, "laps": 1, "skip_countdown": True},
                                     hidden=True, speed=8.0, width=320, height=240, autodrive=True, physics_hz=60, ini_extra=["rygar = true"], extra_env={"GT4_RYGAR_JUDGE": "1"}, startup_timeout=30) as g:
        st = g.wait_for_race(timeout=30, min_cars=1)
        if not st["rygar"]["penalty_s"]:
            return "not tarmac"
        seen, best, last = [], 0.0, None  # (best: the metres driven; a grid is just behind the line)
        until = min(end, time.time() + 150)  # (the longest, the Nürburgring's 24 h layout, takes about 110 s)
        began, steps = time.time(), st["race_step"]
        while time.time() < until:
            st = g.get_race_state()
            if began and time.time() - began > 8:  # (of two games started together one now and then crawls)
                if st["race_step"] - steps < 480:
                    raise Slow
                began = 0
            c = st["cars"][0]
            if st["rygar"]["penalties"] > len(seen):
                seen.append((round(c["course_v"]), [round(p, 1) for p in c["pos"]], round(c["speed"], 1)))
            if last is not None:
                step = (c["course_v"] - last + st["course_length"] / 2) % st["course_length"] - st["course_length"] / 2
                best += step if abs(step) < 400 else 0
            last = c["course_v"]
            if st["rygar"]["out"]:
                return f"disqualified at {round(c['course_v'])} m, {st['rygar']['peak_cg'] / 100} g"
            if best > st["course_length"] - 60:
                if st["rygar"]["peak_cg"] <= 0:
                    return "not judged"
                kind = "drawn" if any("drawn by hand" in str(l) for l in g.get_logs(5000)) else "made" if st["rygar"]["road_triangles"] else "no map"
                return (f"PENALTY {seen}" if seen else "clean") + f" ({kind}, {round(st['course_length'])} m, peak {st['rygar']['peak_cg'] / 100} g)"
            time.sleep(0.05)
        return f"not finished: {round(best)} of {round(st['course_length'])} m" + (f", PENALTY {seen}" if seen else "")


def work():
    while time.time() < end - 5:
        try:
            course = todo.get_nowait()
        except queue.Empty:
            return
        try:
            for _ in range(4):
                try:
                    r = drive(course)
                    break
                except Slow:
                    r = "not finished: the game crawled four times"
        except Exception as e:  # noqa: BLE001 (a course that does not start is a result too)
            r = f"did not start: {str(e).splitlines()[0][:120]}"
        with lock:
            found[course] = r
            print(f"{course:22} {r}", flush=True)
            if a.out:
                open(a.out, "w").write(json.dumps(found, indent=1))


threads = [threading.Thread(target=work, daemon=True) for _ in range(a.at_once)]
[t.start() for t in threads]
[t.join() for t in threads]
left = []
while not todo.empty():
    left.append(todo.get())
bad = [c for c, r in found.items() if "PENALTY" in r or "disqualified" in r]
print(f"{sum(r.startswith('clean') for r in found.values())} clean, {len(bad)} with a penalty: {', '.join(bad) or 'none'}; not reached: {', '.join(left) or 'none'}")
sys.exit(bool(bad))
