"""The pictures on the tiles of the option screen's ReGPU group, made to sit among GT4's own (a helmet, a video camera, a loudspeaker:
photographs of one object each, near grey, soft light from the upper left, a short shadow, no outlines). Small distance-field renders,
written to assets/option/<name>.png and src/hal/option_icons.h (their PNG bytes).

Run after changing one:  py -3 -I tools/option_icons.py [name ...]   (needs Pillow and numpy; without names all are made)
"""
import pathlib, sys
import numpy as np
from PIL import Image, ImageFilter
ROOT = pathlib.Path(__file__).resolve().parent.parent
W, H, OVER = 192, 144, 4
TILE, WIDE = (192, 96), 1.18                     # as GT4's own 96 x 48, twice as sharp; how wide a point of it is seen (.93 in 4:3, 1.25 in 16:9)
SW, SH = W * OVER, H * OVER

hyp = lambda a, b: np.sqrt(a * a + b * b)
def slab(d, h, r=.03):                          # a 2D shape d given a half thickness, edges rounded a little
    ax, ay = d + r, h + r
    return np.minimum(np.maximum(ax, ay), 0) + hyp(np.maximum(ax, 0), np.maximum(ay, 0)) - r
def box2(x, y, hx, hy, r=0.0):
    qx, qy = np.abs(x) - hx + r, np.abs(y) - hy + r
    return np.minimum(np.maximum(qx, qy), 0) + hyp(np.maximum(qx, 0), np.maximum(qy, 0)) - r
def box(x, y, z, hx, hy, hz, r=.05):
    return slab(box2(x, y, hx, hy, r), np.abs(z) - hz, r)
def cyl(a, b, c, r, h, e=.03):                  # round in a, b; c along it
    return slab(hyp(a, b) - r, np.abs(c) - h, e)
def ball(x, y, z, r): return np.sqrt(x * x + y * y + z * z) - r
def ring(a, b, c, R, r): return hyp(hyp(a, b) - R, c) - r
def stick(x, y, z, a, b, r):                    # a rod from a to b
    a, b = np.array(a, float), np.array(b, float); d = b - a
    t = np.clip(((x - a[0]) * d[0] + (y - a[1]) * d[1] + (z - a[2]) * d[2]) / (d @ d), 0, 1)
    return np.sqrt((x - a[0] - t * d[0]) ** 2 + (y - a[1] - t * d[1]) ** 2 + (z - a[2] - t * d[2]) ** 2) - r
def turned(x, y, deg):
    c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg))
    return c * x + s * y, c * y - s * x
def smooth(a, b, k):
    h = np.clip(.5 + .5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)
def plain(r, g, b, metal=.4): return lambda x, y, z: (np.array([r, g, b])[:, None] / 255 * np.ones_like(x), metal)
def mix(on, a, b): return a * (1 - on) + b * on
def col(r, g, b): return np.array([r, g, b])[:, None] / 255
STEEL, CHROME, BLACK, RUBBER = plain(190, 188, 184, .8), plain(214, 214, 214, 1), plain(52, 53, 56, .5), plain(40, 40, 42, .18)

# Each: its parts (a distance, a colour), how it is turned (x, y, z), how wide the picture is, where its middle is
def graphics():
    def fans(x, y): return np.minimum(hyp(x + .93, y), hyp(x - .93, y)), np.where(x < 0, x + .93, x - .93)
    def shroud(x, y, z):
        r, _ = fans(x, y)
        return np.maximum(box(x, y, z - .12, 1.95, .95, .3, .1), -np.maximum(r - .76, .02 - z))
    def blades(x, y, z):
        r, u = fans(x, y); a = np.arctan2(y, u) + r * 1.1; n = 9
        a = (a + np.pi / n) % (2 * np.pi / n) - np.pi / n
        return np.maximum(slab(np.maximum(np.abs(a) * r - .15 - .07 * r, r - .7), np.abs(z - .2 - a * r * .45) - .025, .01), .2 - r) * .7
    def hubs(x, y, z): r, _ = fans(x, y); return slab(r - .25, np.abs(z - .24) - .1, .05)
    def rims(x, y, z): r, _ = fans(x, y); return hyp(r - .8, z - .43) - .045
    def board(x, y, z): return np.minimum(box(x + .02, y + .1, z + .26, 1.92, 1.0, .04, .02), box(x + .5, y + 1.16, z + .26, .95, .14, .03, .01))
    def bracket(x, y, z): return np.minimum(box(x + 2.08, y + .12, z + .02, .035, 1.25, .46, .02), box(x + 2.2, y - 1.12, z + .02, .15, .035, .46, .02))
    gold = lambda x, y, z: (np.where(y < -1.1, mix(((x * 9) % 1 > .3) * 1., col(40, 70, 50), col(206, 168, 84)), col(38, 62, 50)), .5)
    return [(shroud, plain(104, 106, 111, .55)), (blades, plain(62, 64, 68, .5)), (hubs, CHROME), (rims, CHROME), (board, gold), (bracket, STEEL)], (16, -28, 4), 5.1, (-.08, -.06)

