"""gcc 2.96 pointers to member functions in decomp C++.

The attribute thunks (MBlinkActor__set_period -> func_005E3E70 and ~60 like it) take the game's
member-function pointer by value and call it: `typedef void (Obj::*PM)(float); ... (o->*pmf)(x)`.
The value comes from game data in gcc 2.96's layout, {short delta; short index; fn | short
delta2}: index -1 for a plain function (fn, this + delta), else a 1-based slot in the vtable found
at this + delta2 (8-byte entries {short delta, short index, fn}). clang reads it as an Itanium
member pointer {ptr, adj} and calls `delta | index << 16`.

The typedef becomes that struct plus two resolvers, and each `(E->*m)(args)` a call of the
resolved function with this first: the targets are the game's functions, plain cdecl with the
object as their first argument."""
import re

TYPEDEF = re.compile(r"^([ \t]*)typedef\s+([^;()]+?)\s*\(\s*(\w+)\s*::\s*\*\s*(\w+)\s*\)\s*\(([^()]*)\)\s*;", re.M)


def fix(text, stats):
    if "::*" not in text or "->*" not in text:
        return text
    names = {}

    def rep(m):
        ind, ret, cls, name, args = m.groups()
        args = args.strip()
        params = "" if args in ("", "void") else ", " + args
        names[name] = True
        return (f"{ind}struct {name} {{ short delta; short index; unsigned fn; }}; /* GT4 port: gcc 2.96 member function pointer */\n"
                f"{ind}typedef {ret} (*{name}__fn)(void *{params});\n"
                f"{ind}static inline char *{name}__this(const void *o, {name} m) {{\n"
                f"{ind}    if (m.index < 0) return (char *)o + m.delta;\n"
                f"{ind}    const char *e = *(char *const *)((const char *)o + (short)m.fn) + m.index * 8 - 8;\n"
                f"{ind}    return (char *)o + m.delta + *(const short *)e;\n"
                f"{ind}}}\n"
                f"{ind}static inline {name}__fn {name}__func(const void *o, {name} m) {{\n"
                f"{ind}    if (m.index < 0) return ({name}__fn)m.fn;\n"
                f"{ind}    const char *e = *(char *const *)((const char *)o + (short)m.fn) + m.index * 8 - 8;\n"
                f"{ind}    return *({name}__fn const *)(e + 4);\n"
                f"{ind}}}")

    out = TYPEDEF.sub(rep, text)
    if not names:
        return text
    # which variables / parameters have these types
    var_type = {}
    for n in names:
        for vm in re.finditer(r"\b" + n + r"\s+(\w+)\s*[,);=]", out):
            var_type[vm.group(1)] = n
    if not var_type:
        return text
    # (E->*v)(  with E an identifier, a call f(x) or f(x).g()
    # the member pointer itself may be a member: (self->*(self->pmf))(
    call = re.compile(r"\(((?:\w+\s*\([^()]*\)(?:\s*\.\s*\w+\s*\(\s*\))?)|\w+)\s*->\s*\*\s*(\w+|\(\s*\w+\s*(?:->|\.)\s*\w+\s*\))\s*\)\s*\(")
    count = 0

    def crep(m):
        nonlocal count
        e, v = m.group(1), m.group(2)
        t = var_type.get(re.findall(r"\w+", v)[-1])
        if not t:
            return m.group(0)
        count += 1
        rest = out_text[m.end():m.end() + 1]
        sep = "" if rest == ")" else ", "
        return f"{t}__func({e}, {v})({t}__this({e}, {v}){sep}"

    out_text = out
    pieces, last = [], 0
    for m in call.finditer(out):
        pieces.append(out[last:m.start()])
        pieces.append(crep(m))
        last = m.end()
    pieces.append(out[last:])
    out = "".join(pieces)
    if count == 0:
        return text
    # a null test of a member pointer held in a struct: no function and no vtable slot
    for v in var_type:
        out = re.sub(r"\b(\w+\s*(?:->|\.)\s*" + v + r")\s*([!=]=)\s*0\b", r"(\1.fn | \1.index) \2 0", out)
    stats["pmf"] = stats.get("pmf", 0) + count
    return out
