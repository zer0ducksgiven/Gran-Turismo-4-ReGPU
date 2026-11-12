"""`extern void free(void); void f(int a) { free(); }` (m2c, C++): on the EE free received the
wrapper's own a0. In C++ the declaration is also mangled (_Z12gt4libc_freev, a stub). Declare it
with C linkage and its pointer, and pass the wrapper's single parameter."""
import re

DECL = re.compile(r'^extern\s+void\s+free\s*\(\s*void\s*\)\s*;', re.M)
FUNC = re.compile(r'^\w[\w\s\*]*?\b\w+\s*\(\s*(?:int|s32|unsigned|u32|void\s*\*)\s+(\w+)(?:\s*=\s*0)?\s*\)\s*\{', re.M)


def fix(text, stats):
    if not DECL.search(text) or "free()" not in text:
        return text
    fm = FUNC.search(text)
    if not fm:
        return text
    arg = fm.group(1)
    text = DECL.sub('extern "C" void free(void *); /* GT4 port: the EE passed the caller\'s a0 */', text)
    text, n = re.subn(r"\bfree\(\)", f"free((void *){arg})", text)
    stats["free-args"] = stats.get("free-args", 0) + n
    return text