def enhancements():
    def terminal(x, y, z): return np.minimum(cyl(x, z, y - 2.2, .17, .2, .08), cyl(x, z, y - 1.95, .11, .2))
    def porcelain(x, y, z):
        r = .31 + .05 * np.cos(y * 17) * (y > .95) * (y < 1.75)
        return np.minimum(slab(hyp(x, z) - r, np.abs(y - 1.1) - .82, .07) * .7, cyl(x, z, y + 1.62, .15, .16, .05))
    def body(x, y, z):
        a = np.abs(x); hexa = np.maximum(a * .866 + np.abs(z) * .5, np.abs(z)) - .56
        return np.minimum(np.minimum(slab(hexa, np.abs(y - .18) - .26, .05), cyl(x, z, y + .2, .6, .09, .04)), cyl(x, z, y + .36, .5, .08))
    def thread(x, y, z):
        a = np.arctan2(z, x) / (2 * np.pi); t = np.abs(((y * 7.5 + a) % 1) - .5) * 2
        d = slab(hyp(x, z) - .37 - .055 * t, np.abs(y + .97) - .58, .03)
        return np.maximum(d, -np.maximum(hyp(x, z) - .27, -1.35 - y)) * .7
    def spark(x, y, z): return np.minimum(cyl(x, z, y + 1.82, .06, .1, .02), np.minimum(box(x - .33, y + 1.74, z, .05, .26, .11, .03), box(x - .15, y + 2.03, z, .23, .05, .11, .03)))
    white = lambda x, y, z: (mix((np.abs(y - .72) < .035) * 1. + (np.abs(y - .84) < .035) * 1., col(236, 234, 228), col(176, 36, 32)), .45)
    return [(terminal, STEEL), (porcelain, white), (body, CHROME), (thread, plain(150, 148, 145, .9)), (spark, plain(150, 143, 134, .7))], (12, 20, -58), 5.0, (.04, .0)

def races():
    wave = lambda x, y: .2 * np.sin(x * 2.5 + .5 * y) * np.clip((x + 1.55) * .9, 0, 1) + .1 * np.sin(x * 1.2 - 1.1 * y)
    def flag(x, y, z): return box(x - .2, y - .42 + .1 * np.sin(x * 1.7), z - wave(x, y), 1.72, 1.08, .025, .015) * .62
    def pole(x, y, z): return cyl(x + 1.58, z, y + .35, .07, 2.05, .03)
    def knob(x, y, z): return ball(x + 1.58, y - 1.78, z, .14)
    def checks(x, y, z):
        u, v = (x - .2 + 1.72) / 3.44 * 6, (y - .42 + .1 * np.sin(x * 1.7) + 1.08) / 2.16 * 4
        return mix(((np.floor(u) + np.floor(v)) % 2), col(236, 236, 234), col(34, 34, 37)), .22
    return [(flag, checks), (pole, STEEL), (knob, CHROME)], (8, -20, -9), 5.95, (.16, -.2)

