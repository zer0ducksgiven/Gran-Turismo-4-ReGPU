"""The hand-made track data of the PS2 mod "Gran Turismo 4 Rygar Edition" -> src/hal/rygar/road_data.h, light_data.h and weather_data.h.

  py -3 -I tools/rygar_data.py MOD_REPOSITORY GT4.iso    (the mod's own repository, at the commit it is on; the user's disc)

The author's annotations only: which triangles of a course's collision mesh are road (numbers), and where each light stands,
its colour and where it shines; and what weather each series of races has. Nothing of the disc goes in: the disc is read to check that each drawing is of the mesh the
disc has, and to give that mesh the short check value the game compares (hal::rygar::RoadMeshHash).
"""
import ast
import hashlib
import json
import os
import pathlib
import re
import struct
import subprocess
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from vspec_disc import Vol

ROOT = pathlib.Path(__file__).resolve().parent.parent


def course(vol, files, layout):
    d = vol.get(files["crs/" + layout])
    if d[:4] == b"\xc5\xee\xf7\xff":
        d = zlib.decompressobj(-15).decompress(d[8:])
    return d[d.index(b"RNW4"):]


def triangles(rnw):
    n, = struct.unpack_from("<H", rnw, 0x48)
    at, = struct.unpack_from("<I", rnw, 0x78)
    return n, rnw[at:at + 12 * n]


def checkpoints(rnw):
    n, = struct.unpack_from("<H", rnw, 0x3C)
    at, = struct.unpack_from("<I", rnw, 0x60)
    return rnw[at:at + 40 * n]


def fnv(data, h=2166136261):
    for w, in struct.iter_unpack("<I", data):
        h = (h ^ w) * 16777619 & 0xFFFFFFFF
    return h


def which(vol, files, layout):
    """The check value of a layout: its mesh and its checkpoints (a course driven the other way round has the same mesh)"""
    rnw = course(vol, files, layout)
    return fnv(checkpoints(rnw), fnv(triangles(rnw)[1]))


def wrapped(items, width=150):
    lines, line = [], "   "
    for i in items:
        if len(line) + len(i) + 2 > width:
            lines.append(line)
            line = "   "
        line += " " + i + ","
    return "\n".join(lines + [line])


# The Beginner Course keeps its floodlight once, three times too big and by the origin, and its models' programs put it on ten
# poles; the notes have the lamps where it is kept. Where they stand (heads x, y, z and the way they look), as src/hal/rygar/roofs.h
# (DrawnShapes) reads those programs. No other layout's lamps are like that (each is within 2 m of something drawn)
FLOODLIGHTS = [
    (-179.19, 7.21, -38.75, 0), (-177.63, 7.21, -38.75, 0), (54.73, 6.43, -73.84, 0), (56.29, 6.43, -73.84, 0), (83.16, 6.77, 83.26, 177.9),
    (81.60, 6.77, 83.21, 177.9), (-149.96, 6.50, 47.02, 177.9), (-151.52, 6.50, 46.97, 177.9), (-102.32, 9.85, 18.86, -23), (-100.88, 9.85, 19.47, -23),
    (-99.09, 9.85, -21.86, 177.9), (-100.65, 9.85, -21.92, 177.9), (-1.86, 9.85, -26.67, -179), (-3.42, 9.84, -26.64, -179), (-4.39, 9.85, 15.58, 36.6),
    (-3.13, 9.85, 14.65, 36.6), (54.57, 9.85, -13.97, 82), (54.79, 9.85, -15.51, 82), (-170.78, 9.85, -1.81, -93.8), (-170.88, 9.85, -0.25, -93.8)]


