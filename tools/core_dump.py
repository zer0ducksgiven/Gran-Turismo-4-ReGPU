#!/usr/bin/env python3
"""Unpack CORE.GT4 from the disc image to build/core/ram.bin (a flat EE RAM image) (for offline tools such as
tools/syscalls.py). Usage: py -3 tools/core_dump.py <disc.iso>"""
import struct, sys, zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def find(iso, name):
    pvd = iso[16 * 2048:17 * 2048]
    root = pvd[156:156 + 34]
    lba, size = struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0]
    d = iso[lba * 2048:lba * 2048 + size]
    i = 0
    while i < len(d):
        n = d[i]
        if n == 0:
            i = (i // 2048 + 1) * 2048
            continue
        fname = d[i + 33:i + 33 + d[i + 32]].decode("ascii", "replace").split(";")[0]
        if fname == name:
            l, s = struct.unpack_from("<I", d, i + 2)[0], struct.unpack_from("<I", d, i + 10)[0]
            return iso[l * 2048:l * 2048 + s]
        i += n
    sys.exit(f"{name} not found")


with open(sys.argv[1], "rb") as f:
    import mmap
    iso = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    core = bytes(find(iso, "CORE.GT4"))
size = struct.unpack_from("<I", core, 2)[0]
elf = zlib.decompress(core[6:], -15)
pos = 0
for _ in range(2):
    pos += 2 + struct.unpack_from("<H", elf, pos)[0]
count, entry = struct.unpack_from("<iI", elf, pos); pos += 8
image = bytearray(0x02000000)  # EE RAM, flat: address == offset
for _ in range(count):
    addr, n = struct.unpack_from("<Ii", elf, pos); pos += 8
    image[addr:addr + n] = elf[pos:pos + n]; pos += n
out = ROOT / "build" / "core" / "ram.bin"
out.parent.mkdir(parents=True, exist_ok=True)
out.write_bytes(image)
print(f"{out}: {count} sections, entry 0x{entry:08X}")
