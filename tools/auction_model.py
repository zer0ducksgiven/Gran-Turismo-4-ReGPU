"""The Auction's place on the World Map: a gavel on its block, a small lit model in the manner of the map's own (they are
80 to 300 triangles, about 2 units wide, standing on y = 0, over a soft shadow). Drawn here from turned profiles, with the
light that corners lose worked out per vertex, and written to src/hal/auction_model.h; mods::MakeIcon (mod_car4.cpp) makes
the game's model file of it.

Run after changing it:  py -3 tools/auction_model.py [preview.png]   (needs numpy; Pillow for the preview)
"""
import math
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parent.parent
# the texture: a column a colour, darker to lighter downwards
COLOURS = [(142, 80, 50), (208, 166, 88), (100, 56, 38), (168, 104, 68)]  # wood, brass, the block, the head's faces
WOOD, BRASS, BLOCK, FACE = range(4)
SIDE = 64


def turned(profile, sides, colours):
    """a shape turned about y: profile is runs of (radius, y) points, smooth inside a run and creased between runs"""
    tris = []
    for run, colour in zip(profile, colours):
        run = [np.array(p, float) for p in run]
        ns = []
        for i in range(len(run)):
            n = np.zeros(2)
            for a, b in ((i - 1, i), (i, i + 1)):
                if a >= 0 and b < len(run):
                    d = run[b] - run[a]
                    n += np.array([d[1], -d[0]]) / np.linalg.norm(d)
            ns.append(n / np.linalg.norm(n))

        def at(i, k):
            a = 2 * math.pi * (k % sides) / sides
            c, s = math.cos(a), math.sin(a)
            return (run[i][0] * c, run[i][1], run[i][0] * s), (ns[i][0] * c, ns[i][1], ns[i][0] * s), colour
        for i in range(len(run) - 1):
            for k in range(sides):
                q = [at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1)]
                if run[i + 1][0] > 1e-6:
                    tris.append((q[0], q[1], q[2]))
                if run[i][0] > 1e-6:
                    tris.append((q[0], q[2], q[3]))
    return tris


def moved(tris, m, t):
    return [tuple((tuple(m @ np.array(p) + t), tuple(m @ np.array(n)), c) for p, n, c in tri) for tri in tris]


def about_z(deg):
    a = math.radians(deg)
    return np.array([[math.cos(a), -math.sin(a), 0], [math.sin(a), math.cos(a), 0], [0, 0, 1]])


def build():
    # the block: a low round step (profiles go upwards, so outsides face out)
    block = turned([[(0.60, 0.0), (0.60, 0.13)], [(0.60, 0.13), (0.54, 0.19)], [(0.54, 0.19), (0.0, 0.19)]], 18, [BLOCK, BLOCK, WOOD])
    # the head, along y: faces, a rounded rim, a brass band near each end, a waisted middle
    r, h = 0.33, 0.56
    head = turned([
        [(0.0, -h), (r - 0.05, -h)], [(r - 0.05, -h), (r, -h + 0.05), (r, -h + 0.15)],
        [(r + 0.025, -h + 0.15), (r + 0.025, -h + 0.25)], [(r - 0.02, -h + 0.25), (r - 0.05, 0), (r - 0.02, h - 0.25)],
        [(r + 0.025, h - 0.25), (r + 0.025, h - 0.15)], [(r, h - 0.15), (r, h - 0.05), (r - 0.05, h)], [(r - 0.05, h), (0.0, h)],
    ], 16, [FACE, WOOD, BRASS, WOOD, BRASS, WOOD, FACE])
    # the bands' edges
    head += turned([[(r - 0.02, -h + 0.15), (r + 0.025, -h + 0.15)], [(r + 0.025, -h + 0.25), (r - 0.05, -h + 0.25)],
                    [(r - 0.05, h - 0.25), (r + 0.025, h - 0.25)], [(r + 0.025, h - 0.15), (r - 0.02, h - 0.15)]], 16, [BRASS] * 4)
    # the handle, along y from the head's middle, thicker towards its round end
    handle = turned([[(0.10, 0.2), (0.10, 0.5), (0.135, 1.05), (0.145, 1.22), (0.10, 1.33), (0.0, 1.36)]], 10, [WOOD])
    lean = 28  # degrees the head leans off upright, its lower rim on the block
    m = about_z(lean)
    # the lowest point of the leaning head goes on the block's top
    low = min((m @ np.array(p))[1] for tri in head for p, _, _ in tri)
    t = np.array([-0.16, 0.19 - low, 0.0])
    gavel = moved(head, m, t) + moved(handle, m @ about_z(-90), t)
    tris = moved(block, np.eye(3), np.array([-0.12, 0, 0])) + gavel
    P = np.array([[v[0] for v in tri] for tri in tris])
    N = np.array([[v[1] for v in tri] for tri in tris])
    C = np.array([tri[0][2] for tri in tris])
    middle = (P[:, :, 0].min() + P[:, :, 0].max()) / 2
    P[:, :, 0] -= middle
    return P, N, C


