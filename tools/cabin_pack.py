"""The cockpit view's interiors in one file: every model, picture and .ini of a cabins folder, about a sixth of its size.

  py -3 tools/cabin_pack.py CABINS_FOLDER OUT.pak [--quality 80] [--without mirrors] [--jobs N]

The game reads it where it lies (src/host/cabin_pack.cpp has the format): beside gt4pc.exe, as cabins.pak; files in the cabins
folder go before it. What models share is kept once; points are kept to 1/65536 m, directions to 1/1024, places in a picture to
1/16384; photographs (JPEG) are made again at --quality. A file read back is a whole .glb or .ini."""
import argparse
import collections
import hashlib
import io
import json
import lzma
import os
import struct
import sys
from multiprocessing import Pool

import numpy as np
from PIL import Image

RAW, LZMA = 0, 1                    # how a block is packed
PLAIN, WORDS, INDICES = 0, 1, 2     # and what was done to its bytes before (cabin_pack.cpp undoes it)
FILTER = [{"id": lzma.FILTER_LZMA1, "preset": 9 | lzma.PRESET_EXTREME, "dict_size": 1 << 22, "lc": 3, "lp": 0, "pb": 0}]
STEP = {"POSITION": 65536.0, "NORMAL": 1024.0, "TEXCOORD_0": 16384.0}
SOLID = 1 << 21                     # a block's size, about


def planes(words):
    """32-bit words, their bytes sorted: all the first ones, all the second ones .."""
    return words.astype("<u4").view(np.uint8).reshape(-1, 4).T.tobytes()


def packed(job):
    data, kind, width = job
    if kind == WORDS:  # figures by column, each as what it adds to the one before
        w = np.frombuffer(data, "<u4").reshape(-1, width).T
        data = planes(np.diff(w, axis=1, prepend=np.zeros((width, 1), np.uint32)).ravel())
    elif kind == INDICES:
        w = np.frombuffer(data, "<u4").astype(np.int64)
        d = np.diff(w, prepend=0)
        data = planes(((d << 1) ^ (d >> 63)).astype(np.uint32))
    return lzma.compress(data, lzma.FORMAT_RAW, filters=FILTER)


def photograph(was, quality):
    """a JPEG again, smaller, where no eye tells (43 dB); small bright ones, badges and lamps, want their colours whole"""
    image = Image.open(io.BytesIO(was)).convert("RGB")
    a = np.asarray(image, np.float32)
    for q, colours in ((quality, 2), (quality, 0), (90, 0)):
        o = io.BytesIO()
        image.save(o, "JPEG", quality=q, subsampling=colours, optimize=True)
        if len(o.getvalue()) < len(was) and ((np.asarray(Image.open(o).convert("RGB"), np.float32) - a) ** 2).mean() < 255 ** 2 / 10 ** 4.3:
            return o.getvalue()
    return was


