"""The used car lots' Parts button picture, a piston on its connecting rod, made to sit by GT4's own key and clipboard
(photographs of one object each: satin metal, soft light from the upper left, a short shadow, no outlines). A small
distance-field render, written to assets/parts_icon.png and src/hal/parts_icon.h (its PNG bytes).

Run after changing it:  py -3 -I tools/parts_icon.py   (needs Pillow and numpy)
"""
import pathlib
import numpy as np
from PIL import Image, ImageFilter
ROOT = pathlib.Path(__file__).resolve().parent.parent
SIZE, OVER = 128, 5
S = SIZE * OVER

hyp = lambda a, b: np.sqrt(a * a + b * b)
def slab(d, h):                                  # a 2D shape d given a half thickness, edges rounded a little
    ax, ay = d + .03, h + .03
    return np.minimum(np.maximum(ax, ay), 0) + hyp(np.maximum(ax, 0), np.maximum(ay, 0)) - .03
def box(x, y, hx, hy, r=0.0):
    qx, qy = np.abs(x) - hx + r, np.abs(y) - hy + r
    return np.minimum(np.maximum(qx, qy), 0) + hyp(np.maximum(qx, 0), np.maximum(qy, 0)) - r

# The part: the piston's axis is y (crown up), the pin's and the crank's z
def piston(x, y, z):
    rad = hyp(x, z)
    d = slab(rad - 1.0, np.abs(y - 1.05) - .85)
    for g in (1.68, 1.47, 1.26):
        d = np.maximum(d, -np.maximum(np.abs(y - g) - .045, .9 - rad))
    d = np.maximum(d, -np.maximum(rad - .84, y - 1.05))                                   # hollow below
    d = np.maximum(d, -np.maximum(box(x, y - .45, .5, .58, .25), .74 - np.abs(z)))       # the pin's flat
    d = np.maximum(d, -np.maximum(hyp(x, y - .1) - .42, .3 - np.abs(z)))                 # the skirt's arch
    d = np.maximum(d, -(np.sqrt((x + .42) ** 2 + (y - 2.75) ** 2 + z * z) - .92))        # valve reliefs
    return np.maximum(d, -(np.sqrt((x - .42) ** 2 + (y - 2.75) ** 2 + z * z) - .92))
def pin(x, y, z):
    r = hyp(x, y - .68)
    return slab(np.maximum(r - .25, .14 - r), np.abs(z) - .8)
def rod(x, y, z):
    t = np.clip((.68 - y) / 2.75, 0, 1)
    beam = slab(np.maximum(np.abs(x) - (.24 + .13 * t), np.abs(y + .7) - 1.4), np.abs(z) - .2)
    beam = np.maximum(beam, -np.maximum(box(x, y + .62, .13 + .07 * t, .92, .1), .09 - np.abs(z)))
    r = hyp(x, y + 2.15)
    end = slab(np.minimum(r - .74, box(np.abs(x) - .68, y + 2.15, .17, .42, .05)), np.abs(z) - .3)
    d = np.minimum(beam, end)
    d = np.maximum(d, -np.maximum(np.abs(y + 2.15) - .02, .27 - np.abs(z)))              # the cap's joint
    return np.maximum(d, -(r - .49))
def bolts(x, y, z):
    return slab(hyp(np.abs(x) - .69, z) - .13, np.abs(y + 2.15) - .55)
def scene(p):
    x, y, z = p
    return np.stack([piston(x, y, z), pin(x, y, z), rod(x, y, z), bolts(x, y, z)])
dist = lambda p: scene(p).min(0)

def turn(axis, deg):
    c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg))
    m = np.eye(3); i, j = [(1, 2), (2, 0), (0, 1)][axis]
    m[i, i], m[i, j], m[j, i], m[j, j] = c, -s, s, c
    return m
