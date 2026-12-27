#!/usr/bin/env python3
"""The gearbox every car really has, for the game: docs/car-gearboxes.csv -> src/hal/rygar/gearbox_data.h.

Run after changing the list:  py -3 -I tools/gearbox_table.py   (--check: fail if the header is out of date)

The list's codes: H clutch pedal and H-pattern, Q sequential, F a race car GT4's makers thought up (driven as a sequential),
P paddles, A automatic, C continuously variable, O electric or one gear, ? not found out.
"""
import csv
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
LIST = ROOT / "docs/car-gearboxes.csv"
HIDDEN = ROOT / "src/hal/vspec_hidden.h"
OUT = ROOT / "src/hal/rygar/gearbox_data.h"
KINDS = {"H": "kHPattern", "Q": "kSequential", "F": "kSequential", "P": "kPaddles", "A": "kOwn", "C": "kOwn", "O": "kOwn", "?": "kOwn"}


def made():
    with open(LIST, encoding="utf-8-sig", newline="") as f:
        cars = [(r["label"], r["code"]) for r in csv.DictReader(f)]
    if len({c for c, _ in cars}) != len(cars) or any(k not in KINDS for _, k in cars):
        sys.exit("gearbox_table: a car is there twice, or with a code that isn't one")
    missing = set(re.findall(r'^    \{ "(\w+)", "', HIDDEN.read_text(encoding="utf-8"), re.M)) - {c for c, _ in cars}
    if missing:
        sys.exit(f"gearbox_table: cars of vspec_hidden.h that aren't in the list: {', '.join(sorted(missing))}")
    lines = ["#pragma once", "// The gearbox each car really has (made by tools/gearbox_table.py from docs/car-gearboxes.csv: change it there).",
             "// By label, sorted. kOwn: an automatic, a CVT, an electric car, or not known: driven as GT4 has it.", "#include <cstdint>", "",
             "namespace hal::rygar", "{", "enum Gearbox : uint8_t { kOwn, kHPattern, kSequential, kPaddles }; // (as src/game/include/gearbox.h's GBX_)",
             "struct CarGearbox", "{", "    const char* car;", "    Gearbox gearbox;", "};", "inline constexpr CarGearbox kGearboxes[] = {"]
    lines += [f'    {{ "{car}", {KINDS[code]} }},' for car, code in sorted(cars, key=lambda c: c[0].encode())]
    return "\n".join([*lines, "};", "}", ""])


if __name__ == "__main__":
    text = made()
    if "--check" in sys.argv:
        sys.exit(0 if OUT.exists() and OUT.read_text(encoding="utf-8") == text else "gearbox_data.h is out of date: run tools/gearbox_table.py")
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(OUT.relative_to(ROOT))
