"""A detailed car model for the tests, made here: a .glb as people's packs have them. Its body is in pieces that are elsewhere in the
picture than on the car, in two materials, and most of its triangles are in what nobody sees (docs/MODS.md, "A car of your own")."""
import json
import math
import struct
import zlib
from array import array

ACROSS, ALONG, CELLS = 64, 64, 2  # the body's pieces round and along it, and the cells of each a side: 32,768 triangles
PARTS = 14000  # what is inside: 168,000
PAINT, WRONG, DARK = (230, 0, 200), (0, 230, 0), (10, 10, 10)  # the livery; what is between its pieces in the picture, and never on the car; the inside


def png(colour, side):
    """A picture: colour(x, y)."""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    tile = [b"\0" + b"".join(bytes(colour(x, y)) for x in range(16)) * (side // 16) for y in range(16)]  # (it repeats every 16)
    rows = b"".join(tile) * (side // 16)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", side, side, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")


def _skin(round_, along):
    """A place on the body: 1.8 m wide, 1.1 high from 0.2 up, 4.4 long, with ribs of 4 mm."""
    def power(v, e):
        return math.copysign(abs(v) ** e, v)
    a, b = round_ * 2 * math.pi, (along - 0.5) * math.pi * 0.9999
    out = 1 + 0.004 * math.sin(round_ * 2 * math.pi * 30) * math.sin(along * math.pi * 40)
    flat = power(math.cos(b), 0.5) * out
    return 0.9 * flat * power(math.cos(a), 0.6), 0.75 + 0.55 * flat * power(math.sin(a), 0.6), 2.2 * power(math.sin(b), 0.7) * out


def _body(first, last):
    """The pieces first to last along the car, as (positions, picture places, corners)."""
    at, uv, corners = array("f"), array("f"), array("I")
    across, along = ACROSS * CELLS, ALONG * CELLS
    for v in range(first, last):
        for u in range(ACROSS):
            piece = (u + v * ACROSS) * 1777 % (ACROSS * ALONG)  # (its place in the picture)
            base = len(at) // 3
            for j in range(CELLS + 1):
                for i in range(CELLS + 1):
                    at.extend(_skin((u * CELLS + i) % across / across, (v * CELLS + j) / along))
                    uv.extend(((piece % ACROSS + 0.3 + 0.4 * i / CELLS) / ACROSS, (piece // ACROSS + 0.3 + 0.4 * j / CELLS) / ALONG))
            for j in range(CELLS):
                for i in range(CELLS):
                    a = base + j * (CELLS + 1) + i
                    corners.extend((a, a + 1, a + CELLS + 2, a, a + CELLS + 2, a + CELLS + 1))
    return at, uv, corners


def _inside():
    """Small boxes all through the body."""
    at, uv, corners = array("f"), array("f"), array("I")
    for n in range(PARTS):
        x, y, z = (((n * k) % 9973 / 9973 - 0.5) * size for k, size in ((3571, 1.0), (6007, 0.6), (8111, 2.8)))
        for side in range(6):
            base, k, out = len(at) // 3, side // 2, 1 if side & 1 else -1
            for c in range(4):
                d = [0, 0, 0]
                d[k], d[(k + 1) % 3], d[(k + 2) % 3] = out, 1 if c & 1 else -1, out if c & 2 else -out
                at.extend((x + d[0] * 0.012, y + 0.75 + d[1] * 0.012, z + d[2] * 0.012))
                uv.extend((c & 1, c >> 1))
            corners.extend((base, base + 1, base + 2, base + 1, base + 3, base + 2))
    return at, uv, corners


def livery(x, y):
    """16 pixels a piece: the paint a little past its edge, for the smaller pictures of a car further off."""
    return PAINT if 3 <= x % 16 < 13 and 3 <= y % 16 < 13 else WRONG


def glb():
    data, views, accessors = bytearray(), [], []

    def view(b):
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(b)})
        data.extend(b + bytes(-len(b) % 4))
        return len(views) - 1

    def numbers(a, kind, parts):
        accessors.append({"bufferView": view(a.tobytes()), "componentType": 5126 if a.typecode == "f" else 5125, "count": len(a) // parts, "type": kind})
        if kind == "VEC3":
            accessors[-1].update(min=[min(a[i::3]) for i in range(3)], max=[max(a[i::3]) for i in range(3)])
        return len(accessors) - 1

    meshes = []
    for material, (at, uv, corners) in enumerate((_body(0, ALONG // 2), _body(ALONG // 2, ALONG), _inside())):
        meshes.append({"primitives": [{"attributes": {"POSITION": numbers(at, "VEC3", 3), "TEXCOORD_0": numbers(uv, "VEC2", 2)}, "indices": numbers(corners, "SCALAR", 1),
                                       "material": material}]})
    images = [{"bufferView": view(picture), "mimeType": "image/png"} for picture in (png(livery, 16 * ACROSS), png(lambda x, y: DARK, 16))]
    materials = [{"name": name, "pbrMetallicRoughness": {"baseColorTexture": {"index": picture}}} for name, picture in (("front", 0), ("rear", 0), ("mechanics", 1))]
    head = json.dumps({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0, 1, 2]}], "nodes": [{"mesh": i} for i in range(3)], "meshes": meshes, "materials": materials,
                       "textures": [{"source": 0}, {"source": 1}], "images": images, "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(data)}]}).encode()
    head += b" " * (-len(head) % 4)
    return struct.pack("<4sII", b"glTF", 2, 28 + len(head) + len(data)) + struct.pack("<I4s", len(head), b"JSON") + head + struct.pack("<I4s", len(data), b"BIN\0") + bytes(data)