def wheel():
    def rim(x, y, z):
        d = ring(x, y, z, 1.55, .2)
        return d - .018 * np.cos(np.arctan2(y, x) * 2) ** 8
    def spokes(x, y, z):
        d = np.full_like(x, 9.)
        for deg in (0, 180, 270):
            u, v = turned(x, y, deg); one = slab(box2(u - .85, v, .68, .2 - .05 * np.clip(u - .3, 0, 1), .05), np.abs(z + .1 * (1.5 - u) * .9) - .035, .02)
            for at in (.72, 1.02): one = np.maximum(one, -(hyp(u - at, v) - .085))
            d = np.minimum(d, one)
        return d * .9
    def hub(x, y, z): return np.minimum(cyl(x, y, z + .12, .46, .1, .05), ring(x, y, z + .02, .4, .03))
    def horn(x, y, z): return slab(hyp(x, y) - .29, np.abs(z + .02) - .07, .05)
    def bolts(x, y, z):
        a = (np.arctan2(y, x) + np.pi / 6) % (np.pi / 3) - np.pi / 6; r = hyp(x, y)
        return ball(r * np.cos(a) - .385, r * np.sin(a), z + .0, .04)
    leather = lambda x, y, z: (mix((np.abs(x) < .1) * (y > 0) * 1., col(46, 46, 49), col(190, 34, 30)), .25)
    return [(rim, leather), (spokes, STEEL), (hub, BLACK), (horn, CHROME), (bolts, CHROME)], (20, -24, 7), 4.9, (0, 0)

def ticks(a, r, n, wide, inner, outer):         # marks round a dial: a the angle in turns
    off = np.abs((a * n + .5) % 1 - .5) / n * 2 * np.pi * r
    return (off < wide) & (r > inner) & (r < outer)
def hand(x, y, turn, length, wide, back=.25):   # on a dial, from its middle; turn in turns, clockwise from the top
    c, s = np.cos(turn * 2 * np.pi), np.sin(turn * 2 * np.pi)
    along, aside = x * s + y * c, x * c - y * s
    return box2(along - (length - back) / 2, aside, (length + back) / 2, wide, .0)

def hud():                                      # a stopwatch
    def case(x, y, z): return np.maximum(cyl(x, y, z, 1.45, .3, .14), -np.maximum(hyp(x, y) - 1.24, .2 - z))
    def lip(x, y, z): return ring(x, y, z - .27, 1.33, .085)
    def dial(x, y, z): return cyl(x, y, z - .17, 1.26, .04, .01)
    def crown(x, y, z):
        a = np.arctan2(z, x)
        return np.minimum(np.minimum(slab(hyp(x, z) - .25 - .014 * np.cos(a * 16), np.abs(y - 1.86) - .14, .04), cyl(x, z, y - 1.58, .13, .18)), ring(x, y - 2.12, z, .3, .05))
    def buttons(x, y, z):
        d = np.full_like(x, 9.)
        for deg in (42, -42):
            u, v = turned(x, y, deg); d = np.minimum(d, np.minimum(cyl(u, z, v - 1.55, .09, .14), cyl(u, z, v - 1.74, .17, .08, .04)))
        return d
    def hands(x, y, z): return np.minimum(slab(hand(x, y, .13, 1.06, .035), np.abs(z - .25) - .015, .008), cyl(x, y, z - .25, .09, .04))
    def small(x, y, z): return slab(hand(x, y + .48, .7, .24, .022, .05), np.abs(z - .23) - .01, .005)
    def face(x, y, z):
        r, a = hyp(x, y), np.arctan2(x, y) / (2 * np.pi); q, b = hyp(x, y + .48), np.arctan2(x, y + .48) / (2 * np.pi)
        ink = ticks(a, r, 12, .045, .84, 1.12) | ticks(a, r, 60, .015, 1.0, 1.12) | (np.abs(q - .33) < .014) | ticks(b, q, 6, .02, .24, .33)
        return mix(ink * 1., col(238, 236, 229), col(36, 36, 40)), .12
    return [(case, STEEL), (lip, CHROME), (dial, face), (crown, CHROME), (buttons, STEEL), (hands, plain(196, 32, 28, .2)), (small, plain(30, 30, 34, .2))], (14, -26, 10), 5.5, (0, .34)

