"""The Auction's pictures (docs/AUCTION.md), in the look of the showroom's buttons and the used car lots' year emblems:
a chrome gavel (Bid), a chrome U-turn arrow (Walk away), and a faint grey gavel for the list page's middle, as the lots
have their decade. Written to assets/auction_*.png and src/hal/auction_icons.h (their PNG bytes).

Run after changing it:  py -3 -I tools/auction_icons.py   (needs Pillow and numpy)
"""
import math
import pathlib

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parent.parent
S = 1024
CHROME = [(0, (110, 115, 125)), (0.15, (250, 251, 253)), (0.3, (185, 190, 198)), (0.48, (135, 140, 150)), (0.6, (255, 255, 255)),
          (0.76, (175, 180, 190)), (1, (85, 90, 98))]
WOOD = [(0, (70, 38, 20)), (0.3, (150, 92, 50)), (0.55, (112, 64, 32)), (0.8, (170, 110, 62)), (1, (64, 34, 18))]


def grad(stops, angle):
    ca, sa = math.cos(angle), math.sin(angle)
    X, Y = np.meshgrid(np.arange(S), np.arange(S))
    ts = [x * ca + y * sa for x, y in ((0, 0), (S, 0), (0, S), (S, S))]
    T = ((X * ca + Y * sa) - min(ts)) / (max(ts) - min(ts))
    out = np.zeros((S, S, 3))
    for c in range(3):
        out[..., c] = np.interp(T, [s[0] for s in stops], [s[1][c] for s in stops])
    return Image.fromarray(out.astype("uint8"))


def rot(pts, cx, cy, a):
    c, s = math.cos(a), math.sin(a)
    return [(cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c) for x, y in pts]


def shadow(mask, dx, dy, blur, alpha):
    sh = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    sh.putalpha(mask.filter(ImageFilter.GaussianBlur(blur)).point(lambda v: v * alpha // 255))
    return ImageChops.offset(sh, dx, dy)


def paint(out, mask, colour, outline=200):
    c = colour.convert("RGBA")
    c.putalpha(mask)
    out.alpha_composite(c)
    rim = ImageChops.subtract(mask, mask.filter(ImageFilter.MinFilter(21)))
    r = Image.new("RGBA", (S, S), (40, 42, 48, 0))
    r.putalpha(rim.point(lambda v: v * 140 // 255))
    out.alpha_composite(r)
    ol = ImageChops.subtract(mask.filter(ImageFilter.MaxFilter(9)), mask)
    o = Image.new("RGBA", (S, S), (30, 30, 34, 0))
    o.putalpha(ol.point(lambda v: v * outline // 255))
    out.alpha_composite(o)


def gavel_masks():
    """drawn level (the head across, the handle down from its middle), then turned so the head's left end comes down on
    the block below it"""
    cx, cy = 470, 370
    head = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(head)
    d.rounded_rectangle((cx - 225, cy - 95, cx + 225, cy + 95), 40, fill=255)
    for end in (-1, 1):  # the striking faces, a little wider
        x = cx + end * 235
        d.rounded_rectangle((x - 45, cy - 115, x + 45, cy + 115), 30, fill=255)
    band = Image.new("L", (S, S), 0)
    db = ImageDraw.Draw(band)
    for end in (-1, 1):
        x = cx + end * 150
        db.rectangle((x - 22, cy - 100, x + 22, cy + 100), fill=255)
    handle = Image.new("L", (S, S), 0)
    dh = ImageDraw.Draw(handle)
    dh.polygon([(cx - 40, cy), (cx + 40, cy), (cx + 30, cy + 470), (cx - 30, cy + 470)], fill=255)
    dh.ellipse((cx - 48, cy + 430, cx + 48, cy + 526), fill=255)
    head, band, handle = (m.rotate(40, resample=Image.BICUBIC, center=(cx, cy)) for m in (head, band, handle))
    block = Image.new("L", (S, S), 0)
    ImageDraw.Draw(block).rounded_rectangle((40, 690, 440, 790), 36, fill=255)
    return head, band, handle, block


def gavel():
    head, band, handle, block = gavel_masks()
    out = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    out.alpha_composite(shadow(block, 14, 20, 18, 150))
    paint(out, block, grad(WOOD, math.radians(80)), 170)
    out.alpha_composite(shadow(ImageChops.lighter(head, handle), 18, 28, 20, 190))
    paint(out, handle, grad(WOOD, math.radians(-50)), 190)
    paint(out, head, grad(CHROME, math.radians(130)))
    b = grad([(0, (200, 160, 70)), (0.45, (255, 230, 150)), (1, (150, 110, 40))], math.radians(130)).convert("RGBA")
    b.putalpha(ImageChops.multiply(band, head))
    out.alpha_composite(b)
    return out


def leave():
    """a thick arrow that turns back on itself, to the left"""
    m = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(m)
    cx, cy, R, w = 560, 470, 250, 120
    d.pieslice((cx - R, cy - R, cx + R, cy + R), -90, 90, fill=255)
    d.pieslice((cx - R + w, cy - R + w, cx + R - w, cy + R - w), -90, 90, fill=0)
    d.rectangle((330, cy + R - w, cx, cy + R), fill=255)          # the lower run back to the left
    d.rectangle((440, cy - R, cx, cy - R + w), fill=255)          # the upper run, from the left
    d.polygon([(130, cy + R - w / 2), (360, cy + R - w / 2 - 190), (360, cy + R - w / 2 + 190)], fill=255)  # the head, pointing left
    out = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    out.alpha_composite(shadow(m, 18, 28, 20, 190))
    paint(out, m, grad(CHROME, math.radians(70)))
    return out


def emblem():
    """the list page's faint picture: the gavel in grey lines, as the lots' 70s/80s/90s"""
    head, band, handle, block = gavel_masks()
    whole = ImageChops.lighter(ImageChops.lighter(head, handle), block)
    lines = ImageChops.subtract(whole.filter(ImageFilter.MaxFilter(31)), whole.filter(ImageFilter.MinFilter(15)))
    lines = ImageChops.lighter(lines, ImageChops.subtract(band.filter(ImageFilter.MaxFilter(15)), band.filter(ImageFilter.MinFilter(9))))
    out = Image.new("RGBA", (S, S), (150, 150, 152, 0))
    out.putalpha(lines.point(lambda v: v * 230 // 255))
    return out


pictures = [("auction_bid", gavel(), 128), ("auction_leave", leave(), 128), ("auction_emblem", emblem(), 256)]
text = "#pragma once\n// The Auction's pictures (assets/auction_*.png, by tools/auction_icons.py): PNG bytes\n"
for name, img, size in pictures:
    path = ROOT / "assets" / (name + ".png")
    img.resize((size, size), Image.LANCZOS).save(path, optimize=True)
    data = path.read_bytes()
    rows = [", ".join(str(b) for b in data[i:i + 32]) for i in range(0, len(data), 32)]
    var = "k" + "".join(p.capitalize() for p in name.split("_")) + "Png"
    text += "inline constexpr unsigned char " + var + "[] = {\n" + ",\n".join(rows) + "\n};\n"
    print(name, len(data), "bytes")
(ROOT / "src/hal/auction_icons.h").write_text(text, encoding="utf-8", newline="\n")
