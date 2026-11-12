"""`bool` data members: g++ 2.96 for the EE made bool 4 bytes (func_0045D8E0 reads its flags at
0x434, 0x438 and 0x43C with lw / sw), clang makes it 1, so every field after a bool member sat
at the wrong offset (the object pointer at 0x488 was read 8 bytes early, from a float). Each bool
data member of a struct, class or union in a C++ source becomes gt4_bool4 (gt4port_prelude.h),
4 bytes and otherwise a bool. Member functions, statics and locals are left alone."""
import re
from fix_narrow_returns import body_end

HEAD = re.compile(r"\b(?:struct|class|union)[ \t]+\w*[ \t\r\n]*(?::[^{;()]*)?\{")
MEMBER = re.compile(r"(^[ \t\r\n]*|[;{}][ \t]*|\b(?:public|private|protected)[ \t]*:[ \t]*|\n[ \t]*)(?:(mutable|volatile)[ \t]+)?bool(?=[ \t]+[A-Za-z_]\w*[ \t]*(?:\[[^\]]*\][ \t]*)*(?:,[ \t]*[A-Za-z_]\w*[ \t]*(?:\[[^\]]*\][ \t]*)*)*;)")


def fix(text, stats):
    if "bool" not in text:
        return text
    spans = []
    for m in HEAD.finditer(text):
        end = body_end(text, m.end() - 1)
        if end > 0:
            spans.append((m.end(), end - 1))
    if not spans:
        return text
    out, pos, n = [], 0, 0
    # outermost bodies only (a nested type's body is inside its parent's span)
    spans.sort()
    merged = []
    for s, e in spans:
        if merged and s < merged[-1][1]:
            continue
        merged.append((s, e))
    for s, e in merged:
        body = text[s:e]
        # blank out member function bodies first: their `bool x;` are locals
        inner, depth, keep = [], 0, []
        new, k = [], 0
        for fm in re.finditer(r"\)[^;{}]*\{", body):
            pass

        def repl(m):
            return m.group(1) + (m.group(2) + " " if m.group(2) else "") + "gt4_bool4"
        segs, last, depth, i = [], 0, 0, 0
        # split the body into depth-0 text (member declarations) and nested braces
        out_body, i, start = [], 0, 0
        while i < len(body):
            c = body[i]
            if c == "{":
                close = body_end(body, i)
                if close < 0:
                    break
                head = body[max(0, body.rfind(";", 0, i), body.rfind("}", 0, i)):i]
                seg = body[start:i]
                out_body.append(MEMBER.sub(repl, seg))
                inner_text = body[i:close]
                if re.search(r"\b(?:struct|class|union)\b[^()]*$", head):  # a nested type: its members too
                    inner_text = "{" + fix_body(inner_text[1:-1], repl) + "}"
                out_body.append(inner_text)
                i = start = close
                continue
            i += 1
        out_body.append(MEMBER.sub(repl, body[start:]))
        newb = "".join(out_body)
        if newb != body:
            n += newb.count("gt4_bool4") - body.count("gt4_bool4")
            out.append(text[pos:s]); out.append(newb); pos = e
    if not n:
        return text
    out.append(text[pos:])
    stats["bool-members"] = stats.get("bool-members", 0) + n
    return "".join(out)


def fix_body(body, repl):
    out, i, start = [], 0, 0
    while i < len(body):
        if body[i] == "{":
            close = body_end(body, i)
            if close < 0:
                break
            out.append(MEMBER.sub(repl, body[start:i]))
            out.append(body[i:close])
            i = start = close
            continue
        i += 1
    out.append(MEMBER.sub(repl, body[start:]))
    return "".join(out)
