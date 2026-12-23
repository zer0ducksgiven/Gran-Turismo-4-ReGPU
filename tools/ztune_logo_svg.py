#!/usr/bin/env python3
"""The Z-tune logo for dark backgrounds as a drawing, and the same with "Ultimate" as part of it: the launcher's titles of
these two experiences (wwwroot/ztune_title.svg, ztune_ultimate.svg). The letters are Anton's (SIL Open Font License), as in
assets/ztune_title_logo.png; a drawing stays sharp on any screen.

  python3 tools/ztune_logo_svg.py Anton-Regular.ttf        (needs fonttools; the font: github.com/google/fonts, ofl/anton)
"""
import sys
from pathlib import Path

from fontTools.misc.transform import Transform
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont

OUT = Path(__file__).resolve().parent.parent / "launcher/GT4Launcher/wwwroot"
PLATE, GAP, TOP, FOOT, SLANT = 66, 6, 2, 114, 0.2126 # (tan 12 degrees; a plate leans about its foot)
BLUE, RED = "#2563eb", "#dc2626"

font = TTFont(sys.argv[1])
glyphs, names = font.getGlyphSet(), font.getBestCmap()
_box = BoundsPen(glyphs)
glyphs[names[ord("Z")]].draw(_box)
SIZE, BASE = 98 / (_box.bounds[3] - _box.bounds[1]), 108 # (the capital is 98 high)


def letter(c, middle):
    """The letter's outline, its middle at `middle` halfway up the plate."""
    pen = BoundsPen(glyphs)
    glyphs[names[ord(c)]].draw(pen)
    left, _, right, top = pen.bounds
    high = min(1, 101 / (top * SIZE)) # (the dot of the i stays inside its plate)
    path = SVGPathPen(glyphs, ntos=lambda v: f"{v:.1f}".rstrip("0").rstrip("."))
    at = Transform(SIZE, 0, SLANT * SIZE * high, -SIZE * high, middle - (left + right) / 2 * SIZE + (FOOT - BASE) * SLANT, BASE)
    glyphs[names[ord(c)]].draw(TransformPen(path, at))
    return path.getCommands(), (right - left) * SIZE


def logo(words, name, title):
    plates, feet, letters, x = [], [], [], 2
    for word in words:
        for n, c in enumerate(word):
            if c == "-":
                letters.append(f"M{x + 12.5:.1f} 59h28l-4.2 20h-28Z")
                x += 32 + GAP
                continue
            wide = max(PLATE, letter(c, 0)[1] + 20)
            letters.append(letter(c, x + wide / 2)[0])
            lean = (FOOT - TOP) * SLANT
            plates.append(f"M{x + lean:.1f} {TOP}h{wide:.1f}L{x + wide:.1f} {FOOT}H{x:.1f}Z")
            feet.append(f'<path fill="{RED if n else BLUE}" d="M{x:.1f} {FOOT}h{wide:.1f}l-.9 4h-{wide:.1f}Z"/>')
            x += wide + GAP
        x += 24
    wide = x - 24 - GAP + (FOOT - TOP) * SLANT + 2
    (OUT / name).write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {wide:.0f} 120" width="{wide * 4:.0f}" height="480"><title>{title}</title>\n'
                            f'<path fill="#0b0a0a" fill-opacity=".62" stroke="#b9bac4" stroke-opacity=".8" d="{"".join(plates)}"/>\n{"".join(feet)}\n<path fill="#eceef2" d="{"".join(letters)}"/>\n</svg>\n')
    print(name, round(wide), "x 120")


logo(["Z-tune"], "ztune_title.svg", "Z-tune")
logo(["Z-tune", "Ultimate"], "ztune_ultimate.svg", "Z-tune Ultimate")