def meters():                                   # a rev counter
    def cup(x, y, z): return np.maximum(cyl(x, y, z + .3, 1.6, .62, .1), -np.maximum(hyp(x, y) - 1.46, .1 - z))
    def bezel(x, y, z): return ring(x, y, z - .3, 1.57, .12)
    def dial(x, y, z): return cyl(x, y, z - .08, 1.5, .04, .01)
    def needle(x, y, z): return slab(hand(x, y, .115, 1.18, .05, .3), np.abs(z - .24) - .02, .01)
    def cap(x, y, z): return slab(hyp(x, y) - .2, np.abs(z - .24) - .08, .05)
    def face(x, y, z):
        r, a = hyp(x, y), np.arctan2(x, y) / (2 * np.pi); on = np.abs(a) < .38
        big, little = ticks(a + .375, r, 32 / 3, .05, 1.0, 1.32), ticks(a + .375, r, 160 / 3, .016, 1.16, 1.32)
        red = on & (a > .285) & (r > 1.16) & (r < 1.36)
        c = mix(((big | little) & on & (np.abs(a) < .379)) * 1., col(30, 31, 34), col(240, 240, 236))
        return mix(red * 1., c, col(206, 36, 30)), .15
    return [(cup, BLACK), (bezel, CHROME), (dial, face), (needle, plain(226, 84, 30, .2)), (cap, BLACK)], (14, 26, 0), 5.3, (-.08, -.03)

def cameras():                                  # a small camera on its sucker
    def body(x, y, z): return np.maximum(box(x, y - .62, z, 1.18, .78, .48, .14), -np.maximum(box2(x + .72, y - .98, .28, .17, .04), .44 - z))
    def front(x, y, z): return np.minimum(box(x - .32, y - .62, z - .5, .72, .66, .08, .08), cyl(x - .32, y - .62, z - .66, .56, .16, .04))
    def barrel(x, y, z): return np.maximum(cyl(x - .32, y - .62, z - .8, .5, .2, .03), -np.maximum(hyp(x - .32, y - .62) - .4, .78 - z))
    def glass(x, y, z): return np.maximum(ball(x - .32, y - .62, z - .18, .74), hyp(x - .32, y - .62) - .4)
    def button(x, y, z): return np.minimum(cyl(x + .7, z, y - 1.43, .2, .06, .03), np.maximum(box(x + .72, y - .98, z - .44, .28, .17, .02, .02), -9))
    def arm(x, y, z): return np.minimum(stick(x, y, z, (0, -.2, 0), (0, -.72, 0), .15), np.minimum(cyl(y + .68, x * 0 + z, x, .24, .34, .05), stick(x, y, z, (0, -.72, 0), (-.1, -1.2, -.1), .17)))
    def sucker(x, y, z): r = hyp(x + .1, z + .1); return np.minimum(slab(r - .5 + .28 * (y + 1.2), np.abs(y + 1.28) - .12, .05), slab(r - .92, np.abs(y + 1.48) - .07, .05)) * .85
    lens = lambda x, y, z: (mix(np.exp(-hyp(x - .18, y - .76) ** 2 / .03)[None], col(28, 34, 58), col(150, 170, 220)), .9)
    return [(body, plain(150, 151, 154, .55)), (front, BLACK), (barrel, CHROME), (glass, lens), (button, plain(190, 36, 32, .3)), (arm, BLACK), (sucker, plain(60, 61, 65, .45))], (14, -30, 0), 5.3, (0, -.06)

def rygar():                                    # the sun, a cloud, its rain
    def sun(x, y, z): return ball(x - .85, y - .78, z + .55, .68)
    def rays(x, y, z):
        u, v = x - .85, y - .78; a = np.arctan2(v, u); n = 10; a = (a + np.pi / n) % (2 * np.pi / n) - np.pi / n; r = hyp(u, v)
        return slab(box2(r * np.cos(a) - .98, r * np.sin(a), .13, .06, .05), np.abs(z + .55) - .06, .04)
    def cloud(x, y, z):
        d = ball(x + .95, y - .02, z, .55)
        for cx, cy, cz, r in ((-.3, .38, 0, .78), (.5, .16, .08, .6), (1.1, -.08, 0, .46), (.1, -.1, .25, .5), (-.5, -.12, .2, .48)): d = smooth(d, ball(x - cx, y - cy, z - cz, r), .12)
        return smooth(d, -(y + .46), -.1) if False else np.maximum(d, -(y + .48))
    def drops(x, y, z):
        d = np.full_like(x, 9.)
        for cx, cy in ((-.95, -.92), (-.28, -1.18), (.4, -.9), (1.02, -1.2)):
            t = np.clip((y - cy) / .36, 0, 1); d = np.minimum(d, np.sqrt((x - cx - .09 * t) ** 2 + (y - cy - .36 * t) ** 2 + (z - .1) ** 2) - .15 * (1 - t) - .02)
        return d * .85
    return [(sun, plain(240, 178, 52, .3)), (rays, plain(240, 178, 52, .3)), (cloud, plain(226, 228, 232, .3)), (drops, plain(92, 140, 200, .7))], (8, -14, 0), 5.2, (.12, .12)

