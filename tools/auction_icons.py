"""The Auction's pictures (docs/AUCTION.md). The showrooms' buttons are photographs of real things (a key, a clipboard, a
spanner), so these are rendered as such: a bidder's numbered paddle (Bid) and a door left ajar (Walk away), solid shapes
marched as distance fields under a studio light, with their own soft shadow. And the list page's emblem: a gavel in the
inlaid lines the used car lots' 70s, 80s and 90s are drawn in. And the clipboard the
bidders are listed on, with its pen marks. Written to assets/auction_*.png and src/hal/auction_icons.h
(their PNG bytes).

Run after changing it:  py -3 -I tools/auction_icons.py [--quick]   (needs Pillow and numpy; about half a minute)
"""
import math
import pathlib
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
QUICK = "--quick" in sys.argv
N = 192 if QUICK else 448  # the rendered size; the pictures are 128 (drawn at about 70 on the page, more at big scales)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def turn(ax, ay, az):
    x, y, z = (math.radians(a) for a in (ax, ay, az))
    rx = np.array([[1, 0, 0], [0, math.cos(x), -math.sin(x)], [0, math.sin(x), math.cos(x)]])
    ry = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    rz = np.array([[math.cos(z), -math.sin(z), 0], [math.sin(z), math.cos(z), 0], [0, 0, 1]])
    return rx @ ry @ rz


# ---- shapes: distances, for points (n, 3)
def box(p, half, r=0.0):
    q = np.abs(p) - (np.array(half) - r)
    return np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(1), 0) - r


def plate(d2, z, half, r):  # a flat outline d2 pulled out along z, its edge rounded
    q = np.stack([d2 + r, np.abs(z) - half + r], 1)
    return np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(1), 0) - r


def capsule(p, a, b, r0, r1):
    a, b = np.array(a, float), np.array(b, float)
    t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
    return np.linalg.norm(p - a - t[:, None] * (b - a), axis=1) - (r0 + (r1 - r0) * t)


def studio(d):
    """what a direction sees: a wide soft light overhead, a strip at the left, a dim floor"""
    up = d[:, 1]
    v = 0.30 + 0.25 * np.clip(up, -1, 1)
    v = v + 1.0 * np.clip((d @ unit(np.array([-0.35, 0.85, 0.45])) - 0.55) / 0.35, 0, 1) ** 1.2
    v = v + 0.6 * np.exp(-((d[:, 0] + 0.75) / 0.16) ** 2) * (d[:, 2] > -0.2)
    return v


