"""Z-tune's feature list for the launcher: src/hal/vspec_features.h -> launcher/GT4Launcher/wwwroot/evo_features.js.

Run after changing a row of kVspecFeatures:  py -3 -I tools/evo_features.py   (--check: fail if the .js is out of date)
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
HEADER = ROOT / "src/hal/vspec_features.h"
OUT = ROOT / "launcher/GT4Launcher/wwwroot/evo_features.js"
ROW = re.compile(r'\{\s*"([a-z0-9_]+)",\s*"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)"(,\s*true)?\s*\},')


def made():
    text = HEADER.read_text(encoding="utf-8")
    body = text[text.index("kVspecFeatures[] = {"):]
    body = body[:body.index("};")]
    rows = [{"key": k, "group": g, "name": n, "about": a, **({"offAtFirst": True} if off else {})} for k, g, n, a, off in
            ((m.group(1), *(json.loads('"' + m.group(i) + '"') for i in (2, 3, 4)), m.group(5)) for m in ROW.finditer(body))]
    keys = [r["key"] for r in rows]
    if len(set(keys)) != len(keys):
        sys.exit("evo_features: a key is there twice")
    lines = ["// Z-tune's features (made by tools/evo_features.py from src/hal/vspec_features.h: change them there)",
             "const EVO_FEATURES = ["]
    lines += ["  " + json.dumps(r, ensure_ascii=False) + "," for r in rows]
    lines += ["]", ""]
    return "\n".join(lines), len(rows)


if __name__ == "__main__":
    js, n = made()
    if "--check" in sys.argv:
        sys.exit(0 if OUT.exists() and OUT.read_text(encoding="utf-8") == js else "evo_features.js is out of date: run tools/evo_features.py")
    OUT.write_text(js, encoding="utf-8", newline="\n")
    print(f"{n} features -> {OUT.relative_to(ROOT)}")
