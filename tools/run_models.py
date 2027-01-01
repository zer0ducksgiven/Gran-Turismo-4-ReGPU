"""The challenge run's icons on its map (src/hal/run_models.h), in the manner of the World Map's: tools/map_models.py has how.

Run after changing one:  py -3 tools/run_models.py [folder for previews]
"""
import math
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from map_models import ROOT, about_y, about_z, box, emit, flat, moved, trophy, tube, turned  # noqa: E402

WHITE, BLACK, GOLD, RED, AZURE = (240, 240, 240), (46, 46, 48), (236, 190, 44), (216, 52, 46), (58, 150, 226)
lift = lambda tris, y: moved(tris, np.eye(3), np.array([0, y, 0]))


def base(r, h, colour):
    return turned([[(r, 0), (r, h)], [(r, h), (r - 0.05, h + 0.05)], [(r - 0.05, h + 0.05), (0, h + 0.05)]], 20, [colour] * 3)


def cloth(x, y, w, h, z, colours, cols=6, rows=4, phase=0.0):  # a waving chequered flag, seen from both sides
    tris = []
    at = lambda u, v: (x + w * u, y - h * v, z + 0.10 * math.sin(u * 2 * math.pi + phase) * (0.3 + u))
    for c in range(cols):
        for r in range(rows):
            q = [at(u, v) for u, v in ((c / cols, r / rows), (c / cols, (r + 1) / rows), ((c + 1) / cols, (r + 1) / rows), ((c + 1) / cols, r / rows))]
            colour = colours[(c + r) & 1]
            tris += flat(q, colour) + flat(q[::-1], colour)
    return tris


def flag():
    B, K, W, Y = range(4)
    pole = turned([[(0.045, 0.1), (0.045, 1.72)], [(0.045, 1.72), (0.085, 1.78), (0.045, 1.85), (0, 1.86)]], 10, [B, Y])
    return base(0.46, 0.10, B) + moved(pole, np.eye(3), np.array([-0.42, 0, 0])) + cloth(-0.38, 1.68, 1.25, 0.86, 0, (K, W)), [WHITE, BLACK, (236, 236, 236), GOLD], (0.0, 0.0, 2.1, 1.7)


def elite():
    tris, _, shadow = trophy()
    return tris, [(238, 190, 52), (150, 24, 24), (230, 224, 214), (150, 104, 18)], shadow


