#!/usr/bin/env python3
r"""Decrypt + unpack the CORE.GT4 of the GT4 Online Public Beta (SCUS-97436) / Spec II into a flat 32 MB EE RAM
image, like tools/core_dump.py does for retail.

Format (derived by disassembling the beta bootstrap SCUS_974.36, ImageLoader at 0x1004748..0x1004E40):
  file      = u64 nonce | ciphertext (size-12 bytes) | u32 crc
  crc       = MSB-first CRC-32C-style (poly 1EDC6F41, table at 0x10720C8, init FFFFFFFF, final NOT) of file[0:size-4], stored LE
  cipher    = Salsa20/20, 128-bit key "PolyphonyDigital" (the bootstrap stores it XOR 0x55 at 0x10724C8),
              tau constants stored XOR 0xABADCAFE at 0x1072D68, 64-bit nonce = file[0:8], block counter from 0
  plaintext = the retail CORE layout: u16 flags | u32 inflated size | raw deflate stream
              inflated: 2 x (u16 len, bytes) hash blocks | i32 count | u32 entry | count x (u32 addr, i32 len, bytes)
A retail (unencrypted) CORE is accepted too (auto when the crc check fails). A plain EE ELF (Spec II ships its game as a
6.5 MB SCUS_974.36 ELF and has no CORE.GT4) is accepted too: PT_LOAD segments are placed at their addresses.

Usage: py -3 tools/core_beta_unpack.py CORE.GT4 OUTDIR [--bootstrap SCUS_974.36]
Writes OUTDIR/ram.bin, OUTDIR/sections.json, OUTDIR/hash0.bin, OUTDIR/hash1.bin, OUTDIR/core_plain.bin
(the decrypted-but-still-deflated file, i.e. what the retail format would be)."""
import json, struct, sys, zlib
from pathlib import Path

DEFAULT_KEY = b"PolyphonyDigital"
MASK = 0xABADCAFE
TAU = struct.pack("<4I", 0xCADDB29B, 0x9A8DAE90, 0xD2CFE7C8, 0xC08DAF8A)  # xor MASK -> "expand 16-byte k"


def rotl(x, n):
    return ((x << n) | (x >> (32 - n))) & 0xFFFFFFFF


def salsa_block(st):
    x = list(st)

    def qr(a, b, c, d):
        x[b] ^= rotl((x[a] + x[d]) & 0xFFFFFFFF, 7)
        x[c] ^= rotl((x[b] + x[a]) & 0xFFFFFFFF, 9)
        x[d] ^= rotl((x[c] + x[b]) & 0xFFFFFFFF, 13)
        x[a] ^= rotl((x[d] + x[c]) & 0xFFFFFFFF, 18)
    for _ in range(10):
        qr(0, 4, 8, 12); qr(5, 9, 13, 1); qr(10, 14, 2, 6); qr(15, 3, 7, 11)
        qr(0, 1, 2, 3); qr(5, 6, 7, 4); qr(10, 11, 8, 9); qr(15, 12, 13, 14)
    return struct.pack("<16I", *[(x[i] + st[i]) & 0xFFFFFFFF for i in range(16)])


def salsa_xor(key, nonce, data):
    c = [t ^ MASK for t in struct.unpack("<4I", TAU)]
    k = struct.unpack("<4I", key)
    out = bytearray(len(data))
    ctr = 0
    for off in range(0, len(data), 64):
        st = [c[0], k[0], k[1], k[2], k[3], c[1], nonce & 0xFFFFFFFF, nonce >> 32,
              ctr & 0xFFFFFFFF, ctr >> 32, c[2], k[0], k[1], k[2], k[3], c[3]]
        ks = salsa_block(st)
        chunk = data[off:off + 64]
        out[off:off + len(chunk)] = bytes(a ^ b for a, b in zip(chunk, ks))
        ctr += 1
    return bytes(out)


def crc_msb(data):
    tab = []
    for i in range(256):
        r = i << 24
        for _ in range(8):
            r = ((r << 1) ^ 0x1EDC6F41) & 0xFFFFFFFF if r & 0x80000000 else (r << 1) & 0xFFFFFFFF
        tab.append(r)
    crc = 0xFFFFFFFF
    for b in data:
        crc = ((crc << 8) & 0xFFFFFFFF) ^ tab[(crc >> 24) ^ b]
    return ~crc & 0xFFFFFFFF


def key_from_bootstrap(path):
    d = Path(path).read_bytes()
    # key table is at vaddr 0x10724C8; segment 1 maps file offset 0x1000 -> 0x1000000
    off = 0x10724C8 - 0x1000000 + 0x1000
    return bytes(b ^ 0x55 for b in d[off:off + 16])


