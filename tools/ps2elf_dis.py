#!/usr/bin/env python3
r"""Disassemble / cross-reference a PS2 EE ELF (loaded at its program-header addresses) with rabbitizer.
Usage (run with "py -3", from D:/GT4):
  py -3 tools/ps2elf_dis.py ELF dis ADDR [END|+BYTES]     disassemble (default: to first `jr ra` + delay slot)
  py -3 tools/ps2elf_dis.py ELF xref ADDR                 find lui/addiu|ori|lw|... constant references to ADDR
  py -3 tools/ps2elf_dis.py ELF funcs                     list function starts (targets of jal + addiu sp,sp,-N prologues)
  py -3 tools/ps2elf_dis.py ELF str ADDR                  print the C string at ADDR
"""
import struct, sys
import rabbitizer


class Elf:
    def __init__(self, path):
        d = open(path, "rb").read()
        self.entry = struct.unpack_from("<I", d, 24)[0]
        phoff, = struct.unpack_from("<I", d, 28)
        phent, phnum = struct.unpack_from("<HH", d, 42)
        self.segs = []
        for i in range(phnum):
            t, off, va, pa, fsz, msz, fl, al = struct.unpack_from("<8I", d, phoff + i * phent)
            if t == 1:
                buf = bytearray(msz)
                buf[:fsz] = d[off:off + fsz]
                self.segs.append((va, bytes(buf)))

    def read(self, addr, n):
        for va, b in self.segs:
            if va <= addr < va + len(b):
                return b[addr - va:addr - va + n]
        raise KeyError(hex(addr))

    def word(self, addr):
        return struct.unpack("<I", self.read(addr, 4))[0]

    def cstr(self, addr):
        out = bytearray()
        while True:
            c = self.read(addr, 1)[0]
            if c == 0 or len(out) > 400:
                return bytes(out)
            out.append(c); addr += 1

    def text_range(self):
        va, b = self.segs[0]
        return va, va + len(b)


def ins_at(elf, a):
    return rabbitizer.Instruction(elf.word(a), vram=a, category=rabbitizer.InstrCategory.R5900)


def dis(elf, start, end=None):
    if end is None:
        end = start
        while True:
            w = elf.word(end); end += 4
            if w == 0x03E00008:
                end += 4; break
    for a in range(start, end, 4):
        i = ins_at(elf, a)
        print(f"{a:08X}: {elf.word(a):08X}  {i.disassemble()}")


def xref(elf, target):
    """Track lui rX,hi then addiu/ori/load/store with lo, within a linear scan (register-local)."""
    lo, hi = elf.text_range()
    hits = []
    luis = {}
    for a in range(lo, hi, 4):
        w = elf.word(a)
        op = w >> 26
        rt = (w >> 16) & 31; rs = (w >> 21) & 31
        imm = w & 0xFFFF
        if op == 0x0F:  # lui
            luis[rt] = (imm << 16, a)
        elif rs in luis:
            base = luis[rs][0]
            simm = imm - 0x10000 if imm & 0x8000 else imm
            val = None
            if op in (0x09, 0x20, 0x21, 0x23, 0x24, 0x25, 0x28, 0x29, 0x2B, 0x37, 0x3F, 0x1E, 0x1F, 0x31, 0x39):
                val = (base + simm) & 0xFFFFFFFF
            elif op == 0x0D:
                val = base | imm
            if val == target:
                hits.append(a)
        if op not in (0x0F,) and False:
            pass
    return hits


def main():
    elf = Elf(sys.argv[1]); cmd = sys.argv[2]
    if cmd == "dis":
        s = int(sys.argv[3], 16)
        e = None
        if len(sys.argv) > 4:
            a = sys.argv[4]
            e = s + int(a[1:], 16) if a.startswith("+") else int(a, 16)
        dis(elf, s, e)
    elif cmd == "xref":
        for h in xref(elf, int(sys.argv[3], 16)):
            print(f"{h:08X}")
    elif cmd == "str":
        print(elf.cstr(int(sys.argv[3], 16)))
    elif cmd == "funcs":
        lo, hi = elf.text_range()
        fs = set()
        for a in range(lo, hi, 4):
            w = elf.word(a)
            if w >> 26 == 3:
                fs.add((w & 0x3FFFFFF) << 2)
            if (w >> 16) == 0x27BD and (w & 0x8000):
                fs.add(a)
        for f in sorted(fs):
            print(f"{f:08X}")


if __name__ == "__main__":
    main()
