"""Rygar Edition's icon set: draws assets/rygar/<name>.png and packs their bytes in src/hal/rygar/icons.h.

One set for the event page, the dealer, the launcher and the settings. The shape carries the meaning, the colour only
supports it. Run after changing a drawing:  python3 -I tools/rygar_icons.py
"""
import io
import math
import pathlib

from PIL import Image, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parent.parent
N, K = 64, 8  # a picture's side, and how many times larger it is drawn
S = N * K
WHITE, INK = (245, 246, 250, 255), (22, 26, 34, 255)


def u(*v):
    return [x * S / 64 for x in v]


class Icon:
    def __init__(self, back=None):
        self.im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)
        if back:  # the event page's icons sit on a rounded plate
            self.d.rounded_rectangle(u(2, 2, 62, 62), int(S * 0.17), fill=back, outline=(255, 255, 255, 90), width=K)

    def line(self, *p, w=5, fill=WHITE):
        q = u(*p)
        self.d.line(q, fill=fill, width=int(w * K), joint="curve")
        r = w * K / 2
        for x, y in zip(q[::2], q[1::2]):
            self.d.ellipse([x - r, y - r, x + r, y + r], fill=fill)

    def poly(self, *p, fill=WHITE):
        self.d.polygon(u(*p), fill=fill)

    def disc(self, x, y, r, fill=WHITE):
        self.d.ellipse(u(x - r, y - r, x + r, y + r), fill=fill)

    def ring(self, x, y, r, w=5, fill=WHITE):
        self.d.ellipse(u(x - r, y - r, x + r, y + r), outline=fill, width=int(w * K))

    def png(self):
        out = self.im.resize((N, N), Image.LANCZOS)
        b = io.BytesIO()
        out.save(b, "PNG", optimize=True)
        return b.getvalue()


def cloud(i, y=0, fill=WHITE):
    i.disc(22, 30 + y, 10, fill), i.disc(35, 24 + y, 13, fill), i.disc(46, 32 + y, 8.5, fill)
    i.d.rounded_rectangle(u(12, 28 + y, 54.5, 40.5 + y), int(S * 0.09), fill=fill)


def qualifying():  # a stopwatch
    i = Icon((38, 74, 128, 255))
    i.ring(32, 36, 19), i.line(32, 12, 32, 17, w=6), i.line(26, 10, 38, 10), i.line(47, 19, 50, 22)
    i.line(32, 36, 41, 27, w=5), i.disc(32, 36, 3.5)
    return i


def standing():  # the start lights
    i = Icon((60, 64, 76, 255))
    i.d.rounded_rectangle(u(9, 20, 55, 44), int(S * 0.08), fill=INK, outline=WHITE, width=3 * K)
    for x in (20, 32, 44):
        i.disc(x, 32, 5, (236, 70, 56, 255))
    return i


def rolling():  # cars two by two behind a line, moving
    i = Icon((60, 64, 76, 255))
    for x in (12, 29):
        i.line(x, 18, x + 14, 32, w=6), i.line(x + 14, 32, x, 46, w=6)
    i.line(52, 15, 52, 49, w=6)
    return i


def mixed():  # some roll, some stand: the chevron over the lights
    i = Icon((60, 64, 76, 255))
    for x in (17, 32):
        i.line(x, 11, x + 9, 20, w=5), i.line(x + 9, 20, x, 29, w=5)
    i.line(49, 10, 49, 30, w=5)
    i.d.rounded_rectangle(u(11, 36, 53, 54), int(S * 0.07), fill=INK, outline=WHITE, width=int(2.5 * K))
    for x in (21, 32, 43):
        i.disc(x, 45, 4, (236, 70, 56, 255))
    return i


def penalty():  # a warning triangle
    i = Icon((196, 118, 20, 255))
    i.line(32, 12, 54, 49, w=5), i.line(54, 49, 10, 49, w=5), i.line(10, 49, 32, 12, w=5)
    i.line(32, 26, 32, 37, w=5.5), i.disc(32, 43.5, 3)
    return i


def disqualification():  # a black flag
    i = Icon((168, 34, 30, 255))
    i.line(16, 11, 16, 54, w=5)
    i.poly(18, 12, 51, 12, 45, 24, 51, 37, 18, 37, fill=INK)
    i.line(18, 12, 51, 12, w=2.5), i.line(51, 12, 45, 24, w=2.5), i.line(45, 24, 51, 37, w=2.5), i.line(51, 37, 18, 37, w=2.5)
    i.line(27, 19, 37, 30, w=4), i.line(37, 19, 27, 30, w=4)
    return i


