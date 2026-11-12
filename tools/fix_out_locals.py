"""`int local; f(&local, ...)` (hand-lifted wrappers): on the EE `local` was the start of the
caller's stack buffer, and the callee fills more than 4 bytes of it (func_00231C10 hands
func_00231460 a 16-byte vector; natively the rest overwrote the return address). Back such a
scalar with 64 bytes (C++ reference, so every other use is unchanged).

A struct local handed on the same way gets the same treatment (fix_structs): the decomp declares
such a struct only as far as the fields the function reads, and the callee fills all of it
(func_00448738 declares 17 bytes of a 24-byte spec database row; the copy zeroed the return
address). The room it gets is the function's whole EE frame, which no buffer in it can exceed."""
import re

def _function_head(text, brace):
    """Is the `{` at `brace` a function body's? A struct/union/class head is not, whatever a
    comment in front of it says (func_00481410's `/* ... operator[] (stl_map.h) */ struct Map {`
    was taken for one, and the map's tree member became a reference: a null tree at run time)."""
    head = text[text.rfind(";", 0, brace) + 1:brace]
    head = head[head.rfind("}") + 1:]
    head = re.sub(r"/\*.*?\*/|//[^\n]*", " ", head, flags=re.S)
    if "*/" in head:  # the comment began before the last `;`
        head = head[head.rfind("*/") + 2:]
    if re.match(r"\s*(?:template\s*<[^{]*>\s*)?(?:typedef\s+)?(?:struct|class|union|enum|namespace)\b", head):
        return False
    return ")" in head


DECL = re.compile(r"^([ \t]+)(int|s32|u32|unsigned int|f32|float|void \*)[ \t]+(\w+);([ \t]*\r?)$", re.M)


def fix(text, stats, is_cpp):
    if not is_cpp or "&" not in text:
        return text

    def in_function(pos):
        depth, i = 0, pos
        while i > 0:
            i -= 1
            c = text[i]
            if c == "}":
                depth += 1
            elif c == "{":
                if depth == 0:
                    return _function_head(text, i)
                depth -= 1
        return False

    def sub(m):
        ind, t, n, eol = m.groups()
        if not in_function(m.start()):
            return m.group(0)
        if not re.search(r"[(,]\s*&" + n + r"\s*[,)]", text):
            return m.group(0)
        stats["out-locals"] = stats.get("out-locals", 0) + 1
        return (f"{ind}struct {{ {t} v; char pad[60]; }} {n}__gt4buf; "
                f"/* GT4 port: the callee fills a stack buffer here, not one word */{eol}\n"
                f"{ind}{t} &{n} = {n}__gt4buf.v;{eol}")
    return DECL.sub(sub, text)


SDECL = re.compile(r"^([ \t]+)((?:struct[ \t]+)?[A-Za-z_]\w*)[ \t]+(\w+);([ \t]*\r?)$", re.M)
NOT_STRUCT = {"int", "s32", "u32", "unsigned", "signed", "float", "f32", "double", "f64", "char", "short", "long", "bool", "void",
              "s8", "u8", "s16", "u16", "s64", "u64", "s128", "u128", "return", "goto", "delete", "else", "typedef", "using",
              "case", "new", "throw", "struct", "union", "class", "enum", "extern", "static", "const", "register", "volatile"}


def fix_structs(text, stats, frame):
    """`Type local; f(&local, ...)` with a struct Type: back it with `frame` bytes."""
    if "&" not in text or frame <= 0:
        return text

    def in_function(pos):
        depth, i = 0, pos
        while i > 0:
            i -= 1
            c = text[i]
            if c == "}":
                depth += 1
            elif c == "{":
                if depth == 0:
                    return _function_head(text, i)
                depth -= 1
        return False

    def sub(m):
        ind, t, n, eol = m.groups()
        if t in NOT_STRUCT or t.split()[-1] in NOT_STRUCT or not in_function(m.start()):
            return m.group(0)
        if not re.search(r"[(,]\s*&" + n + r"\s*[,)]", text):
            return m.group(0)
        if re.search(r"\bsizeof\s*\(?\s*" + n + r"\b", text):
            return m.group(0)
        stats["out-structs"] = stats.get("out-structs", 0) + 1
        return (f"{ind}struct {{ {t} v; char pad[{frame}]; }} {n}__gt4buf; "
                f"/* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */{eol}\n"
                f"{ind}{t} &{n} = {n}__gt4buf.v;{eol}")
    return SDECL.sub(sub, text)
