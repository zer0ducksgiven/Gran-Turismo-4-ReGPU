"""Callers that pass 32 bits where the definition takes a 64-bit register (tools/check_passthrough.py,
fix_wide_protos).

On the EE the caller's 32-bit value (often a pointer) sat sign-extended in the 64-bit register;
natively the caller pushes 4 bytes and every later argument shifts (func_0042EA18 passing a car
index to func_0042E968's u64 key). The caller's prototype becomes a static inline with the caller's
own signature that widens those arguments and calls the definition by its label."""
import re

TYPE_WORDS = {"int", "char", "short", "long", "unsigned", "signed", "float", "double", "void", "bool", "const",
              "s8", "u8", "s16", "u16", "s32", "u32", "s64", "u64", "f32", "f64", "size_t"}


def wrapper(clean, name, s, e, plist, want, is_c, declarations, INTISH, WIDE):
    """(start, end, text) replacing the prototype whose parameters span clean[s:e], or None."""
    if any(p.strip() in ("...", "") for p in plist):
        return None
    if len(declarations(clean, name)) != 1:
        return None
    if re.search(r"\b" + name + r"\s*\([^;{]*\)\s*(?:throw\s*\(\s*\)\s*)?\{", clean):
        return None  # defined here too
    name_at = s - 1  # the "(" after the name
    while name_at > 0 and clean[name_at - 1].isspace():
        name_at -= 1
    name_at -= len(name)
    if clean[name_at:name_at + len(name)] != name:
        return None
    ls = clean.rfind("\n", 0, name_at) + 1
    se = clean.find(";", e)
    if se < 0 or "\n" in clean[e:se]:
        return None
    pre = clean[ls:name_at]
    ret = re.sub(r'\bextern\s*(?:"C"\s*)?|\bstatic\b|\binline\b', "", pre).strip()
    if not ret or "(" in ret or ";" in ret or "}" in ret:
        return None
    types, names, wtypes, args = [], [], [], []
    for i, (p, w) in enumerate(zip(plist, want)):
        p = p.strip()
        m = re.match(r"^(.*?[\s*&])(\w+)$", p)
        if m and m.group(2) not in TYPE_WORDS and not re.fullmatch(r"\s*(?:const\s+)?(?:struct|union|enum)\s+", m.group(1)):
            t = m.group(1).strip()
        else:
            t = p
        if w and "*" not in t and not INTISH.search(t) and not WIDE.search(t):
            return None  # a struct by value
        n = f"gt4_w{i}"
        types.append(t)
        names.append(n)
        wtypes.append("long long" if w else t)
        args.append(f"(long long)(int)(__INTPTR_TYPE__)({n})" if w and not WIDE.search(t) else n)
    link = "" if is_c else 'extern "C" '
    params = ", ".join(f"{t} {n}" for t, n in zip(types, names))
    body = ("" if ret == "void" else "return ") + f"{name}__gt4wide({', '.join(args)});"
    text = (f'{link}{ret} {name}__gt4wide({", ".join(wtypes)}) __asm__("_{name}"); '
            f"/* GT4 port: the definition takes 64 bits here; the EE register held this value sign-extended */\n"
            f"static inline {ret} {name}({params}) {{ {body} }}")
    return (ls, se + 1, text)