def maybe(i):  # "?" in the corner: it may, or may not
    i.disc(48, 48, 15, INK), i.ring(48, 48, 15, w=2.5)
    i.d.arc(u(42.5, 38.5, 53.5, 49.5), 180, 90, fill=WHITE, width=4 * K)
    i.line(48, 48, 48, 51, w=4), i.disc(48, 56.5, 2.4)
    return i


def road(kind):  # the road ahead: grey, with puddles and drops, or white
    i = Icon({"dry": (112, 98, 78, 255), "wet": (40, 86, 130, 255), "snow": (104, 140, 172, 255)}[kind])
    i.poly(24, 11, 40, 11, 57, 54, 7, 54, fill={"dry": (58, 60, 66, 255), "wet": (26, 34, 48, 255), "snow": WHITE}[kind])
    line = (120, 142, 162, 255) if kind == "snow" else WHITE
    for y, h in ((14, 6), (25, 8), (39, 12)):
        w = 1 + (y - 11) * .045
        i.poly(32 - w, y, 32 + w, y, 32 + w + h * .04, y + h, 32 - w - h * .04, y + h, fill=line)
    if kind == "wet":
        for x, y, r in ((21, 44, 5.5), (43, 31, 4.5), (46, 48, 5)):
            blue = (150, 208, 255, 255)
            i.disc(x, y, r, blue), i.poly(x - r * .86, y - r * .5, x, y - r * 2.1, x + r * .86, y - r * .5, fill=blue)
    elif kind == "snow":
        for x, y, r in ((19, 45, 6.5), (44, 27, 5.5), (46, 46, 6.5)):
            for k in range(3):
                a = k * math.pi / 3 + math.pi / 2
                i.line(x - r * math.cos(a), y - r * math.sin(a), x + r * math.cos(a), y + r * math.sin(a), w=2.6, fill=(52, 96, 140, 255))
    return i


def later():  # what comes after
    i = Icon()
    for x in (14, 32):
        i.line(x, 14, x + 17, 32, w=8), i.line(x + 17, 32, x, 50, w=8)
    return i


def weather(kind):
    if kind.endswith("_maybe"):
        return maybe(weather(kind[:-6]))
    i = Icon({"clear": (58, 128, 190, 255), "clouds": (92, 116, 140, 255), "rain": (40, 86, 130, 255), "storm": (34, 52, 92, 255),
              "snow": (104, 140, 172, 255), "fog": (112, 122, 130, 255), "night": (24, 32, 66, 255), "sun_clouds": (58, 128, 190, 255), "night_clouds": (24, 32, 66, 255)}[kind])
    if kind == "clear":
        i.disc(32, 32, 11, (255, 214, 92, 255))
        for k in range(8):
            a = k * math.pi / 4
            i.line(32 + 17 * math.cos(a), 32 + 17 * math.sin(a), 32 + 22 * math.cos(a), 32 + 22 * math.sin(a), w=4, fill=(255, 214, 92, 255))
    elif kind == "night":
        i.disc(32, 32, 18, (240, 232, 190, 255)), i.disc(40, 27, 15, (24, 32, 66, 255))
    elif kind == "sun_clouds":
        i.disc(42, 21, 10, (255, 214, 92, 255)), cloud(i, 11)
    elif kind == "night_clouds":
        i.disc(41, 22, 12, (240, 232, 190, 255)), i.disc(46, 18, 10, (24, 32, 66, 255)), cloud(i, 11, (190, 198, 214, 255))
    elif kind == "clouds":
        cloud(i, 6)
    elif kind == "fog":
        cloud(i, -4)
        for y in (45, 53):
            i.line(14, y, 50, y, w=4)
    else:
        cloud(i, -5)
        for x in (20, 32, 44):
            if kind == "snow":
                i.disc(x, 45 + (x == 32) * 6, 3.4)
            else:
                i.line(x + 2, 42, x - 2, 53, w=4, fill=(150, 208, 255, 255))
        if kind == "storm":
            i.poly(35, 34, 25, 47, 31, 47, 27, 59, 41, 43, 34, 43, 39, 34, fill=(255, 214, 92, 255))
    return i


