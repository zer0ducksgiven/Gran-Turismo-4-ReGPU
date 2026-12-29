#!/usr/bin/env python3
"""How the computer's drivers race: one race watched for some race seconds, and what happened in it.

  python3 tests/ai/race_report.py --course autumn --cars 6 --seconds 180 --sky 3 --drivers 2 --human 0.8

--drivers: 1 the port's own (docs/AI-DRIVERS.md), 2 GT4's. --sky: Rygar Edition's, 1 clear, 3 rain, 4 storm, 5 snow; 0: without it.
--human: the player's car follows the racing line at this part of a good pace and looks at nobody. Several scenarios at once: --json, and
the tests' `report()`."""
import argparse
import json
import math
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "rygar"))
from common import launch, ready  # noqa: E402

SPORT = ["supra_rz_97", "nsx_r_92", "lancer_evo6_gsr_99", "rx7_spiritr_a_02", "nsx_r_02"]
ROAD = {0, 1, 7, 9, 10, 11, 12, 20, 21, 22, 5}  # (5: snow on it; beside a road it counts as road too)


def human(g, pace, sky=0, off=0.0, stop=None):
    """The player's car round the racing line on its own, at pace times what its tyres can do."""
    pts = g.sample_course_spline(lane=6, step_m=5.0)["points"]
    pts = g.offset_spline(pts, off)
    grip = {3: .75, 4: .7, 5: .32}.get(sky, 1.0)
    g.set_spline(pts, car=0, max_speed=75.0 * pace, max_lat_accel=8.5 * grip * pace, max_brake_decel=7.0 * grip * pace)


def report(course="autumn", cars=6, seconds=120, sky=0, drivers=1, pace=0.0, laps=20, car="nsx_r_02", opponents=None, hz=60, race="am_sunday_0001", seed=7, speed=12.0, env=None, ini=(), watch=None, off=0.0, wall=110, **more):
    env = {"GT4_AI_DRIVERS": str(drivers), "GT4_RYGAR_SEED": str(seed), "GT4_RYGAR_TIME": "3", **(env or {})}
    if sky:
        env["GT4_RYGAR_SKY"] = str(sky)
    ini = ["rygar = true", *([f"grid_cars = {cars}"] if cars > 6 else []), "rygar_off = disqualification" + ("" if sky else ",weather"), *ini]
    spec = {"course": course, "car": car, "race": race, "opponents": opponents if isinstance(opponents, list) else [opponents or ""] * (cars - 1), "grid_cars": cars, "laps": laps, "skip_countdown": True, **more}
    if not opponents:
        spec["opponents"] = [SPORT[i % len(SPORT)] for i in range(cars - 1)]
    out = {"course": course, "cars": cars, "sky": sky, "drivers": drivers, "pace": pace}
    with launch(direct_race=spec, hidden=True, speed=1.0, width=320, height=240, physics_hz=hz, clock_seed=42, ini_extra=ini, extra_env=env, startup_timeout=60) as g:
        ready(g, cars)
        if pace:
            human(g, pace, sky, off)
        g.set_speed(speed)
        g.set_speed(speed)
        me = 1 if pace else 0
        began = first = None
        off_road, samples, spun, turned, away, times, lap, worst = [0] * cars, 0, [0] * cars, [False] * cars, [0.0] * cars, [[] for _ in range(cars)], {}, 0.0
        stopped = [0] * cars
        until = time.time() + wall
        last, generation = -1, g.get_race_state()["race_generation"]
        while time.time() < until:
            st = g.get_race_state()
            f = st["ai"]["frame"]
            if st["race_generation"] != generation:
                raise RuntimeError(f"the race ended after {f} frames")
            if len(st["cars"]) < cars or len(st["ai"]["cars"]) < cars:
                continue
            if f == last:
                time.sleep(.01)
                continue
            last = f
            if began is None:
                began, first = f, st
            if watch:
                watch(g, st)
            samples += 1
            for i, c in enumerate(st["cars"]):
                a = st["ai"]["cars"][i]
                bad = sum(w["ground"] and w["surface"] not in ROAD for w in c["wheels"]) if "wheels" in c else 0
                off_road[i] += bad >= 2
                back = c["speed"] < -1 or abs(c["v_lat"]) > max(4.0, .5 * abs(c["speed"]))
                spun[i] += back and not turned[i]
                turned[i] = back
                stopped[i] += c["speed"] < 2 and f - began > 900
                worst = max(worst, 0)
                if c["lap"] != lap.get(i, (c["lap"], 0))[0]:
                    if i in lap and lap[i][0] >= 1:
                        times[i].append((f - lap[i][1]) / 60)
                    lap[i] = (c["lap"], f)
                lap.setdefault(i, (c["lap"], f))
            if (f - began) / 60 >= seconds:
                break
        length = st["course_length"]
        def went(i):
            p = lambda s: (s["cars"][i]["lap"] - 1) * length + s["cars"][i]["course_v"]
            return p(st) - p(first)
        hits = [h for h in st["ai"]["contacts"]]
        with_me = [h for h in hits if 0 in (h["a"], h["b"])]
        theirs = [h for h in with_me if (h["blame"] if h["a"] else 1 - h["blame"]) > .5]
        t = (f - began) / 60
        out.update(seconds=round(t), samples=samples, hits=len(hits), hard=sum(h["amount"] >= .2 for h in hits), hits_me=len(with_me), by_them=len(theirs), by_them_hard=sum(h["amount"] >= .2 for h in theirs),
                   penalties=st["rygar"]["penalties"], off=[round(100 * o / samples) for o in off_road[me:]], spins=spun[me:], stopped=[round(100 * s / samples) for s in stopped[me:]],
                   kmh=[round(went(i) / t * 3.6) for i in range(cars)], laps=[[round(x, 1) for x in l] for l in times], weather={k: st["weather"][k] for k in ("rain", "wet", "white", "grip_wet", "grip_snow")} if sky else None,
                   strength=st["ai"]["strength"], order=[c["rank"] for c in st["cars"]])
        out["contacts"] = hits
        out["log"] = [str(l) for l in g.get_logs(3000) if "ai:" in str(l)]
    return out


def show(r):
    who = {0: "auto", 1: "ours", 2: "GT4's"}[r["drivers"]]
    print(f"{r['course']:12} {r['cars']:2} cars sky {r['sky']} {who:6} human {r['pace']}: {r['seconds']} s, {r['samples']} looks; hits {r['hits']} ({r['hard']} hard), with me {r['hits_me']}, by them {r['by_them']} ({r['by_them_hard']} hard), penalties {r['penalties']}")
    print(f"    km/h {r['kmh']} off% {r['off']} spins {r['spins']} stood% {r['stopped']}")
    print(f"    laps {r['laps']} {r['weather'] or ''} {r['log'][-1:]}", flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--course", default="autumn")
    ap.add_argument("--cars", type=int, default=6)
    ap.add_argument("--seconds", type=float, default=120)
    ap.add_argument("--sky", type=int, default=0)
    ap.add_argument("--drivers", type=int, default=1)
    ap.add_argument("--human", type=float, default=0.0)
    ap.add_argument("--hz", type=int, default=60)
    ap.add_argument("--opponents")
    ap.add_argument("--race", default="am_sunday_0001")
    ap.add_argument("--json")
    a = ap.parse_args()
    r = report(a.course, a.cars, a.seconds, a.sky, a.drivers, a.human, opponents=a.opponents, hz=a.hz, race=a.race)
    show(r)
    if a.json:
        Path(a.json).write_text(json.dumps(r))