def standing(layout, lights):
    kept = [l for l in lights if layout not in ("20r60r", "r_20r60r") or max(abs(l["pos"][0]), abs(l["pos"][2])) > 5]
    if len(kept) == len(lights):
        return lights
    like = next(l for l in lights if l not in kept)
    return kept + [{**like, "pos": [x, y, z], "yaw": yaw, "intensity": 1.2, "radius": 45} for x, y, z, yaw in FLOODLIGHTS]


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    repo, vol = sys.argv[1], Vol(sys.argv[2])
    files = vol.ls()
    git = lambda *a: subprocess.check_output(["git", "-C", repo, *a], text=True)
    names = [n for n in git("ls-tree", "--name-only", "HEAD", "game/tracks/").split() if n.endswith(".json")]
    commit = git("rev-parse", "--short", "HEAD").strip()
    roads, runs, layouts, lights, skipped = [], [], [], [], []
    for name in sorted(names):
        d = json.loads(git("show", "HEAD:" + name))
        layout = d["layout"]
        if "crs/" + layout not in files:
            skipped.append(layout)
            continue
        if "road" in d:
            n, tri = triangles(course(vol, files, layout))
            if hashlib.sha256(tri).hexdigest()[:16] != d["road"]["mesh"]:
                sys.exit(f"{layout}: drawn on another mesh than this disc's")
            inside = d["road"]["inside"]
            if any(a > b for a, b in inside) or any(inside[i][1] >= inside[i + 1][0] for i in range(len(inside) - 1)) or inside[-1][1] >= n:
                sys.exit(f"{layout}: its intervals are not in order")
            roads.append((layout, fnv(tri), n, len(runs), len(inside)))
            runs += inside
        if d.get("lights"):
            first = len(lights)
            for l in standing(layout, d["lights"]):
                on, off = (int(t[:2]) * 60 + int(t[3:]) for t in (l["from"], l["to"]))
                lights.append((*l["pos"], int(l["colour"][1:], 16), l["intensity"], l["radius"], l["yaw"], l["pitch"], l["cone"], on, off))
            layouts.append((layout, which(vol, files, layout), first, len(lights) - first))
    top = f"#pragma once\n// Made by tools/rygar_data.py from the author's own annotations (Rygar Edition's repository, {commit}). Not to be edited here.\n"
    out = top + "#include <cstdint>\n\nnamespace hal::rygar\n{\n"
    out += "// The limits drawn by hand: a course's collision mesh by its check value and number of triangles, its runs in kDrawnRuns\n"
    out += "struct DrawnRoad\n{\n    const char* layout;\n    uint32_t mesh;\n    int triangles, first, count;\n};\n"
    out += "inline constexpr DrawnRoad kDrawnRoads[] = {\n" + "".join(f'    {{ "{l}", 0x{h:08X}u, {n}, {a}, {c} }},\n' for l, h, n, a, c in roads) + "};\n"
    out += "// first and last triangle of each run that may be driven on\ninline constexpr uint16_t kDrawnRuns[][2] = {\n"
    out += wrapped([f"{{ {a}, {b} }}" for a, b in runs]) + "\n};\n}\n"
    (ROOT / "src/hal/rygar/road_data.h").write_text(out, encoding="utf-8", newline="\n")
    num = lambda x: f"{x:g}" + ("" if any(c in f"{x:g}" for c in ".e") else ".0") + "f"
    out = top + "#include <cstdint>\n\nnamespace hal::rygar\n{\n"
    out += "// A light beside the track: where (GT4's metres), colour, strength, reach, where it points (degrees: yaw 0 = +z, 90 = +x;\n// pitch -90 = down), its cone, and the minutes of the day it is lit from and to\n"
    out += "struct TrackLight\n{\n    float x, y, z;\n    uint32_t colour;\n    float strength, reach, yaw, pitch, cone;\n    uint16_t from, to;\n};\n"
    out += "// a layout by the check value of its mesh and checkpoints (RoadPlaces::course)\nstruct TrackLights\n{\n    const char* layout;\n    uint32_t course;\n    int first, count;\n};\n"
    out += "inline constexpr TrackLights kTrackLights[] = {\n" + "".join(f'    {{ "{l}", 0x{h:08X}u, {a}, {c} }},\n' for l, h, a, c in layouts) + "};\n"
    out += "inline constexpr TrackLight kLights[] = {\n"
    out += wrapped([f"{{ {num(x)}, {num(y)}, {num(z)}, 0x{c:06X}, {num(s)}, {num(r)}, {num(yw)}, {num(p)}, {num(cn)}, {a}, {b} }}" for x, y, z, c, s, r, yw, p, cn, a, b in lights]) + "\n};\n}\n"
    (ROOT / "src/hal/rygar/light_data.h").write_text(out, encoding="utf-8", newline="\n")
    # the series' weather: the mod's own table (scripts/weather-catalog.py made it), and the roofed stretches it checked by eye
    series = re.findall(r"/\* (\w+): category (\d), (\d+) min, (\d+) laps \*/", git("show", "HEAD:native/rygar_weather_catalog.h"))
    roofs = ast.literal_eval(re.search(r"^ROOFED = (.*)$", git("show", "HEAD:scripts/storm-module.py"), re.M)[1])
    out = top + "#include <cstdint>\n\nnamespace hal::rygar\n{\n"
    out += "// A series' weather (RW_*, src/game/include/rygar_weather.h): the minutes its races are planned for, and for the\n// endurance races that go by laps how many those minutes are\n"
    out += "struct SeriesWeather\n{\n    const char* series;\n    uint8_t category;\n    uint16_t minutes, laps;\n};\n"
    out += "inline constexpr SeriesWeather kSeriesWeather[] = {\n" + "".join(f'    {{ "{n}", {c}, {m}, {l} }},\n' for n, c, m, l in sorted(series)) + "};\n"
    out += "// Road under a roof, in metres from the line\nstruct RoofedRoad\n{\n    const char* layout;\n    uint32_t course;\n    float from, to;\n};\n"
    out += "inline constexpr RoofedRoad kRoofedRoads[] = {\n" + "".join(f'    {{ "{l}", 0x{which(vol, files, l):08X}u, {num(a)}, {num(b)} }},\n' for l, r in sorted(roofs.items()) for a, b in r) + "};\n}\n"
    (ROOT / "src/hal/rygar/weather_data.h").write_text(out, encoding="utf-8", newline="\n")
    print(f"{len(series)} series with weather")
    print(f"{len(roads)} roads ({len(runs)} runs), {len(lights)} lights on {len(layouts)} layouts; not on this disc: {', '.join(skipped) or 'none'}")


if __name__ == "__main__":
    main()
