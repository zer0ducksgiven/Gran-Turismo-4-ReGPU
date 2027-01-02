"""Our places' icons on the World Map: the Auction's gavel, the Championship Builder's trophy, the Event Synthesizer's
desk, Rygar Edition's circuit (the Circuit Experience) and GT Mode co-op's two helmets. Small lit models in the manner of the map's own (they are 80 to 300 triangles, about 2 units wide, standing on y = 0,
over a soft shadow), drawn here from turned profiles, tubes and boxes, with the light that corners lose worked out per vertex,
and written to src/hal/map_models.h; mods::MakeIcon (mod_car4.cpp) makes the game's model files of them.

Run after changing one:  py -3 tools/map_models.py [folder for previews]   (needs numpy; Pillow for the previews)
"""
import math
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parent.parent
# the texture: a column a colour (4 or 8 of them), darker to lighter downwards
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
    return [tuple((tuple(m @ np.array(p) + t), tuple(m @ np.array(n) / np.linalg.norm(m @ np.array(n))), c) for p, n, c in tri) for tri in tris]


def about_z(deg):
    a = math.radians(deg)
    return np.array([[math.cos(a), -math.sin(a), 0], [math.sin(a), math.cos(a), 0], [0, 0, 1]])


def about_y(deg):
    a = math.radians(deg)
    return np.array([[math.cos(a), 0, math.sin(a)], [0, 1, 0], [-math.sin(a), 0, math.cos(a)]])


def flat(points, colour, cuts=(1, 1)):
    """a four-cornered face, cut into smaller ones so that its shading can change across it; its corners go round it so that
    the outside is where cross(b - a, d - a) points"""
    a, b, c, d = (np.array(p, float) for p in points)
    n = np.cross(b - a, d - a)
    n = tuple(n / np.linalg.norm(n))
    tris = []
    for i in range(cuts[0]):
        for j in range(cuts[1]):
            q = [(tuple((a * (1 - u) + b * u) * (1 - v) + (d * (1 - u) + c * u) * v), n, colour)
                 for u, v in ((i / cuts[0], j / cuts[1]), ((i + 1) / cuts[0], j / cuts[1]), ((i + 1) / cuts[0], (j + 1) / cuts[1]), (i / cuts[0], (j + 1) / cuts[1]))]
            tris += [(q[0], q[1], q[2]), (q[0], q[2], q[3])]
    return tris


def box(low, high, colour, cuts=(1, 1)):
    """without its underside; cuts: of the top, along x and z"""
    (x, y, z), (X, Y, Z) = low, high
    return (flat([(x, Y, z), (x, Y, Z), (X, Y, Z), (X, Y, z)], colour, cuts[::-1]) + flat([(x, y, Z), (X, y, Z), (X, Y, Z), (x, Y, Z)], colour) +
            flat([(X, y, z), (x, y, z), (x, Y, z), (X, Y, z)], colour) + flat([(X, y, Z), (X, y, z), (X, Y, z), (X, Y, Z)], colour) +
            flat([(x, y, z), (x, y, Z), (x, Y, Z), (x, Y, z)], colour))


def tube(path, radius, sides, colour):
    """round a path in the plane z = 0; its ends stay open"""
    path = np.array(path, float)
    rings = []
    for i, p in enumerate(path):
        d = path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]
        d /= np.linalg.norm(d)
        across = np.array([d[1], -d[0], 0])
        rings.append([(across * math.cos(t) + np.array([0, 0, math.sin(t)])) for t in (2 * math.pi * k / sides for k in range(sides))])
    tris = []
    for i in range(len(path) - 1):
        for k in range(sides):
            q = [(tuple(path[j] + rings[j][m % sides] * radius), tuple(rings[j][m % sides]), colour) for j, m in ((i, k), (i + 1, k), (i + 1, k + 1), (i, k + 1))]
            for t in ((q[0], q[1], q[2]), (q[0], q[2], q[3])):
                a, b, c = (np.array(v[0]) for v in t)
                tris.append(t if np.cross(b - a, c - a) @ np.array(t[0][1]) > 0 else (t[0], t[2], t[1]))
    return tris


