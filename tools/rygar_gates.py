"""Rygar Edition's START and FINISH gates -> src/hal/rygar/circuit_gates.h.

  py -3 -I tools/rygar_gates.py MOD_REPOSITORY GT4.iso [REFERENCE_FOLDER]    (needs numpy; after tools/rygar_circuit.py)

Where a trial's sector starts and ends GT4's licence tests put a banner between two posts. The author's own planner
(scripts/gt4_build/ce_stands.py of the mod at its tag) finds each one's place on the disc's own road; this runs it on every
trial and writes the places down, with the models a course has not and another course has. The game builds those from the
player's own disc (src/hal/rygar/gadgets.h). REFERENCE_FOLDER gets the planner's own merged models, to compare with.
"""
import math
import os
import pathlib
import re
import struct
import subprocess
import sys
import tempfile
import types
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from rygar_circuit import TAG, number
from specdb import DB

ROOT = pathlib.Path(__file__).resolve().parent.parent


def catalogue():
    text = (ROOT / "src/hal/rygar/circuit_data.h").read_text(encoding="utf-8")
    courses = re.findall(r'^    \{ \d+, "(\w+)"', text, re.M)
    rows = re.findall(r"^    \{ (\d+), (\d+), (true|false), ([\d.e+-]+)f, ([\d.e+-]+)f, \{", text, re.M)
    return [dict(key=int(k), course=courses[int(c)], full=f == "true", start_m=float(a), finish_m=float(b)) for k, c, f, a, b in rows]


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    source = subprocess.check_output(["git", "-C", sys.argv[1], "show", TAG + ":scripts/gt4_build/ce_stands.py"], text=True, encoding="utf-8")
    planner = types.ModuleType("ce_stands")
    planner.__file__ = "/mod/scripts/gt4_build/ce_stands.py"
    exec(compile(source, planner.__file__, "exec"), planner.__dict__)
    db = DB(sys.argv[2])
    files = db.vol.ls()
    trials = catalogue()
    merged = []
    merge = planner.merge
    planner.merge = lambda base, extras, night=False: merged.append((extras, night, merge(base, extras, night))) or merged[-1][2]
    courses, sets, gates, findings = [], [], [], []
    with tempfile.TemporaryDirectory() as folder:
        folder = pathlib.Path(folder)
        for path in files:
            if path.startswith("crs/") and "." not in path and "/" not in path[4:]:
                raw = db.vol.get(files[path])
                if raw[:4] == b"\xc5\xee\xf7\xff":
                    raw = zlib.decompressobj(-15).decompress(raw[8:])
                (folder / path[4:]).write_bytes(raw)
        donors = planner.donor_catalogue(folder)
        blobs = {name: planner.gdgt_of((folder / name).read_bytes()).blob for name in sorted({c for c, _ in donors.values()})}
        for name in dict.fromkeys(t["course"] for t in trials):
            raw = (folder / name).read_bytes()
            merged.clear()
            _, result = planner.plan_course(raw, [t for t in trials if t["course"] == name], donors, folder)
            extras, night, blob = merged[-1] if merged else ([], False, None)
            own = planner.gdgt_of(raw).count
            more = [(next(c for c, b in blobs.items() if b == g.blob), i) for g, i in extras]
            if len(more) > 8:
                sys.exit(f"{name}: {len(more)} models from other courses")
            courses.append(f'{{ "{name}", {own}, {str(night).lower()}, {len(more)}, {{ {", ".join(f"""{{ "{c}", {i} }}""" for c, i in more)} }} }}')
            if blob and len(sys.argv) == 4:
                pathlib.Path(sys.argv[3], name).write_bytes(blob)
            for key, (count, plans) in result.items():
                if isinstance(plans, str):
                    findings.append(f"{key} ({name}): none, {plans}")
                    continue
                if not plans:
                    continue
                words = list(struct.iter_unpack("<2I6f", planner.descriptors(plans)))
                sets.append(f"{{ {key}, {len(gates)}, {len(words)} }}")
                gates += [f"{{ {w[0]}, {', '.join(number(v) for v in (*w[2:5], w[6], w[7]))} }}" for w in words]
                findings += [f"{key} ({name}) {role}: {f}" for role, plan in zip(("START", "FINISH"), plans) for f in plan["findings"]]
    out = f"""#pragma once
// Made by tools/rygar_gates.py: the author's planner (Rygar Edition {TAG}, scripts/gt4_build/ce_stands.py) on the disc's roads. Not to be edited here.
#include <cstdint>

namespace hal::rygar
{{
// A course's objects: how many it has of its own (cones, some also posts and banners), whether it is a night one, and
// the models its gates need from other courses, which go after its own
struct GateCourse
{{
    const char* course;
    uint8_t own;
    bool night;
    uint8_t more;
    struct {{ const char* course; uint8_t object; }} from[8];
}};
struct GateSet {{ uint16_t code, first, count; }}; // a trial's: its number, and its pieces in kGates (START's, then FINISH's)
struct Gate {{ uint8_t object; float x, y, z, heading, roll; }};
inline constexpr GateCourse kGateCourses[] = {{
""" + "".join(f"    {c},\n" for c in courses) + "};\ninline constexpr GateSet kGateSets[] = {\n" + "".join(f"    {s},\n" for s in sets) \
        + "};\ninline constexpr Gate kGates[] = {\n" + "".join(f"    {g},\n" for g in gates) + "};\n}\n"
    (ROOT / "src/hal/rygar/circuit_gates.h").write_text(out, encoding="utf-8", newline="\n")
    print(f"{len(courses)} courses, {len(sets)} sectors, {len(gates)} pieces")
    print("\n".join(findings))


if __name__ == "__main__":
    main()
