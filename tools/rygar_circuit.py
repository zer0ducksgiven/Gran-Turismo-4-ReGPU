"""Rygar Edition's Circuit Experience -> src/hal/rygar/circuit_data.h.

  py -3 -I tools/rygar_circuit.py MOD_REPOSITORY GT4.iso    (the mod's own repository, at its tag TAG; the user's disc)

The author's catalogue (game/circuit-experience.json: circuits, cars, tyres, reference times and medal limits) with each
circuit's sectors in metres, which the disc's course files give, as the mod's own scripts/gt4_build/circuit.py works them out.
"""
import json
import math
import os
import pathlib
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from rygar_data import course
from specdb import DB

ROOT = pathlib.Path(__file__).resolve().parent.parent
TAG = "v1.3.3"
RUN_UP = 120  # metres from the grid to the start line
TYRES = {"S3": "f", "R4": "j", "Dirt": "l", "Snow": "m"}  # the letter that ends a tyre row's name
# Spec II's cars, which the retail disc has not: the closest it has, approved by the author (plan 5.9)
CARS = {"tascani_ccs_03": "tiburon_gt_v6_01", "gt_one_race_99": "gt_one_race_exxon_99", "_905b_evo1_92": "_905b_evo1_exxon_92"}


def geometry(rnw):
    length, = struct.unpack_from("<f", rnw, 0x14)
    n, = struct.unpack_from("<H", rnw, 0x3C)
    at, = struct.unpack_from("<I", rnw, 0x60)
    points = [struct.unpack_from("<10f", rnw, at + 40 * i) for i in range(n)]
    splits = []
    if struct.unpack_from("<H", rnw, 0x38)[0]:  # the course's own timing sectors
        table, = struct.unpack_from("<I", rnw, 0x58)
        count, offset = struct.unpack_from("<2I", rnw, table)
        splits = struct.unpack_from(f"<{count}f", rnw, offset)
    good = lambda all_: sorted({v for v in all_ if 50 < v < length - 50})
    splits = good(splits)
    if not splits:
        count = 2 if length < 3000 else 3 if length < 6000 else 6
        splits = good(min(points, key=lambda p: abs(p[9] - length * i / count))[9] for i in range(1, count))
    return length, points, [0.0, *splits, length]


def pose(points, at, length):
    at %= length
    for i, a in enumerate(points):
        b = points[(i + 1) % len(points)]
        end = b[9] if i + 1 < len(points) else length + b[9]
        if a[9] <= at < end:
            t = (at - a[9]) / (end - a[9])
            return [*(a[j] + (b[j] - a[j]) * t for j in (3, 4, 5)), math.atan2(b[3] - a[3], b[5] - a[5])]
    raise ValueError("no checkpoints there")


def number(x):
    s = f"{x:.9g}"
    return s + ("" if any(c in s for c in ".e") else ".0") + "f"


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    db = DB(sys.argv[2])
    files = db.vol.ls()
    text = subprocess.check_output(["git", "-C", sys.argv[1], "show", TAG + ":game/circuit-experience.json"], text=True, encoding="utf-8")
    data = json.loads(text)
    limits = data["reference_medal_permille"]
    cars, rows, tyres = db.ids("GENERIC_CAR"), db.table("GENERIC_CAR").rows, db.ids("FRONTTIRE")
    parts = {key: name for name, key in db.ids("DEFAULT_PARTS").items()}
    circuits, trials = [], []
    for c in data["courses"]:
        car = CARS.get(c["car"], c["car"])
        letter = TYRES[c["tyres"]]
        if car not in cars or f"ft_{car}_{letter}" not in tyres:
            sys.exit(f"{c['course']}: {car} is not whole on this disc")
        stock = parts[struct.unpack_from("<I", rows[cars[car]])[0]]
        rnw = course(db.vol, files, c["course"])
        length, points, bounds = geometry(rnw)
        if c.get("sector_overrides"):
            bounds = [0.0, *c["sector_overrides"], length]
        times = c.get("reference_ms") or {}
        times = [*(times.get("sectors") or [None] * (len(bounds) - 1)), times.get("full")]
        if len(times) != len(bounds):
            sys.exit(f"{c['course']}: {len(bounds) - 1} sectors on this disc, {len(times) - 1} reference times")
        opened = None not in times
        circuits.append(f'{{ {c["id"]}, "{c["course"]}", "{c["name"]}", "{c.get("short_name") or c["name"]}", "{car}", "{stock}", {c["licence"]}, \'{letter}\', '
                        f'{number(length)}, {len(trials)}, {len(bounds) - 1}, {struct.unpack_from("<H", rnw, 0x54)[0]}, {str(opened).lower()} }}')
        for i, best in enumerate(times):
            full = i == len(bounds) - 1
            start, goal = (0.0, length) if full else bounds[i:i + 2]
            medal = [(best * limits[m] + 500) // 1000 if opened and (full or m != "platinum") else 0 for m in ("platinum", "gold", "silver", "bronze")]
            trials.append(f'{{ {c["id"] * 100 + i + 1}, {len(circuits) - 1}, {str(full).lower()}, {number(start)}, {number(goal)}, '
                          f'{{ {", ".join(number(v) for v in pose(points, start - RUN_UP, length))} }}, {{ {", ".join(map(str, medal))} }} }}')
    prizes = data["prizes_gold"]
    out = f"""#pragma once
// Made by tools/rygar_circuit.py from the author's catalogue (Rygar Edition {TAG}) and the disc's courses. Not to be edited here.
#include <cstdint>

namespace hal::rygar
{{
// A circuit of the Circuit Experience: its number, course, names, provided car and its stock parts, licence (0 none, 1 B, 2 A, 3 IB, 4 IA), the letter of
// its tyres' rows, length in metres, its trials in kTrials (each sector's, then the full lap's), how many
// sections its course has of its own (a trial's is added after them), and whether it has times yet
struct Circuit
{{
    uint8_t id;
    const char *course, *name, *brief, *car, *parts;
    uint8_t licence;
    char tyres;
    float length;
    uint16_t first, sectors, own;
    bool open;
}};
// A trial: its code's number (circuit x 100 + its place), its circuit in kCircuits, where it starts and ends, where the car is put
// (x, y, z, heading: {RUN_UP} m before the start) and the times to beat in ms (platinum, on full laps only; gold, silver, bronze)
struct Trial
{{
    uint16_t code, circuit;
    bool full;
    float start, goal, grid[4];
    uint32_t times[4];
}};
inline constexpr int kRunUp = {RUN_UP}, kRunUpKmh = {data["start_kph"]};
// Paid for a gold cup, by the circuit's licence; half for a silver one, a quarter for a bronze one
inline constexpr int kSectorPrize[5] = {{ {", ".join(map(str, prizes["sector"]))} }}, kLapPrize[5] = {{ {", ".join(map(str, prizes["full"]))} }};
inline constexpr Circuit kCircuits[] = {{
""" + "".join(f"    {c},\n" for c in circuits) + "};\ninline constexpr Trial kTrials[] = {\n" + "".join(f"    {t},\n" for t in trials) + "};\n}\n"
    (ROOT / "src/hal/rygar/circuit_data.h").write_text(out, encoding="utf-8", newline="\n")
    print(f"{len(circuits)} circuits, {len(trials)} trials, {sum(c.endswith('true }') for c in circuits)} circuits open")


if __name__ == "__main__":
    main()