def open_sky(P, N):
    """how much of the light from above and around each corner gets, 0 to 1"""
    rng = np.random.default_rng(4)
    d = rng.normal(size=(160, 3))
    d /= np.linalg.norm(d, axis=1)[:, None]
    a, e1, e2 = P[:, 0], P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]
    out, known = np.ones(P.shape[:2]), {}
    for i in range(len(P)):
        for k in range(3):
            key = tuple(np.round(np.r_[P[i, k], N[i, k]], 4))
            if key not in known:
                o = P[i, k] * 0.98 + P[i].mean(0) * 0.02 + N[i, k] * 0.01
                got = whole = 0.0
                for v in d:
                    w = float(v @ N[i, k])
                    if w <= 0:
                        continue
                    whole += w
                    if v[1] < 0 and o[1] + v[1] * 3 < 0:  # the map: some of its light comes back
                        got += w * 0.45
                        continue
                    h = np.cross(v, e2)
                    det = (e1 * h).sum(1)
                    f = np.where(np.abs(det) > 1e-9, 1 / np.where(det == 0, 1, det), 0)
                    s = o - a
                    u = f * (s * h).sum(1)
                    q = np.cross(s, e1)
                    ww = f * (q @ v)
                    t = f * (e2 * q).sum(1)
                    if not ((np.abs(det) > 1e-9) & (u >= 0) & (ww >= 0) & (u + ww <= 1) & (t > 1e-3)).any():
                        got += w
                known[key] = got / whole
            out[i, k] = known[key]
    return out


def texture():
    img = np.zeros((SIDE, SIDE, 4), np.uint8)
    img[..., 3] = 255
    w = SIDE // len(COLOURS)
    for y in range(SIDE):
        s = 0.42 + 0.58 * y / (SIDE - 1)
        for c, rgb in enumerate(COLOURS):
            img[y, c * w:(c + 1) * w, :3] = [round(v * s) for v in rgb]
    return img


def preview(P, N, C, A, path):
    """as the map draws it: 25 degrees from above, turned as ModelFace's model_rotate has it"""
    from PIL import Image
    tex, views, big = texture() / 255.0, [], 420
    for yaw in (-30, 0, 30, 55, 150, 200):
        y, x = math.radians(yaw), math.radians(40)
        R = np.array([[1, 0, 0], [0, math.cos(x), -math.sin(x)], [0, math.sin(x), math.cos(x)]]) @ np.array(
            [[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
        img, z = np.ones((big, big, 3)) * 0.78, np.full((big, big), -9.0)
        light = np.array([0, 0.629, 0.777])
        for p, n, c, a in zip(P @ R.T, N @ R.T, C, A):
            s = p[:, :2] * [1, -1] * big / 2.6 + [big / 2, big * 0.68]
            area = (s[1, 0] - s[0, 0]) * (s[2, 1] - s[0, 1]) - (s[1, 1] - s[0, 1]) * (s[2, 0] - s[0, 0])
            if area >= 0:  # faces away
                continue
            x0, y0 = np.maximum(np.floor(s.min(0)).astype(int), 0)
            x1, y1 = np.minimum(np.ceil(s.max(0)).astype(int) + 1, big)
            X, Y = np.meshgrid(np.arange(x0, x1) + .5, np.arange(y0, y1) + .5)
            w1 = ((X - s[0, 0]) * (s[2, 1] - s[0, 1]) - (Y - s[0, 1]) * (s[2, 0] - s[0, 0])) / area
            w2 = ((s[1, 0] - s[0, 0]) * (Y - s[0, 1]) - (s[1, 1] - s[0, 1]) * (X - s[0, 0])) / area
            w0 = 1 - w1 - w2
            Z = w0 * p[0, 2] + w1 * p[1, 2] + w2 * p[2, 2]
            at = (w0 >= 0) & (w1 >= 0) & (w2 >= 0) & (Z > z[y0:y1, x0:x1])
            lit = np.clip(n @ light, 0, 1) * 0.7 + 0.7 * 0.6
            shade = np.minimum(w0 * lit[0] + w1 * lit[1] + w2 * lit[2], 1)
            sky = w0 * a[0] + w1 * a[1] + w2 * a[2]
            col = tex[(np.clip(sky, 0, 1) * (SIDE - 1)).astype(int), c * 16 + 8, :3] * shade[..., None]
            img[y0:y1, x0:x1][at], z[y0:y1, x0:x1][at] = col[at], Z[at]
        views.append(img)
    full = np.concatenate([np.concatenate(views[:3], 1), np.concatenate(views[3:], 1)], 0)
    Image.fromarray((full * 255).clip(0, 255).astype(np.uint8)).save(path)


P, N, C = build()
A = open_sky(P, N)
A = np.clip((A - 0.15) / 0.8, 0, 1)
rows, index, numbers = [], {}, []
for i in range(len(P)):
    for k in range(3):
        v = (*np.round(P[i, k], 4), *np.round(N[i, k], 3), round((C[i] * 16 + 8) / SIDE, 4), round((A[i, k] * (SIDE - 2) + 1) / SIDE, 3))
        v = tuple(float(x) + 0.0 for x in v)
        if v not in index:
            index[v] = len(rows)
            rows.append(v)
        numbers.append(index[v])
print(len(rows), "vertices", len(numbers) // 3, "triangles", P.reshape(-1, 3).min(0).round(3), P.reshape(-1, 3).max(0).round(3))
text = ("#pragma once\n// The Auction's gavel on the World Map, by tools/auction_model.py: place, normal and texture place of each vertex, the\n"
        "// triangles, and its colours (a column of the texture each, dark to light)\n"
        "inline constexpr float kAuctionVertices[][8] = {\n" + "\n".join("{" + ", ".join("%gf" % x if "." in "%g" % x or "e" in "%g" % x else "%g" % x for x in v) + "}," for v in rows) +
        "\n};\ninline constexpr unsigned short kAuctionTriangles[] = {\n" + ",\n".join(", ".join(map(str, numbers[i:i + 30])) for i in range(0, len(numbers), 30)) +
        "\n};\ninline constexpr unsigned kAuctionSide = %d; // of the texture\ninline constexpr unsigned char kAuctionColours[][3] = { " % SIDE +
        ", ".join("{ %d, %d, %d }" % c for c in COLOURS) + " };\n")
(ROOT / "src/hal/auction_model.h").write_text(text, encoding="utf-8", newline="\n")
if len(sys.argv) > 1:
    preview(P, N, C, A, sys.argv[1])