def render(scene, view, colour, zoom, middle):
    """scene(p) -> (distance, material) with material an int array; colour(p, m) -> rgb, shine, gloss"""
    ys, xs = np.mgrid[0:N, 0:N]
    px = np.stack([(xs.ravel() + 0.5) / N * 2 - 1, 1 - (ys.ravel() + 0.5) / N * 2], 1) * zoom + middle
    eye = np.array([0, 0, 9.0])
    look = unit(np.concatenate([px, np.zeros((len(px), 1))], 1) - eye)
    back = view.T
    o, d = eye @ back.T, look @ back.T
    dist = lambda p: scene(p)[0]
    t, alive = np.full(len(px), 6.0), np.arange(len(px))
    hit = np.zeros(len(px), bool)
    for _ in range(90):
        s = dist(o + d[alive] * t[alive, None])
        t[alive] += s
        done = s < 0.0012
        hit[alive[done]] = True
        alive = alive[~done & (t[alive] < 13)]
        if not len(alive):
            break
    k = np.flatnonzero(hit)
    p = o + d[k] * t[k, None]
    e = 0.0015
    n = unit(np.stack([dist(p + np.eye(3)[i] * e) - dist(p - np.eye(3)[i] * e) for i in range(3)], 1))
    m = scene(p)[1]
    base, shine, gloss = colour(p, m)
    lamp = unit(np.array([-0.45, 0.75, 0.65])) @ back.T
    # its own shadows, soft, and how closed in a place is
    lit, s = np.ones(len(k)), np.full(len(k), 0.03)
    for _ in range(28):
        h = dist(p + n * 0.01 + lamp * s[:, None])
        lit = np.minimum(lit, np.clip(0.5 + 9 * h / s, 0, 1))
        s = s + np.clip(h, 0.02, 0.25)
    closed = np.ones(len(k))
    for q in (0.05, 0.12, 0.25, 0.45):
        closed -= np.clip(q - dist(p + n * q), 0, None) * 0.55 / (q * 4) * 1.6
    closed = np.clip(closed, 0.15, 1)
    nv, dv, pv = n @ view.T, d[k] @ view.T, lamp @ view.T
    r = dv - 2 * (dv * nv).sum(1, keepdims=True) * nv
    fresnel = shine + (1 - shine) * np.clip(1 + (dv * nv).sum(1), 0, 1) ** 5 * 0.7
    diffuse = np.clip(n @ lamp, 0, 1) * (0.25 + 0.75 * lit) * 0.82 + (0.34 + 0.16 * nv[:, 1]) * closed
    spark = np.clip((unit(pv - dv) * nv).sum(1), 0, 1) ** gloss * lit * np.clip(gloss / 90, 0.1, 1)
    out = base * (diffuse * (1 - fresnel))[:, None] + ((studio(r) * closed * fresnel) + spark * 0.5)[:, None] * (0.35 + 0.65 * base * (shine > 0.4)[:, None] + 0.65 * (shine <= 0.4)[:, None])
    out = np.where((shine < 0)[:, None], base, out)  # gives light itself
    rgba = np.zeros((N * N, 4))
    rgba[k, :3] = np.clip(out, 0, 1) ** (1 / 1.12)
    rgba[k, 3] = 1
    return Image.fromarray((rgba.reshape(N, N, 4) * 255).round().astype("uint8"))


