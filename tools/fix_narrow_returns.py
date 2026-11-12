"""A function defined to return a narrow integer (`s16 func_004749B8(...)`) that another source
declares as returning int: on the EE the callee leaves the whole register sign- or zero-extended,
so both spellings read the same value. On x86 the callee sets only al / ax and the caller that
declared int reads eax's stale upper bits (func_0047FEC0 indexed a table with a pointer's upper
half above the s16 that func_004749B8 returned).

Every such definition returns the full register here, as the EE code does: the return type
becomes int / unsigned, and each `return x;` in its body goes through a local of the narrow type
(`return gt4_narrow_ret = x;`), which truncates and extends exactly as the declared type did."""
import re

SIGNED = {"s8": 1, "s16": 1, "char": 1, "signed char": 1, "short": 1, "short int": 1, "signed short": 1}
UNSIGNED = {"u8": 1, "u16": 1, "unsigned char": 1, "unsigned short": 1, "unsigned short int": 1}
NARROW = "|".join(sorted(map(re.escape, list(SIGNED) + list(UNSIGNED)), key=len, reverse=True))
# a definition at file scope (or inside an `extern "C" {` block): narrow type, plain name, `{`
DEF = re.compile(r'^([ \t]*(?:extern[ \t]+"C"[ \t]+)?(?:static[ \t]+)?(?:inline[ \t]+)?)(' + NARROW + r')([ \t\r\n]+)(\w+)'
                 r'([ \t]*\([^;{}()]*(?:\([^;{}()]*\)[^;{}()]*)*\)[ \t\r\n]*(?:throw[ \t]*\([ \t]*\)[ \t\r\n]*)?)\{', re.M)


def body_end(text, open_brace):
    """Index just past the `}` that closes the `{` at open_brace (strings and comments skipped)."""
    depth = 0
    for m in _TOKEN.finditer(text, open_brace):
        c = m.group(0)
        if c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return m.end()
    return -1


# comments, string and character literals (skipped), and the braces themselves
_TOKEN = re.compile(r"""/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'|[{}]""", re.S)


def _unused():
    return -1


def fix(text, stats):
    out, pos, names = [], 0, {}
    for m in DEF.finditer(text):
        if m.start() < pos:
            continue
        head, typ, gap, name, params = m.groups()
        if name in ("main", "if", "while", "for", "switch") or "::" in params:
            continue
        brace = m.end() - 1
        end = body_end(text, brace)
        if end < 0:
            continue
        body = text[brace + 1:end - 1]
        if "#define" in body or "#undef" in body or not re.search(r"\breturn\b", body):
            continue
        wide = "int" if typ in SIGNED else "unsigned int"
        out.append(text[pos:m.start()])
        out.append(f"{head}{wide}{gap}{name}{params}{{ {typ} gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */\n"
                   f"#define return return gt4_narrow_ret =\n{body}\n#undef return\n}}")
        pos = end
        names[name] = (typ, wide)
    if not names:
        return text
    out.append(text[pos:])
    text = "".join(out)
    for name, (typ, wide) in names.items():
        # same-file declarations must agree with the definition
        text = re.sub(r"\b" + re.escape(typ) + r"([ \t\r\n]+" + name + r"[ \t]*\([^;{}]*\)[ \t\r\n]*(?:throw[ \t]*\([ \t]*\)[ \t\r\n]*)?"
                      r"(?:__asm__[ \t]*\([^)]*\)[ \t\r\n]*)?;)", wide + r"\1", text)
    stats["narrow-returns"] = stats.get("narrow-returns", 0) + len(names)
    return text