def rygar_options():                            # its numbers: three sliders, the sun's, the clouds' and the rain's
    at = ((-1.05, .55), (0, -.45), (1.05, .2))
    def panel(x, y, z):
        d = box(x, y, z, 1.75, 1.35, .22, .12)
        for cx, _ in at: d = np.maximum(d, -np.maximum(box2(x - cx, y, .09, 1.02, .08), .06 - z))
        return d
    def screws(x, y, z): return slab(hyp(np.abs(x) - 1.56, np.abs(y) - 1.16) - .08, np.abs(z - .22) - .03, .02)
    def knob(i):
        cx, cy = at[i]
        return lambda x, y, z: np.minimum(box(x - cx, y - cy, z - .42, .34, .25, .17, .07), box(x - cx, y - cy, z - .2, .06, .12, .2, .02))
    def paint(r, g, b, i): return lambda x, y, z: (mix((np.abs(y - at[i][1]) < .03) * 1., col(r, g, b), col(40, 40, 44)), .35)
    marks = lambda x, y, z: (mix(((np.abs((y * 4 + .5) % 1 - .5) < .1) & (np.abs(y) < 1.03) & (np.minimum(np.minimum(np.abs(x + 1.05), np.abs(x)), np.abs(x - 1.05)) < .3)) * 1., col(112, 114, 119), col(214, 214, 212)), .5)
    return [(panel, marks), (screws, CHROME), (knob(0), paint(240, 178, 52, 0)), (knob(1), paint(232, 233, 236, 1)), (knob(2), paint(86, 138, 204, 2))], (20, -26, 4), 5.0, (0, 0)

ICONS = {"graphics": graphics, "enhancements": enhancements, "races": races, "wheel": wheel, "hud": hud, "meters": meters, "cameras": cameras, "rygar": rygar, "rygar_options": rygar_options}

def turn(axis, deg):
    c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg))
    m = np.eye(3); i, j = [(1, 2), (2, 0), (0, 1)][axis]
    m[i, i], m[i, j], m[j, i], m[j, j] = c, -s, s, c
    return m
