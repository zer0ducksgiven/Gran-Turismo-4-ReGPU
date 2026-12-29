#!/usr/bin/env python3
"""64-bit host hazard audit (read-only: reports, never edits).

The port is a 32-bit process with guest RAM identity-mapped (src/hal/memory.h), so guest addresses
are host pointers and `T *` is 4 bytes everywhere. This tool finds the code that stops being
correct when the host is 64-bit, so it can be moved onto src/hal/guest_types.h a class at a time.

Scopes
  host   src/hal, src/host, src/disc, src/main.cpp
  native   src/game/runtime/*.c (hand-written natives; recomp_gen*.c excluded)
  override src/game/override/** (replacements for decomp files; compiled after tools/port_import.py)

Two layers
  1. A textual scan (always; every file in both scopes). Comments and strings are blanked first;
     casts are typed by a per-file table of declared integers/pointers, so a hit says what it is.
  2. A compiler oracle (when tools/llvm/bin/clang.exe exists; --no-oracle skips it): every host
     .cpp and every game-side native .c is parsed with --target=x86_64-pc-windows-msvc
     -fsyntax-only and the diagnostics a 64-bit build produces are collected. Type-exact, but it
     only sees casts the code did not already launder through uintptr_t (layer 1 finds those).
     Override sources are not fed to the oracle: they only compile after tools/port_import.py.

Usage
  py -3 tools/check_64bit.py                  summary by class, a few examples each
  py -3 tools/check_64bit.py --list CLASS     every file:line of one class (name from the summary)
  py -3 tools/check_64bit.py --json OUT.json  everything, machine-readable
  py -3 tools/check_64bit.py --selftest       the scanner's own fixtures, then guest_types.h:
                                              -fsyntax-only as C and C++ for i686 and x86_64, and
                                              tests/hw/test_guest_types.cpp built and run for both
  py -3 tools/check_64bit.py --max N          examples per class in the summary (default 4)
Exit code: 0 when the scan (and the self-test, if asked) completed; 1 on a self-test failure.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import host_toolchain  # noqa: E402

CLANG = host_toolchain.llvm("clang")
EXTS = {".c", ".cpp", ".cc", ".h", ".hpp", ".inl"}

# class id -> (title, what goes wrong on a 64-bit host)
CLASSES = {
    "ptr_to_int32": ("pointer -> 32-bit integer cast", "the upper 32 bits of a host pointer are dropped"),
    "int32_to_ptr": ("32-bit integer -> pointer cast", "a guest address is used as a host pointer without the guest base"),
    "uintptr_addr": ("guest address made a pointer through uintptr_t/size_t", "same as int32_to_ptr, but hidden from the compiler"),
    "const_addr_ptr": ("constant address cast to a pointer", "a PS2 address literal dereferenced as a host address"),
    "identity_accessor": ("hal::Ptr() identity accessor", "already a choke point: becomes guest_ptr(); listed to size the work"),
    "guest_struct_ptr_member": ("data pointer member in a guest-layout struct", "the field grows to 8 bytes and shifts every later offset"),
    "guest_struct_fnptr_member": ("function pointer member in a guest-layout struct", "8-byte field in a 4-byte slot; the slot holds a 32-bit code address"),
    "fnptr_int_cast": ("function pointer <-> 32-bit integer", "a native code address does not fit unless the image stays below 4 GB"),
    "long_in_guest_layout": ("`long` in a guest layout or game-side native", "EE long is 64-bit, Windows long is 32-bit, Linux x86_64 long is 64-bit"),
    "host_size_type": ("size_t/ptrdiff_t/(u)intptr_t on the game side or in a guest struct", "4 bytes on the EE, 8 on a 64-bit host"),
    "printf_ptr_as_int": ("pointer or size_t printed with %x/%d/%u", "varargs read 4 of 8 bytes; later arguments shift"),
    "sizeof_pointer": ("sizeof(pointer type)/sizeof(size_t) arithmetic or assert", "the value changes from 4 to 8"),
    "x86_inline_asm": ("inline assembly", "x86-32 instructions/registers; clang-cl x64 has no __asm blocks"),
    "x86_asm_label": ("asm label / linker name with the x86-32 leading underscore", "x64 COFF names have no underscore prefix"),
    "x86_callconv": ("explicit calling convention", "__cdecl/__stdcall/__fastcall are ignored on x64: stack-argument assumptions break"),
    "x86_context": ("CONTEXT.Eip/Esp/Eax... in an exception handler", "the x64 CONTEXT has Rip/Rsp/Rax and different instruction encodings"),
    "interlocked_long": ("_InterlockedXxx on long", "fine on Win64 (long stays 32-bit); breaks on LP64 hosts"),
    "x87_mmx_state": ("x87/MMX state handling", "x64 returns floats in xmm0: emms/st(0) workarounds no longer apply"),
}
ORACLE_CLASSES = {
    "oracle_ptr_to_int": "clang x86_64: pointer cast to a smaller integer",
    "oracle_int_to_ptr": "clang x86_64: smaller integer cast to a pointer",
    "oracle_implicit_ptr_int": "clang x86_64: implicit pointer<->integer conversion",
    "oracle_format": "clang x86_64: printf format/argument mismatch",
    "oracle_shorten_64_to_32": "clang x86_64: implicit 64-bit -> 32-bit narrowing (size_t/ptrdiff_t into int)",
    "oracle_x86_context": "clang x86_64: CONTEXT member that only exists on x86-32",
    "oracle_static_assert": "clang x86_64: static_assert that pins a 32-bit host",
    "oracle_other_error": "clang x86_64: other errors (x86-32-only constructs)",
}

INT32 = r"(?:unsigned\s+int|signed\s+int|unsigned\s+long|signed\s+long|unsigned|signed|int|long|u32|s32|uint32_t|int32_t|u_int|uint|DWORD|ULONG|LONG|UINT|gu32|gs32)"
HOSTW = r"(?:uintptr_t|intptr_t|size_t|ptrdiff_t|DWORD_PTR|ULONG_PTR|UINT_PTR|LONG_PTR)"
INT_DECL_TYPES = r"(?:unsigned\s+int|signed\s+int|unsigned|signed|int|u32|s32|uint32_t|int32_t|u_int|uint|DWORD|UINT|ULONG)"
KEYWORDS = {"return", "sizeof", "if", "else", "while", "for", "do", "switch", "case", "goto", "new", "delete", "typedef", "struct", "union",
            "class", "enum", "const", "static", "volatile", "extern", "inline", "register", "void", "char", "short", "int", "long", "float",
            "double", "unsigned", "signed", "this", "nullptr", "NULL", "true", "false", "auto", "using", "namespace", "template", "typename",
            "operator", "public", "private", "protected", "virtual", "friend", "throw", "constexpr", "break", "continue", "default"}


# ------------------------------------------------------------------------------------------------
# source preparation
# ------------------------------------------------------------------------------------------------
def blank(text):
    """Returns (code, code_with_strings): comments replaced by spaces in both; string and char
    literal contents also replaced by spaces in the first. Offsets and newlines are preserved."""
    n = len(text)
    a = list(text)  # comments + strings blanked
    b = list(text)  # comments blanked
    i = 0
    while i < n:
        c = text[i]
        if c == "/" and i + 1 < n and text[i + 1] == "/":
            j = text.find("\n", i)
            j = n if j < 0 else j
            while j > 0 and j < n and text[j - 1] == "\\":  # line-continued // comment
                k = text.find("\n", j + 1)
                j = n if k < 0 else k
            for k in range(i, j):
                a[k] = b[k] = " "
            i = j
        elif c == "/" and i + 1 < n and text[i + 1] == "*":
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                if text[k] != "\n":
                    a[k] = b[k] = " "
            i = j
        elif c == '"':
            # C++ raw string: R"delim( ... )delim"
            if i > 0 and text[i - 1] == "R" and (i < 2 or not (text[i - 2].isalnum() or text[i - 2] == "_") or text[i - 2] in "uUL8"):
                m = re.compile(r'"([^()\\ \n]{0,16})\(').match(text, i)
                if m:
                    end = text.find(")" + m.group(1) + '"', m.end())
                    end = n if end < 0 else end + len(m.group(1)) + 2
                    for k in range(i + 1, end - 1):
                        if text[k] != "\n":
                            a[k] = " "
                    i = end
                    continue
            j = i + 1
            while j < n and text[j] != '"' and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            for k in range(i + 1, min(j, n)):
                a[k] = " "
            i = j + 1
        elif c == "'":
            j = i + 1
            while j < n and text[j] != "'" and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            if j - i <= 6:  # a char literal (not a C++14 digit separator run)
                for k in range(i + 1, min(j, n)):
                    a[k] = " "
                i = j + 1
            else:
                i += 1
        else:
            i += 1
    return "".join(a), "".join(b)


class Src:
    def __init__(self, path, scope):
        self.path = path
        self.rel = path.relative_to(ROOT).as_posix()
        self.scope = scope
        self.text = path.read_text(encoding="utf-8", errors="replace")
        self.code, self.code_s = blank(self.text)
        self.starts = [0]
        for m in re.finditer("\n", self.text):
            self.starts.append(m.end())
        self.lines = self.text.split("\n")
        self._decls()

    def line(self, pos):
        lo, hi = 0, len(self.starts) - 1
        while lo < hi:
            mid = (lo + hi + 1) // 2
            if self.starts[mid] <= pos:
                lo = mid
            else:
                hi = mid - 1
        return lo + 1

    def _decls(self):
        """Per-file table: identifiers declared as 32-bit integers, and as pointers. A name
        declared both ways somewhere in the file is dropped (no scoping here: stay conservative)."""
        ints, ptrs = set(), set()
        pre = r"(?:^|[;{}(,])\s*(?:(?:const|static|volatile|register|extern|constexpr)\s+)*"
        for m in re.finditer(pre + r"(" + INT_DECL_TYPES + r")\s+(?:const\s+)?([A-Za-z_]\w*)\s*(?=[=;,)\[])", self.code, re.M):
            if m.group(2) not in KEYWORDS:
                ints.add(m.group(2))
                # the rest of `int a, b = 0, c;`
                rest = self.code[m.end():self.code.find(";", m.end()) if self.code.find(";", m.end()) > 0 else m.end()]
                if "(" not in rest and ")" not in rest:
                    for d in rest.split(",")[1:]:
                        mm = re.match(r"\s*([A-Za-z_]\w*)\s*(?:=|$|\[)", d)
                        if mm and mm.group(1) not in KEYWORDS:
                            ints.add(mm.group(1))
        for m in re.finditer(pre + r"((?:(?:struct|union|unsigned|signed)\s+)?[A-Za-z_][\w:]*(?:\s*<[^<>;(){}]*>)?)\s*(?:const\s*)?\*+\s*(?:const\s+)?"
                             r"([A-Za-z_]\w*)\s*(?=[=;,)\[])", self.code, re.M):
            ty = m.group(1).split()[-1]
            if m.group(2) in KEYWORDS or ty in ints or ty in ("return", "sizeof", "delete", "case", "goto", "else", "throw"):
                continue  # `(a * b)`: a multiplication, or not a declaration
            ptrs.add(m.group(2))
        both = ints & ptrs
        self.ints, self.ptrs = ints - both, ptrs - both


def collect(scope_filter=None):
    files = []

    def add(p, scope):
        if p.name == "guest_types.h":
            return  # the remedy, not a hazard
        if p.suffix.lower() in EXTS and (scope_filter is None or scope == scope_filter):
            files.append((p, scope))
    for d in ("src/hal", "src/host", "src/disc"):
        for p in sorted((ROOT / d).rglob("*")):
            if p.is_file():
                add(p, "host")
    if (ROOT / "src/main.cpp").exists():
        add(ROOT / "src/main.cpp", "host")
    for p in sorted((ROOT / "src/game/runtime").glob("*")):
        if p.is_file() and not p.name.startswith("recomp_gen"):
            add(p, "native")
    for p in sorted((ROOT / "src/game/override").rglob("*")):
        if p.is_file():
            add(p, "override")
    return files


# ------------------------------------------------------------------------------------------------
# layer 1: textual scan
# ------------------------------------------------------------------------------------------------
def top_level_split(s):
    out, depth, cur, q = [], 0, [], None
    i = 0
    while i < len(s):
        c = s[i]
        if q:
            cur.append(c)
            if c == "\\" and i + 1 < len(s):
                cur.append(s[i + 1])
                i += 1
            elif c == q:
                q = None
        elif c in "\"'":
            q = c
            cur.append(c)
        elif c in "([{":
            depth += 1
            cur.append(c)
        elif c in ")]}":
            depth -= 1
            cur.append(c)
        elif c == "," and depth == 0:
            out.append("".join(cur))
            cur = []
        else:
            cur.append(c)
        i += 1
    out.append("".join(cur))
    return out


def match_paren(code, open_pos, o="(", c=")"):
    depth = 0
    for i in range(open_pos, len(code)):
        if code[i] == o:
            depth += 1
        elif code[i] == c:
            depth -= 1
            if depth == 0:
                return i
    return -1


SPEC = re.compile(r"%([-+ #0]*)(\*|\d+)?(?:\.(\*|\d+))?(hh|h|ll|l|z|t|j|I64|I32|I|L|q)?([diouxXcspfFeEgGaAn%])")
NARROW_CAST = re.compile(r"^\s*(?:\(\s*" + INT32 + r"\s*\)|(?:" + INT32 + r"|static_cast\s*<\s*" + INT32 + r"\s*>)\s*\()")
PRINTF_CALL = re.compile(r"\b((?:hal::|host::|std::)?(?:Log\w*|\w*printf\w*|gt4_log\w*|\w*Printf\w*))\s*\(")


def scan_printf(s, hit):
    for m in PRINTF_CALL.finditer(s.code):
        op = m.end() - 1
        cl = match_paren(s.code, op)
        if cl < 0:
            continue
        args = top_level_split(s.code_s[op + 1:cl])
        fi = next((i for i, a in enumerate(args) if a.strip().startswith('"') or re.match(r'\s*[LuU8]*R?"', a)), None)
        if fi is None:
            continue
        fmt = "".join(re.findall(r'"((?:[^"\\\n]|\\.)*)"', args[fi]))
        ai = fi + 1
        for sm in SPEC.finditer(fmt):
            flags, width, prec, length, conv = sm.groups()
            if conv == "%":
                continue
            ai += (width == "*") + (prec == "*")
            arg = args[ai].strip() if ai < len(args) else ""
            ai += 1
            if conv not in "diouxX" or length in ("ll", "z", "t", "j", "I64", "I", "q"):
                continue
            if not arg or NARROW_CAST.match(arg):
                continue  # explicitly narrowed: counted as ptr_to_int32 where it is a pointer
            why = None
            if re.match(r"&\s*[A-Za-z_]", arg) or arg == "this":
                why = "address"
            elif re.fullmatch(r"[A-Za-z_]\w*", arg) and arg in s.ptrs:
                why = "pointer variable"
            elif re.match(r"(?:\(\s*" + HOSTW + r"\s*\)|" + HOSTW + r"\s*\(|reinterpret_cast\s*<\s*" + HOSTW + r"\s*>)", arg):
                why = "pointer-sized integer"
            elif re.match(r"sizeof\b", arg) or re.search(r"(?:\.|->)(?:size|length|capacity)\(\)\s*$", arg) or re.match(r"(?:strlen|wcslen)\s*\(", arg):
                why = "size_t"
            elif re.search(r"\.data\(\)\s*$|\.c_str\(\)\s*$", arg):
                why = "pointer"
            if why:
                hit("printf_ptr_as_int", s, s.code.find(arg.split("\n")[0], op) if arg else m.start(), f"%{length or ''}{conv} <- {why}: {arg[:50]}")


STRUCT_HEAD = re.compile(r"\b(?:typedef\s+)?(struct|union|class)\b(?:\s+(?:__attribute__\s*\(\([^)]*\)\)\s*)?([A-Za-z_]\w*))?\s*(?:final\s*)?(?::[^;{}()]*)?\{")


def struct_bodies(s):
    """Yields (name, body_start, body_end) for struct/union/class definitions."""
    for m in STRUCT_HEAD.finditer(s.code):
        ob = m.end() - 1
        cb = match_paren(s.code, ob, "{", "}")
        if cb < 0:
            continue
        name = m.group(2)
        if not name:  # typedef struct { ... } Name;
            t = re.match(r"\s*(?:__attribute__\s*\(\([^)]*\)\)\s*)?([A-Za-z_]\w*)\s*;", s.code[cb + 1:cb + 200])
            name = t.group(1) if t else None
        yield name or "(anonymous)", ob + 1, cb


def members(code, start, end):
    """Depth-1 statements of a struct body: (offset, text). Nested braces (method bodies, nested
    types) are skipped; nested types are visited on their own by struct_bodies()."""
    i, st = start, start
    while i < end:
        c = code[i]
        if c == "{":
            j = match_paren(code, i, "{", "}")
            if j < 0 or j > end:
                return
            # `int a[2] = { ... };` keeps going; a body ends the statement
            k = j + 1
            while k < end and code[k] in " \t\r\n":
                k += 1
            if k < end and code[k] == ";":
                i = k
                continue
            i = st = j + 1
            continue
        if c == ";":
            txt = code[st:i]
            lead = len(txt) - len(txt.lstrip())
            yield st + lead, txt.strip()
            st = i + 1
        elif c == ":" and re.search(r"\b(public|private|protected)\s*$", code[st:i]):
            st = i + 1
        i += 1


def guest_cast_names(sources):
    """Struct names some host file casts a pointer to: the host-side structs that overlay memory."""
    names = set()
    pat = re.compile(r"(?:reinterpret_cast\s*<\s*(?:const\s+|volatile\s+)*(?:struct\s+)?(?:\w+::)*([A-Za-z_]\w*)\s*\*\s*(?:const\s*)?>"
                     r"|\(\s*(?:const\s+|volatile\s+)*(?:struct\s+)?([A-Za-z_]\w*)\s*\*\s*\))")
    for s in sources:
        if s.scope != "host":
            continue
        for m in pat.finditer(s.code):
            names.add(m.group(1) or m.group(2))
    return names - {"void", "char", "uint8_t", "uint16_t", "uint32_t", "uint64_t", "int8_t", "int16_t", "int32_t", "int64_t", "float",
                    "double", "int", "short", "long", "unsigned", "u8", "u16", "u32", "u64", "wchar_t", "BYTE", "DWORD"}


def scan_structs(s, guest_names, hit):
    for name, b0, b1 in struct_bodies(s):
        if s.scope == "host" and name not in guest_names:
            continue  # a host-only struct may hold host pointers
        for pos, txt in members(s.code, b0, b1):
            if not txt or re.match(r"(?:static|typedef|friend|using|template|enum|constexpr|inline|virtual|explicit|operator)\b", txt):
                continue
            head = txt.split("=")[0]
            is_fnptr = re.search(r"\(\s*(?:__\w+\s+)?\*\s*(?:const\s+)?\w+\s*(?:\[[^\]]*\]\s*)?\)\s*\(", head) is not None
            if is_fnptr:
                hit("guest_struct_fnptr_member", s, pos, f"{name}: {txt[:70]}")
                continue
            if "(" in head:
                continue  # a method declaration
            if "*" in head:
                hit("guest_struct_ptr_member", s, pos, f"{name}: {txt[:70]}")
            if re.search(r"\blong\b", head) and not re.search(r"\blong\s+long\b|\blong\s+double\b", head):
                hit("long_in_guest_layout", s, pos, f"{name}: {txt[:70]}")
            if re.search(r"\b" + HOSTW + r"\b", head):
                hit("host_size_type", s, pos, f"{name}: {txt[:70]}")


PTR_TYPE = r"(?:(?:const|volatile|struct|union|unsigned|signed)\s+)*[A-Za-z_][\w:]*(?:\s+(?:const|volatile|int|char|short|long))*\s*(?:const\s*)?\*+\s*(?:const\s*)?"
RX = {
    # ---- pointer -> int32
    "p2i_launder_fn": re.compile(r"\b" + INT32 + r"\s*\(\s*" + HOSTW + r"\s*\("),
    "p2i_launder_c": re.compile(r"\(\s*" + INT32 + r"\s*\)\s*\(?\s*\(\s*" + HOSTW + r"\s*\)"),
    "p2i_static": re.compile(r"static_cast\s*<\s*" + INT32 + r"\s*>\s*\(\s*(?:reinterpret_cast\s*<\s*" + HOSTW + r"\s*>|" + HOSTW + r"\s*\(|\(\s*" + HOSTW + r"\s*\))"),
    "p2i_addrof": re.compile(r"\(\s*" + INT32 + r"\s*\)\s*&\s*(?!&)[A-Za-z_(]"),
    "p2i_this": re.compile(r"\(\s*" + INT32 + r"\s*\)\s*this\b"),
    "p2i_reint": re.compile(r"reinterpret_cast\s*<\s*" + INT32 + r"\s*>\s*\("),
    "p2i_ident": re.compile(r"\(\s*" + INT32 + r"\s*\)\s*([A-Za-z_]\w*)\b(?!\s*(?:\(|\[|\.|->))"),
    # ---- int32 -> pointer
    "i2p_launder": re.compile(r"(?:reinterpret_cast\s*<\s*[^<>;{}]*\*\s*(?:const\s*)?>\s*\(\s*(?:" + HOSTW + r"\s*\(|\(\s*" + HOSTW + r"\s*\))"
                              r"|\(\s*" + PTR_TYPE + r"\)\s*\(?\s*(?:\(\s*" + HOSTW + r"\s*\)|" + HOSTW + r"\s*\())"),
    "i2p_const": re.compile(r"(?:\(\s*" + PTR_TYPE + r"\)|reinterpret_cast\s*<\s*[^<>;{}]*\*\s*(?:const\s*)?>\s*\()\s*\(*\s*(0[xX][0-9A-Fa-f]{5,8})[uUlL]*\b"),
    "i2p_ident": re.compile(r"\(\s*" + PTR_TYPE + r"\)\s*(\(*)\s*([A-Za-z_]\w*)\b(?!\s*(?:\(|\.|->))"),
    "i2p_reint_ident": re.compile(r"reinterpret_cast\s*<\s*[^<>;{}]*\*\s*(?:const\s*)?>\s*\(\s*(\(*)\s*([A-Za-z_]\w*)\b(?!\s*(?:\(|\.|->))"),
    "accessor": re.compile(r"(?<![\w.>])(?:hal::)?Ptr\s*\("),
    # ---- function pointers
    "fn_cast_c": re.compile(r"\(\s*[A-Za-z_][\w\s\*]*\(\s*(?:__cdecl|__stdcall|__fastcall)?\s*\*\s*\)\s*\([^()]*\)\s*\)\s*\(*\s*([A-Za-z_]\w*|0[xX][0-9A-Fa-f]+)"),
    "fn_to_int": re.compile(r"\(\s*" + INT32 + r"\s*\)\s*&?\s*((?:func_|cf_|cp_)[0-9A-Fa-f]{8}|[A-Za-z_]\w*__[A-Za-z_]\w*)\b(?!\s*\()"),
    "fn_alias": re.compile(r"\busing\s+([A-Za-z_]\w*)\s*=\s*[^;]*\(\s*(?:__cdecl|__stdcall|__fastcall)?\s*\*\s*\)\s*\([^;]*;"),
    "fn_typedef": re.compile(r"\btypedef\s+[^;()]*\(\s*(?:__cdecl|__stdcall|__fastcall)?\s*\*\s*([A-Za-z_]\w*)\s*\)\s*\([^;]*;"),
    # ---- sizeof
    "sizeof_ptr": re.compile(r"\bsizeof\s*\(\s*(?:[A-Za-z_][\w\s:]*\*+\s*|" + HOSTW + r"\s*|long\s*|unsigned\s+long\s*)\)"),
    # ---- x86-32 only
    "asm_block": re.compile(r"(?:\b__asm\b(?!__)\s*[{A-Za-z]|\b_asm\b|\b__asm__\s*(?:volatile\s*|__volatile__\s*)?\(\s*\"(?!_)|\basm\s*(?:volatile\s*)?\(\s*\"|__attribute__\s*\(\(\s*naked|__declspec\s*\(\s*naked)"),
    "asm_label": re.compile(r"__asm__\s*\(\s*\"_|asm\s*\(\s*\"_\w+\"\s*\)|/(?:alternatename|include|export|INCLUDE|ALTERNATENAME|EXPORT):_\w+"),
    "callconv": re.compile(r"\b(__cdecl|__stdcall|__fastcall|__thiscall|__vectorcall)\b|__attribute__\s*\(\(\s*(?:regparm|cdecl|stdcall|fastcall|thiscall)"),
    "context": re.compile(r"(?:->|\.)\s*(Eip|Esp|Ebp|Eax|Ebx|Ecx|Edx|Esi|Edi|SegFs|SegGs|ExtendedRegisters|FloatSave)\b"),
    "interlocked": re.compile(r"\b_?Interlocked\w+\s*\("),
    "x87": re.compile(r"\b(?:_mm_empty|_m_empty|__builtin_ia32_emms|_control87|_controlfp|__readfsdword|__writefsdword)\s*\(|\bemms\b|\bfninit\b|\bfnstcw\b|\bfldcw\b"),
    "game_long": re.compile(r"\blong\b"),
    "game_hostw": re.compile(r"\b" + HOSTW + r"\b"),
}


def scan_file(s, guest_names, hit):
    code = s.code
    fn_types = set(m.group(1) for m in RX["fn_alias"].finditer(code)) | set(m.group(1) for m in RX["fn_typedef"].finditer(code))

    seen = set()

    def once(cls, pos, note):
        key = (cls, s.line(pos))
        if key not in seen:
            seen.add(key)
            hit(cls, s, pos, note)

    def snippet(m, n=70):
        return " ".join(code[m.start():m.start() + n].split())

    # pointer -> int32
    for k in ("p2i_launder_fn", "p2i_launder_c", "p2i_static"):
        for m in RX[k].finditer(code):
            once("ptr_to_int32", m.start(), "via pointer-sized integer: " + snippet(m))
    for m in RX["p2i_addrof"].finditer(code):
        once("ptr_to_int32", m.start(), "address-of: " + snippet(m))
    for m in RX["p2i_this"].finditer(code):
        once("ptr_to_int32", m.start(), "this: " + snippet(m))
    for m in RX["p2i_reint"].finditer(code):
        once("ptr_to_int32", m.start(), "reinterpret_cast: " + snippet(m))
    for m in RX["p2i_ident"].finditer(code):
        if m.group(1) in s.ptrs:
            once("ptr_to_int32", m.start(), f"`{m.group(1)}` is declared a pointer: " + snippet(m))

    # int32 -> pointer
    laundered = set()
    for m in RX["i2p_launder"].finditer(code):
        laundered.add(s.line(m.start()))
        once("uintptr_addr", m.start(), snippet(m))
    for m in RX["i2p_const"].finditer(code):
        v = int(m.group(1), 16)
        if v >= 0x10000:
            once("const_addr_ptr", m.start(), snippet(m))
    for k in ("i2p_ident", "i2p_reint_ident"):
        for m in RX[k].finditer(code):
            ident = m.group(2)
            if ident in s.ints and s.line(m.start()) not in laundered:
                # `(T *)(a + b)`: only when the first operand is the integer; `(T *)x` likewise
                once("int32_to_ptr", m.start(), f"`{ident}` is declared a 32-bit integer: " + snippet(m))
    for m in RX["accessor"].finditer(code):
        if not re.match(r"\s*\(\s*uint32_t\s+\w+\s*\)\s*\{", code[m.end() - 1:m.end() + 40]):  # not its definition
            once("identity_accessor", m.start(), snippet(m))

    # function pointers
    for m in RX["fn_cast_c"].finditer(code):
        a = m.group(1)
        if a.startswith("0") or a in s.ints or re.match(r"[a-z]\d$|[a-z]{2}$", a):
            once("fnptr_int_cast", m.start(), "integer called through a function-pointer cast: " + snippet(m))
    for m in RX["fn_to_int"].finditer(code):
        once("fnptr_int_cast", m.start(), "function address stored as a 32-bit integer: " + snippet(m))
    for t in fn_types:
        for m in re.finditer(r"reinterpret_cast\s*<\s*" + re.escape(t) + r"\s*>\s*\(", code):
            once("fnptr_int_cast", m.start(), f"cast to function pointer type {t}: " + snippet(m))
    for m in re.finditer(r"reinterpret_cast\s*<[^<>;{}]*\(\s*(?:__cdecl\s*)?\*\s*\)\s*\([^<>;{}]*>\s*\(", code):
        once("fnptr_int_cast", m.start(), "cast to function pointer: " + snippet(m))

    for m in RX["sizeof_ptr"].finditer(code):
        once("sizeof_pointer", m.start(), snippet(m))

    # x86-32
    for m in RX["asm_block"].finditer(s.code_s):  # strings kept: a label is `__asm__("_name")`
        once("x86_inline_asm", m.start(), " ".join(s.code_s[m.start():m.start() + 70].split()))
    for m in RX["asm_label"].finditer(s.code_s):
        once("x86_asm_label", m.start(), " ".join(s.code_s[m.start():m.start() + 60].split()))
    for m in RX["callconv"].finditer(code):
        once("x86_callconv", m.start(), snippet(m))
    for m in RX["context"].finditer(code):
        once("x86_context", m.start(), "CONTEXT." + m.group(1))
    for m in RX["interlocked"].finditer(code):
        once("interlocked_long", m.start(), snippet(m))
    for m in RX["x87"].finditer(code):
        once("x87_mmx_state", m.start(), snippet(m))

    scan_structs(s, guest_names, lambda cls, s_, pos, note: once(cls, pos, note))
    scan_printf(s, lambda cls, s_, pos, note: hit(cls, s, pos, note))  # one hit per argument

    if s.scope != "host":
        # natives are compiled as written; overrides pass through port_import's long -> long long
        # rewrite first (tools/port_import.py rewrite_long), so there `long` already means 64 bits
        for m in RX["game_long"].finditer(code):
            before, after = code[max(0, m.start() - 12):m.start()], code[m.end():m.end() + 12]
            if re.search(r"\blong\s+$", before) or re.match(r"\s+(?:long|double)\b", after):
                continue
            once("long_in_guest_layout", m.start(), "bare `long`: " + " ".join(code[max(0, m.start() - 20):m.start() + 40].split()))
        for m in RX["game_hostw"].finditer(code):
            if s.line(m.start()) in laundered:
                continue
            once("host_size_type", m.start(), " ".join(code[max(0, m.start() - 20):m.start() + 40].split()))


def run_scan(files):
    sources = [Src(p, scope) for p, scope in files]
    guest_names = guest_cast_names(sources)
    hits = []

    def hit(cls, s, pos, note):
        ln = s.line(max(pos, 0))
        hits.append({"class": cls, "scope": s.scope, "file": s.rel, "line": ln, "note": note,
                     "text": s.lines[ln - 1].strip()[:160] if ln - 1 < len(s.lines) else ""})
    for s in sources:
        scan_file(s, guest_names, hit)
    hits.sort(key=lambda h: (h["class"], h["file"], h["line"]))
    return sources, hits


# ------------------------------------------------------------------------------------------------
# layer 2: clang x86_64 oracle
# ------------------------------------------------------------------------------------------------
DIAG = re.compile(r"^(.*?):(\d+):(\d+): (warning|error|fatal error): (.*?)(?: \[(-W[\w#-]+)\])?$")


def oracle_class(kind, msg, flag):
    if flag in ("-Wpointer-to-int-cast", "-Wvoid-pointer-to-int-cast", "-Wmicrosoft-cast") or "cast from pointer to smaller type" in msg:
        return "oracle_ptr_to_int"
    if flag in ("-Wint-to-pointer-cast", "-Wint-to-void-pointer-cast"):
        return "oracle_int_to_ptr"
    if flag == "-Wint-conversion" or "incompatible pointer to integer" in msg or "incompatible integer to pointer" in msg:
        return "oracle_implicit_ptr_int"
    if flag and flag.startswith("-Wformat"):
        return "oracle_format"
    if flag == "-Wshorten-64-to-32":
        return "oracle_shorten_64_to_32"
    if re.search(r"no member named '(E[a-z]{2}|ExtendedRegisters|FloatSave|Seg\w+)' in '_?CONTEXT'", msg):
        return "oracle_x86_context"
    if "static assertion failed" in msg or "static_assert failed" in msg:
        return "oracle_static_assert"
    if kind in ("error", "fatal error"):
        return "oracle_other_error"
    return None


def run_oracle(files, jobs):
    if not CLANG.exists():
        return None, f"{CLANG} not found"
    zlib = [d for d in ROOT.glob("build/*/_deps/zlib-src")] + [d for d in ROOT.glob("build/*/_deps/zlib-build")]
    base = [str(CLANG), *host_toolchain.target("x86_64", link=False), "-fsyntax-only", "-ferror-limit=0", "-fdiagnostics-show-option",
            "-fno-caret-diagnostics", "-fno-color-diagnostics", "-Wformat", "-Wint-to-pointer-cast", "-Wpointer-to-int-cast",
            "-Wshorten-64-to-32", "-Wno-unused-value", "-Wno-deprecated-declarations", "-msse4.1"]
    cxx = ["-std=c++20", "-Isrc", "-Isrc/host", *[f"-I{d}" for d in zlib], "-DNOMINMAX", "-DWIN32_LEAN_AND_MEAN",
           "-D_CRT_SECURE_NO_WARNINGS", "-DUNICODE", "-D_UNICODE", "-DGT4_HAVE_GAME=1"]
    tus = []
    for p, scope in files:
        rel = p.relative_to(ROOT).as_posix()
        if scope == "host" and p.suffix == ".cpp":
            tus.append((rel, base + cxx + [rel]))
        elif scope == "native" and p.suffix == ".c":
            tus.append((rel, base + [rel]))

    def one(tu):
        rel, cmd = tu
        r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, errors="replace")
        return rel, r.returncode, r.stderr

    seen, hits, failed = set(), [], []
    with ThreadPoolExecutor(jobs) as ex:
        for rel, rc, err in ex.map(one, tus):
            fatal = False
            for line in err.splitlines():
                m = DIAG.match(line.strip())
                if not m:
                    continue
                f, ln, _, kind, msg, flag = m.groups()
                try:
                    fr = Path(f) if Path(f).is_absolute() else ROOT / f
                    fr = fr.resolve().relative_to(ROOT).as_posix()
                except ValueError:
                    continue  # a system header
                if not fr.startswith("src/"):
                    continue
                if kind == "fatal error":
                    fatal = True
                cls = oracle_class(kind, msg, flag)
                if not cls:
                    continue
                key = (fr, int(ln), cls, msg)
                if key in seen:
                    continue
                seen.add(key)
                hits.append({"class": cls, "scope": "host" if not fr.startswith("src/game/") else "native", "file": fr, "line": int(ln),
                             "note": msg + (f" [{flag}]" if flag else ""), "text": ""})
            if fatal:
                failed.append(rel)
    hits.sort(key=lambda h: (h["class"], h["file"], h["line"]))
    return {"translation_units": len(tus), "fatal": failed, "hits": hits}, None


# ------------------------------------------------------------------------------------------------
# the generated / decomp side: measured, not scanned for hits
# ------------------------------------------------------------------------------------------------
def decomp_stats():
    st = {}
    rc = sorted((ROOT / "src/game/runtime").glob("recomp_gen*.c"))
    if rc:
        deref = fnc = labels = funcs = 0
        for p in rc:
            t = p.read_text(errors="replace")
            deref += len(re.findall(r"\*\((?:unsigned |signed )?(?:int|short|char|float|long long) \*\)\(", t))
            fnc += len(re.findall(r"\(\((?:int|float|void|long long) \(\*\)\(", t))
            labels += len(re.findall(r'__asm__\("_', t))
            funcs += len(re.findall(r"^/\* \w+ \(0x[0-9A-F]{8}\) \*/$", t, re.M))
        st["recomp_gen"] = {"files": len(rc), "functions": funcs, "int_register_dereferences": deref,
                            "int_called_as_function": fnc, "underscore_asm_labels": labels}
    p = ROOT / "build/game/gen/absolute.s"
    if p.exists():
        addrs = [int(x, 16) for x in re.findall(r'^\.set "[^"]+", 0x([0-9A-F]{8})$', p.read_text(errors="replace"), re.M)]
        st["absolute_s"] = {"symbols": len(addrs), "lowest": f"0x{min(addrs):08X}" if addrs else None,
                            "highest": f"0x{max(addrs):08X}" if addrs else None}
    p = ROOT / "build/game/gen/functable.c"
    if p.exists():
        t = p.read_text(errors="replace")
        st["functable"] = {"entries": len(re.findall(r"^\s*\{\s*0x[0-9A-Fa-f]+", t, re.M)), "underscore_asm_labels": len(re.findall(r'__asm__\("_', t))}
    d = ROOT / "build/game/src"
    if d.exists():
        n = ptr_members = fn_members = 0
        for q in d.rglob("*"):
            if q.is_file() and q.suffix in (".c", ".cpp", ".h"):
                n += 1
        st["imported_sources"] = {"files": n}
    for name, pat in (("port_build.py", r"--target=(i686[\w-]+)"), ("port_link.py", r"--target=(i686[\w-]+)|/machine:(x86)|/base:(0x[0-9a-fA-F]+)")):
        p = ROOT / "tools" / name
        if p.exists():
            found = sorted({next(g for g in m.groups() if g) for m in re.finditer(pat, p.read_text(errors="replace"))})
            st[name] = found
    return st


# ------------------------------------------------------------------------------------------------
# self-test
# ------------------------------------------------------------------------------------------------
FIXTURE = r'''
struct GuestNode { GuestNode* next; void (*cb)(int); long ticks; size_t n; int ok; };
struct HostOnly { char* name; };
using EntryFn = void(__cdecl*)(uint32_t);
void f(uint32_t addr, int reg, char* p, CONTEXT* c) {
    GuestNode* n = reinterpret_cast<GuestNode*>(uintptr_t(addr));       // uintptr_addr
    uint32_t back = uint32_t(uintptr_t(p));                               // ptr_to_int32
    int v = *(int *)(reg + 4);                                            // int32_to_ptr
    volatile unsigned* r = (volatile unsigned*)0x10003000;                // const_addr_ptr
    uint8_t* q = hal::Ptr(addr);                                          // identity_accessor
    auto e = reinterpret_cast<EntryFn>(NativeFunction(addr));             // fnptr_int_cast, (x86_callconv on the alias)
    Log("p=%08X n=%u ok=%p", p, sizeof(GuestNode), p);                    // printf_ptr_as_int x2
    static_assert(sizeof(void*) == 4, "x");                               // sizeof_pointer
    c->Eip += 2;                                                          // x86_context
    _InterlockedOr(reinterpret_cast<long*>(q), 1);                        // interlocked_long
    __asm { emms }                                                        // x86_inline_asm, x87_mmx_state
    int a = (int)p;                                                       // ptr_to_int32 (typed)
    // uint32_t(uintptr_t(p)) in a comment must not count
    const char* s = "uint32_t(uintptr_t(p)) in a string must not count";
}
extern char cp_00123456[] __asm__("_func_00123456");                      // x86_asm_label
'''
FIXTURE_EXPECT = {"guest_struct_ptr_member": 1, "guest_struct_fnptr_member": 1, "long_in_guest_layout": 1, "host_size_type": 1,
                  "uintptr_addr": 1, "ptr_to_int32": 2, "int32_to_ptr": 1, "const_addr_ptr": 1, "identity_accessor": 1,
                  "fnptr_int_cast": 1, "printf_ptr_as_int": 2, "sizeof_pointer": 1, "x86_context": 1, "interlocked_long": 1,
                  "x86_inline_asm": 1, "x87_mmx_state": 1, "x86_asm_label": 1, "x86_callconv": 1}


# Independent checks for the pieces tests/hw/test_guest_types.cpp cannot reach: the build-time
# constant GT4_GUEST_BASE path, and guest_addr_ok() against bounds written as literals (not as
# the header's own formula). The window is a real VirtualAlloc at a fixed host address, so the
# addresses below are what the test asserts, not what the header computes.
CONST_BASE_TEST = r"""
#define GT4_GUEST_CHECKS
#include "guest_types.h"
#include <windows.h>
#include <stdio.h>
static int fails;
#define CK(c) do { if (!(c)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
int main()
{
    /* BASE_HI is the host address of guest address 0 (0 = identity mapping below 4 GB). */
    const unsigned long long host_at = HOST_AT; /* where the window really is */
    const unsigned long long gaddr = GUEST_AT;  /* guest address that lands on it */
    unsigned char *w = (unsigned char *)VirtualAlloc((void *)(gt4_hostuptr)host_at, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!w) { printf("SKIP: cannot reserve host address 0x%llx\n", host_at); return 0; }
    CK(GT4_GUEST_IDENTITY == 0 || sizeof(void *) == 4);
    CK(GT4_HOST64 == (sizeof(void *) == 8));
    /* literal expectations */
    CK(guest_ptr((gptr)gaddr) == (void *)w);
    CK(guest_ptr((gptr)gaddr + 0x123) == (void *)(w + 0x123));
    CK(guest_addr(w + 0x123) == (gptr)gaddr + 0x123);
    CK(guest_ptr(0) == 0 && guest_addr(0) == 0);
    w[0x10] = 0x5A;
    CK(guest_r8((gptr)gaddr + 0x10) == 0x5A);
    guest_w32((gptr)gaddr + 0x20, 0xCAFEBABEu);
    CK(*(unsigned *)(w + 0x20) == 0xCAFEBABEu);
    /* window bounds as literals: window = [BASE, BASE + 2^32) */
    CK(guest_addr_ok((void *)(gt4_hostuptr)HOST_BASE));
    CK(guest_addr_ok((void *)(gt4_hostuptr)(HOST_BASE + 0xFFFFFFFFull)));
#if !GT4_GUEST_IDENTITY
    CK(!guest_addr_ok((void *)(gt4_hostuptr)(HOST_BASE + 0x100000000ull)));
    CK(!guest_addr_ok((void *)(gt4_hostuptr)(HOST_BASE - 1ull)));
    CK(guest_addr((void *)(gt4_hostuptr)(HOST_BASE + 0xFFFFFFF0ull)) == 0xFFFFFFF0u);
#endif
    printf("const-base test: %s\n", fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
"""
CONST_BASE_VARIANTS = (  # (target, label, defines) ; HOST_BASE is the host address of guest 0
    ("x86_64-pc-windows-msvc", "x64 GT4_GUEST_BASE=0 (identity below 4 GB)", ["-DGT4_GUEST_BASE=0ull", "-DHOST_BASE=0ull", "-DHOST_AT=0x30000000ull", "-DGUEST_AT=0x30000000ull"]),
    ("x86_64-pc-windows-msvc", "x64 GT4_GUEST_BASE=0x100000000", ["-DGT4_GUEST_BASE=0x100000000ull", "-DHOST_BASE=0x100000000ull", "-DHOST_AT=0x100400000ull", "-DGUEST_AT=0x400000ull"]),
    ("i686-pc-windows-msvc", "x86 (macro is ignored, identity)", ["-DGT4_GUEST_BASE=0x100000000ull", "-DHOST_BASE=0ull", "-DHOST_AT=0x30000000ull", "-DGUEST_AT=0x30000000ull"]),
)


def selftest():
    ok = True
    print("== self-test 1/4: scanner fixtures")
    with tempfile.TemporaryDirectory() as td:
        # the fixture is scanned as a host file (structs count only when something casts to them)
        fx = Path(td) / "fixture.cpp"
        fx.write_text(FIXTURE)

        class FSrc(Src):
            def __init__(self, path):
                self.path, self.rel, self.scope = path, "fixture.cpp", "host"
                self.text = path.read_text()
                self.code, self.code_s = blank(self.text)
                self.starts = [0] + [m.end() for m in re.finditer("\n", self.text)]
                self.lines = self.text.split("\n")
                self._decls()
        s = FSrc(fx)
        got = Counter()
        scan_file(s, guest_cast_names([s]), lambda cls, s_, pos, note: got.update([cls]))
        for cls in sorted(set(FIXTURE_EXPECT) | set(got)):
            e, g = FIXTURE_EXPECT.get(cls, 0), got.get(cls, 0)
            good = e == g
            ok &= good
            print(f"  {'ok  ' if good else 'FAIL'} {cls:28} expected {e} got {g}")

        print("== self-test 2/4: src/hal/guest_types.h -fsyntax-only")
        hdr = ROOT / "src/hal/guest_types.h"
        if not CLANG.exists() or not hdr.exists():
            print("  FAIL clang or the header is missing")
            return False
        for target in ("i686-pc-windows-msvc", "x86_64-pc-windows-msvc", "i686-pc-windows-itanium", "x86_64-unknown-linux-gnu"):
            for lang in (["-x", "c", "-std=c99"], ["-x", "c", "-std=c11"], ["-x", "c++", "-std=c++11"], ["-x", "c++", "-std=c++20"]):
                r = subprocess.run([str(CLANG), f"--target={target}", *lang, "-fsyntax-only", "-nostdlibinc", "-Wall", "-Wextra", "-pedantic",
                                    "-Werror", str(hdr)], capture_output=True, text=True)
                good = r.returncode == 0
                ok &= good
                print(f"  {'ok  ' if good else 'FAIL'} {target:26} {' '.join(lang[1:])}")
                if not good:
                    print("\n".join("      " + x for x in r.stderr.splitlines()[:8]))

        print("== self-test 3/4: tests/hw/test_guest_types.cpp built and run")
        test = ROOT / "tests/hw/test_guest_types.cpp"
        here = host_toolchain.arches()  # (on Linux x86_64 alone)
        for target in ("i686-pc-windows-msvc", "x86_64-pc-windows-msvc"):
            if target.split("-")[0] not in here:
                print(f"  SKIP {target}: no libraries for it here")
                continue
            exe = Path(td) / f"test_guest_types_{target.split('-')[0]}.exe"
            r = subprocess.run([str(CLANG), *host_toolchain.target(target.split("-")[0]), "-std=c++20", "-O2", "-Wall", "-Wextra", "-Werror", "-fuse-ld=lld", str(test),
                                "-o", str(exe)], capture_output=True, text=True)
            if r.returncode:
                ok = False
                print(f"  FAIL build {target}\n" + "\n".join("      " + x for x in (r.stdout + r.stderr).splitlines()[:12]))
                continue
            rc, said, _ = host_toolchain.run(exe)
            good = rc == 0
            ok &= good
            print(f"  {'ok  ' if good else 'FAIL'} run {target} (exit {rc})")
            print("\n".join("      " + x for x in said.splitlines()))
        print("== self-test 4/4: constant GT4_GUEST_BASE path and literal guest_addr_ok bounds")
        src = Path(td) / "const_base.c"
        src.write_text(CONST_BASE_TEST)
        for i, (target, label, defs) in enumerate(CONST_BASE_VARIANTS):
            if target.split("-")[0] not in here:
                print(f"  SKIP {label}: no 32-bit libraries here")
                continue
            exe = Path(td) / f"const_base_{i}.exe"
            r = subprocess.run([str(CLANG), *host_toolchain.target(target.split("-")[0]), "-x", "c", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-fuse-ld=lld",
                                "-I", str(ROOT / "src/hal"), *defs, str(src), "-o", str(exe)], capture_output=True, text=True)
            if r.returncode:
                ok = False
                print(f"  FAIL build {label}\n" + "\n".join("      " + x for x in (r.stdout + r.stderr).splitlines()[:12]))
                continue
            rc, said, _ = host_toolchain.run(exe)
            good = rc == 0
            ok &= good
            print(f"  {'ok  ' if good else 'FAIL'} {label} (exit {rc}) {said.strip()}")
    print("self-test:", "PASS" if ok else "FAIL")
    return ok


# ------------------------------------------------------------------------------------------------
def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--list", metavar="CLASS", help="print every hit of one class")
    ap.add_argument("--json", metavar="FILE", help="write all hits as JSON")
    ap.add_argument("--max", type=int, default=4, help="examples per class in the summary")
    ap.add_argument("--no-oracle", action="store_true", help="skip the clang x86_64 pass")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--selftest", action="store_true")
    args = ap.parse_args()
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")

    st_ok = selftest() if args.selftest else True

    files = collect()
    sources, hits = run_scan(files)
    oracle, why = (None, "skipped (--no-oracle)") if args.no_oracle else run_oracle(files, args.jobs)
    ohits = oracle["hits"] if oracle else []
    stats = decomp_stats()

    if args.list:
        sel = [h for h in hits + ohits if h["class"] == args.list]
        for h in sel:
            print(f"{h['file']}:{h['line']}: [{h['scope']}] {h['note']}")
        print(f"{len(sel)} hits of class {args.list}")
        return 0 if st_ok else 1

    nfiles = Counter(s.scope for s in sources)
    print(f"check_64bit: scanned {nfiles['host']} host files, {nfiles['native']} game-side natives, {nfiles['override']} override files "
          f"({sum(len(s.lines) for s in sources)} lines)")
    by = defaultdict(list)
    for h in hits:
        by[h["class"]].append(h)
    print()
    print("LAYER 1 - textual scan")
    print("  counts are source lines (several casts on one line count once); host = src/hal, src/host, src/disc,")
    print("  src/main.cpp; native = src/game/runtime/*.c without recomp_gen*; override = src/game/override/**")
    print(f"  {'class':28} {'host':>6} {'native':>6} {'overr.':>6} {'total':>6}  what breaks on a 64-bit host")
    total = 0
    for cls, (title, breaks) in CLASSES.items():
        hs = by.get(cls, [])
        c = Counter(h["scope"] for h in hs)
        total += len(hs)
        print(f"  {cls:28} {c['host']:6} {c['native']:6} {c['override']:6} {len(hs):6}  {title}: {breaks}")
    sc = Counter(h["scope"] for h in hits)
    print(f"  {'TOTAL':28} {sc['host']:6} {sc['native']:6} {sc['override']:6} {total:6}")
    print()
    for cls in CLASSES:
        hs = by.get(cls, [])
        if not hs:
            continue
        top = Counter(h["file"] for h in hs).most_common(3)
        print(f"  [{cls}] {len(hs)} hits; most in: " + ", ".join(f"{f} ({n})" for f, n in top))
        for h in hs[:args.max]:
            print(f"      {h['file']}:{h['line']}: {h['note'][:110]}")
    print()
    print("LAYER 2 - clang --target=x86_64-pc-windows-msvc -fsyntax-only")
    if oracle is None:
        print(f"  not run: {why}")
    else:
        oby = defaultdict(list)
        for h in ohits:
            oby[h["class"]].append(h)
        print(f"  {oracle['translation_units']} translation units (host .cpp + game-side native .c); "
              f"{len(oracle['fatal'])} stopped at a fatal error" + (": " + ", ".join(oracle["fatal"]) if oracle["fatal"] else ""))
        for cls, title in ORACLE_CLASSES.items():
            hs = oby.get(cls, [])
            c = Counter(h["scope"] for h in hs)
            print(f"  {cls:28} {c['host']:6} {c['native']:6} {'-':>6} {len(hs):6}  {title}")
        print()
        for cls in ORACLE_CLASSES:
            hs = oby.get(cls, [])
            if not hs:
                continue
            top = Counter(h["file"] for h in hs).most_common(3)
            print(f"  [{cls}] {len(hs)} hits; most in: " + ", ".join(f"{f} ({n})" for f, n in top))
            for h in hs[:args.max]:
                print(f"      {h['file']}:{h['line']}: {h['note'][:120]}")
    print()
    print("GENERATED / DECOMP SIDE (measured from the current build tree, not scanned for hits)")
    for k, v in stats.items():
        print(f"  {k}: {json.dumps(v)}")
    if args.json:
        out = {"files": dict(nfiles), "layer1": hits, "layer1_counts": {c: len(by.get(c, [])) for c in CLASSES},
               "oracle": oracle, "oracle_skipped": why, "decomp": stats}
        Path(args.json).write_text(json.dumps(out, indent=1))
        print(f"\nwrote {args.json}")
    print(f"\ncheck_64bit: done - {total} layer-1 hits, {len(ohits)} oracle diagnostics"
          + (f", self-test {'PASS' if st_ok else 'FAIL'}" if args.selftest else ""))
    return 0 if st_ok else 1


if __name__ == "__main__":
    sys.exit(main())