def crown():
    B, K, Y, R = range(4)
    tris = turned([[(0.78, 0.0), (0.78, 0.08)], [(0.78, 0.08), (0.70, 0.08)]], 24, [B, B])
    for row in range(2):  # the chequered drum the halls have
        for i, t in enumerate(turned([[(0.70, 0.08 + 0.13 * row), (0.70, 0.21 + 0.13 * row)]], 24, [0])):
            tris.append(tuple((p, n, K if (i // 2 + row) & 1 else B) for p, n, _ in t))
    tris += turned([[(0.70, 0.34), (0.0, 0.34)]], 24, [B])
    y = 0.36
    tris += turned([[(0.56, y), (0.60, y + 0.04), (0.60, y + 0.14), (0.56, y + 0.18)]], 24, [Y])
    tris += turned([[(0.50, y + 0.1), (0.52, y + 0.42), (0.36, y + 0.62), (0.0, y + 0.70)]], 18, [R])  # its velvet
    n = 6
    for i in range(n):
        a0, a1, a2 = (2 * math.pi * (i + k) / n for k in (0, 0.5, 1))
        low = lambda a, r=0.57, h=y + 0.17: (r * math.cos(a), h, r * math.sin(a))
        tip = (0.70 * math.cos(a1), y + 0.80, 0.70 * math.sin(a1))
        mid = (0.60 * math.cos(a1), y + 0.17, 0.60 * math.sin(a1))
        for q in ((low(a0), tip, mid), (mid, tip, low(a2))):
            tris += [tuple((p, m, Y) for p, m in zip(o, [tuple(np.cross(np.subtract(o[1], o[0]), np.subtract(o[2], o[0])) / np.linalg.norm(np.cross(np.subtract(o[1], o[0]), np.subtract(o[2], o[0]))))] * 3)) for o in (q, q[::-1])]
        ball = turned([[(0, -0.085), (0.06, -0.06), (0.085, 0), (0.06, 0.06), (0, 0.085)]], 8, [Y])
        tris += moved(ball, np.eye(3), np.array(tip))
    return tris, [WHITE, BLACK, (240, 190, 40), (188, 30, 40)], (0.0, 0.0, 2.7, 2.3)


def question():
    B, A = 0, 1
    arc = [(0.42 * math.cos(math.radians(a)), 1.40 + 0.42 * math.sin(math.radians(a)), 0) for a in range(175, -50, -22)]
    path = arc + [(0.10, 0.93, 0), (0.0, 0.76, 0), (0.0, 0.60, 0)]
    dot = turned([[(0, -0.16), (0.11, -0.12), (0.16, 0), (0.11, 0.12), (0, 0.16)]], 12, [A])
    ends = [moved(turned([[(0, -0.13), (0.09, -0.09), (0.13, 0), (0.09, 0.09), (0, 0.13)]], 10, [A]), np.eye(3), np.array(path[i], float)) for i in (0, -1)]
    return base(0.50, 0.09, B) + tube(path, 0.13, 10, A) + ends[0] + ends[1] + lift(dot, 0.32), [WHITE, AZURE, WHITE, WHITE], (0.0, 0.0, 1.9, 1.6)


def tyre():
    K, H = 0, 1
    r, w = 0.56, 0.17
    return turned([[(r - 0.10, -w), (r - 0.03, -w + 0.02), (r, -w + 0.07), (r, w - 0.07), (r - 0.03, w - 0.02), (r - 0.10, w)], [(r - 0.10, w), (0.33, w - 0.01)],
                   [(0.33, w - 0.01), (0.27, w - 0.08), (0.12, w - 0.05), (0.10, w), (0, w)]], 22, [K, K, H]) + turned([[(0.33, -w), (r - 0.10, -w)]], 22, [K])


def tyres():
    tris = []
    for i, (x, z) in enumerate(((0, 0), (0.04, -0.03), (-0.03, 0.03))):
        tris += moved(tyre(), about_y(17 * i), np.array([x - 0.28, 0.17 + 0.345 * i, z]))
    lean = about_z(-68)
    t = moved(tyre(), lean, np.zeros(3))
    low = min(p[1] for tri in t for p, _, _ in tri)
    tris += moved(t, about_y(-14), np.array([0.62, -low, 0.16]))
    return tris, [(58, 58, 62), (206, 206, 210), WHITE, WHITE], (0.05, 0.0, 2.9, 2.2)


def spanner():
    B, Y = 0, 1
    T = 0.10

    def sector(cx, cy, r0, r1, a0, a1, n, colour):  # a bent bar, flat to the front
        out = []
        for i in range(n):
            a, b = (math.radians(a0 + (a1 - a0) * k / n) for k in (i, i + 1))
            p = lambda r, t, z: (cx + r * math.cos(t), cy + r * math.sin(t), z)
            out += flat([p(r0, a, T), p(r1, a, T), p(r1, b, T), p(r0, b, T)], colour) + flat([p(r0, b, -T), p(r1, b, -T), p(r1, a, -T), p(r0, a, -T)], colour)
            out += flat([p(r1, a, T), p(r1, a, -T), p(r1, b, -T), p(r1, b, T)], colour) + flat([p(r0, b, T), p(r0, b, -T), p(r0, a, -T), p(r0, a, T)], colour)
        for a, s in ((math.radians(a0), 1), (math.radians(a1), -1)):
            p = lambda r, z: (cx + r * math.cos(a), cy + r * math.sin(a), z)
            out += flat([p(r0, T), p(r0, -T), p(r1, -T), p(r1, T)][::s], colour)
        return out
    tris = sector(0, 0.78, 0.17, 0.40, 128, 412, 18, B) + sector(0, -0.80, 0.13, 0.32, 0, 360, 22, B)
    tris += box((-0.13, -0.55, -T * 0.65), (0.13, 0.45, T * 0.65), Y)
    tris = moved(tris, about_z(-38), np.zeros(3))
    low = min(p[1] for tri in tris for p, _, _ in tri)
    return lift(tris, 0.06 - low), [(214, 216, 220), (216, 60, 48), WHITE, WHITE], (0.0, 0.0, 2.6, 1.5)


def garage():
    W, K, G, R = range(4)
    x, z, h, top = 0.78, 0.56, 0.72, 1.18
    tris = box((-x, 0, -z), (x, h, z), W)
    for s in (1, -1):  # the gables
        tris += flat([(-x * s, h, z * s), (x * s, h, z * s), (0, top, z * s), (0, top, z * s)], W)
    o, t = 0.12, 0.09  # the roof: two slabs, over the walls by o
    for s in (1, -1):
        down = np.array([(x + o) * s, h - (top - h) * o / x, 0])
        a, b = np.array([0, top, 0]), down
        up = np.array([0, t, 0])
        Z = np.array([0, 0, z + o])
        q = [a + up + Z, b + up + Z, b + up - Z, a + up - Z]
        tris += flat([tuple(v) for v in q[::s]], R)
        for f in (1, -1):
            e = [a + Z * f, b + Z * f, b + up + Z * f, a + up + Z * f]
            tris += flat([tuple(v) for v in e[::s * f]], R)
        e = [b + Z, b - Z, b + up - Z, b + up + Z]
        tris += flat([tuple(v) for v in e[::s]], R)
    tris += box((-0.56, 0, z), (0.56, 0.62, z + 0.03), K)
    for i in range(4):  # its door's slats
        tris += box((-0.51, 0.06 + 0.14 * i, z + 0.03), (0.51, 0.15 + 0.14 * i, z + 0.065), G)
    return tris, [WHITE, BLACK, (150, 152, 158), (206, 50, 44)], (0.0, 0.0, 2.7, 2.2)


def pin():
    R, W = 0, 1
    shape = turned([[(0.0, 0.0), (0.07, 0.10), (0.36, 0.72), (0.42, 0.95), (0.36, 1.20), (0.20, 1.35), (0.0, 1.40)]], 18, [R])
    ball = moved(turned([[(0.40, 0.9), (0.445, 0.95), (0.40, 1.0)]], 18, [W]), np.eye(3), np.zeros(3))
    return lift(shape + ball, 0.0), [(222, 44, 40), WHITE, WHITE, WHITE], (0.0, 0.0, 0.9, 0.8)


def bar(cx, cy, r0, r1, a0, a1, n, colour, T):  # a bent bar, flat to the front
    out = []
    for i in range(n):
        a, b = (math.radians(a0 + (a1 - a0) * k / n) for k in (i, i + 1))
        p = lambda r, t, z: (cx + r * math.cos(t), cy + r * math.sin(t), z)
        out += flat([p(r0, a, T), p(r1, a, T), p(r1, b, T), p(r0, b, T)], colour) + flat([p(r0, b, -T), p(r1, b, -T), p(r1, a, -T), p(r0, a, -T)], colour)
        out += flat([p(r1, a, T), p(r1, a, -T), p(r1, b, -T), p(r1, b, T)], colour) + flat([p(r0, b, T), p(r0, b, -T), p(r0, a, -T), p(r0, a, T)], colour)
    for a, s in ((math.radians(a0), 1), (math.radians(a1), -1)):
        p = lambda r, z: (cx + r * math.cos(a), cy + r * math.sin(a), z)
        out += flat([p(r0, T), p(r0, -T), p(r1, -T), p(r1, T)][::s], colour)
    return out


def slab(points, T, colour):  # a flat convex shape, anticlockwise from the front, as thick as 2 T
    c = tuple(np.mean(points, axis=0))
    out = []
    for i, p in enumerate(points):
        q = points[(i + 1) % len(points)]
        out += flat([(*c, T), (*p, T), (*q, T), (*q, T)], colour) + flat([(*c, -T), (*q, -T), (*p, -T), (*p, -T)], colour)
        out += flat([(*p, T), (*p, -T), (*q, -T), (*q, T)], colour)
    return out


def key():  # a car's key on its ring, with a red fob
    M, K, R = range(3)
    T = 0.075
    tris = slab([(-0.30, 0.98), (0.30, 0.98), (0.36, 1.12), (0.36, 1.46), (0.24, 1.62), (-0.24, 1.62), (-0.36, 1.46), (-0.36, 1.12)], 0.13, K)
    tris += slab([(-0.18, 1.12), (0.18, 1.12), (0.18, 1.34), (-0.18, 1.34)], 0.17, R)
    tris += box((-0.11, 0.12, -T), (0.11, 0.98, T), M) + slab([(-0.11, 0.12), (0.0, 0.0), (0.11, 0.12)], T, M)
    for y, w in ((0.22, 0.12), (0.42, 0.17), (0.62, 0.10)):
        tris += box((0.11, y, -T), (0.11 + w, y + 0.12, T), M)
    tris = moved(tris, about_z(-40), np.zeros(3)) + []
    ring = bar(0, 0, 0.20, 0.27, 0, 360, 18, M, 0.045)
    top = about_z(-40) @ np.array([0, 1.74, 0])
    tris += moved(ring, about_y(38), top)
    low = min(p[1] for t in tris for p, _, _ in t)
    x = np.mean([p[0] for t in tris for p, _, _ in t])
    return moved(tris, np.eye(3), np.array([-x, 0.05 - low, 0])), [(214, 216, 222), (44, 44, 50), (214, 44, 38), WHITE], (0.0, 0.0, 2.4, 1.4)


def lights():  # the start's gantry, all five of its lamps lit
    P, K, R = range(3)
    tris = []
    for s in (-1, 1):
        tris += box((s * 1.02 - 0.07, 0, -0.07), (s * 1.02 + 0.07, 1.30, 0.07), P) + box((s * 1.02 - 0.17, 0, -0.17), (s * 1.02 + 0.17, 0.09, 0.17), K)
    tris += box((-1.16, 1.12, -0.10), (1.16, 1.62, 0.10), K) + box((-1.20, 1.62, -0.13), (1.20, 1.70, 0.13), P)
    lamp = turned([[(0.15, 0), (0.15, 0.02), (0.10, 0.10), (0, 0.13)]], 14, [R])
    front = np.array([[1, 0, 0], [0, 0, -1], [0, 1, 0]], float)
    for i in range(5):
        for z, m in ((0.10, front), (-0.10, about_y(180) @ front)):
            tris += moved(lamp, m, np.array([-0.88 + 0.44 * i, 1.37, z]))
    return tris, [WHITE, BLACK, (236, 44, 36), WHITE], (0.0, 0.0, 2.9, 1.3)


def wheel():  # the wheel of fortune
    W, R, B, Y = range(4)
    tris, n, cy = [], 12, 1.02
    for i in range(n):
        a, b = (2 * math.pi * k / n for k in (i, i + 1))
        for z, s in ((0.07, 1), (-0.07, -1)):
            for h in range(2):
                u, v = a + (b - a) * h / 2, a + (b - a) * (h + 1) / 2
                q = [(0, cy, z), (0.68 * math.cos(u), cy + 0.68 * math.sin(u), z), (0.68 * math.cos(v), cy + 0.68 * math.sin(v), z)]
                tris += flat((q + [q[2]])[::1] if s > 0 else [q[0], q[2], q[1], q[1]], (R, W, B)[i % 3])
    tris += bar(0, cy, 0.68, 0.78, 0, 360, 24, Y, 0.11)
    hub = turned([[(0.13, 0), (0.13, 0.05), (0.09, 0.13), (0, 0.16)]], 12, [Y])
    tris += moved(hub, np.array([[1, 0, 0], [0, 0, -1], [0, 1, 0]], float), np.array([0, cy, 0.07]))
    tris += slab([(0, cy + 0.58), (0.11, cy + 0.94), (-0.11, cy + 0.94)], 0.14, Y)
    for s in (-1, 1):  # its feet
        a, b = np.array([0.0, cy - 0.1]), np.array([0.52 * s, 0.0])
        side = np.array([0.075, 0])
        q = [tuple(a - side), tuple(b - side), tuple(b + side), tuple(a + side)]
        tris += moved(slab(q, 0.05, B), np.eye(3), np.array([0, 0, -0.17]))
    return tris + box((-0.68, 0, -0.30), (0.68, 0.07, 0.14), B), [WHITE, (214, 48, 42), (46, 74, 150), GOLD], (0.0, 0.0, 2.2, 1.4)


def crates():  # a big one and a small one, with ribbons
    C, D, R = range(3)
    tris = []
    for x, z, w, h, turn in ((-0.34, -0.10, 0.50, 0.92, 14), (0.60, 0.22, 0.29, 0.52, -18)):
        t = 0.045
        one = box((-w, 0, -w), (w, h + 0.035, w), C)  # its lid stands clear of the band round it, or the two flicker
        for y in (0, h - 0.10):  # its battens
            one += box((-w - t, y, -w - t), (w + t, y + 0.10, w + t), D)
        r = 0.09 * (w / 0.5) ** 0.5
        one += box((-r, 0, -w - t - 0.03), (r, h + 0.07, w + t + 0.03), R) + box((-w - t - 0.03, 0, -r), (w + t + 0.03, h + 0.07, r), R)
        k = 0.62 * w / 0.5
        for s in (-1, 1):  # the bow
            loop = bar(0, 0, 0.11 * k / 0.62, 0.17 * k / 0.62, 0, 360, 12, R, 0.05)
            one += moved(loop, np.eye(3), np.array([s * 0.17 * k / 0.62, h + 0.06 + 0.13 * k / 0.62, 0]))
        tris += moved(one, about_y(turn), np.array([x, 0, z]))
    return tris, [(206, 160, 98), (150, 106, 58), (214, 44, 40), WHITE], (0.05, 0.0, 2.9, 2.2)


def wreath():  # a winner's wreath on a black stone
    K, G, Y = range(3)
    tris = box((-0.66, 0, -0.26), (0.66, 0.12, 0.26), K) + box((-0.52, 0.12, -0.13), (0.52, 1.16, 0.13), K)
    tris += slab([(-0.52, 1.16), (0.52, 1.16), (0.52, 1.18), (0.0, 1.34), (-0.52, 1.18)], 0.13, K)  # its top
    for s in (1, -1):
        for i in range(8):
            a = math.radians(-78 + 19.5 * i)
            x, y = s * 0.33 * math.cos(a), 0.66 + 0.35 * math.sin(a)
            d = np.array([s * -math.sin(a), math.cos(a)])
            n = np.array([d[1], -d[0]])
            at = np.array([x, y])
            leaf = [tuple(at - d * 0.11), tuple(at + n * 0.065), tuple(at + d * 0.13), tuple(at - n * 0.065)]
            tris += moved(slab(leaf, 0.035, G), np.eye(3), np.array([0, 0, 0.17]))
    tris += moved(slab([(0.0, 0.34), (0.16, 0.16), (0.07, 0.15), (0.0, 0.24), (-0.07, 0.15), (-0.16, 0.16)], 0.04, Y), np.eye(3), np.array([0, 0, 0.19]))
    return tris, [(58, 60, 68), (66, 150, 74), GOLD, WHITE], (0.0, 0.0, 2.1, 1.2)


def swap():  # two arrows that chase each other
    A, B = 0, 1
    tris, T, cy = [], 0.11, 0.80
    for colour, turn in ((A, 0), (B, 180)):
        one = bar(0, 0, 0.42, 0.66, 28, 158, 12, colour, T)
        a = math.radians(24)
        d = np.array([math.cos(a), math.sin(a)])  # its head, down the way round
        t = np.array([math.sin(a), -math.cos(a)])
        head = [tuple(d * 0.25), tuple(d * 0.54 + t * 0.42), tuple(d * 0.83)]
        one += moved(slab(head, T, colour), np.eye(3), np.zeros(3))
        tris += moved(one, about_z(turn), np.array([0, cy, 0]))
    return lift(tris, 0.0), [(224, 60, 44), (52, 122, 206), WHITE, WHITE], (0.0, 0.0, 2.0, 1.2)


text = ("#pragma once\n// The challenge run's icons, by tools/run_models.py (map_models.h has what is what)\n#include \"hal/map_models.h\"\n")
for one in (("RunFlag", flag, 0.80), ("RunElite", elite, 0.78), ("RunCrown", crown, 0.90), ("RunQuestion", question, 0.80), ("RunTyres", tyres, 0.80), ("RunSpanner", spanner, 0.76), ("RunPin", pin, 0.75), ("RunGarage", garage, 0.86),
            ("RunKey", key, 0.78), ("RunLights", lights, 0.84), ("RunWheel", wheel, 0.80), ("RunCrates", crates, 0.80), ("RunSwap", swap, 0.78), ("RunWreath", wreath, 0.84)):
    text += emit(*one)
(ROOT / "src/hal/run_models.h").write_text(text, encoding="utf-8", newline="\n")
