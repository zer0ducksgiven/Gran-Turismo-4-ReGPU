#!/usr/bin/env python3
"""List the EE kernel-call stubs (config/asm_functions.txt) with their syscall numbers, read from
build/core/ram.bin (tools/core_dump.py). Each stub is `addiu v1, zero, N; syscall; jr ra; nop`."""
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ram = (ROOT / "build" / "core" / "ram.bin").read_bytes()
for line in (ROOT / "third_party" / "gt4-decomp" / "config" / "asm_functions.txt").read_text().splitlines():
    if "kernel-call" not in line or line.startswith("#"):
        continue
    a = int(line.split()[0], 16)
    w = struct.unpack_from("<4I", ram, a)
    num = None
    for x in w:
        if x >> 16 == 0x2403:
            num = struct.unpack("<h", struct.pack("<H", x & 0xFFFF))[0]
    print(f"{a:08X} {num if num is not None else '?':>5} " + " ".join(f"{x:08X}" for x in w))
