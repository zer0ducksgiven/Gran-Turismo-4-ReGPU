"""Read untrusted report data. Only local, explicitly known settings can reach GT4."""
import json
import math
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ENUM = {
    "aspect": ("native", "16:9", "4:3"),
    "car_detail": ("original", "high", "ultra"),
    "race_gauge": ("original", "arc", "sweep", "heritage", "ring"),
    "vr": ("off", "screen", "stereo"),
    "triple_mode": ("auto", "physical"),
    "sound_filter": ("original", "clear"),
    "ai_drivers": ("auto", "modern", "original"),
    "driving_aids": ("original", "tcs", "off"),
    "start_type": ("original", "rolling", "standing"),
}


def limits():
    source = (ROOT / "src/host/report_settings.inc").read_text()
    return {k: (float(lo), float(hi)) for k, lo, hi in re.findall(
        r"^REPORT\((\w+), [^,]+, ([-.\d]+), ([-.\d]+)\)", source, re.M)}


def number(key, value, bounds):
    if (key not in bounds or type(value) not in (int, float)
            or not bounds[key][0] <= value <= bounds[key][1] or not math.isfinite(value)):
        raise ValueError(f"invalid diagnostic setting {key!r}")
    if key in ("stick_deadzone_left", "stick_deadzone_right") and value == -1:
        return "auto"
    if key in ENUM:
        if int(value) != value:
            raise ValueError(f"invalid choice for {key}")
        return ENUM[key][int(value)]
    if bounds[key] == (0, 1) and key not in ("paint_coat", "vibrance", "wide_gamut") and value not in (0, 1):
        raise ValueError(f"invalid switch {key}")
    return str(int(value)) if value == int(value) else str(value)


def weather(race):
    values = {}
    for key, name, low, high in (("weatherSeed", "SEED", -2147483648, 2147483647),
                                 ("weatherMonth", "MONTH", 1, 12), ("weatherDay", "DAY", 1, 31)):
        if key in race:
            value = race[key]
            if type(value) is not int or not low <= value <= high:
                raise ValueError(f"invalid {key}")
            values["GT4_RYGAR_" + name] = str(value)
    return values


def preset(doc):
    if not isinstance(doc, dict) or doc.get("schema") != 2 or doc.get("edition") != "retail":
        raise ValueError("expected retail diagnostics version 2")
    settings, runtime, race = doc.get("settings"), doc.get("runtime"), doc.get("race")
    if not all(isinstance(d, dict) for d in (settings, runtime, race)) or not settings:
        raise ValueError("missing game configuration")
    bounds = limits()
    ini = {k: number(k, v, bounds) for k, v in settings.items()}
    for key, active in (("vspec", "ztune_active"), ("rygar", "rygar_active")):
        if active in runtime:
            if runtime[active] not in ("0", "1"):
                raise ValueError("invalid active mod")
            ini[key] = runtime[active]
    rygar, options = (ROOT / "src/hal/rygar/features.h").read_text().split("ModuleOption kOptions[]")
    evo = (ROOT / "src/hal/vspec_features.h").read_text()
    for field, key, src in (("evoOff", "evo_off", evo), ("rygarOff", "rygar_off", rygar)):
        keys = set(re.findall(r'^ +\{ "([a-z0-9_]+)"', src, re.M))
        off = doc.get(field, [])
        if not isinstance(off, list) or not all(isinstance(k, str) and k in keys for k in off):
            raise ValueError(f"invalid {key}")
        ini[key] = ",".join(sorted(set(off)))
    allowed = {k: (float(lo), float(hi)) for k, lo, hi in re.findall(
        r'^ +\{ "(\w+)", .*?", ([-.\d]+), ([-.\d]+), [\d.]+, [\d.]+', options, re.M)}
    values = doc.get("rygarOptions", {})
    if not isinstance(values, dict):
        raise ValueError("invalid Rygar options")
    for k, v in values.items():
        ini["rygar_" + k] = number(k, v, allowed)
    # A report cannot request a headset, a desktop mode switch or an unbounded allocation.
    if ini.get("vr", "off") != "off" or ini.get("triple") == "1":
        raise ValueError("VR and triple-screen sessions need a manual display setup")
    ini["fullscreen"] = "0"
    w, h = settings.get("width", 640), settings.get("height", 480)
    if type(w) is not int or type(h) is not int or w * h > 3840 * 2160 * 2:
        raise ValueError("unsupported display size")
    spec = None
    if race:
        weather(race)
        course, car, cars = race.get("course"), race.get("firstCar"), race.get("cars")
        if not all(isinstance(v, str) and re.fullmatch(r"[a-zA-Z0-9_]{1,48}", v) for v in (course, car)):
            raise ValueError("invalid or incomplete race identifiers")
        if type(cars) is not int or not 1 <= cars <= 64:
            raise ValueError("invalid grid")
        spec = dict(course=course, car=car, grid_cars=cars, skip_countdown=True)
    return [f"{k} = {v}" for k, v in sorted(ini.items())], spec, (w, h)


def read(path):
    with open(path, "rb") as f:
        data = f.read(65537)
    if len(data) > 65536:
        raise ValueError("diagnostics too large")
    doc = json.loads(data)
    return doc, preset(doc)