def decrypt(core, key):
    """Return the plaintext (flags|size|deflate) or None if the crc does not match."""
    n = len(core)
    stored = struct.unpack_from("<I", core, n - 4)[0]
    if crc_msb(core[:n - 4]) != stored:
        return None
    nonce = struct.unpack_from("<Q", core, 0)[0]
    return salsa_xor(key, nonce, core[8:n - 4])


def unpack(plain, out_dir):
    flags, size = struct.unpack_from("<HI", plain, 0)
    elf = zlib.decompress(plain[6:], -15)
    if len(elf) != size:
        raise SystemExit(f"inflate gave {len(elf)} bytes, header says {size}")
    pos = 0
    hashes = []
    for _ in range(2):
        n = struct.unpack_from("<H", elf, pos)[0]
        hashes.append(elf[pos + 2:pos + 2 + n]); pos += 2 + n
    count, entry = struct.unpack_from("<iI", elf, pos); pos += 8
    image = bytearray(0x02000000)
    secs = []
    for i in range(count):
        addr, n = struct.unpack_from("<Ii", elf, pos); pos += 8
        assert 0x100000 <= addr and addr + n <= 0x02000000, (hex(addr), n)
        image[addr:addr + n] = elf[pos:pos + n]; pos += n
        secs.append({"index": i, "address": addr, "size": n, "end": addr + n})
    assert pos == len(elf), (pos, len(elf))
    out = Path(out_dir); out.mkdir(parents=True, exist_ok=True)
    (out / "ram.bin").write_bytes(image)
    (out / "hash0.bin").write_bytes(hashes[0]); (out / "hash1.bin").write_bytes(hashes[1])
    (out / "core_plain.bin").write_bytes(plain)
    info = {"boot_flags": flags, "inflated_size": size, "entry": entry, "sections": secs,
            "hash0_len": len(hashes[0]), "hash1_len": len(hashes[1])}
    (out / "sections.json").write_text(json.dumps(info, indent=1))
    print(f"{out / 'ram.bin'}: flags 0x{flags:04X}, inflated {size}, {count} sections, entry 0x{entry:08X}, "
          f"hash blocks {len(hashes[0])}+{len(hashes[1])} bytes")
    for s in secs:
        print(f"  [{s['index']:2d}] 0x{s['address']:08X} +{s['size']:<9d} -> 0x{s['end']:08X}")


def load_elf(d, out_dir):
    entry, phoff = struct.unpack_from("<I", d, 24)[0], struct.unpack_from("<I", d, 28)[0]
    phent, phnum = struct.unpack_from("<HH", d, 42)
    image = bytearray(0x02000000)
    secs = []
    for i in range(phnum):
        t, off, va, pa, fsz, msz, fl, al = struct.unpack_from("<8I", d, phoff + i * phent)
        if t != 1:
            continue
        assert 0x100000 <= va and va + msz <= 0x02000000, (hex(va), msz)
        image[va:va + fsz] = d[off:off + fsz]
        secs.append({"index": len(secs), "address": va, "size": fsz, "memsz": msz, "end": va + fsz, "flags": fl})
    out = Path(out_dir); out.mkdir(parents=True, exist_ok=True)
    (out / "ram.bin").write_bytes(image)
    (out / "sections.json").write_text(json.dumps({"elf": True, "entry": entry, "sections": secs}, indent=1))
    print(f"{out / 'ram.bin'}: plain ELF, {len(secs)} PT_LOAD, entry 0x{entry:08X}")
    for s in secs:
        print(f"  [{s['index']:2d}] 0x{s['address']:08X} +{s['size']:<9d} (memsz {s['memsz']}) -> 0x{s['end']:08X}")


def main():
    a = sys.argv[1:]
    if len(a) < 2:
        sys.exit(__doc__)
    core = Path(a[0]).read_bytes()
    if core[:4] == b"ELF":
        return load_elf(core, a[1])
    key = DEFAULT_KEY
    if "--bootstrap" in a:
        key = key_from_bootstrap(a[a.index("--bootstrap") + 1])
        print("key from bootstrap:", key)
    plain = decrypt(core, key)
    if plain is None:
        print("crc mismatch: treating as an unencrypted (retail-format) CORE")
        plain = core
    else:
        print(f"crc ok, decrypted {len(plain)} bytes")
        plain = plain
    unpack(plain, a[1])


if __name__ == "__main__":
    main()
