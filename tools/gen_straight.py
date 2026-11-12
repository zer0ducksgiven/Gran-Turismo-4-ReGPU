#!/usr/bin/env python3
"""Natives for stubbed PS2 functions whose code is straight-line: no branches, only register
moves and integer ALU ops, loads and stores, direct calls (`jal`) and a final `jr ra` or tail
`j`. Small constructors are the usual case (base ctor, vtable store, field stores). Each MIPS
register becomes a C local; anything outside that subset skips the function.
Writes src/game/runtime/straight_gen.c. Re-run after port_link.py when the stub list changes.
Usage: py -3 tools/gen_straight.py"""
import re, struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ram = (ROOT / "build" / "core" / "ram.bin").read_bytes()
stubs = re.findall(r'gt4_unimplemented\(0x([0-9A-F]{8})u, "(\w+)"\)', (ROOT / "build" / "game" / "gen" / "stubs.c").read_text())
OUT = ROOT / "src" / "game" / "runtime" / "straight_gen.c"
CODE_LO, CODE_HI = 0x00100000, 0x00617A80  # function addresses stored as data need the native one
R = ["zero", "at", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7",
     "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "t8", "t9", "k0", "k1", "gp", "sp", "fp", "ra"]
ARGS = ["a0", "a1", "a2", "a3", "t0", "t1", "t2", "t3"]


class Skip(Exception):
    pass


def w(a):
    return struct.unpack_from("<I", ram, a)[0]


def s16(x):
    return x - 0x10000 if x & 0x8000 else x


def translate(addr, name):
    lines, calls, codeptrs = [], set(), set()
    const = {0: 0}           # register -> known constant (for code-address detection)
    frame = 0
    fdirty, fwritten = set(), set()
    pc = addr

    def rd_(r):
        if r == 0:
            return "0"
        if r in const and CODE_LO <= const[r] < CODE_HI:
            codeptrs.add(const[r])
            return f"(int)cp_{const[r]:08X}"
        return R[r]

    def setc(r, v):
        if r:
            if v is None:
                const.pop(r, None)
            else:
                const[r] = v & 0xFFFFFFFF

    def emit(i, a):
        nonlocal frame
        op, rs, rt, rd, sa, fn, imm = i >> 26, (i >> 21) & 31, (i >> 16) & 31, (i >> 11) & 31, (i >> 6) & 31, i & 63, i & 0xFFFF
        if i == 0:
            return
        if rd == 29 and op == 0 or rt == 29 and op in (0x09, 0x19):
            # stack pointer adjust: the prologue opens the frame, the epilogue closes it
            if op in (0x09, 0x19) and rs == 29:
                if s16(imm) < 0 and not frame:
                    frame = -s16(imm)
                    lines.append(f"    char fr[{frame}]; sp = (int)fr;")
                return
            raise Skip("sp write")
        def dst(r, expr, c=None):
            if r == 0:
                return
            lines.append(f"    {R[r]} = {expr};")
            setc(r, c)
        if op == 0:
            A, B = R[rs] if rs else "0", R[rt] if rt else "0"
            cs, ct = const.get(rs), const.get(rt)
            if fn == 0x00: dst(rd, f"(int)((unsigned){B} << {sa})", (ct << sa) if ct is not None else None)
            elif fn == 0x02: dst(rd, f"(int)((unsigned){B} >> {sa})")
            elif fn == 0x03: dst(rd, f"{B} >> {sa}")
            elif fn in (0x21, 0x2D):
                c = (cs + ct) if cs is not None and ct is not None else None
                dst(rd, f"{A} + {B}" if rs and rt else (A if rs else B), c)
            elif fn in (0x23,): dst(rd, f"{A} - {B}")
            elif fn == 0x24: dst(rd, f"{A} & {B}")
            elif fn == 0x25:
                c = (cs | ct) if cs is not None and ct is not None else None
                dst(rd, f"{A} | {B}", c)
            elif fn == 0x26: dst(rd, f"{A} ^ {B}")
            elif fn == 0x27: dst(rd, f"~({A} | {B})")
            elif fn == 0x2A: dst(rd, f"{A} < {B}")
            elif fn == 0x2B: dst(rd, f"(unsigned){A} < (unsigned){B}")
            elif fn == 0x0A: lines.append(f"    if (!{B}) {R[rd]} = {A};"); setc(rd, None)
            elif fn == 0x0B: lines.append(f"    if ({B}) {R[rd]} = {A};"); setc(rd, None)
            else: raise Skip(f"special {fn:#x}")
            return
        base = R[rs] if rs else "0"
        off = s16(imm)
        if op in (0x09, 0x19):
            c = const.get(rs)
            dst(rt, f"{base} + {off}" if rs else str(off), (c + off) if c is not None else None)
        elif op == 0x0C: dst(rt, f"{base} & {imm}")
        elif op == 0x0D:
            c = const.get(rs)
            dst(rt, f"{base} | {imm}", (c | imm) if c is not None else None)
        elif op == 0x0E: dst(rt, f"{base} ^ {imm}")
        elif op == 0x0F: dst(rt, f"0x{imm << 16:08X}", imm << 16)
        elif op == 0x0A: dst(rt, f"{base} < {off}")
        elif op == 0x0B: dst(rt, f"(unsigned){base} < (unsigned){off}")
        elif op in (0x20, 0x21, 0x23, 0x24, 0x25, 0x27, 0x37):
            if op == 0x37 and rs != 29:
                raise Skip("ld")
            if rs == 29 and off >= frame:
                raise Skip("stack argument")
            ty = {0x20: "signed char", 0x21: "short", 0x23: "int", 0x24: "unsigned char", 0x25: "unsigned short", 0x27: "int", 0x37: "int"}[op]
            dst(rt, f"*({ty} *)({base} + {off})")
        elif op in (0x28, 0x29, 0x2B, 0x3F):
            if op == 0x3F and rs != 29 and rt != 0:
                raise Skip("sd")
            ty = {0x28: "char", 0x29: "short", 0x2B: "int", 0x3F: "int"}[op]
            if op == 0x3F and rt == 0 and rs != 29:
                lines.append(f"    *(int *)({base} + {off}) = 0; *(int *)({base} + {off + 4}) = 0;")
            else:
                lines.append(f"    *({ty} *)({base} + {off}) = {rd_(rt)};")
        elif op == 0x31:  # lwc1
            lines.append(f"    f{rt} = *(int *)({base} + {off});"); fdirty.add(rt); fwritten.add(rt)
        elif op == 0x39:  # swc1
            if rt not in fwritten:
                raise Skip("float arguments")
            lines.append(f"    *(int *)({base} + {off}) = f{rt};"); fdirty.discard(rt)
        elif op == 0x11 and rs == 0x04:  # mtc1
            lines.append(f"    f{rd} = {rd_(rt)};"); fdirty.add(rd); fwritten.add(rd)
        elif op == 0x11 and rs == 0x00:  # mfc1
            if rd not in fwritten:
                raise Skip("float arguments")
            dst(rt, f"f{rd}")
        else:
            raise Skip(f"op {op:#x}")

    for _ in range(400):
        i = w(pc)
        op = i >> 26
        if op in (0x02, 0x03):  # j / jal: delay slot first
            target = ((pc + 4) & 0xF0000000) | ((i & 0x03FFFFFF) << 2)
            emit(w(pc + 4), pc + 4)
            if any(f in fdirty for f in range(12, 20)):
                raise Skip("float arguments")
            calls.add(target)
            call = f"cf_{target:08X}(" + ", ".join(rd_(R.index(r)) for r in ARGS) + ")"
            if op == 0x02:
                if fdirty:
                    raise Skip("float result")
                lines.append(f"    return {call};")
                return lines, calls, codeptrs
            lines.append(f"    v0 = {call};")
            for r in (2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 1):
                const.pop(r, None)
            pc += 8
            continue
        if i == 0x03E00008:  # jr ra
            emit(w(pc + 4), pc + 4)
            if fdirty:
                raise Skip("float result")
            lines.append("    return v0;")
            return lines, calls, codeptrs
        if op in (0x01, 0x04, 0x05, 0x06, 0x07, 0x14, 0x15, 0x16, 0x17) or (op == 0 and (i & 63) in (0x08, 0x09)) or (op == 0x11 and ((i >> 21) & 31) == 8):
            raise Skip("branch")
        emit(i, pc)
        pc += 4
    raise Skip("too long")


out, skipped = [], {}
decls = set()
for addr_s, name in stubs:
    a = int(addr_s, 16)
    try:
        lines, calls, codeptrs = translate(a, name)
    except Skip as e:
        skipped[str(e)] = skipped.get(str(e), 0) + 1
        continue
    for c in calls:
        decls.add(f'int cf_{c:08X}(int, int, int, int, int, int, int, int) __asm__("_func_{c:08X}");')
    for c in codeptrs:
        decls.add(f'extern char cp_{c:08X}[] __asm__("_func_{c:08X}");')
    used = set(re.findall(r"\b(f\d+)\b", "\n".join(lines)))
    regs = [r for r in R[1:] if r not in ARGS]
    body = [f"int gs_{addr_s}(int a0, int a1, int a2, int a3, int t0, int t1, int t2, int t3) __asm__(\"_{name}\");",
            f"int gs_{addr_s}(int a0, int a1, int a2, int a3, int t0, int t1, int t2, int t3)",
            "{",
            "    int " + ", ".join(f"{r} = 0" for r in regs) + ";"]
    if used:
        body.append("    int " + ", ".join(f"{f} = 0" for f in sorted(used)) + ";")
    body += lines
    body.append("}")
    out.append(f"/* {name} (0x{addr_s}) */\n" + "\n".join(body))
hdr = ("/* Generated by tools/gen_straight.py: stubbed PS2 functions with straight-line code, translated\n"
       " * register by register from the executable. Do not edit; fix the generator or write a native. */\n"
       "#pragma clang diagnostic ignored \"-Wunused-variable\"\n"
       "#pragma clang diagnostic ignored \"-Wunused-but-set-variable\"\n")
OUT.write_text(hdr + "\n".join(sorted(decls)) + "\n\n" + "\n\n".join(out) + "\n", newline="\n")
print(f"{len(out)} straight-line natives of {len(stubs)} stubs; skipped: " + ", ".join(f"{k} {v}" for k, v in sorted(skipped.items(), key=lambda x: -x[1])))
