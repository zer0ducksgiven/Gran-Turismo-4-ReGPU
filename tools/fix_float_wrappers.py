"""fix_passthrough (port_import.py) turns a parameterless wrapper whose call m2c wrote as `g()`
into `f(int gt4_a0, .. gt4_a3) { g(gt4_a0, .. gt4_a3); }`: on the EE the wrapper hands a0..a3 on
untouched. It hands f12.. on just as untouched, and leaves g's f0 for its own caller. Natively
those floats are dropped (func_00421D30 forwards func_004875B0(q, out, tx, ty, tz), whose tx..tz
were never passed), so where g's definition takes or returns floating point, the wrapper takes
g's own parameter list and returns what g returns, and g's declaration becomes that prototype."""
import os
import re
from pathlib import Path

import port_source

ROOT = Path(__file__).resolve().parent.parent
_INDEX = None
FL = re.compile(r"^\s*(?:const\s+)?(float|f32|double|f64)\b(?![^*]*\*)")


def _index():
    global _INDEX
    if _INDEX is None:
        _INDEX = {}
        for base in (ROOT / "third_party" / "gt4-decomp" / "src", ROOT / "src" / "game" / "override"):
            for dp, _, fs in os.walk(base):
                for f in fs:
                    native = port_source.native_path(f)
                    if native.startswith("func_") and native.endswith((".c", ".cpp")):
                        _INDEX[native.rsplit(".", 1)[0]] = os.path.join(dp, f)  # overrides win
    return _INDEX


def callee_sig(name):
    """(return kind, [param kinds]) of func_X's own definition; kinds 'i', 'f' (float), 'd' (double)."""
    p = _index().get(name)
    if not p:
        return None
    t = port_source.native_text(Path(p).read_text(errors="replace"))
    m = re.search(r'^[ \t]*(?:extern[ \t]+"C"[ \t]+)?(?:static[ \t]+)?([\w \t*]+?)[ \t*]*\b' + name + r"[ \t]*\(([^()]*)\)[ \t\r\n]*\{", t, re.M)
    if not m:
        return None
    ps = [x.strip() for x in m.group(2).split(",") if x.strip() and x.strip() != "void"]
    if any("..." in x or "(" in x for x in ps):
        return None
    kind = lambda x: ({"float": "f", "f32": "f", "double": "d", "f64": "d"}[FL.match(x).group(1)] if FL.match(x) else "i")
    ret = m.group(1).strip()
    full = t[m.start():m.start(2)]
    rk = "v" if re.fullmatch(r"(?:const\s+)?void", ret) and "*" not in full.split(name)[0] else kind(ret + ("*" if "*" in full.split(name)[0] else ""))
    return rk, [kind(x) for x in ps]


C = {"i": "int", "f": "float", "d": "double"}


WS = r"[ \t\r\n]*"
HEAD = r'(^[ \t]*(?:extern[ \t]+"C"[ \t]+)?(?:static[ \t]+)?)[^\n;{}()]*?\b(func_[0-9A-F]{8})[ \t]*\(int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3\)'


def fix(text, stats, is_c=True):
    if "int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3" not in text:
        return text
    n = 0
    out = text
    for m in re.finditer(r"\b(func_[0-9A-F]{8})\(gt4_a0, gt4_a1, gt4_a2, gt4_a3\)", text):
        g = m.group(1)
        sig = callee_sig(g)
        if not sig or not any(k in "fd" for k in sig[0] + "".join(sig[1])):
            continue
        rk, ks = sig
        if rk == "d" or len(ks) > 12:
            continue
        names = [f"gt4_a{i}" for i in range(len(ks))]
        params = ", ".join(f"{C[k]} {nm}" for k, nm in zip(ks, names)) or "void"
        args = ", ".join(names)
        rt = "void" if rk == "v" else C[rk]
        # only a wrapper whose whole body is this one call: `{ g(gt4_a0, .. gt4_a3); }`
        whole = re.compile(HEAD + "(" + WS + r"\{" + WS + r")(?:return[ \t]+)?" + g
                           + r"\(gt4_a0, gt4_a1, gt4_a2, gt4_a3\);(" + WS + r"\})", re.M)
        hm = whole.search(out)
        if not hm:
            continue
        call = ("return " if rt != "void" else "") + f"{g}({args});"
        out = out[:hm.start()] + f"{hm.group(1)}{rt} {hm.group(2)}({params}){hm.group(3)}{call}{hm.group(4)}" + out[hm.end():]
        # the callee's declaration: its real prototype (a variadic one would promote floats to double)
        link = "extern " if is_c else 'extern "C" '
        out = re.sub(r"[^\n;{}]*\b" + g + r"[ \t]*\([^()]*\)[ \t]*;",
                     f'{link}{rt} {g}({", ".join(C[k] for k in ks) or "void"}); /* GT4 port: its definition\'s floats (fix_float_wrappers.py) */',
                     out, count=1)
        n += 1
    if n:
        stats["float-wrappers"] = stats.get("float-wrappers", 0) + n
    return out