def gavel():
    WOOD, BRASS, BLOCK, FACE = range(4)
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
    # its best side at 30 degrees, where most of the map's icons rest
    tris = moved(tris, about_y(-66), np.zeros(3))
    return tris, [(142, 80, 50), (208, 166, 88), (100, 56, 38), (168, 104, 68)], (0.0, 0.0, 1.7, 2.0)


# these two in the colours of the map's own: white, with black chequers or charcoal parts and one flat accent
def trophy():
    BODY, BLACK, WHITE, YELLOW = range(4)
    sides = 16
    # the plinth: a chequered drum, as the map's halls have, on a step
    tris = turned([[(0.60, 0.0), (0.60, 0.09)], [(0.60, 0.09), (0.52, 0.09)]], sides, [BODY, BODY])
    for row in range(2):
        for i, t in enumerate(turned([[(0.52, 0.09 + 0.16 * row), (0.52, 0.25 + 0.16 * row)]], sides, [0])):
            tris.append(tuple((p, n, BLACK if (i // 2 + row) & 1 else WHITE) for p, n, _ in t))
    tris += turned([[(0.52, 0.41), (0.30, 0.41)]], sides, [BODY])
    # the foot, the stem and its ring, the bowl, its lip, and down inside
    tris += turned([[(0.32, 0.41), (0.30, 0.47), (0.13, 0.56), (0.08, 0.68)], [(0.08, 0.68), (0.15, 0.73), (0.08, 0.78)],
                    [(0.08, 0.78), (0.28, 0.86), (0.45, 1.04), (0.52, 1.30), (0.54, 1.66)], [(0.54, 1.66), (0.60, 1.68), (0.60, 1.75)], [(0.60, 1.75), (0.51, 1.75)],
                    [(0.51, 1.75), (0.48, 1.30), (0.30, 1.02), (0.0, 0.94)]], sides, [BODY, BODY, BODY, BODY, BODY, YELLOW])
    ear = [(0.55, 1.55, 0), (0.70, 1.62, 0), (0.87, 1.55, 0), (0.92, 1.38, 0), (0.83, 1.18, 0), (0.64, 1.04, 0), (0.46, 1.03, 0)]
    for side in (1, -1):
        tris += tube([(x * side, y, z) for x, y, z in ear], 0.062, 6, BODY)
    return tris, [(240, 240, 240), (44, 44, 46), (240, 240, 240), (236, 196, 40)], (0.0, 0.0, 2.0, 1.7)


def desk():
    BODY, SLOT, RED, WHITE = range(4)
    # a wedge, its top tilted to the front, with a chequered strip along the front edge
    W, D, low, high = 0.98, 0.70, 0.30, 0.74
    def up(x, v, h=0.0):  # a place on the top: v from the front, 0, to the back, 1; h: how far off it
        n = np.array([0, 2 * D, high - low]) / math.hypot(2 * D, high - low)
        return tuple(np.array([x, low + (high - low) * v, D - 2 * D * v]) + n * h)
    tris = flat([(-W, 0, D), (W, 0, D), (W, low, D), (-W, low, D)], BODY)
    tris += flat([(W, 0, -D), (-W, 0, -D), (-W, high, -D), (W, high, -D)], BODY)
    tris += flat([(W, 0, D), (W, 0, -D), (W, high, -D), (W, low, D)], BODY) + flat([(-W, 0, -D), (-W, 0, D), (-W, low, D), (-W, high, -D)], BODY)
    tris += flat([up(-W, 0), up(W, 0), up(W, 1), up(-W, 1)], BODY, (8, 6))
    for row in range(2):
        for i in range(12):
            x, X = -W + 2 * W * i / 12, -W + 2 * W * (i + 1) / 12
            y, Y = 0.04 + 0.11 * row, 0.15 + 0.11 * row
            tris += flat([(x, y, D + 0.004), (X, y, D + 0.004), (X, Y, D + 0.004), (x, Y, D + 0.004)], SLOT if (i + row) & 1 else WHITE)

    def raised(x, X, v, V, h, colour, side):  # a box on the tilted top
        a, b, c, d = (up(x, v, h), up(X, v, h), up(X, V, h), up(x, V, h))
        e, f, g, i = (up(x, v), up(X, v), up(X, V), up(x, V))
        return flat([a, b, c, d], colour) + flat([e, f, b, a], side) + flat([f, g, c, b], side) + flat([g, i, d, c], side) + flat([i, e, a, d], side)
    # three faders in their slots, and two knobs
    for x, at, colour in ((-0.70, 0.62, RED), (-0.32, 0.30, RED), (0.06, 0.48, RED)):
        tris += flat([up(x - 0.045, 0.10, 0.006), up(x + 0.045, 0.10, 0.006), up(x + 0.045, 0.90, 0.006), up(x - 0.045, 0.90, 0.006)], SLOT, (1, 4))
        tris += raised(x - 0.135, x + 0.135, at - 0.10, at + 0.10, 0.16, colour, colour)
    tilt = math.atan2(high - low, 2 * D)
    m = np.array([[1, 0, 0], [0, math.cos(tilt), -math.sin(tilt)], [0, math.sin(tilt), math.cos(tilt)]])
    for v, turn in ((0.74, 40), (0.27, -50)):
        knob = turned([[(0.21, 0.0), (0.19, 0.17)], [(0.19, 0.17), (0.0, 0.17)]], 14, [SLOT, SLOT])
        a = math.radians(turn)
        s, c = math.sin(a), math.cos(a)
        mark = [np.array([x * c + z * s, 0.175, -x * s + z * c]) for x, z in ((-0.03, -0.04), (0.03, -0.04), (0.03, -0.18), (-0.03, -0.18))]
        tris += moved(knob + flat(mark, WHITE), m, np.array(up(0.60, v)))
    # a little off the map, over a shadow nearly twice as wide, as the map's own are: a flat box hides a smaller one
    tris = moved(tris, np.eye(3), np.array([0, 0.17, 0]))
    return tris, [(218, 218, 218), (58, 58, 60), (222, 66, 62), (226, 226, 226)], (0.0, 0.0, 3.7, 3.1)


def circuit():
    BODY, BLACK, WHITE, AZURE = range(4)
    # a circuit in the sun: a white slab in the shape of its outside, the road on it, a third of it (a sector) azure
    key = np.array([(-0.98, 0.10), (-0.86, -0.42), (-0.36, -0.62), (0.10, -0.40), (0.52, -0.62), (0.98, -0.36), (0.96, 0.14), (0.62, 0.40), (0.22, 0.30), (-0.14, 0.58), (-0.64, 0.58)])
    steps, line = 4, []
    for i in range(len(key)):  # (Catmull-Rom)
        a, b, c, d = (key[(i + k) % len(key)] for k in (-1, 0, 1, 2))
        for s in range(steps):
            u = s / steps
            line.append(0.5 * (2 * b + (c - a) * u + (2 * a - 5 * b + 4 * c - d) * u * u + (3 * b - a - 3 * c + d) * u ** 3))
    line, n = np.array(line), len(line)
    way = np.roll(line, -1, 0) - np.roll(line, 1, 0)
    way /= np.linalg.norm(way, axis=1)[:, None]
    out = np.stack([way[:, 1], -way[:, 0]], 1)  # away from the middle, or into it
    if (out * line).sum() < 0:
        out = -out
    at = lambda i, off, y: (line[i % n][0] + out[i % n][0] * off, y, line[i % n][1] + out[i % n][1] * off)
    side = lambda i, s: (out[i % n][0] * s, 0.0, out[i % n][1] * s)
    def face(q, ns, colour, like):
        g = np.cross(np.subtract(q[1], q[0]), np.subtract(q[2], q[0]))
        order = ((0, 1, 2), (0, 2, 3)) if g @ np.array(like) > 0 else ((0, 2, 1), (0, 3, 2))
        return [tuple((q[k], ns[k], colour) for k in t) for t in order]
    top, road, up = 0.30, 0.36, (0.0, 1.0, 0.0)
    tris = []
    for i in range(n):
        j = i + 1
        for off, s in ((0.30, 1), (-0.30, -1)):  # the ring's walls
            tris += face([at(i, off, 0), at(j, off, 0), at(j, off, top), at(i, off, top)], [side(i, s), side(j, s), side(j, s), side(i, s)], BODY, side(i, s))
        for a, b in ((0.30, 0.18), (-0.18, -0.30)):  # its top beside the road
            tris += face([at(i, a, top), at(j, a, top), at(j, b, top), at(i, b, top)], [up] * 4, BODY, up)
        for off, s in ((0.18, 1), (-0.18, -1)):  # the road, a little higher
            tris += face([at(i, off, top), at(j, off, top), at(j, off, road), at(i, off, road)], [side(i, s), side(j, s), side(j, s), side(i, s)], BLACK, side(i, s))
        tris += face([at(i, 0.18, road), at(j, 0.18, road), at(j, -0.18, road), at(i, -0.18, road)], [up] * 4, AZURE if 14 <= i < 29 else BLACK, up)
    # the flag at the line, on the near left
    x, z = line[42 % n] + out[42 % n] * 0.24
    pole = turned([[(0.042, top), (0.042, 1.72)], [(0.042, 1.72), (0.0, 1.75)]], 8, [BODY, BODY])
    tris += moved(pole, np.eye(3), np.array([x, 0, z]))
    cols, rows, w, h = 5, 4, 0.98, 0.72
    wave = lambda u: 0.07 * math.sin(u * 2 * math.pi) * (0.3 + u)
    for c in range(cols):
        for r in range(rows):
            q = [(x + 0.04 + w * u, 1.68 - h * v, z + wave(u)) for u, v in ((c / cols, r / rows), (c / cols, (r + 1) / rows), ((c + 1) / cols, (r + 1) / rows), ((c + 1) / cols, r / rows))]
            nn = np.cross(np.subtract(q[1], q[0]), np.subtract(q[2], q[0]))
            nn = nn / np.linalg.norm(nn)
            for s in (1, -1):
                tris += face(q, [tuple(nn * s)] * 4, BLACK if (c + r) & 1 else WHITE, nn * s)
    return tris, [(240, 240, 240), (50, 50, 53), (236, 236, 236), (58, 150, 226)], (0.0, 0.0, 3.1, 2.4)


def helmets():
    WHITE, DARK, BLUE, PALE = range(4)
    # two drivers side by side: a white helmet and a friend's blue one, on a low step with the map's chequers round it
    W, D = 1.10, 0.72
    outline = [(W * (1 if c >= 0 else -1) * abs(c) ** 0.55, D * (1 if s >= 0 else -1) * abs(s) ** 0.55)
               for c, s in ((math.cos(2 * math.pi * k / 32), math.sin(2 * math.pi * k / 32)) for k in range(32))]
    tris = []
    for k in range(32):
        (x, z), (X, Z) = outline[k], outline[(k + 1) % 32]
        for row in range(2):
            y, Y = 0.08 * row, 0.08 * (row + 1)
            tris += flat([(X, y, Z), (x, y, z), (x, Y, z), (X, Y, Z)], DARK if (k + row) & 1 else PALE)
        tris.append(tuple((p, (0.0, 1.0, 0.0), PALE) for p in ((0.0, 0.16, 0.0), (X, 0.16, Z), (x, 0.16, z))))

    def helmet(shell, stripe):
        # rings from the neck up, the face towards +z: half width, reach to the front and to the back, height
        rings = [(0.29, 0.40, 0.30, 0.0), (0.37, 0.56, 0.40, 0.04), (0.40, 0.62, 0.45, 0.14), (0.41, 0.60, 0.48, 0.25), (0.415, 0.55, 0.50, 0.30),
                 (0.43, 0.52, 0.52, 0.31), (0.44, 0.47, 0.54, 0.58), (0.445, 0.52, 0.54, 0.59), (0.42, 0.46, 0.51, 0.71), (0.35, 0.35, 0.42, 0.82), (0.23, 0.21, 0.27, 0.90), (0.09, 0.07, 0.10, 0.935), (0.0, 0.0, 0.0, 0.94)]
        last, per = len(rings) - 1, 8  # per: faces a side, between the stripe's edges
        def angle(i, k):  # the stripe over the top is as wide everywhere
            a = math.asin(min(0.085 / max(rings[i][0], 0.0851), 1))
            k %= 2 * per + 2
            return a + (math.pi - 2 * a) * k / per if k <= per else math.pi + a + (math.pi - 2 * a) * (k - per - 1) / per
        def at(i, k):
            w, f, b, y = rings[i]
            t = angle(i, k)
            return np.array([w * math.sin(t), y, (f if math.cos(t) > 0 else b) * math.cos(t)])
        def normal(i, k):
            if i == last:
                return np.array([0, 1.0, 0])
            t = angle(i, k)
            up = at(min(i + 1, last - 1), k) - at(max(i - 1, 0), k)
            w, f, b, y = rings[i]
            r = np.cross(up, np.array([w * math.cos(t), 0, -(f if math.cos(t) > 0 else b) * math.sin(t)]))
            r = r / np.linalg.norm(r)
            return r if r @ np.array([math.sin(t), 0.3, math.cos(t)]) > 0 else -r
        out, n = [], 2 * per + 2
        for i in range(last):
            for k in range(n):
                middle = k in (per, n - 1)
                away = min(k + 1, n - 1 - k) if k != n - 1 else 0  # faces from the middle of the front
                colour = DARK if 4 <= i <= 6 and away < 5 else stripe if middle and i >= 6 or k == per and i >= 3 or i == last - 1 else shell
                q = [at(i, k), at(i, k + 1), at(i + 1, k + 1), at(i + 1, k)]
                m = [normal(i, k), normal(i, k + 1), normal(i + 1, k + 1), normal(i + 1, k)]
                for t in ((0, 1, 2), (0, 2, 3)):
                    a, b, c = (q[j] for j in t)
                    g = np.cross(b - a, c - a)
                    if np.linalg.norm(g) < 1e-9:
                        continue
                    if g @ (m[t[0]] + m[t[1]] + m[t[2]]) < 0:
                        t = (t[0], t[2], t[1])
                    out.append(tuple((tuple(q[j]), tuple(m[j]), colour) for j in t))
        return out
    tris += moved(helmet(WHITE, DARK), about_y(-8) * 1.14, np.array([-0.53, 0.16, -0.02])) + moved(helmet(BLUE, WHITE), about_y(26) * 1.14, np.array([0.53, 0.16, -0.02]))
    return tris, [(240, 240, 240), (46, 46, 49), (44, 122, 226), (226, 226, 226)], (0.0, 0.0, 3.6, 2.6)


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
                w = d @ N[i, k]
                v, w = d[w > 0], w[w > 0]
                ground = (v[:, 1] < 0) & (o[1] + v[:, 1] * 3 < 0)  # the map: some of its light comes back
                h = np.cross(v[:, None], e2[None])
                det = (e1 * h).sum(2)
                f = np.where(np.abs(det) > 1e-9, 1 / np.where(det == 0, 1, det), 0)
                s = o - a
                u = f * (s * h).sum(2)
                q = np.cross(s, e1)
                x = f * (v @ q.T)
                t = f * (e2 * q).sum(1)
                hit = ((np.abs(det) > 1e-9) & (u >= 0) & (x >= 0) & (u + x <= 1) & (t > 1e-3)).any(1)
                known[key] = (w * np.where(ground, 0.45, np.where(hit, 0.0, 1.0))).sum() / w.sum()
            out[i, k] = known[key]
    return out


def texture(COLOURS):
    img = np.zeros((SIDE, SIDE, 4), np.uint8)
    img[..., 3] = 255
    w = SIDE // len(COLOURS)
    for y in range(SIDE):
        s = 0.42 + 0.58 * y / (SIDE - 1)
        for c, rgb in enumerate(COLOURS):
            img[y, c * w:(c + 1) * w, :3] = [round(v * s) for v in rgb]
    return img


def preview(P, N, C, A, colours, path):
    """as the map draws it: 25 degrees from above, turned as ModelFace's model_rotate has it"""
    from PIL import Image
    tex, views, big = texture(colours) / 255.0, [], 420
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
            col = tex[(np.clip(sky, 0, 1) * (SIDE - 1)).astype(int), (c * 2 + 1) * SIDE // (2 * len(colours)), :3] * shade[..., None]
            img[y0:y1, x0:x1][at], z[y0:y1, x0:x1][at] = col[at], Z[at]
        views.append(img)
    full = np.concatenate([np.concatenate(views[:3], 1), np.concatenate(views[3:], 1)], 0)
    Image.fromarray((full * 255).clip(0, 255).astype(np.uint8)).save(path)


HEAD = ("#pragma once\n// Our places' icons on the World Map, by tools/map_models.py: place, normal and texture place of each vertex, the triangles,\n"
        "// the colours (a column of the texture each, dark to light), and the shadow's middle and width along x and z\n"
        "inline constexpr unsigned kMapModelSide = %d; // of the texture\n"
        "struct MapModel\n{\n    const float (*vertices)[8];\n    unsigned vertexCount;\n    const unsigned short* triangles;\n    unsigned numberCount;\n"
        "    const unsigned char (*colours)[3];\n    unsigned colourCount;\n    float shadow[4];\n};\n" % SIDE)
number = lambda x: ("%gf" if "." in "%g" % x or "e" in "%g" % x else "%g") % x


def emit(name, make, size):
    tris, colours, shadow = make()
    tris, shadow = moved(tris, np.eye(3) * size, np.zeros(3)), [x * size for x in shadow]
    P = np.array([[v[0] for v in tri] for tri in tris])
    N = np.array([[v[1] for v in tri] for tri in tris])
    C = np.array([tri[0][2] for tri in tris])
    for k in (0, 2):
        P[:, :, k] -= (P[:, :, k].min() + P[:, :, k].max()) / 2
    A = np.clip((open_sky(P, N) - 0.15) / 0.8, 0, 1)
    rows, index, numbers = [], {}, []
    for i in range(len(P)):
        for k in range(3):
            v = (*np.round(P[i, k], 4), *np.round(N[i, k], 3), round((C[i] + 0.5) / len(colours), 4), round((A[i, k] * (SIDE - 2) + 1) / SIDE, 3))
            v = tuple(float(x) + 0.0 for x in v)
            if v not in index:
                index[v] = len(rows)
                rows.append(v)
            numbers.append(index[v])
    print(name, len(rows), "vertices", len(numbers) // 3, "triangles", P.reshape(-1, 3).min(0).round(3), P.reshape(-1, 3).max(0).round(3))
    if len(sys.argv) > 1:
        preview(P, N, C, A, colours, pathlib.Path(sys.argv[1]) / (name.lower() + ".png"))
    return ("inline constexpr float k%sVertices[][8] = {\n" % name + "\n".join("{" + ", ".join(map(number, v)) + "}," for v in rows) +
             "\n};\ninline constexpr unsigned short k%sTriangles[] = {\n" % name + ",\n".join(", ".join(map(str, numbers[i:i + 30])) for i in range(0, len(numbers), 30)) +
             "\n};\ninline constexpr unsigned char k%sColours[][3] = { " % name + ", ".join("{ %d, %d, %d }" % c for c in colours) + " };\n" +
             "inline constexpr MapModel k%s{ k%sVertices, %d, k%sTriangles, %d, k%sColours, %d, { %s } };\n" %
             (name, name, len(rows), name, len(numbers), name, len(colours), ", ".join(map(number, shadow))))


if __name__ == "__main__":
    text = HEAD
    # the last number: the whole model's size, to match the map's own icons (its halls and the Jukebox) on the screen
    for one in (("Gavel", gavel, 0.88), ("Trophy", trophy, 0.76), ("Desk", desk, 0.78), ("Circuit", circuit, 0.80), ("Helmets", helmets, 0.84)):
        text += emit(*one)
    (ROOT / "src/hal/map_models.h").write_text(text, encoding="utf-8", newline="\n")