def render(name):
    parts, (rx, ry, rz), span, (mx, my) = ICONS[name]()
    scene = lambda p: np.stack([d(*p) for d, _ in parts])
    dist = lambda p: scene(p).min(0)
    view = turn(2, rz) @ turn(0, rx) @ turn(1, ry)                                        # the thing to the camera
    size = span / SW                                                                       # (span: the picture's width)
    X, Y = np.meshgrid((np.arange(SW) + .5 - SW / 2) * size + mx, (SH / 2 - np.arange(SH) - .5) * size + my)
    pos = view.T @ np.stack([X.ravel(), Y.ravel(), np.full(X.size, 4.0)])
    into = view.T @ np.array([0, 0, -1.0])
    live, hit = np.arange(X.size), np.zeros(X.size, bool)
    for _ in range(130):
        d = dist(pos[:, live]); pos[:, live] += into[:, None] * d * .85
        hit[live[d < .002]] = True
        live = live[(d >= .002) & ((view @ pos[:, live])[2] > -4)]
    q = pos[:, hit]
    n = np.stack([dist(q + e[:, None]) - dist(q - e[:, None]) for e in np.eye(3) * .006]); n /= np.linalg.norm(n, axis=0) + 1e-9
    occ = np.ones(q.shape[1])
    for h in (.06, .14, .3, .55): occ -= np.clip(h - dist(q + n * h), 0, None) * .5
    occ = np.clip(occ, .15, 1)
    light = np.array([-.42, .55, .72]); light /= np.linalg.norm(light)
    to, shade = view.T @ light, np.ones(q.shape[1])
    for t in np.linspace(.08, 2.6, 26): shade = np.minimum(shade, np.clip(.5 + 7 * dist(q + n * .03 + to[:, None] * t) / t, 0, 1))
    c = view @ n; ref = 2 * c[2] * c - np.array([[0], [0], [1]])                          # what it mirrors: a soft bright sky over a dark floor
    sky = np.clip(.5 + .5 * (ref[1] * .75 - ref[0] * .45), 0, 1)
    env = .14 + .95 * sky ** 1.6
    spot = np.exp(-((ref[0] + .45) ** 2 + (ref[1] - .5) ** 2) / .05)
    diff = np.clip(light @ c, 0, 1) * shade
    which, tone, metal = scene(q).argmin(0), np.zeros((3, q.shape[1])), np.zeros(q.shape[1])
    for i, (_, paint) in enumerate(parts):
        on = which == i; tone[:, on], metal[on] = paint(*q[:, on])
    soft = .36 * occ + .74 * diff
    out = tone * (soft * (1 - .55 * metal) + metal * env * occ * (.5 + .5 * shade) * .85) + metal * spot * shade * .34
    out = np.clip(out * (1 + np.random.default_rng(4).normal(0, .012, out.shape[1])), 0, 1) ** .9
    down = lambda a: a.reshape(H, OVER, W, OVER, -1).mean((1, 3))
    rgb = np.zeros((X.size, 3)); rgb[hit] = out.T
    cover = down(hit.astype(float)); body = down(rgb) / np.maximum(cover, 1e-6)
    sh = Image.fromarray((cover[..., 0] * 255).astype("uint8")).filter(ImageFilter.GaussianBlur(2.2))
    sh = np.roll(np.asarray(sh, float) / 255 * .6, (4, 4), (0, 1))[..., None]; sh[:4], sh[:, :4] = 0, 0
    alpha = cover + sh * (1 - cover)
    rgb = (body * cover + .05 * sh * (1 - cover)) / np.maximum(alpha, 1e-6)
    to = ROOT / "assets/option"; to.mkdir(exist_ok=True)
    thing = Image.fromarray((np.clip(np.concatenate([rgb * alpha, alpha], 2), 0, 1) * 255 + .5).astype("uint8"), "RGBA")
    thing = np.asarray(thing.resize((round(W * TILE[1] / H / WIDE), TILE[1]), Image.LANCZOS), float)
    thing[..., :3] = np.clip(thing[..., :3] / np.maximum(thing[..., 3:] / 255, 1e-3), 0, 255)
    tile = Image.new("RGBA", TILE); tile.paste(Image.fromarray((thing + .5).clip(0, 255).astype("uint8"), "RGBA"), ((TILE[0] - thing.shape[1]) // 2, 0))
    tile.save(to / f"{name}.png", optimize=True)

def header():
    text = "#pragma once\n// The option screen's ReGPU tiles' pictures (assets/option, by tools/option_icons.py): PNG bytes\n#include <cstddef>\n"
    for name in ICONS:
        data = (ROOT / f"assets/option/{name}.png").read_bytes()
        text += f"inline constexpr unsigned char kOption_{name}[] = {{\n" + ",\n".join(", ".join(str(b) for b in data[i:i + 32]) for i in range(0, len(data), 32)) + "\n};\n"
    text += "struct OptionIcon { const char* name; const unsigned char* png; size_t size; };\ninline constexpr OptionIcon kOptionIcons[] = {\n"
    text += "".join(f'    {{ "{n}", kOption_{n}, sizeof kOption_{n} }},\n' for n in ICONS) + "};\n"
    (ROOT / "src/hal/option_icons.h").write_text(text, encoding="utf-8", newline="\n")
if __name__ == "__main__":
    np.seterr(all="ignore")
    for name in sys.argv[1:] or ICONS: render(name)
    if all((ROOT / f"assets/option/{n}.png").exists() for n in ICONS): header()
