"""The Auction's showroom (docs/AUCTION.md): the backdrop of a car's page, made as the game's own are (a wall of one
material, out of focus, over a floor with a pool of light): a heavy curtain, a polished stage, and the auctioneer's lectern
at the right. And what the car's paint reflects there. Written to assets/auction_hall.png, _lectern.png, _env.png and
src/hal/auction_hall.h (their PNG bytes).

Run after changing it:  py -3 -I tools/auction_hall.py   (needs Pillow and numpy; under a minute)
"""
import importlib.util
import io
import pathlib

import numpy as np
from PIL import Image, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("auction_icons", ROOT / "tools/auction_icons.py")
icons = importlib.util.module_from_spec(spec)
spec.loader.exec_module(icons)

W, H, K = 640, 438, 2       # the page's units; drawn at K times
FLOOR = 268                 # where the curtain meets the stage
rng = np.random.default_rng(11)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def blur(a, r):
    """a (h, w, n) picture blurred, its edges carried on"""
    k = int(3 * r) + 1
    g = np.exp(-0.5 * (np.arange(-k, k + 1) / r) ** 2)
    g /= g.sum()
    for axis in (0, 1):
        a = np.moveaxis(a, axis, 0)
        wide = np.concatenate([np.repeat(a[:1], k, 0), a, np.repeat(a[-1:], k, 0)])
        a = np.moveaxis(sum(g[i] * wide[i:i + a.shape[0]] for i in range(2 * k + 1)), 0, axis)
    return a


def curtain(x, y):
    """its colour before the light: folds of uneven widths, hanging straight, a little fuller at the foot"""
    u = x + 5 * np.sin(x / 71 + 1.3) + 3 * np.sin(x / 29) + (y / FLOOR) ** 3 * 2.5 * np.sin(x / 17)
    fold = lambda v: np.sin(2 * np.pi * u / 23 + 0.8 * np.sin(u / 60)) + 0.35 * np.sin(2 * np.pi * u / 11.3 + 1)
    n = -(fold(u + 0.5) * 0 + np.gradient(fold(u), axis=1) * K * 4.2)
    lit = np.clip((0.55 * n + 0.83) / np.sqrt(1 + n * n), 0, 1.2)
    deep = smooth(-1.25, 0.6, fold(u))       # the valleys are closed in
    sheen = np.clip(1 - np.abs(n - 0.75) / 0.5, 0, 1) ** 2 * 0.22  # velvet, along the turning edges
    v = lit * (0.30 + 0.70 * deep) + sheen
    return v[..., None] * np.array([0.36, 0.062, 0.078]) + sheen[..., None] * np.array([0.16, 0.08, 0.075])


def lectern():
    """walnut, a panel set into its front, a sloping top with a brass lamp"""
    def scene(p):
        t = (p[:, 1] + 1.15) / 1.9
        q = p.copy()
        q[:, 0] /= 0.80 + 0.20 * np.clip(t, 0, 1)
        body = icons.box(q - np.array([0, -0.22, 0]), (0.56, 0.98, 0.40), 0.03) * 0.8
        body = np.maximum(body, -icons.box(q - np.array([0, -0.18, 0.40]), (0.40, 0.72, 0.035), 0.01))
        foot = icons.box(p - np.array([0, -1.24, 0]), (0.64, 0.09, 0.50), 0.03)
        s = p - np.array([0, 0.86, 0])
        top = icons.box(s @ icons.turn(-20, 0, 0), (0.72, 0.055, 0.52), 0.025)
        disc = icons.plate(np.hypot(p[:, 0], p[:, 1] + 0.05) - 0.20, p[:, 2] - 0.385, 0.02, 0.01)
        arm = np.minimum(icons.capsule(p, (0.46, 0.85, -0.2), (0.46, 1.32, -0.2), 0.022, 0.022), icons.capsule(p, (0.46, 1.32, -0.2), (0.12, 1.42, 0.0), 0.022, 0.022))
        shade = icons.capsule(p, (-0.10, 1.40, 0.02), (0.30, 1.40, 0.02), 0.085, 0.085)
        glow = icons.capsule(p, (-0.06, 1.335, 0.05), (0.26, 1.335, 0.05), 0.05, 0.05)
        parts = np.stack([np.minimum(body, foot), top, np.minimum(np.minimum(disc, arm), shade), glow], 1)
        return parts.min(1), parts.argmin(1)

    def colour(p, m):
        base = icons.wood(p, 1, (0.25, 0.10, 0.045), (0.50, 0.23, 0.10))
        base = np.where((m == 1)[:, None], icons.wood(p, 0, (0.30, 0.13, 0.055), (0.58, 0.28, 0.13)), base)
        base = np.where((m == 2)[:, None], np.array([1.0, 0.80, 0.34]), base)
        base = np.where((m == 3)[:, None], np.array([1.0, 1.0, 0.92]), base)
        return base, np.choose(m, [0.07, 0.10, 0.65, -1.0]), np.choose(m, [40.0, 60.0, 60.0, 10.0])
    one = icons.render(scene, icons.turn(7, 24, 0), colour, 1.62, np.array([0.0, 0.05]))
    return one.crop(one.getbbox())