def best():  # a star
    i = Icon()
    p = []
    for r, fill in ((31, INK), (26, (255, 200, 40, 255))):
        p = []
        for k in range(10):
            a, q = -math.pi / 2 + k * math.pi / 5, r if k % 2 == 0 else r * 0.45
            p += [32 + q * math.cos(a), 34 + q * math.sin(a)]
        i.poly(*p, fill=fill)
    return i


def owned():  # a tick
    i = Icon()
    i.disc(32, 32, 28, (34, 120, 62, 255)), i.ring(32, 32, 28, w=3)
    i.line(19, 33, 28, 43, w=7), i.line(28, 43, 46, 22, w=7)
    return i


def no_cup():  # an empty place for a cup
    i = Icon()
    i.d.ellipse(u(19.5, 17, 44.5, 47), outline=(255, 255, 255, 130), width=int(4.5 * K))  # (shown wider than high, as GT4's cups)
    return i


def lock():  # a padlock
    i = Icon()
    i.ring(32, 24, 13, w=6), i.d.rounded_rectangle(u(14, 28, 50, 56), int(S * 0.07), fill=WHITE)
    i.disc(32, 40, 4, INK), i.line(32, 40, 32, 48, w=4, fill=INK)
    return i


def clutch():  # GT Auto's new clutch: its disc, the lining with its grooves, the hub's springs and the splines
    i = Icon()
    steel, dark, lining = (186, 192, 202, 255), (44, 48, 56, 255), (112, 92, 74, 255)
    i.disc(32, 32, 30, dark), i.disc(32, 32, 28.5, lining)
    for k in range(16):
        a = k * math.pi / 8 + 0.12
        i.line(32 + 18 * math.cos(a), 32 + 18 * math.sin(a), 32 + 29 * math.cos(a + 0.1), 32 + 29 * math.sin(a + 0.1), w=1.6, fill=dark)
    i.disc(32, 32, 19, dark), i.disc(32, 32, 17.5, steel)
    for k in range(6):
        a = k * math.pi / 3
        x, y, c, s = 32 + 12 * math.cos(a), 32 + 12 * math.sin(a), 3.6 * math.sin(a), 3.6 * math.cos(a)
        i.line(x - c, y + s, x + c, y - s, w=5.4, fill=dark), i.line(x - c, y + s, x + c, y - s, w=3.2, fill=(214, 60, 44, 255))
    i.disc(32, 32, 7, dark), i.disc(32, 32, 5.6, WHITE), i.disc(32, 32, 3.6, dark)
    return i


ICONS = {"qualifying": qualifying, "standing": standing, "rolling": rolling, "mixed": mixed, "penalty": penalty, "dq": disqualification,
         **{k: (lambda k=k: weather(k)) for k in ("clear", "clouds", "rain", "storm", "snow", "fog", "night", "sun_clouds", "night_clouds", "clouds_maybe", "rain_maybe", "snow_maybe")},
         **{f"road_{k}": (lambda k=k: road(k)) for k in ("dry", "wet", "snow")}, "later": later, "best": best, "owned": owned, "no_cup": no_cup, "lock": lock, "clutch": clutch}

if __name__ == "__main__":
    folder = ROOT / "assets/rygar"
    folder.mkdir(parents=True, exist_ok=True)
    out = ["#pragma once", "// Rygar Edition's icons (assets/rygar, by tools/rygar_icons.py): PNG bytes", "namespace hal::rygar", "{"]
    rows = []
    for name, draw in ICONS.items():
        data = draw().png()
        (folder / f"{name}.png").write_bytes(data)
        out += [f"inline constexpr unsigned char kIcon_{name}[] = {{", ",\n".join(", ".join(map(str, data[i:i + 32])) for i in range(0, len(data), 32)), "};"]
        rows.append(f'    {{ "{name}", kIcon_{name}, sizeof kIcon_{name} }},')
    out += ["struct Icon", "{", "    const char* name;", "    const unsigned char* png;", "    unsigned size;", "};", "inline constexpr Icon kIcons[] = {", *rows, "};", "}", ""]
    (ROOT / "src/hal/rygar/icons.h").write_text("\n".join(out), encoding="utf-8", newline="\n")
    print(len(ICONS), "icons")
