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
    tris += box((-0.13, -0.55, -T * 0.8), (0.13, 0.45, T * 0.8), Y)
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
        tris += box((-0.51, 0.06 + 0.14 * i, z + 0.03), (0.51, 0.15 + 0.14 * i, z + 0.05), G)
    return tris, [WHITE, BLACK, (150, 152, 158), (206, 50, 44)], (0.0, 0.0, 2.7, 2.2)


def pin():
    R, W = 0, 1
    shape = turned([[(0.0, 0.0), (0.07, 0.10), (0.36, 0.72), (0.42, 0.95), (0.36, 1.20), (0.20, 1.35), (0.0, 1.40)]], 18, [R])
    ball = moved(turned([[(0.40, 0.9), (0.445, 0.95), (0.40, 1.0)]], 18, [W]), np.eye(3), np.zeros(3))
    return lift(shape + ball, 0.0), [(222, 44, 40), WHITE, WHITE, WHITE], (0.0, 0.0, 0.9, 0.8)


text = ("#pragma once\n// The challenge run's icons, by tools/run_models.py (map_models.h has what is what)\n#include \"hal/map_models.h\"\n")
for one in (("RunFlag", flag, 0.80), ("RunElite", elite, 0.78), ("RunCrown", crown, 0.90), ("RunQuestion", question, 0.80), ("RunTyres", tyres, 0.80), ("RunSpanner", spanner, 0.76), ("RunPin", pin, 0.75), ("RunGarage", garage, 0.86)):
    text += emit(*one)
(ROOT / "src/hal/run_models.h").write_text(text, encoding="utf-8", newline="\n")
