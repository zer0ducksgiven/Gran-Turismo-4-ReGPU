#!/usr/bin/env python3
"""Turns the engines' and the cars' data into src/hal/enginesim/tables.h.

    python3 tools/engine-sim/tables.py            writes it
    python3 tools/engine-sim/tables.py --check    says whether it is as the data has it

The data (src/hal/enginesim/data): engines.tsv, a row for each engine; cars.tsv, a row for each of GT4's cars. Lengths in mm, angles in degrees
of the crank. quirks.tsv: what recordings of a few cars tell of the lengths nobody has published (facts.h's Quirks); their engine's part of it
goes for all with that engine, and the rest for those with that body too. What is not known for an engine is an estimate from others like it: "confidence" says so (A measured or published, B in part, C estimated).
"""
import csv
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parents[2] / "src" / "hal" / "enginesim"
JOINS = {"SINGLE": "Single", "DUAL": "Dual", "Y-DUALTIP": "YDual", "X": "X", "Y": "Y", "H": "H", "NONE": "Single"}
AIR = {"NA": 0, "TURBO": 1, "TWIN": 2, "SEQ": 1, "SC": 3, "SC+TURBO": 4}


def rows(name):
    with open(HERE / "data" / name, encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f, delimiter="\t"))


def number(text, other=0.0):
    try:
        return f"{float(text):.6g}"
    except ValueError:
        return f"{other:.6g}"


def engine_of(car):
    """The name of its engine's row: its own where something of it is different"""
    return car["engine"] if car["overrides"] in ("", "-") else f"{car['engine']}#{car['label']}"


def engines():
    out = {r["key"]: r for r in rows("engines.tsv")}
    for c in rows("cars.tsv"):
        if engine_of(c) != c["engine"]:
            out[engine_of(c)] = dict(out[c["engine"]], key=engine_of(c), **dict(p.split("=", 1) for p in c["overrides"].split(";")))
    return sorted(out.values(), key=lambda r: r["key"])


def engine(r):
    q = lambda s: '"' + s.replace('"', "") + '"'
    n = lambda k: number(r[k])
    diesel = r["layout"].startswith("D:")
    layout = r["layout"].removeprefix("D:")
    return "    { " + ", ".join([
        q(r["key"]), q(layout), str(int(diesel)), n("litres"), n("bore_mm"), n("stroke_mm"), n("compression"), n("valves"), q(r["valvetrain"]), q(r["firing"]), q(r["bankseq"]),
        n("cam_in_open_btdc"), n("cam_in_close_abdc"), n("cam_ex_open_bbdc"), n("cam_ex_close_atdc"), n("vtec_rpm"), q(r["intake"]), n("runner_mm"), n("plenum_l"), str(AIR[r["air"]]),
        n("boost_bar"), q(r["manifold"]), n("primary_mm"), n("primary_dia_mm"), n("spread"), "Joins::" + JOINS[r["exhaust"]], n("pipe_mm"), n("cats"), n("silencers"), n("tips")]) + " },"


QUIRKS = "primary runner front way box boxLength tail apart uneven block intakeUp blockUp dull dice".split()
EARS = [f"ear{hz}" for hz in (56, 112, 225, 450, 900, 1800, 3600, 7200)]
WITH_ENGINE = "primary runner uneven block dice".split()


def quirks(r):
    """Its own, or those of the car most like it that was recorded"""
    base = lambda c: c["engine"].split("#")[0]
    by = {c["label"]: c for c in rows("cars.tsv")}
    best = None
    for q in rows("quirks.tsv"):
        c = by[q["label"]]
        if q["label"] == r["label"]:
            best = (0, q)
        elif base(c) == base(r) and r["kind"] == "road":
            far = abs(float(c["wheelbase_mm"]) - float(r["wheelbase_mm"])) + 5 * abs(float(c["year"]) - float(r["year"])) + 1
            best = min(best or (1e9, q), (far, q), key=lambda b: b[0])
    if not best:
        return "{}"
    far, q = best
    same = far < 80
    value = {k: q[k] if same or k in WITH_ENGINE else ("0" if k in ("intakeUp", "blockUp", "dull", "dice") else "1") for k in QUIRKS}
    ears = "{ " + ", ".join(q[k] if same else "0" for k in EARS) + " }"
    return "{ " + ", ".join([*(value[k] for k in QUIRKS), ears]) + " }"


def car(r):
    tips = [[float(v) for v in t.split(",")] for t in r["tip_xyz_m"].split(";") if t not in ("", "-")] or [[0.0, 0.3, 2.0]]
    ways = [[float(v) for v in t.split(",")] for t in r["tip_dir"].split(";") if t not in ("", "-")] or [[0.0, 0.0, 1.0]]
    gears = [r[k] for k in ("stock_ratios", "close_ratios", "super_close_ratios", "full_custom_ratios")]
    final = [number(r[k]) for k in ("stock_final", "close_final", "super_close_final", "full_custom_final")]
    gears = ['"' + ("" if g in ("-", "") else g) + '"' for g in gears]
    left, right = min(tips), max(tips)
    return "    { " + ", ".join(
        [f'"{r["label"]}"', f'"{engine_of(r)}"', str({"front": 0, "mid": 1, "rear": 2}[r["position"]]), str({"road": 0, "race": 1, "tuner": 2, "concept": 3, "other": 4}[r["kind"]]),
         number(r["year"], 1990), number(r["length_mm"], 4300), number(r["wheelbase_mm"], 2500), str(len(tips))]
        + [f"{v:.4g}" for v in (*left, *right)] + [f"{ways[0][2]:.3g}", number(r["torque_nm"]), number(r["pulls_from_rpm"])]
        + ["{ " + ", ".join(gears) + " }", "{ " + ", ".join(final) + " }", quirks(r)]) + " },"


def made():
    out = ["#pragma once", "// Made by tools/engine-sim/tables.py from data/: do not edit", '#include "hal/enginesim/facts.h"', "", "namespace hal::sim", "{", "inline constexpr EngineFacts kEngineFacts[] = {"]
    out += [engine(r) for r in engines()]
    out += ["};", "inline constexpr CarFacts kCarFacts[] = {"]
    out += [car(r) for r in sorted(rows("cars.tsv"), key=lambda r: r["label"])]
    return "\n".join(out + ["};", "}", ""])


if __name__ == "__main__":
    text = made()
    path = HERE / "tables.h"
    if "--check" in sys.argv:
        if path.read_text(encoding="utf-8") != text:
            sys.exit("tables.h is not what the data says: run tools/engine-sim/tables.py")
    else:
        path.write_text(text, encoding="utf-8", newline="\n")