def read(job):
    """a .glb as pieces: (kind, width, bytes); the pieces after one another are the file again"""
    path, quality = job
    b = open(path, "rb").read()
    if not path.endswith(".glb"):
        return [("text", 0, b)]
    size = struct.unpack("<I", b[12:16])[0]
    j, bin_ = json.loads(b[20:20 + size]), 20 + size + 8
    what = {}
    for m in j.get("meshes", []):
        for p in m["primitives"]:
            for name, k in list(p["attributes"].items()) + ([("INDICES", p["indices"])] if "indices" in p else []):
                a = j["accessors"][k]
                whole = not a.get("byteOffset", 0) and a["componentType"] == (5125 if name == "INDICES" else 5126) and "byteStride" not in j["bufferViews"][a["bufferView"]]
                what[a["bufferView"]] = (name if whole else None, {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[a["type"]])
    images = {i["bufferView"]: i for i in j.get("images", []) if "bufferView" in i}
    parts, at = [], 0
    for k, v in enumerate(j["bufferViews"]):
        d = b[bin_ + v.get("byteOffset", 0):][: v["byteLength"]]
        name, width = what.get(k, (None, 0))
        kind = "text"
        if k in images:
            kind = "picture"
            if images[k].get("mimeType") == "image/jpeg" and quality:
                d = photograph(d, quality)
        elif name in STEP:
            kind = "words"
            d = (np.round(np.frombuffer(d, "<f4").astype(np.float64) * STEP[name]) / STEP[name] + 0.0).astype("<f4").tobytes()
        elif name == "INDICES":
            kind = "indices"
        parts.append((kind, width, d))
        v["byteOffset"], v["byteLength"] = at, len(d)
        at += len(d)
        if at % 4:
            parts.append(("text", 0, bytes(-at % 4)))
            at += -at % 4
    j["buffers"] = [{"byteLength": at}]
    head = json.dumps(j, separators=(",", ":")).encode()
    head += b" " * (-len(head) % 4)
    return [("text", 0, struct.pack("<4sIIII", b"glTF", 2, 28 + len(head) + at, len(head), 0x4E4F534A) + head + struct.pack("<II", at, 0x004E4942))] + parts


def main():
    a = argparse.ArgumentParser()
    a.add_argument("folder"), a.add_argument("out")
    a.add_argument("--quality", type=int, default=80), a.add_argument("--jobs", type=int, default=8)
    a.add_argument("--without", action="append", default=[]), a.add_argument("--only", help="files whose name has this, for a try")
    o = a.parse_args()
    names = []
    for root, dirs, files in os.walk(o.folder):
        dirs[:] = sorted(d for d in dirs if d not in o.without)
        names += [os.path.relpath(os.path.join(root, f), o.folder).replace("\\", "/") for f in sorted(files) if f.endswith((".glb", ".ini", ".txt"))]
    names = sorted(n for n in names if not o.only or any(q in n for q in o.only.split(",")))
    with Pool(o.jobs) as pool:
        users, data, order = collections.defaultdict(set), {}, {}
        for n, parts in zip(names, pool.imap(read, [(os.path.join(o.folder, n), o.quality) for n in names], chunksize=4)):
            order[n] = []
            for kind, width, d in parts:
                h = hashlib.sha256(d).digest() + bytes([width]) + kind.encode()
                data.setdefault(h, (kind, width, d))
                users[h].add(n)
                order[n].append(h)
        # blocks: what the same files use goes together
        groups, jobs, where = {}, [], {}
        for n in names:
            for h in order[n]:
                if h in where:
                    continue
                kind, width, d = data[h]
                key = (h,) if kind == "picture" else (kind, width) if not n.endswith(".glb") else (kind, width, frozenset(users[h]) if len(users[h]) < 5 else "many")
                g = groups.get(key)
                if g is None or len(jobs[g][0]) > SOLID:
                    g = groups[key] = len(jobs)
                    jobs.append((bytearray(), {"words": WORDS, "indices": INDICES}.get(kind, PLAIN), width, kind))
                where[h] = g, len(jobs[g][0]), len(d)
                jobs[g][0].extend(d)
        small = pool.map(packed, [(bytes(d), k, w) for d, k, w, _ in jobs], chunksize=4)
    blocks, body, total = [], [], collections.Counter()
    at = 0
    for (d, k, w, kind), s in zip(jobs, small):
        way = LZMA
        if len(s) >= len(d) * 0.98:
            way, s, k = RAW, bytes(d), PLAIN
        blocks.append(struct.pack("<QIIBBBB", at, len(s), len(d), way, k, w, 0))
        body.append(s)
        at += len(s)
        total[kind] += len(s)
    index = struct.pack("<II", len(blocks), len(names)) + b"".join(blocks)
    for n in names:
        runs = []
        for h in order[n]:
            g, off, size = where[h]
            if runs and runs[-1][0] == g and runs[-1][1] + runs[-1][2] == off:
                runs[-1][2] += size
            elif size:
                runs.append([g, off, size])
        e = n.encode()
        index += struct.pack("<HI", len(e), len(runs)) + e + b"".join(struct.pack("<III", *r) for r in runs)
    head = lzma.compress(index, lzma.FORMAT_RAW, filters=FILTER)
    with open(o.out + ".part", "wb") as f:
        f.write(struct.pack("<8sIIII", b"GT4CABIN", 1, len(head), len(index), 0))
        f.write(head)
        for s in body:
            f.write(s)
    os.replace(o.out + ".part", o.out)
    print(f"{len(names)} files, {len(blocks)} blocks, {os.path.getsize(o.out) / 1e6:.1f} MB:", ", ".join(f"{k} {v / 1e6:.1f}" for k, v in total.most_common()), f"index {len(head) / 1e6:.2f}")


if __name__ == "__main__":
    sys.exit(main())
