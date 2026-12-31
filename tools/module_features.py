"""The port's own mods for the launcher: src/hal/<module>/features.h and src/hal/modules.cpp -> launcher/GT4Launcher/wwwroot/module_features.js.

Run after changing a feature or an option of a module:  py -3 -I tools/module_features.py   (--check: fail if the .js is out of date)
(Z-tune has a tab of its own: tools/evo_features.py)
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "launcher/GT4Launcher/wwwroot/module_features.js"
MODULES = ("rygar",)
WORD = r'"((?:[^"\\]|\\.)*)"'
NUMBER = r"(-?[0-9.]+)"
FEATURE = re.compile(r"^\s*\{ " + ", ".join([WORD] * 5) + r"(?:, (true|false))? \},", re.M)
OPTION = re.compile(r"^\s*\{ " + ", ".join([WORD] * 5 + [NUMBER] * 4) + f"(?:, {WORD})?" + r" \},", re.M)


def table(text, name):
    body = text[text.index(name + "[] = {"):]
    body = body[:body.index("\n};")]
    return body, sum(line.lstrip().startswith("{ ") for line in body.splitlines()[1:])


def words(match, *at):
    return [json.loads('"' + match.group(i) + '"') for i in at]


def number(text):
    return int(float(text)) if float(text).is_integer() else float(text)


def module(key):
    text = (ROOT / "src/hal" / key / "features.h").read_text(encoding="utf-8")
    body, rows = table(text, "kFeatures")
    features = [dict(zip(("key", "group", "name", "about", "when"), words(m, 1, 2, 3, 4, 5))) | ({"normal": False} if m.group(6) == "false" else {})
                for m in FEATURE.finditer(body)]
    if len(features) != rows:
        sys.exit(f"module_features: {rows - len(features)} of {key}'s features are written in a way this can't read")
    body, rows = table(text, "kOptions")
    options = []
    for m in OPTION.finditer(body):
        o = dict(zip(("key", "feature", "name", "about", "unit"), words(m, 1, 2, 3, 4, 5)))
        o.update(zip(("least", "most", "step", "normal"), map(number, m.group(6, 7, 8, 9))))
        if m.group(10):
            o["choices"] = words(m, 10)[0].split("|")
            if words(m, 10)[0] != words(m, 10)[0].lower():
                sys.exit(f"{o['key']}: its choices are written in lower case (the ini is read that way; the launcher gives them capitals)")
        options.append(o)
    if len(options) != rows:
        sys.exit(f"module_features: {rows - len(options)} of {key}'s options are written in a way this can't read")
    keys = [f["key"] for f in features]
    if len(set(keys)) != len(keys) or len({o["key"] for o in options}) != len(options):
        sys.exit("module_features: a key is there twice")
    if lost := [o["key"] for o in options if o["feature"] not in keys]:
        sys.exit(f"module_features: no feature for the options {lost}")
    code = (ROOT / "src/hal/modules.cpp").read_text(encoding="utf-8")
    m = re.search(r"\{ " + key + "::kId, " + ", ".join([WORD] * 4) + ",", code)
    return dict(zip(("id", "name", "author", "version", "about"), [key, *words(m, 1, 2, 3, 4)]), features=features, options=options)


def made():
    lines = ["// The port's own mods (made by tools/module_features.py from src/hal/*/features.h: change them there)", "const MODULES = ["]
    for m in map(module, MODULES):
        head = json.dumps({k: v for k, v in m.items() if k not in ("features", "options")}, ensure_ascii=False)
        lines.append("  " + head[:-1] + ",")
        for part in ("features", "options"):
            lines += [f'    "{part}": [', *("      " + json.dumps(r, ensure_ascii=False) + "," for r in m[part]), "    ],"]
        lines.append("  },")
    return "\n".join([*lines, "]", ""])


if __name__ == "__main__":
    js = made()
    if "--check" in sys.argv:
        sys.exit(0 if OUT.exists() and OUT.read_text(encoding="utf-8") == js else "module_features.js is out of date: run tools/module_features.py")
    OUT.write_text(js, encoding="utf-8", newline="\n")
    print(OUT.relative_to(ROOT))