def hall():
    y, x = np.mgrid[0:H * K, 0:W * K] / K
    out = np.zeros((H * K, W * K, 3))
    warm = np.array([1.0, 0.86, 0.66])
    # the wall, lit from above by three spots, dark to the sides and the top
    light = 0.09 + 0.95 * np.exp(-((x - 318) / 165) ** 2 - ((y - 200) / 85) ** 2)
    for cx, w in ((130, 52), (318, 74), (520, 52)):
        wide = w * (0.45 + 0.75 * y / FLOOR)
        light += 0.24 * np.exp(-((x - cx) / wide) ** 2) * smooth(20, 190, y)
    wall = curtain(x, y) * light[..., None] * warm
    wall *= (1 - 0.60 * smooth(FLOOR - 16, FLOOR, y))[..., None]  # its foot, in its own shade
    wall = blur(wall, 2.4 * K)
    # the stage: dark boards running away from us, polished, so the curtain shows in them
    deep = np.clip((y - FLOOR) / (H - FLOOR), 0, 1)
    mirror = wall[np.clip((2 * FLOOR - y[:, 0] - 2) * K, 0, H * K - 1).astype(int)]
    mirror = blur(mirror, 7 * K)
    far = 1 / (0.22 + deep)                                      # how far away a row is
    across = (x - 320) * far / 26
    grain = 0.5 + 0.5 * np.sin(across * 9 + 3 * np.sin(across * 2.1)) * np.exp(-far / 5)
    seam = 1 - 0.35 * np.exp(-((across - np.round(across)) / (0.035 * np.sqrt(far))) ** 2) * smooth(0.02, 0.25, deep)
    board = 0.86 + 0.14 * np.sin(np.round(across) * 12.9)
    wood = (np.array([0.185, 0.115, 0.075])[None, None] * (0.82 + 0.18 * grain)[..., None]) * (seam * board)[..., None]
    pool = 0.09 + 2.5 * np.exp(-((x - 308) / 215) ** 2 - ((y - 314) / 33) ** 2) + 0.35 * np.exp(-((x - 308) / 330) ** 2 - ((y - 320) / 70) ** 2)
    floor = wood * pool[..., None] * warm * 1.05 + mirror * (0.42 * np.exp(-deep * 2.2))[..., None]
    floor += (0.16 * np.exp(-((x - 308) / 170) ** 2 - ((y - 312) / 20) ** 2))[..., None] * warm
    floor = blur(floor, 0.8 * K)
    edge = smooth(FLOOR - 3, FLOOR + 3, y)[..., None]            # (out of focus, as the wall is)
    out = wall * (1 - edge) + floor * edge
    # the lectern, its shadow and its picture in the floor
    one = lectern()
    h = 124
    w = round(one.width * h / one.height)
    left, foot = 533, 300
    one = one.resize((w * K, h * K), Image.LANCZOS)
    a = np.asarray(one).astype(float) / 255
    bright = smooth(0.55, 0.85, a[..., 1:2])                     # (brass and the lamp keep their own colour)
    a[..., :3] = a[..., :3] ** 1.15 * (np.array([1.02, 0.80, 0.62]) * (1 - bright) + np.array([1.9, 1.5, 0.95]) * bright)
    a[..., :3] *= (1.06 - 0.30 * np.linspace(0, 1, a.shape[1]))[None, :, None]

    def lay(img, part, top, much, soft):
        full = np.zeros((H * K, W * K, 4))
        rows = min(part.shape[0], H * K - top * K)
        full[top * K:top * K + rows, left * K:left * K + part.shape[1], :3] = part[:rows, :, :3] * part[:rows, :, 3:]
        full[top * K:top * K + rows, left * K:left * K + part.shape[1], 3] = part[:rows, :, 3]
        full = blur(full, soft * K)
        return img * (1 - full[..., 3:] * much) + full[..., :3] * much
    shade = np.exp(-(((x - left - w / 2 - 7) / (w * 0.62)) ** 2 + ((y - foot + 5) / 9) ** 2) ** 1.4)
    out *= (1 - 0.86 * shade)[..., None]
    flip = a[::-1].copy()
    flip[..., 3] *= np.linspace(1, 0, flip.shape[0])[:, None] ** 1.5
    out = lay(out, flip, foot - 3, 0.30, 2.2)
    out = lay(out, a, foot - h, 1.0, 0.75)
    glow = np.exp(-((x - left - w * 0.52) / 24) ** 2 - ((y - foot + h * 0.90) / 17) ** 2)
    out += glow[..., None] * np.array([0.30, 0.20, 0.09])
    # the corners fall away; the page's words are at the top left
    out *= (1 - 0.45 * smooth(0.55, 1.15, np.hypot((x - 320) / 320, (y - 235) / 235)))[..., None]
    out *= (0.55 + 0.45 * smooth(0, 110, y))[..., None]
    out = out.reshape(H, K, W, K, 3).mean((1, 3))
    out = 1 - np.exp(-1.25 * out)                                # (light, not paint: it never burns out)
    out = np.clip(out, 0, 1) ** (1 / 1.55)
    # the lectern's corner is a picture of its own over the other: 256 colours are too few for both
    return colours(out), colours(out[150:322, 512:640])


