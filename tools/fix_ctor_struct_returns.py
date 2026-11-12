"""A C++ class with a constructor, returned by value: g++ 2.96 returns it through a hidden pointer
in a0 (func_00480970: `Val f(a, b)` reads its arguments from a1 and a2). The native ABI does that
only for a class with a non-trivial copy constructor or destructor; a class with just a
constructor comes back in eax:edx. Sources disagree about which the same class is (the caller,
func_00484530, declares Val with a copy constructor and a destructor; the definition declares it
with a constructor only), so the caller pushed a hidden pointer the callee took for its first
argument.

Every class that has a constructor and is returned by value in its source gets an empty
destructor here, which makes it a memory return natively too: the EE rule, in every source."""
import re
from fix_narrow_returns import body_end

HEAD = re.compile(r"\b(struct|class)[ \t]+(\w+)[ \t\r\n]*(?::[^{;]*)?\{")


def _one_word(body):
    """A class of one 32-bit member (an iterator: `struct It { Node *node; It() {} }`) comes back
    in v0 on the EE whatever constructors it has (func_005EAC20 returns one with its arguments
    in a0 and a1), so it stays a register return here."""
    flat = body
    while True:  # drop member function bodies, initializer lists' braces and parameter lists
        new = re.sub(r"\{[^{}]*\}|\([^()]*\)", "\x00", flat)
        if new == flat:
            break
        flat = new
    members = []
    for decl in flat.split(";"):
        decl = re.sub(r"/\*.*?\*/|//[^\n]*", " ", decl, flags=re.S)
        decl = re.sub(r"\b(?:public|private|protected)\s*:", " ", decl).strip()
        if not decl or "\x00" in decl or re.match(r"(?:typedef|friend|using|static|enum|struct\s+\w+$|class\s+\w+$)\b", decl):
            continue
        members.append(decl)
    if len(members) != 1:
        return False
    m = members[0]
    return "[" not in m and "," not in m and not re.search(r"\b(?:double|f64|s64|u64|long long|s128|u128)\b", m)


def fix(text, stats):
    edits = []
    for m in HEAD.finditer(text):
        kind, name = m.group(1), m.group(2)
        brace = m.end() - 1
        if text.count(name + "(", brace) + text.count(name + " (", brace) == 0:
            continue  # no constructor anywhere after the head: skip the brace matching
        end = body_end(text, brace)
        if end < 0:
            continue
        body = text[brace + 1:end - 1]
        n = re.escape(name)
        if not re.search(r"(?<![\w~:])" + n + r"[ \t]*\(", body):
            continue  # no constructor
        if re.search(r"~[ \t]*" + n + r"\b", body):
            continue  # has a destructor already
        if re.search(r"(?<![\w~:])" + n + r"[ \t]*\([ \t]*(?:const[ \t]+)?" + n + r"[ \t]*(?:const[ \t]*)?&", body):
            continue  # a copy constructor: a memory return already
        rest = text[:m.start()] + text[end:]
        # returned by value: `Name f(`, `Name Class::f(`, `Name (*p)(`, a cast `(Name (*)(...))`
        returned = re.search(r"(?<![\w:])" + n + r"[ \t\r\n]+(?:\w+::)*\w+[ \t]*\(|(?<![\w:])" + n + r"[ \t]*\([ \t]*\*", rest) \
            or re.search(r"(?<![\w~:.>])" + n + r"[ \t\r\n]+(?:\w+::)*(?:\w+|operator[^\s(]*)[ \t]*\(", body)
        # passed by value: g++ 2.96 hands such a class over by reference too (func_00605778, STL
        # lower_bound, reads its comparator through a3); a destructor makes clang do the same
        by_value = re.search(r"[(,][ \t\r\n]*(?:const[ \t]+)?" + n + r"(?:[ \t]+\w+)?[ \t]*[,)]", rest)
        if not returned and not by_value:
            continue
        if _one_word(body):
            continue
        ins = f" ~{name}() {{}} /* GT4 port: a memory return, as g++ 2.96 makes any class with a constructor */"
        if kind == "class":
            ins = " public:" + ins + " private:"
        edits.append((brace + 1, ins))
    if not edits:
        return text
    for pos, ins in sorted(edits, reverse=True):
        text = text[:pos] + ins + text[pos:]
    stats["ctor-struct-returns"] = stats.get("ctor-struct-returns", 0) + len(edits)
    return text
