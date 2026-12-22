"""The used car lots' Parts clipboard (docs/USED-CARS.md): a brown board with a steel clip, the dealer's printed sheet of
every part a lot's car can come with, and the pen's tick. What is on the car is the page's own (vspec_script.cpp, whose
units this is drawn in: 440 x 296). Written to assets/parts_sheet_l.png, parts_sheet_r.png, parts_tick.png and src/hal/parts_sheet.h.

Run after changing it:  py -3 -I tools/parts_sheet.py   (needs Pillow and numpy; a few seconds)
"""
import math
import pathlib

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
K = 5
W, H = 440 * K, 296 * K
INK, RULE, FAINT = (38, 38, 44, 255), (150, 172, 200, 255), (104, 104, 112, 255)
ENGINE = ["Engine tuning", "Port polishing", "Engine balancing", "Racing chip", "Intercooler", "Exhaust", "Clutch", "Flywheel"]
CHASSIS = ["Suspension", "Brakes", "Brake controller", "Limited-slip diff", "Gearbox", "Driveshaft", "Weight reduction", "Chassis"]


def layer(draw):
    one = Image.new("L", (W, H), 0)
    draw(ImageDraw.Draw(one))
    return one


def lay(img, mask, colour):
    over = (colour if isinstance(colour, Image.Image) else Image.new("RGB", (W, H), colour)).convert("RGBA")
    over.putalpha(mask)
    img.alpha_composite(over)


def shade(img, mask, blur, dx, dy, dark):
    s = mask.filter(ImageFilter.GaussianBlur(blur * K)).point(lambda v: int(v * dark))
    lay(img, s.transform((W, H), Image.AFFINE, (1, 0, -dx * K, 0, 1, -dy * K)), (0, 0, 0))


def u(*box):
    return tuple(v * K for v in box)


def rgb(a):
    return Image.fromarray(np.clip(a, 0, 255).astype("uint8"))


def font(name, size):
    return ImageFont.truetype("C:/Windows/Fonts/" + name, round(size * K))