def finish(img, dx=0.022, dy=0.034):
    """smaller, its edge smooth, over a soft shadow as the showroom's key has"""
    a = np.asarray(img).astype(float)
    a[..., :3] *= a[..., 3:] / 255  # (no dark fringe)
    small = np.stack([np.asarray(Image.fromarray(a[..., c].astype("uint8")).resize((128, 128), Image.LANCZOS)).astype(float) for c in range(4)], 2)
    small[..., :3] = np.clip(small[..., :3] * 255 / np.maximum(small[..., 3:], 1), 0, 255)
    top = Image.fromarray(small.round().astype("uint8"))
    shade = top.getchannel("A").filter(ImageFilter.GaussianBlur(2.6)).point(lambda v: v * 150 // 255)
    out = Image.new("RGBA", (128, 128), (0, 0, 0, 0))
    under = Image.new("RGBA", (128, 128), (0, 0, 0, 0))
    under.paste(Image.merge("RGBA", [Image.new("L", (128, 128), 0)] * 3 + [shade]), (round(dx * 128), round(dy * 128)))
    out.alpha_composite(under)
    out.alpha_composite(top)
    return out


def wood(p, along, dark, light):
    a = p[:, along]
    others = [i for i in range(3) if i != along]
    ring = np.hypot(p[:, others[0]] + 0.6 + 0.012 * np.sin(a * 3), p[:, others[1]] * 1.6 + 0.35)
    g = 0.5 + 0.20 * np.sin(ring * 38 + 0.5 * np.sin(a * 2.3)) + 0.12 * np.sin(ring * 131 + a)
    return np.array(dark) + (np.array(light) - np.array(dark)) * np.clip(g, 0, 1)[:, None]


def paddle():
    """one flat wooden bat, its handle running up into it, with a white face set in and the bidder's number on it"""
    side = 512
    face = Image.new("L", (side, side), 0)
    font = ImageFont.truetype("C:/Windows/Fonts/arialbd.ttf", 350)
    ImageDraw.Draw(face).text((side / 2 - 6, side / 2), "04", font=font, fill=255, anchor="mm")
    face = np.asarray(face).astype(float) / 255
    c = np.array([0, 0.42, 0])

    def outline(p):
        disc = np.hypot(p[:, 0], p[:, 1] - 0.42) - 0.90
        grip = np.linalg.norm(np.maximum(np.abs(p[:, :2] - np.array([0, -0.85])) - np.array([0.10, 0.42]), 0), axis=1) - 0.09
        k = np.clip(0.5 + 0.5 * (disc - grip) / 0.22, 0, 1)
        return disc * (1 - k) + grip * k - 0.22 * k * (1 - k)

    def scene(p):
        bat = plate(outline(p), p[:, 2], 0.075, 0.03)
        card = plate(np.hypot(p[:, 0], p[:, 1] - 0.42) - 0.77, p[:, 2] - 0.07, 0.022, 0.012)
        all_ = np.stack([bat, card], 1)
        return all_.min(1), all_.argmin(1)

    def colour(p, m):
        q = p - c
        u = np.clip(((q[:, 0] / 1.36 + 0.5) * side).astype(int), 0, side - 1)
        v = np.clip(((0.5 - q[:, 1] / 1.36) * side).astype(int), 0, side - 1)
        ink = np.where((np.abs(q[:, 0]) < 0.68) & (np.abs(q[:, 1]) < 0.68), face[v, u], 0)
        white, black = np.array([1.0, 1.0, 0.99]), np.array([0.09, 0.09, 0.11])
        base = np.where((m == 1)[:, None], white + (black - white) * ink[:, None], wood(p, 1, (0.36, 0.18, 0.09), (0.56, 0.32, 0.17)))
        return base, np.choose(m, [0.06, 0.04]), np.choose(m, [45.0, 30.0])
    return finish(render(scene, turn(12, -26, -22), colour, 1.50, np.array([0.05, -0.02])))


def door():
    """a panelled door standing open in its frame, light behind it"""
    hinge, swing = np.array([-0.62, 0, 0.02]), math.radians(-128)
    c, s = math.cos(swing), math.sin(swing)

    def local(p):  # the door's own axes: x from the hinge, z its thickness
        q = p - hinge
        return np.stack([q[:, 0] * c - q[:, 2] * s, q[:, 1], q[:, 0] * s + q[:, 2] * c], 1)

    def scene(p):
        out = box(p, (0.80, 1.30, 0.10), 0.02)
        hole = box(p - np.array([0, -0.10, 0]), (0.62, 1.22, 0.5))
        frame = np.maximum(out, -hole)
        q = local(p)
        leaf = box(q - np.array([0.60, -0.09, 0]), (0.59, 1.19, 0.05), 0.015)
        for y, h in ((0.52, 0.40), (-0.62, 0.48)):
            for z in (0.05, -0.05):
                leaf = np.maximum(leaf, -box(q - np.array([0.60, y, z]), (0.40, h, 0.022), 0.01))
        knob = np.minimum(np.linalg.norm(q - np.array([1.08, -0.08, 0.13]), axis=1) - 0.072, capsule(q, (1.08, -0.08, 0), (1.08, -0.08, 0.12), 0.03, 0.03))
        back = np.minimum(np.linalg.norm(q - np.array([1.08, -0.08, -0.13]), axis=1) - 0.072, capsule(q, (1.08, -0.08, 0), (1.08, -0.08, -0.12), 0.03, 0.03))
        light = box(p - np.array([0, -0.08, -0.08]), (0.63, 1.21, 0.01))
        all_ = np.stack([frame, leaf, np.minimum(knob, back), light], 1)
        return all_.min(1), all_.argmin(1)

    def colour(p, m):
        q = local(p)
        base = np.empty((len(p), 3))
        base[:] = (0.74, 0.76, 0.79)
        leaf = wood(np.stack([q[:, 0], q[:, 1], q[:, 2] * 3], 1), 1, (0.42, 0.21, 0.10), (0.72, 0.42, 0.22))
        base = np.where((m == 1)[:, None], leaf, base)
        base = np.where((m == 2)[:, None], np.array([0.86, 0.72, 0.42]), base)
        glow = np.clip(1.02 - 0.16 * np.hypot(p[:, 0] * 1.4, p[:, 1] - 0.2), 0, 1)[:, None] * np.array([1.0, 0.97, 0.84])
        base = np.where((m == 3)[:, None], glow, base)
        return base, np.choose(m, [0.35, 0.05, 0.7, -1.0]), np.choose(m, [30.0, 45.0, 60.0, 10.0])
    return finish(render(scene, turn(9, -14, 0), colour, 1.58, np.array([-0.22, -0.03])))


def coins():
    """three piles of gold coins, one taller than the next: more money on the table (the jump bid)"""
    r, h = 0.47, 0.135
    rng = np.random.default_rng(3)
    piles = [((-0.42, -0.28), 9), ((0.50, -0.16), 6), ((0.12, 0.62), 3)]
    at = [(x + rng.uniform(-0.035, 0.035), -0.80 + h * (k + 0.5), z + rng.uniform(-0.035, 0.035)) for (x, z), n in piles for k in range(n)]

    def scene(p):
        best = np.full(len(p), 9.0)
        for x, y, z in at:
            q = p - np.array([x, y, z])
            d = np.hypot(q[:, 0], q[:, 2])
            coin = plate(d - r, q[:, 1], h / 2, 0.028)
            best = np.minimum(best, np.maximum(coin, -plate(d - r * 0.80, q[:, 1] - h / 2, 0.016, 0.008)))  # (its raised rim)
        return best, np.zeros(len(p), int)

    def colour(p, m):
        base = np.empty((len(p), 3))
        base[:] = (0.96, 0.74, 0.30)
        return base, np.full(len(p), 0.52), np.full(len(p), 60.0)
    return finish(render(scene, turn(27, 0, 0), colour, 1.22, np.array([0.02, -0.10])))


def emblem():
    """a gavel over its block, inlaid with even lines from its outline inwards"""
    S = 1024
    m = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(m)

    def bar(cx, cy, w, h, deg, r):
        one = Image.new("L", (S, S), 0)
        ImageDraw.Draw(one).rounded_rectangle((cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2), r, fill=255)
        return one.rotate(deg, resample=Image.BICUBIC, center=(cx, cy))
    head, a = (400, 400), math.radians(45)
    parts = [bar(*head, 500, 250, 45, 24), bar(head[0] - 262 * math.cos(a), head[1] + 262 * math.sin(a), 130, 330, 45, 40),
             bar(head[0] + 262 * math.cos(a), head[1] - 262 * math.sin(a), 130, 330, 45, 40),
             bar(head[0] + 330 * math.cos(a), head[1] + 330 * math.sin(a), 640, 130, -45, 65), bar(330, 900, 540, 150, 0, 36)]
    out = np.zeros((S, S))
    for part in parts[::-1]:  # the lower ones first: each covers what is under it, with a gap round it
        f = np.asarray(part) > 127
        depth, cur = np.zeros((S, S)), Image.fromarray((f * 255).astype("uint8"))
        for step in range(1, 90):
            depth += np.asarray(cur) > 127
            cur = cur.filter(ImageFilter.MinFilter(3)) if step % 3 else cur.filter(ImageFilter.GaussianBlur(1)).filter(ImageFilter.MinFilter(3))
            if not (np.asarray(cur) > 127).any():
                break
        near = np.asarray(Image.fromarray((f * 255).astype("uint8")).filter(ImageFilter.MaxFilter(37))) > 127
        out[near] = 0
        out[f & ((depth - 1) % 40 < 24)] = 255
    img = Image.new("RGBA", (S, S), (112, 112, 116, 0))
    img.putalpha(Image.fromarray(out.astype("uint8")).filter(ImageFilter.GaussianBlur(1.5)))
    return img.resize((256, 256), Image.LANCZOS)


def sheet():
    """the bidders' list: a clipboard like the showroom's Description, its paper ruled for six, a box to tick on each line
    (the names and marks are the page's own). Drawn 176 x 188 (vspec_script.cpp's units), kept 512 x 512"""
    K = 8
    W, H = 176 * K, 188 * K
    rng = np.random.default_rng(4)

    def layer(draw):
        one = Image.new("L", (W, H), 0)
        draw(ImageDraw.Draw(one))
        return one

    def lay(img, mask, colour):
        fill = colour if isinstance(colour, Image.Image) else Image.new("RGB", (W, H), colour)
        over = fill.convert("RGBA")
        over.putalpha(mask)
        img.alpha_composite(over)

    def shade(img, mask, blur, dx, dy, dark):
        s = mask.filter(ImageFilter.GaussianBlur(blur * K)).point(lambda v: int(v * dark))
        s = s.transform((W, H), Image.AFFINE, (1, 0, -dx * K, 0, 1, -dy * K))
        lay(img, s, (0, 0, 0))

    def u(*box):
        return tuple(v * K for v in box)
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    board = layer(lambda d: d.rounded_rectangle(u(5, 7, 167, 180), 5 * K, fill=255))
    shade(img, board, 2.4, 2.2, 3.2, 0.62)
    # the board: brown pressed fibre, its lit edge
    grain = np.asarray(Image.fromarray((rng.random((H // 4, W // 4)) * 255).astype("uint8")).resize((W, H), Image.BICUBIC)).astype(float) / 255 - 0.5
    fall = np.linspace(1.10, 0.86, H)[:, None]
    fibre = np.clip(np.array([128, 84, 50])[None, None] * (fall * (1 + 0.22 * grain))[..., None], 0, 255).astype("uint8")
    lay(img, board, (178, 130, 88))
    lay(img, layer(lambda d: d.rounded_rectangle(u(5.8, 7.8, 167, 180), 4.6 * K, fill=255)), (70, 42, 24))
    lay(img, layer(lambda d: d.rounded_rectangle(u(5.8, 7.8, 166.2, 179.2), 4.4 * K, fill=255)), Image.fromarray(fibre))
    # a second sheet showing under the first, then the first
    for off, tone in ((1.2, 214), (0, 246)):
        paper = layer(lambda d: d.rectangle(u(11 + off, 16 + off, 161 + off, 173 + off), fill=255))
        shade(img, paper, 0.9, 0.5, 0.9, 0.45)
        lay(img, paper, Image.fromarray(np.clip(np.array([1.0, 0.992, 0.955])[None, None] * (tone * (1 - 0.05 * np.linspace(0, 1, H)[:, None] + 0.012 * grain))[..., None], 0, 255).astype("uint8")))
    d = ImageDraw.Draw(img)
    head = ImageFont.truetype("C:/Windows/Fonts/arialbd.ttf", round(11.5 * K))
    d.text(u(86, 35.5), "BIDDERS", font=head, fill=(38, 38, 44, 255), anchor="mm")
    d.line(u(17, 44, 155, 44), fill=(38, 38, 44, 255), width=round(0.9 * K))
    for i in range(6):
        y = 46 + 18 * i
        d.line(u(17, y + 17.6, 155, y + 17.6), fill=(150, 172, 200, 255), width=round(0.6 * K))
        d.rectangle(u(18, y + 3.5, 28, y + 13.5), outline=(60, 60, 68, 255), width=round(0.9 * K))
    d.text(u(17, 164), "Your reputation", font=ImageFont.truetype("C:/Windows/Fonts/arialbd.ttf", round(7.6 * K)), fill=(38, 38, 44, 255), anchor="lm")
    # the clip: a sprung steel plate over the paper's top, its rolled edge and rivets
    clip = layer(lambda d: (d.rounded_rectangle(u(56, 11, 116, 25), 3 * K, fill=255), d.rounded_rectangle(u(68, 3, 104, 18), 6 * K, fill=255)))
    clip = ImageChops.subtract(clip, layer(lambda d: d.rounded_rectangle(u(79, 6, 93, 11), 2.5 * K, fill=255)))
    shade(img, clip, 1.1, 0.8, 1.6, 0.6)
    ys = np.linspace(0, 188, H)
    steel = np.interp(ys, [3, 6, 9, 12, 14, 18, 21, 23, 25], [250, 205, 165, 225, 252, 190, 130, 215, 120])
    steel = steel[:, None] * (1 - 0.10 * np.abs(np.linspace(-1.5, 1.5, W))[None])
    lay(img, clip, Image.fromarray(np.clip(steel[..., None] * np.array([0.97, 0.985, 1.0]), 0, 255).astype("uint8")))
    edge = ImageChops.subtract(clip, clip.filter(ImageFilter.MinFilter(2 * (K // 2) + 1)))
    lay(img, edge.point(lambda v: v * 150 // 255), (70, 74, 82))
    d = ImageDraw.Draw(img)
    for x in (62, 110):
        d.ellipse(u(x - 2, 16, x + 2, 20), fill=(120, 124, 132, 255))
        d.ellipse(u(x - 1.7, 16.1, x + 1.3, 19.1), fill=(236, 239, 244, 255))
    return img.resize((512, 512), Image.LANCZOS)


def pen(strokes, colour):
    """a mark of a felt pen: strokes of points, thicker in the middle, 64 x 64"""
    S = 512
    m = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(m)
    for points in strokes:
        pts = np.array(points, float) * S
        for a, b in zip(pts[:-1], pts[1:]):
            for t in np.linspace(0, 1, 120):
                x, y = a + (b - a) * t
                w = S * (0.042 + 0.018 * math.sin(math.pi * t))
                d.ellipse((x - w, y - w, x + w, y + w), fill=255)
    img = Image.new("RGBA", (S, S), colour + (0,))
    img.putalpha(m.point(lambda v: v * 235 // 255))
    return img.resize((64, 64), Image.LANCZOS)


def tick():
    return pen([[(0.14, 0.52), (0.38, 0.82), (0.90, 0.10)]], (24, 52, 150))


def cross():
    return pen([[(0.16, 0.18), (0.50, 0.48), (0.84, 0.86)], [(0.86, 0.14), (0.52, 0.50), (0.14, 0.84)]], (190, 30, 28))


def main():
    text = "#pragma once\n// The Auction's pictures (assets/auction_*.png, by tools/auction_icons.py): PNG bytes\n"
    with ProcessPoolExecutor(6) as pool:
        pictures = [(name, pool.submit(draw)) for name, draw in (("auction_bid", paddle), ("auction_leave", door), ("auction_jump", coins), ("auction_emblem", emblem), ("auction_sheet", sheet), ("auction_tick", tick), ("auction_cross", cross))]
        pictures = [(name, made.result()) for name, made in pictures]
    for name, img in pictures:
        path = ROOT / "assets" / (name + ".png")
        img.save(path, optimize=True)
        data = path.read_bytes()
        rows = [", ".join(str(b) for b in data[i:i + 32]) for i in range(0, len(data), 32)]
        var = "k" + "".join(p.capitalize() for p in name.split("_")) + "Png"
        text += "inline constexpr unsigned char " + var + "[] = {\n" + ",\n".join(rows) + "\n};\n"
        print(name, len(data), "bytes")
    (ROOT / "src/hal/auction_icons.h").write_text(text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
