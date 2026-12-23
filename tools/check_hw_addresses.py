#!/usr/bin/env python3
"""check_hw_addresses.py - audit raw PS2 hardware-range literals against src/hal/ps2_hw.h.

Run from the repo root:   py -3 tools/check_hw_addresses.py

Three stages (all run by default, in this order):

  1. CITATIONS  Every PS2_HW_ADDR / PS2_HW_BITS constant in src/hal/ps2_hw.h must carry a
                'ps2tek: <section> "<quoted text>"' citation whose section and quoted text really
                occur in ref_src/ps2tek/ps2tek.html, AND at least one 'ps2sdk: <path>:<line>' or
                'pcsx2: <path>:<line>' citation whose line really exists in ref_src and carries the
                constant's value (addresses: the literal value is mandatory; bit fields: the value,
                the shift, the bit-field width or the field name).
  2. COMPILE    ps2_hw.h is syntax-checked with tools/llvm/bin/clang.exe as C (c11, c17) and C++
                (c++14, c++20) for i686 and x86_64 with -DPS2_HW_SELFTEST -Wall -Wextra -pedantic
                -Werror, plus one negative test proving the static asserts are evaluated.
  3. SCAN       src/hal, src/host, src/game/runtime, src/game/override are scanned for raw literals
                in the hardware ranges 0x1000xxxx, 0x1100xxxx, 0x1200xxxx, 0x7000xxxx, 0xB000xxxx,
                0x1F80xxxx (any case, with or without casts/suffixes; also decimal spellings).
                Each hit is classified as
                    MATCH    equals a PS2_HW_ADDR constant (named)
                    RANGE    an offset inside a known memory window (scratchpad, VU memory)
                    UNKNOWN  in a hardware range but not a documented register / window
                             (a possible guess, or a data word that merely looks like an address)
                and tagged with a usage context: addr (pointer cast, accessor call, case label,
                comparison, #define), value (plain data) or comment.

Exit status: 0 when stages 1 and 2 pass and the scan completed (UNKNOWNs are reported, not fatal,
unless --strict is given); 1 otherwise.

Options:
  --md PATH     rewrite the block between '<!-- BEGIN AUTO -->' and '<!-- END AUTO -->' in PATH
                (default docs/audit/hw_addresses.md if it exists) with the scan tables
  --no-md       do not touch the markdown file
  --strict      exit 1 if any UNKNOWN literal is found in code (not comments)
  --all         print every hit, not only the UNKNOWN ones
  --skip-compile / --skip-citations
"""
import html
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HEADER = os.path.join(ROOT, "src", "hal", "ps2_hw.h")
REF = os.path.join(ROOT, "ref_src")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import host_toolchain  # noqa: E402

