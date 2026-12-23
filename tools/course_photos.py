"""The courses' photos (assets/courses, src/hal/course_photos.h) from screenshots taken in the game.

Usage: py -3 tools/course_photos.py picks.txt [course ...]   picks.txt: a line a course, "course screenshot.png [gamma]"
Each comes out 640x438, the size of GT4's own full-page pictures (the page stretches it over the screen; bigger ones
overrun the memory the menus have for pictures), in the 256 colours the game's pictures have.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parent.parent / "assets" / "courses"


def bright(im, gamma):
    """Behind a page a photo wants open shadows: dark ones are lifted (night ones less), and the bright parts made bright."""
    a = np.asarray(im, np.float32) / 255
    top = np.percentile(a.max(axis=2), 98)
    a = a * min(1.3, max(1.0, 0.92 / max(top, 0.1)))
    middle = float(np.median(a.max(axis=2)))
    a = np.clip(a, 0, None) ** (1 / (gamma or (min(1.5, max(1.0, 1 + (0.38 - middle) * 2)) if top > 0.5 else 1.2)))
    a = np.where(a > 0.8, 0.8 + 0.2 * np.tanh((a - 0.8) / 0.2), a)
    return Image.fromarray((a * 255 + 0.5).astype(np.uint8))


def palette(im):
    """256 colours by k-means, small strong colours (kerbs, signs) given their say, then dithered to."""
    a = np.asarray(im, np.float32).reshape(-1, 3)
    rng = np.random.default_rng(1)
    chroma = a.max(axis=1) - a.min(axis=1)
    p = 1 + (chroma / 40) ** 2
    pick = a[rng.choice(len(a), 24000, p=p / p.sum())]
    c = pick[rng.choice(len(pick), 256, replace=False)].copy()
    for _ in range(14):
        near = np.argmin((pick * pick).sum(1)[:, None] - 2 * pick @ c.T + (c * c).sum(1)[None], axis=1)
        n = np.bincount(near, minlength=256)
        s = np.stack([np.bincount(near, pick[:, k], 256) for k in range(3)], 1)
        c = np.where(n[:, None] > 0, s / np.maximum(n, 1)[:, None], pick[rng.integers(len(pick), size=256)]).astype(np.float32)
    pal = Image.new("P", (1, 1))
    pal.putpalette(np.clip(c + 0.5, 0, 255).astype(np.uint8).tobytes())
    return im.quantize(palette=pal, dither=Image.Dither.FLOYDSTEINBERG)


def main():
    only = set(sys.argv[2:])
    OUT.mkdir(parents=True, exist_ok=True)
    for line in Path(sys.argv[1]).read_text().splitlines():
        w = line.split()
        if len(w) < 2 or only and w[0] not in only:
            continue
        im = Image.open(w[1]).convert("RGB").resize((640, 438), Image.LANCZOS)
        palette(bright(im, float(w[2]) if len(w) > 2 else 0)).save(OUT / f"{w[0]}.png", optimize=True)
        print(w[0])


if __name__ == "__main__":
    main()