def sheet():
    rng = np.random.default_rng(4)
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    grain = np.asarray(Image.fromarray((rng.random((H // 4, W // 4)) * 255).astype("uint8")).resize((W, H), Image.BICUBIC)).astype(float) / 255 - 0.5
    down = np.linspace(0, 1, H)[:, None]
    # the board: brown pressed fibre with a lit edge
    board = layer(lambda d: d.rounded_rectangle(u(5, 9, 431, 287), 6 * K, fill=255))
    shade(img, board, 2.4, 2.2, 3.2, 0.62)
    lay(img, board, (178, 130, 88))
    lay(img, layer(lambda d: d.rounded_rectangle(u(5.8, 9.8, 431, 287), 5.6 * K, fill=255)), (70, 42, 24))
    lay(img, layer(lambda d: d.rounded_rectangle(u(5.8, 9.8, 430.2, 286.2), 5.4 * K, fill=255)),
        rgb(np.array([128, 84, 50])[None, None] * ((1.10 - 0.24 * down) * (1 + 0.22 * grain))[..., None]))
    # a second sheet showing under the first, then the first
    for off, tone in ((1.4, 214), (0, 246)):
        paper = layer(lambda d: d.rectangle(u(14 + off, 18 + off, 421 + off, 279 + off), fill=255))
        shade(img, paper, 0.9, 0.5, 0.9, 0.45)
        lay(img, paper, rgb(np.array([1.0, 0.992, 0.955])[None, None] * (tone * (1 - 0.05 * down + 0.012 * grain))[..., None]))
    d = ImageDraw.Draw(img)
    title, head, body, small = font("arialbd.ttf", 12.5), font("arialbd.ttf", 9.6), font("arial.ttf", 10.6), font("arial.ttf", 9)

    def line(x0, y0, x1, y1, colour=RULE, wide=0.6):
        d.line(u(x0, y0, x1, y1), fill=colour, width=max(1, round(wide * K)))
    d.text(u(24, 41), "PARTS FITTED", font=title, fill=INK, anchor="lm")
    d.text(u(150, 42.5), "Car", font=small, fill=FAINT, anchor="lm")
    line(166, 48, 412, 48, FAINT, 0.5)
    # power and weight: as it left the factory, as it stands
    d.rectangle(u(24, 54, 412, 93), outline=INK, width=round(0.8 * K))
    d.rectangle(u(24, 54, 412, 65), fill=(222, 224, 226, 255), outline=INK, width=round(0.8 * K))
    line(24, 79, 412, 79, FAINT, 0.5)
    for x in (100, 204, 308):
        line(x, 54, x, 93, FAINT, 0.5)
    for x, word in ((152, "STOCK"), (256, "AS SOLD"), (360, "CHANGE")):
        d.text(u(x, 59.8), word, font=font("arialbd.ttf", 8.2), fill=INK, anchor="mm")
    d.text(u(30, 72.2), "Power", font=body, fill=INK, anchor="lm")
    d.text(u(30, 86.2), "Weight", font=body, fill=INK, anchor="lm")
    # the parts, a box to tick each
    for x, word, names in ((24, "ENGINE", ENGINE), (224, "CHASSIS & DRIVE", CHASSIS)):
        d.text(u(x, 103), word, font=head, fill=INK, anchor="lm")
        line(x, 109.5, x + 188, 109.5, INK, 0.9)
        for i, name in enumerate(names):
            y = 111 + 20 * i
            d.rectangle(u(x + 1, y + 4.5, x + 11, y + 14.5), outline=(60, 60, 68, 255), width=round(0.9 * K))
            d.text(u(x + 17, y + 10.5), name, font=body, fill=INK, anchor="lm")
            line(x, y + 19, x + 188, y + 19)
    # the clip: a sprung steel plate over the paper's top, its rolled edge and rivets
    clip = layer(lambda d: (d.rounded_rectangle(u(178, 12, 258, 27), 3 * K, fill=255), d.rounded_rectangle(u(195, 3, 241, 19), 6 * K, fill=255)))
    clip = ImageChops.subtract(clip, layer(lambda d: d.rounded_rectangle(u(209, 6, 227, 11.5), 2.7 * K, fill=255)))
    shade(img, clip, 1.1, 0.8, 1.6, 0.6)
    steel = np.interp(np.linspace(0, 296, H), [3, 6, 9, 13, 15, 19, 23, 25, 27], [250, 205, 165, 225, 252, 190, 130, 215, 120])
    steel = steel[:, None] * (1 - 0.10 * np.minimum(np.abs(np.linspace(-218, 222, W))[None] / 40, 1.5))
    lay(img, clip, rgb(steel[..., None] * np.array([0.97, 0.985, 1.0])))
    edge = ImageChops.subtract(clip, clip.filter(ImageFilter.MinFilter(2 * (K // 2) + 1)))
    lay(img, edge.point(lambda v: v * 150 // 255), (70, 74, 82))
    d = ImageDraw.Draw(img)
    for x in (185, 251):
        d.ellipse(u(x - 2, 17, x + 2, 21), fill=(120, 124, 132, 255))
        d.ellipse(u(x - 1.7, 17.1, x + 1.3, 20.1), fill=(236, 239, 244, 255))
    return img.resize((1024, 512), Image.LANCZOS)  # shown as two halves: one 1024 wide picture overruns the page's texture memory


def tick():
    """a felt pen's: thicker in the middle"""
    S = 512
    m = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(m)
    pts = np.array([(0.14, 0.52), (0.38, 0.82), (0.90, 0.10)]) * S
    for a, b in zip(pts[:-1], pts[1:]):
        for t in np.linspace(0, 1, 120):
            (x, y), w = a + (b - a) * t, S * (0.042 + 0.018 * math.sin(math.pi * t))
            d.ellipse((x - w, y - w, x + w, y + w), fill=255)
    img = Image.new("RGBA", (S, S), (24, 52, 150, 0))
    img.putalpha(m.point(lambda v: v * 235 // 255))
    return img.resize((64, 64), Image.LANCZOS)


def main():
    board = sheet()
    text = "#pragma once\n// The used car lots' Parts clipboard (assets/parts_sheet_*.png and parts_tick.png, by tools/parts_sheet.py): PNG bytes\n"
    for name, img in (("parts_sheet_l", board.crop((0, 0, 512, 512))), ("parts_sheet_r", board.crop((512, 0, 1024, 512))), ("parts_tick", tick())):
        path = ROOT / "assets" / (name + ".png")
        img.save(path, optimize=True)
        data = path.read_bytes()
        rows = [", ".join(str(b) for b in data[i:i + 32]) for i in range(0, len(data), 32)]
        text += "inline constexpr unsigned char k" + "".join(p.capitalize() for p in name.split("_")) + "Png[] = {\n" + ",\n".join(rows) + "\n};\n"
        print(name, len(data), "bytes")
    (ROOT / "src/hal/parts_sheet.h").write_text(text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