def colours(out):
    """256 of them, the steps between broken up by a little noise, as the game's own backdrops are"""
    noisy = np.clip(out * 255 + rng.normal(0, 1.1, out.shape[:2])[..., None] + rng.uniform(-0.5, 0.5, out.shape), 0, 255).astype("uint8")
    return Image.fromarray(noisy).quantize(256, kmeans=3)


def around():
    """what the paint reflects, all of it in one round picture, as the game's: up at the top, the floor below. Warm lamps in
    rows, a wide soft one over the car, the curtain round the sides, the stage's light"""
    S, k = 256, 4
    y, x = (np.mgrid[0:S * k, 0:S * k] + 0.5) / (S * k) * 2 - 1
    r = np.hypot(x, y)
    a = np.zeros((S * k, S * k, 3))
    soft = np.exp(-((x / 0.52) ** 4 + ((y + 0.60) / 0.16) ** 4))
    a += soft[..., None] * np.array([0.62, 0.56, 0.48])
    a += np.exp(-((x - 0.06) / 0.13) ** 2 - ((y + 0.64) / 0.07) ** 2)[..., None] * np.array([0.9, 0.85, 0.75])
    for cx in (-0.36, 0.42):
        a += np.exp(-((x - cx) / 0.10) ** 2 - ((y + 0.70) / 0.05) ** 2)[..., None] * np.array([0.7, 0.55, 0.36])
    sides = smooth(0.50, 0.74, np.abs(x)) * smooth(-0.55, -0.25, y) * (1 - smooth(0.02, 0.20, y))
    folds = 0.55 + 0.45 * np.sin(np.arctan2(y, np.abs(x)) * 34 + r * 5)
    a += (sides * folds)[..., None] * np.array([0.40, 0.09, 0.09])
    a += (np.exp(-((x / 0.44) ** 4 + ((y - 0.36) / 0.20) ** 4)) * 0.46)[..., None] * np.array([0.78, 0.50, 0.30])
    pic = Image.fromarray((np.clip(a, 0, 1) * 255).astype("uint8"))
    d = ImageDraw.Draw(pic)
    for row, ly in enumerate((-0.30, -0.22, -0.155, -0.10)):
        for i in range(-6, 7):
            px, py, s = (i * (0.115 - row * 0.020)), ly - 0.010 * i * i / 6, 0.010 - row * 0.0017
            d.ellipse([(v + 1) / 2 * S * k for v in (px - s, py - s, px + s, py + s)], fill=(255, 238, 205))
    out = np.asarray(pic).astype(float) / 255
    out = blur(out, 1.2 * k) * smooth(1.0, 0.95, r)[..., None]
    return colours(out.reshape(S, k, S, k, 3).mean((1, 3)))


if __name__ == "__main__":
    text = "#pragma once\n// The Auction's showroom (tools/auction_hall.py): PNG files\n"
    whole, corner = hall()
    for name, picture in (("Hall", whole), ("Lectern", corner), ("Env", around())):
        data = io.BytesIO()
        picture.save(data, "PNG", optimize=True)
        data = data.getvalue()
        (ROOT / f"assets/auction_{name.lower()}.png").write_bytes(data)
        rows = [",".join(map(str, data[i:i + 40])) for i in range(0, len(data), 40)]
        text += f"inline constexpr unsigned char kAuction{name}Png[] = {{\n" + ",\n".join(rows) + "\n};\n"
        print(name, picture.size, len(data))
    (ROOT / "src/hal/auction_hall.h").write_text(text, encoding="utf-8", newline="\n")