VIEW = turn(2, -47) @ turn(0, 24) @ turn(1, 24)           # part to camera: seen from above and the side, leaning as the key does
SPAN, CX, CY = 5.05, -.06, -.12
u = (np.arange(S) + .5) / S * SPAN - SPAN / 2
X, Y = np.meshgrid(u + CX, -u + CY)
at = np.stack([X.ravel(), Y.ravel(), np.full(X.size, 4.0)])
into = VIEW.T @ np.array([0, 0, -1.0])
pos = VIEW.T @ at
live, hit = np.arange(X.size), np.zeros(X.size, bool)
for _ in range(110):
    d = dist(pos[:, live])
    pos[:, live] += into[:, None] * d * .85
    hit[live[d < .002]] = True
    live = live[(d >= .002) & ((VIEW @ pos[:, live])[2] > -4)]
q = pos[:, hit]
n = np.stack([dist(q + e[:, None]) - dist(q - e[:, None]) for e in np.eye(3) * .008])
n /= np.linalg.norm(n, axis=0) + 1e-9
occ = np.ones(q.shape[1])
for h in (.06, .14, .3, .55):
    occ -= np.clip(h - dist(q + n * h), 0, None) * .55
occ = np.clip(occ, .12, 1)
light = np.array([-.42, .5, .76]); light /= np.linalg.norm(light)
to, shade = VIEW.T @ light, np.ones(q.shape[1])
for t in np.linspace(.08, 2.6, 26):
    shade = np.minimum(shade, np.clip(.5 + 7 * dist(q + n * .03 + to[:, None] * t) / t, 0, 1))
c = VIEW @ n
ref = 2 * c[2] * c - np.array([[0], [0], [1]])            # what the metal mirrors: a soft bright sky over a dark floor
sky = np.clip(.5 + .5 * (ref[1] * .75 - ref[0] * .45), 0, 1)
env = .18 + .95 * sky ** 1.4 + .75 * np.exp(-((ref[0] + .45) ** 2 + (ref[1] - .5) ** 2) / .05)
diff = np.clip(light @ c, 0, 1) * shade
tone = np.array([[214, 206, 198], [176, 172, 168], [186, 177, 168], [120, 116, 112]]) / 255.0    # warm, as the key is
col = tone[scene(q).argmin(0)].T * (.3 * occ + .5 * diff + .36 * env * occ * (.45 + .55 * shade))
grain = np.random.default_rng(4).normal(0, .02, col.shape[1])
col = np.clip(col * (1 + grain), 0, 1) ** .88

def down(a):
    return a.reshape(SIZE, OVER, SIZE, OVER, -1).mean((1, 3))
rgb = np.zeros((X.size, 3)); rgb[hit] = col.T
cover = down(hit.astype(float)); body = down(rgb) / np.maximum(cover, 1e-6)
sh = Image.fromarray((cover[..., 0] * 255).astype("uint8")).filter(ImageFilter.GaussianBlur(1.8))
sh = np.roll(np.asarray(sh, float) / 255 * .72, (3, 3), (0, 1))[..., None]
sh[:3], sh[:, :3] = 0, 0
alpha = cover + sh * (1 - cover)
rgb = (body * cover + .04 * sh * (1 - cover)) / np.maximum(alpha, 1e-6)
Image.fromarray((np.clip(np.concatenate([rgb, alpha], 2), 0, 1) * 255 + .5).astype("uint8"), "RGBA").save(ROOT / "assets/parts_icon.png", optimize=True)

data = (ROOT / "assets/parts_icon.png").read_bytes()
rows = [", ".join(str(b) for b in data[i:i + 32]) for i in range(0, len(data), 32)]
(ROOT / "src/hal/parts_icon.h").write_text(
    "#pragma once\n// The used car lots' Parts button picture (assets/parts_icon.png, by tools/parts_icon.py): PNG bytes\n"
    "inline constexpr unsigned char kPartsIconPng[] = {\n" + ",\n".join(rows) + "\n};\n", encoding="utf-8", newline="\n")
print(len(data), "bytes")
