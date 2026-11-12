"""Prototypes whose float parameters sit at other positions than in the function's definition.

The EE passes ints in a0..a3/t0..t3 and floats in $f12.. independently, so `f(int, int, float)`
and `f(int, float, int)` were the same call there, and the decomp's prototypes often disagree with
the definition about where a float goes (mRenderContextPS2__virtual_53 declares
func_0049A080(s32 x5, f32), the definition is (s32 x4, float, s32)). Natively cdecl pushes in
source order and the two swap. The caller's prototype becomes a static inline with the caller's own
order that calls the definition, by its label, with the arguments in the definition's order."""
import re

FLOAT = re.compile(r"^\s*(?:const\s+)?(?:float|f32|double|f64)\b(?![^*]*\*)")


def is_float(p):
    return bool(FLOAT.match(p))


def split_name(p):
    """(type, name) of one parameter; name None when unnamed."""
    p = p.strip()
    m = re.match(r"^(.*?[\s*&])(\w+)$", p)
    words = {"int", "char", "short", "long", "unsigned", "signed", "float", "double", "void", "const",
             "s8", "u8", "s16", "u16", "s32", "u32", "s64", "u64", "f32", "f64"}
    if m and m.group(2) not in words and not re.fullmatch(r"\s*(?:const\s+)?(?:struct|union|enum)\s+", m.group(1)):
        return m.group(1).strip(), m.group(2)
    return p, None


def fix(text, is_c, defs, declarations, split_params, strip_comments, stats):
    clean = strip_comments(text)
    if len(clean) != len(text):
        return text
    edits = []
    seen = set()
    for m in re.finditer(r"\b(func_[0-9A-Fa-f]{8}|\w+__\w+)\s*\(", clean):
        name = m.group(1)
        if name in seen:
            continue
        d = defs.get(name)
        if not d:
            continue
        dp = d[1]
        dfl = [is_float(p) for p in dp]
        if not any(dfl):
            continue
        decls = declarations(clean, name, "\n;{}")
        if len(decls) != 1 or decls[0][0] != m.end():
            continue
        seen.add(name)
        s, e = decls[0]
        plist = split_params(clean[s:e])
        if len(plist) != len(dp) or any(p.strip() in ("", "...", "void") or "(" in p for p in plist):
            continue
        cfl = [is_float(p) for p in plist]
        if cfl == dfl or sum(cfl) != sum(dfl):
            continue
        if re.search(r"\b" + name + r"\s*\([^;{]*\)\s*(?:throw\s*\(\s*\)\s*)?\{", clean):
            continue  # defined here
        name_at = s - 1
        while name_at > 0 and clean[name_at - 1].isspace():
            name_at -= 1
        name_at -= len(name)
        if clean[name_at:name_at + len(name)] != name:
            continue
        ls = max(clean.rfind(c, 0, name_at) for c in "\n;{}") + 1  # may follow another declaration
        se = clean.find(";", e)
        if se < 0 or "\n" in clean[e:se] or "{" in clean[e:se]:
            continue
        ret = re.sub(r'\bextern\s*(?:"C"\s*)?|\bstatic\b|\binline\b', "", clean[ls:name_at]).strip()
        if not ret or any(c in ret for c in "(;}#"):
            continue
        # caller's k-th int goes to the definition's k-th int slot, likewise floats
        ints = [i for i, f in enumerate(cfl) if not f]
        flts = [i for i, f in enumerate(cfl) if f]
        order = []
        for f in dfl:
            order.append(flts.pop(0) if f else ints.pop(0))
        ctypes, cnames = [], []
        for i, p in enumerate(plist):
            t, _ = split_name(p)
            ctypes.append(t)
            cnames.append(f"gt4_f{i}")
        dtypes = []
        for i, p in enumerate(dp):
            t, _ = split_name(p)
            # the definition's own struct types may not exist here: pass non-floats as the caller's types
            dtypes.append("float" if dfl[i] else ctypes[order[i]])
        link = "" if is_c else 'extern "C" '
        args = ", ".join(cnames[j] for j in order)
        body = ("" if ret == "void" else "return ") + f"{name}__gt4ford({args});"
        rep = (f'{link}{ret} {name}__gt4ford({", ".join(dtypes)}) __asm__("_{name}"); '
               f"/* GT4 port: the definition orders its float parameters differently (separate registers on the EE) */\n"
               f'static inline {ret} {name}({", ".join(f"{t} {n}" for t, n in zip(ctypes, cnames))}) {{ {body} }}')
        edits.append((ls, se + 1, rep))
    if not edits:
        return text
    stats["float-order"] = stats.get("float-order", 0) + len(edits)
    for s, e, rep in sorted(edits, key=lambda x: -x[0]):
        text = text[:s] + rep + text[e:]
    return text