CLANG = str(host_toolchain.llvm("clang"))
SCAN_DIRS = ["src/hal", "src/host", "src/game/runtime", "src/game/override"]
SCAN_EXT = (".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".inc", ".inl")
SELF = {os.path.normcase(HEADER)}
HW_TOPS = (0x1000, 0x1100, 0x1200, 0x7000, 0xB000, 0x1F80)
DEFAULT_MD = os.path.join(ROOT, "docs", "audit", "hw_addresses.md")

CONST_RX = re.compile(r"^PS2_HW_(ADDR|BITS)\(\s*(\w+)\s*,\s*(0[xX][0-9A-Fa-f]+|\d+)\s*\);\s*/\*(.*)\*/\s*$")
TEK_RX = re.compile(r'ps2tek:\s*(.+?)\s*"([^"]+)"')
SRC_RX = re.compile(r"\b(ps2sdk|pcsx2):\s*([\w./+-]+):(\d+)")


# ------------------------------------------------------------------------------------------------
# header parsing
# ------------------------------------------------------------------------------------------------
def parse_header():
    consts = []
    with open(HEADER, "r", encoding="utf-8") as f:
        for ln, line in enumerate(f, 1):
            s = line.rstrip("\n")
            if s.startswith("PS2_HW_ADDR(") or s.startswith("PS2_HW_BITS("):
                m = CONST_RX.match(s)
                if not m:
                    consts.append({"kind": "?", "name": s[:60], "value": None, "comment": "", "line": ln, "bad": True})
                    continue
                consts.append({"kind": m.group(1), "name": m.group(2), "value": int(m.group(3), 0),
                               "comment": m.group(4), "line": ln, "bad": False})
    return consts


# ------------------------------------------------------------------------------------------------
# stage 1: citations
# ------------------------------------------------------------------------------------------------
_file_cache = {}


def ref_lines(kind, rel):
    key = (kind, rel)
    if key not in _file_cache:
        p = os.path.join(REF, kind, rel.replace("/", os.sep))
        if not os.path.isfile(p):
            _file_cache[key] = None
        else:
            with open(p, "r", encoding="utf-8", errors="replace") as f:
                _file_cache[key] = f.read().split("\n")
    return _file_cache[key]


def tek_text():
    if "tek" not in _file_cache:
        with open(os.path.join(REF, "ps2tek", "ps2tek.html"), "r", encoding="utf-8", errors="replace") as f:
            t = f.read()
        t = re.sub(r"<[^>]*>", " ", t)
        t = html.unescape(t).replace("\xa0", " ")
        _file_cache["tek"] = re.sub(r"\s+", " ", t)
    return _file_cache["tek"]


NAME_STOP = {"PS2", "EE", "BASE", "SIZE", "MASK", "SHIFT", "OFS", "BIT", "BITS", "STAT", "CTRL", "MODE"}


def line_supports(c, text):
    """Does the cited source line carry this constant?
    Returns (strength, reason): strength is 'strong', 'weak' or None."""
    v = c["value"]
    low = text.lower()
    hexes = []
    for h in re.findall(r"0x[0-9a-f]+", low):
        hexes.append(int(h, 16))
    if v in hexes:
        return "strong", "value"
    if c["kind"] == "ADDR":
        return None, None  # addresses must appear literally
    # PCSX2 size tokens: _64kb, _16kb, _1mb
    for m in re.finditer(r"_(\d+)(kb|mb)", low):
        if int(m.group(1)) * (1024 if m.group(2) == "kb" else 1024 * 1024) == v:
            return "strong", "size token"
    # inclusive range a..b on one line (size = b - a + 1), or an offset from the EE I/O base
    for a in hexes:
        for b in hexes:
            if b > a and b - a + 1 == v:
                return "strong", "range 0x%X..0x%X" % (a, b)
        if a - 0x10000000 == v and v:
            return "strong", "offset of 0x%X from the EE I/O base" % a
    lsb = (v & -v).bit_length() - 1 if v else 0
    width = bin(v).count("1")
    # mask at shift: '& 0x3FF) << 16'
    for m in re.finditer(r"0x([0-9a-f]+)\)?\s*<<\s*(\d+)", low):
        if (int(m.group(1), 16) << int(m.group(2))) & 0xFFFFFFFF == v:
            return "strong", "mask<<shift"
    for m in re.finditer(r"\(?\s*(\d+)\s*<<\s*(\d+)\s*\)?", low):
        if (int(m.group(1)) << int(m.group(2))) & 0xFFFFFFFF == v:
            return "strong", "n<<shift"
    toks = [t for t in c["name"].split("_") if len(t) >= 2 and t not in NAME_STOP]
    squashed = text.upper().replace("_", "")
    tok_hit = None
    for t in toks:
        if re.search(r"(?<![A-Za-z0-9])%s(?![A-Za-z0-9])" % re.escape(t), text, re.I):
            tok_hit = t
        elif len(t) >= 4 and t.upper() in squashed:
            tok_hit = t
    if tok_hit:
        # the field name is on the line; say what else agrees (shift, bit-field width, enum value)
        if re.search(r"<<\s*%d(?!\d)" % lsb, low):
            return "strong", "field %s << %d" % (tok_hit, lsb)
        if re.search(r":\s*%d\s*;" % width, low):
            return "strong", "bit-field %s : %d" % (tok_hit, width)
        # name alone is not evidence of the VALUE: a bit-field named FQC at the wrong width/shift
        # must not pass. Demand a numeric corroboration; otherwise it is only 'weak'.
        if re.search(r"bit\s*%d" % lsb, low) or re.search(r"1\s*<<\s*%d(?!\d)" % lsb, low):
            return "strong", "field %s bit %d" % (tok_hit, lsb)
        return "weak", "name %s only (no value/shift/width on the line)" % tok_hit
    if v < 64 and re.search(r"=\s*\(?\s*%d\s*\)?" % v, low):
        return "strong", "= %d" % v
    # differently-named bit-field of the right width: corroboration only
    if re.search(r":\s*%d\s*;" % width, low):
        return "weak", "bit-field width %d (field named differently)" % width
    return None, None


def check_tek_bits(where, c, teks):
    """Verify the VALUE against the ps2tek quote. Returns (errors, verified).
    verified=True means the number itself (mask, shift, index, enum value or low address byte)
    was matched against ps2tek text, which is independent of the name appearing on a source line."""
    errs = []
    verified = False
    v = c["value"]
    name = c["name"]
    for _sec, quote in teks:
        m = re.match(r"\s*(\d+)(?:\s*-\s*(\d+))?\s+\S", quote)
        if m:
            lo = int(m.group(1))
            hi = int(m.group(2)) if m.group(2) else lo
            if lo <= 31 and hi <= 31 and hi >= lo:
                mask = ((1 << (hi - lo + 1)) - 1) << lo
                is_index = name.endswith("_SHIFT") or name.startswith(("PS2_INTC_", "PS2_DMAC_"))
                if v == mask and not is_index:
                    verified = True
                elif is_index and v == lo:
                    verified = True
                elif re.search(r"(?<![0-9])%d\s*=" % v, quote) and not is_index:
                    verified = True  # enum value inside the field, e.g. "(0=normal, 1=chain, 2=interleave)"
                else:
                    errs.append("%s: value 0x%X disagrees with ps2tek bits %d-%d (mask 0x%X, index %d)" % (where, v, lo, hi, mask, lo))
        m = re.search(r"1000xx([0-9A-Fa-f]{2})h", quote)
        if m and name.startswith("PS2_DMA_OFS_"):
            if v == int(m.group(1), 16):
                verified = True
            else:
                errs.append("%s: offset 0x%X disagrees with ps2tek %s" % (where, v, m.group(0)))
        elif name.startswith("PS2_DMAC_") and v <= 9 and "0-9" in c["comment"]:
            verified = True  # D_STAT channel causes are bits 0-9 (range check only; order is the ps2tek channel list)
        m = re.match(r"\s*(\d+)=", quote)
        if m and not verified:
            if v == int(m.group(1)):
                verified = True
            else:
                errs.append("%s: enum value %d disagrees with ps2tek %r" % (where, v, quote[:20]))
    return errs, verified


def verify_citations(consts):
    errs = []
    n_tek = n_src = 0
    t = tek_text()
    for c in consts:
        where = "ps2_hw.h:%d %s" % (c["line"], c["name"])
        if c["bad"]:
            errs.append("%s: constant line does not follow 'PS2_HW_x(NAME, VALUE); /* citations */'" % where)
            continue
        if c["value"] > 0xFFFFFFFF:
            errs.append("%s: value does not fit in 32 bits" % where)
        teks = TEK_RX.findall(c["comment"])
        if not teks:
            errs.append("%s: no ps2tek citation" % where)
        for section, quote in teks:
            n_tek += 1
            section = section.strip().rstrip("/").strip()
            if re.sub(r"\s+", " ", section) not in t:
                errs.append("%s: ps2tek section %r not found in ps2tek.html" % (where, section))
            if re.sub(r"\s+", " ", quote) not in t:
                errs.append("%s: ps2tek quote %r not found in ps2tek.html" % (where, quote))
        tek_ok = False
        if c["kind"] == "BITS" and teks:
            e, tek_ok = check_tek_bits(where, c, teks)
            errs.extend(e)
        srcs = SRC_RX.findall(c["comment"])
        if not srcs:
            errs.append("%s: no ps2sdk/pcsx2 file:line citation" % where)
        strong = 0
        for kind, rel, line in srcs:
            n_src += 1
            ls = ref_lines(kind, rel)
            if ls is None:
                errs.append("%s: cited file ref_src/%s/%s does not exist" % (where, kind, rel))
                continue
            i = int(line)
            if i < 1 or i > len(ls):
                errs.append("%s: cited line %s:%d out of range" % (where, rel, i))
                continue
            strength, _why = line_supports(c, ls[i - 1])
            if strength is None:
                errs.append("%s: %s %s:%d does not carry 0x%X: %r" % (where, kind, rel, i, c["value"], ls[i - 1].strip()[:90]))
            elif strength == "strong":
                strong += 1
            elif strength == "weak" and tek_ok and "name " in _why:
                strong += 1  # field name on the source line + value matched against ps2tek
        if srcs and not strong:
            errs.append("%s: only weak (width-only) source citations; need one that names the field or value" % where)
    # duplicate names / conflicting duplicate addresses
    seen = {}
    for c in consts:
        if c["bad"]:
            continue
        if c["name"] in seen:
            errs.append("ps2_hw.h:%d %s: duplicate constant name" % (c["line"], c["name"]))
        seen[c["name"]] = c
    return errs, n_tek, n_src


# ------------------------------------------------------------------------------------------------
# stage 2: compile check
# ------------------------------------------------------------------------------------------------
PROBE = ('#include "ps2_hw.h"\n'
         "uint32_t ps2_hw_probe(uint32_t a) {\n"
         "    switch (a) { case PS2_GS_CSR: return PS2_KSEG1(PS2_SIF_SMFLG); case PS2_D_STAT: return PS2_CHCR_STR; }\n"
         "    return PS2_D_STAT_CIM_CH(PS2_DMAC_GIF) | PS2_INTC_BIT(PS2_INTC_VBLANK_S);\n"
         "}\n")
NEG = '#include "ps2_hw.h"\n%s(PS2_T1_COUNT == 0x10000801, "negative test");\n'


def compile_check():
    ok = True
    out = []
    if not os.path.isfile(CLANG):
        return False, ["clang not found at %s" % CLANG]
    inc = os.path.join(ROOT, "src", "hal")
    for target in ("i686-pc-windows-msvc", "x86_64-pc-windows-msvc"):
        for lang, std in (("c", "c11"), ("c", "c17"), ("c++", "c++14"), ("c++", "c++20")):
            cmd = [CLANG, *host_toolchain.target(target.split("-")[0], link=False), "-fsyntax-only", "-Wall", "-Wextra", "-pedantic", "-Werror",
                   "-DPS2_HW_SELFTEST", "-I", inc, "-x", lang, "-std=" + std, "-"]
            r = subprocess.run(cmd, input=PROBE, capture_output=True, text=True)
            shown = "clang --target=%s -fsyntax-only -Wall -Wextra -pedantic -Werror -DPS2_HW_SELFTEST -Isrc/hal -x %s -std=%s -" % (target, lang, std)
            out.append("  [%s] %s" % ("ok" if r.returncode == 0 else "FAIL", shown))
            if r.returncode != 0:
                ok = False
                out.extend("      " + l for l in (r.stdout + r.stderr).splitlines()[:12])
        # negative: a wrong static assert must be rejected (proves asserts are evaluated)
        for lang, kw in (("c", "_Static_assert"), ("c++", "static_assert")):
            cmd = [CLANG, *host_toolchain.target(target.split("-")[0], link=False), "-fsyntax-only", "-I", inc, "-x", lang, "-"]
            r = subprocess.run(cmd, input=NEG % kw, capture_output=True, text=True)
            rejected = r.returncode != 0 and "static assertion failed" in (r.stdout + r.stderr)
            out.append("  [%s] negative test (%s, %s): wrong assert %s" % ("ok" if rejected else "FAIL", target, lang,
                                                                         "rejected" if rejected else "NOT rejected"))
            if not rejected:
                ok = False
    return ok, out


# ------------------------------------------------------------------------------------------------
# stage 3: scan
# ------------------------------------------------------------------------------------------------
HEX_RX = re.compile(r"(?<![A-Za-z0-9_])(-?)\s*0[xX]([0-9A-Fa-f]{8})(?![0-9A-Fa-f])([uUlL]*)")
DEC_RX = re.compile(r"(?<![A-Za-z0-9_.])(-?)([1-9][0-9]{8,9})(?![0-9A-Za-z_.])")

# I/O blocks, used only to describe where an UNKNOWN sits. Bounds are PCSX2's HWAddress ranges
# (ref_src/pcsx2/pcsx2/Hw.h:10-83) and ps2tek "I/O Maps".
IO_BLOCKS = [
    (0x10000000, 0x10000800, "Timer 0"), (0x10000800, 0x10001000, "Timer 1"), (0x10001000, 0x10001800, "Timer 2"),
    (0x10001800, 0x10002000, "Timer 3"), (0x10002000, 0x10003000, "IPU"), (0x10003000, 0x10003800, "GIF"),
    (0x10003800, 0x10003C00, "VIF0"), (0x10003C00, 0x10004000, "VIF1"), (0x10004000, 0x10005000, "VIF0 FIFO"),
    (0x10005000, 0x10006000, "VIF1 FIFO"), (0x10006000, 0x10007000, "GIF FIFO"), (0x10007000, 0x10008000, "IPU FIFO"),
    (0x10008000, 0x10009000, "DMA ch0 VIF0"), (0x10009000, 0x1000A000, "DMA ch1 VIF1"), (0x1000A000, 0x1000B000, "DMA ch2 GIF"),
    (0x1000B000, 0x1000B400, "DMA ch3 fromIPU"), (0x1000B400, 0x1000C000, "DMA ch4 toIPU"), (0x1000C000, 0x1000C400, "DMA ch5 SIF0"),
    (0x1000C400, 0x1000C800, "DMA ch6 SIF1"), (0x1000C800, 0x1000D000, "DMA ch7 SIF2"), (0x1000D000, 0x1000D400, "DMA ch8 fromSPR"),
    (0x1000D400, 0x1000E000, "DMA ch9 toSPR"), (0x1000E000, 0x1000F000, "DMAC"), (0x1000F000, 0x1000F100, "INTC"),
    (0x1000F100, 0x1000F200, "SIO"), (0x1000F200, 0x1000F300, "SBUS/SIF"), (0x1000F300, 0x1000F400, "SBUS PS1"),
    (0x1000F400, 0x1000F500, "MCH"), (0x1000F500, 0x1000F600, "DMAC ext"),
    (0x12000000, 0x12001000, "GS privileged page 0"), (0x12001000, 0x12002000, "GS privileged page 1"),
    (0x1F800000, 0x1F810000, "IOP I/O (not covered by ps2_hw.h)"),
]


def build_tables(consts):
    by_val = {}
    cmap = {c["name"]: c["value"] for c in consts if not c["bad"]}
    for c in consts:
        if c["kind"] == "ADDR" and not c["bad"]:
            by_val.setdefault(c["value"], []).append(c["name"])
    windows = []
    for base, size in (("PS2_SCRATCHPAD_BASE", "PS2_SCRATCHPAD_SIZE"), ("PS2_VU0_CODE_BASE", "PS2_VU0_CODE_SIZE"),
                       ("PS2_VU0_DATA_BASE", "PS2_VU0_DATA_SIZE"), ("PS2_VU1_CODE_BASE", "PS2_VU1_CODE_SIZE"),
                       ("PS2_VU1_DATA_BASE", "PS2_VU1_DATA_SIZE")):
        if base in cmap and size in cmap:
            windows.append((cmap[base], cmap[base] + cmap[size], base))
    return by_val, windows


def classify(v, by_val, windows):
    """-> (cls, detail)"""
    if v in by_val:
        return "MATCH", " / ".join(by_val[v])
    if (v >> 16) == 0xB000:
        p = v & 0x1FFFFFFF
        if p in by_val:
            return "MATCH", "PS2_KSEG1(%s)" % " / ".join(by_val[p])
        cls, det = classify(p, by_val, windows)
        return cls, "KSEG1 alias of 0x%08X: %s" % (p, det)
    for lo, hi, name in windows:
        if lo <= v < hi:
            return "RANGE", "%s + 0x%X" % (name, v - lo)
    for lo, hi, name in IO_BLOCKS:
        if lo <= v < hi:
            return "UNKNOWN", "inside %s block (0x%08X-0x%08X), no register at +0x%X" % (name, lo, hi - 1, v - lo)
    return "UNKNOWN", "outside every documented register block / memory window"


ADDR_BEFORE = re.compile(
    r"(\*\s*\)\s*\(?\s*$"                       # (type *)0x...
    r"|\bcase\s*$"                              # case 0x...:
    r"|(==|!=|>=|<=|<|>)\s*\(?\s*$"            # comparisons against an address
    r"|\b\w*(rd|wr|read|write|peek|poke|Guest|guest|mem|Mem|MEM|reg|Reg|REG|hw|Hw|HW|map|Map)\w*\s*(<[^<>]*>)?\s*\(\s*$"
    r"|#\s*define\s+\w+\s+\(?\s*(\(\s*[\w\s*]+\)\s*)?$"
    r"|\bconstexpr\s+[\w:]+\s+\w+\s*=\s*$)")
ADDR_AFTER = re.compile(r"^\s*\)?\s*(==|!=|>=|<=)")


def strip_comments_keep_cols(text):
    """Return (code, comments): two strings the same length as text, one with comments blanked,
    one with everything except comments blanked. String/char literals count as code."""
    code = list(text)
    comm = [" " if ch != "\n" else "\n" for ch in text]
    i, n = 0, len(text)
    while i < n:
        ch = text[i]
        if ch == "/" and i + 1 < n and text[i + 1] == "/":
            j = text.find("\n", i)
            j = n if j < 0 else j
            for k in range(i, j):
                comm[k] = text[k]
                code[k] = " "
            i = j
        elif ch == "/" and i + 1 < n and text[i + 1] == "*":
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                if text[k] != "\n":
                    comm[k] = text[k]
                    code[k] = " "
            i = j
        elif ch == '"' or ch == "'":
            q = ch
            j = i + 1
            while j < n and text[j] != q and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            i = min(j + 1, n)
        else:
            i += 1
    return "".join(code), "".join(comm)


def scan_text(text, by_val, windows):
    hits = []
    code, comm = strip_comments_keep_cols(text)
    orig_lines = text.split("\n")
    for which, body in (("code", code), ("comment", comm)):
        for ln, line in enumerate(body.split("\n"), 1):
            found = []
            for m in HEX_RX.finditer(line):
                v = int(m.group(2), 16)
                spelled = "0x" + m.group(2)
                if m.group(1) == "-" and which == "code":
                    # '-0x4FFF0E00' style: only treat as negative when the minus is unary
                    before = line[:m.start()].rstrip()
                    if not before or before[-1] in "(=,?:<>&|+-*/%!~{[;" or before.endswith("return"):
                        v = (-v) & 0xFFFFFFFF
                        spelled = "-" + spelled
                found.append((m.start(), m.end(), v, spelled))
            if which == "code":
                for m in DEC_RX.finditer(line):
                    v = int(m.group(2))
                    if v > 0xFFFFFFFF:
                        continue
                    spelled = m.group(2)
                    if m.group(1) == "-":
                        v = (-v) & 0xFFFFFFFF
                        spelled = "-" + spelled
                    found.append((m.start(), m.end(), v, spelled + " (decimal)"))
            for s, e, v, spelled in found:
                if (v >> 16) not in HW_TOPS:
                    continue
                cls, det = classify(v, by_val, windows)
                if which == "comment":
                    ctx = "comment"
                elif ADDR_BEFORE.search(line[:s]) or ADDR_AFTER.search(line[e:]):
                    ctx = "addr"
                else:
                    ctx = "value"
                hits.append({"line": ln, "value": v, "spelled": spelled, "cls": cls, "detail": det, "ctx": ctx,
                             "text": orig_lines[ln - 1].strip()})
    hits.sort(key=lambda h: (h["line"], h["value"]))
    return hits


def scan(by_val, windows):
    results = []
    nfiles = 0
    for d in SCAN_DIRS:
        top = os.path.join(ROOT, d.replace("/", os.sep))
        for dp, dns, fns in os.walk(top):
            dns.sort()
            for fn in sorted(fns):
                if not fn.lower().endswith(SCAN_EXT):
                    continue
                p = os.path.join(dp, fn)
                if os.path.normcase(p) in SELF:
                    continue
                nfiles += 1
                with open(p, "r", encoding="utf-8", errors="replace") as f:
                    text = f.read()
                hits = scan_text(text, by_val, windows)
                if hits:
                    results.append((os.path.relpath(p, ROOT).replace(os.sep, "/"), hits))
    return results, nfiles


# ------------------------------------------------------------------------------------------------
# reporting
# ------------------------------------------------------------------------------------------------
def summarize(results):
    rows = []
    tot = {"MATCH": 0, "RANGE": 0, "UNKNOWN": 0, "comment": 0}
    for path, hits in results:
        r = {"MATCH": 0, "RANGE": 0, "UNKNOWN": 0, "comment": 0}
        for h in hits:
            if h["ctx"] == "comment":
                r["comment"] += 1
            else:
                r[h["cls"]] += 1
        for k in tot:
            tot[k] += r[k]
        rows.append((path, r))
    return rows, tot


def md_block(results, nfiles, consts):
    rows, tot = summarize(results)
    o = []
    o.append("_Generated by `py -3 tools/check_hw_addresses.py` - do not edit between the AUTO markers._")
    o.append("")
    o.append("ps2_hw.h constants: %d addresses (PS2_HW_ADDR), %d masks/fields/sizes/causes (PS2_HW_BITS)." % (
        sum(1 for c in consts if c["kind"] == "ADDR"), sum(1 for c in consts if c["kind"] == "BITS")))
    o.append("")
    o.append("Files scanned: %d. Files with hardware-range literals: %d. Code literals: %d MATCH, %d RANGE, %d UNKNOWN (+%d in comments)." % (
        nfiles, len(results), tot["MATCH"], tot["RANGE"], tot["UNKNOWN"], tot["comment"]))
    o.append("")
    o.append("### Counts per file")
    o.append("")
    o.append("| file | MATCH | RANGE | UNKNOWN | in comments |")
    o.append("|---|---:|---:|---:|---:|")
    for path, r in rows:
        o.append("| %s | %d | %d | %d | %d |" % (path, r["MATCH"], r["RANGE"], r["UNKNOWN"], r["comment"]))
    o.append("| **total** | **%d** | **%d** | **%d** | **%d** |" % (tot["MATCH"], tot["RANGE"], tot["UNKNOWN"], tot["comment"]))
    o.append("")
    o.append("### Which constants are spelled raw, and how often (code only)")
    o.append("")
    o.append("| literal value | ps2_hw.h name / window | uses | of which addr-context |")
    o.append("|---|---|---:|---:|")
    agg = {}
    for path, hits in results:
        for h in hits:
            if h["ctx"] == "comment" or h["cls"] == "UNKNOWN":
                continue
            k = (h["value"], h["detail"])
            a = agg.setdefault(k, [0, 0])
            a[0] += 1
            a[1] += 1 if h["ctx"] == "addr" else 0
    for (v, det), (n, na) in sorted(agg.items()):
        o.append("| 0x%08X | %s | %d | %d |" % (v, det, n, na))
    o.append("")
    o.append("### Full UNKNOWN list (code)")
    o.append("")
    o.append("| file:line | literal | ctx | where it falls | source line |")
    o.append("|---|---|---|---|---|")
    any_unknown = False
    for path, hits in results:
        for h in hits:
            if h["cls"] == "UNKNOWN" and h["ctx"] != "comment":
                any_unknown = True
                o.append("| %s:%d | %s | %s | %s | `%s` |" % (path, h["line"], h["spelled"], h["ctx"], h["detail"],
                                                           h["text"][:110].replace("|", "\\|").replace("`", "'")))
    if not any_unknown:
        o.append("| (none) | | | | |")
    o.append("")
    o.append("### UNKNOWN literals that appear only in comments")
    o.append("")
    o.append("| file:line | literal | where it falls |")
    o.append("|---|---|---|")
    any_c = False
    for path, hits in results:
        for h in hits:
            if h["cls"] == "UNKNOWN" and h["ctx"] == "comment":
                any_c = True
                o.append("| %s:%d | %s | %s |" % (path, h["line"], h["spelled"], h["detail"]))
    if not any_c:
        o.append("| (none) | | |")
    return "\n".join(o)


BEGIN, END = "<!-- BEGIN AUTO -->", "<!-- END AUTO -->"


def update_md(path, block):
    if os.path.isfile(path):
        with open(path, "r", encoding="utf-8") as f:
            cur = f.read()
    else:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        cur = "# PS2 hardware address audit\n\n%s\n%s\n" % (BEGIN, END)
    if BEGIN not in cur or END not in cur:
        cur = cur.rstrip("\n") + "\n\n%s\n%s\n" % (BEGIN, END)
    a = cur.index(BEGIN) + len(BEGIN)
    b = cur.index(END)
    new = cur[:a] + "\n" + block + "\n" + cur[b:]
    if new != cur:
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(new)
        return True
    return False


def main(argv):
    args = set(a for a in argv if a.startswith("--"))
    md_path = DEFAULT_MD
    if "--md" in argv:
        md_path = os.path.abspath(argv[argv.index("--md") + 1])
    ok = True
    if not os.path.isfile(HEADER):
        print("FAIL: %s missing" % HEADER)
        return 1
    consts = parse_header()
    n_addr = sum(1 for c in consts if c["kind"] == "ADDR")
    n_bits = sum(1 for c in consts if c["kind"] == "BITS")
    print("ps2_hw.h: %d PS2_HW_ADDR + %d PS2_HW_BITS constants" % (n_addr, n_bits))

    print("\n[1/3] citations")
    if "--skip-citations" in args:
        print("  skipped")
    else:
        errs, n_tek, n_src = verify_citations(consts)
        for e in errs:
            print("  FAIL " + e)
        print("  %d ps2tek citations and %d ps2sdk/pcsx2 file:line citations checked against ref_src: %s" % (
            n_tek, n_src, "all verified" if not errs else "%d FAILED" % len(errs)))
        ok = ok and not errs

    print("\n[2/3] compile check (C and C++, 32-bit and 64-bit, -DPS2_HW_SELFTEST)")
    if "--skip-compile" in args:
        print("  skipped")
    else:
        cok, lines = compile_check()
        for l in lines:
            print(l)
        ok = ok and cok

    print("\n[3/3] scan of %s" % ", ".join(SCAN_DIRS))
    by_val, windows = build_tables(consts)
    results, nfiles = scan(by_val, windows)
    rows, tot = summarize(results)
    w = max([len(p) for p, _ in rows] + [4])
    print("  %-*s %6s %6s %8s %8s" % (w, "file", "MATCH", "RANGE", "UNKNOWN", "comment"))
    for path, r in rows:
        print("  %-*s %6d %6d %8d %8d" % (w, path, r["MATCH"], r["RANGE"], r["UNKNOWN"], r["comment"]))
    print("  %-*s %6d %6d %8d %8d" % (w, "TOTAL (%d files scanned)" % nfiles, tot["MATCH"], tot["RANGE"], tot["UNKNOWN"], tot["comment"]))
    print("\n  %s:" % ("all hits" if "--all" in args else "UNKNOWN literals in code (possible guesses; see docs/audit/hw_addresses.md for the verdict on each)"))
    for path, hits in results:
        for h in hits:
            if "--all" in args or (h["cls"] == "UNKNOWN" and h["ctx"] != "comment"):
                print("  %-7s %s:%d %s [%s] %s" % (h["cls"], path, h["line"], h["spelled"], h["ctx"], h["detail"]))
    if "--no-md" not in args:
        changed = update_md(md_path, md_block(results, nfiles, consts))
        print("\n  %s %s" % ("updated" if changed else "unchanged:", os.path.relpath(md_path, ROOT).replace(os.sep, "/")))
    if "--strict" in args and tot["UNKNOWN"]:
        ok = False
    print("\nRESULT: %s (citations+compile %s; scan: %d MATCH, %d RANGE, %d UNKNOWN in code)" % (
        "PASS" if ok else "FAIL", "ok" if ok else "see above", tot["MATCH"], tot["RANGE"], tot["UNKNOWN"]))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
