#!/usr/bin/env python3
"""The pictures on the launcher's tiles (launcher/GT4Launcher/wwwroot/icons/*.svg), drawn new after the ones in GT4's own
menus: one real thing each, satin, lit from above, with a soft shadow to the lower right. All are 380 x 194, a tile's shape.
The lettering on the memory card is TeX Gyre Adventor's (assets/fonts, GUST Font License).

  python3 tools/launcher_icons.py        (needs fonttools)
"""
import pathlib

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.ttLib import TTFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "launcher/GT4Launcher/wwwroot/icons"
FONT = TTFont(ROOT / "assets/fonts/texgyreadventor-regular.otf")
GLYPHS, CMAP, EM = FONT.getGlyphSet(), FONT.getBestCmap(), FONT["head"].unitsPerEm


def words(text, x, y, size, fill, wide=1.0, more=""):
    out, k = [], size / EM
    for c in text:
        pen = SVGPathPen(GLYPHS)
        glyph = GLYPHS[CMAP[ord(c)]]
        glyph.draw(pen)
        if pen.getCommands():
            out.append(f'<path transform="translate({x:.1f} {y}) scale({k * wide:.5f} {-k:.5f})" d="{pen.getCommands()}"/>')
        x += glyph.width * k * wide
    return f'<g fill="{fill}" {more}>{"".join(out)}</g>'


def grad(name, stops, to=(0, 1), more=""):
    s = "".join(f'<stop offset="{a}" stop-color="{c}"/>' if len(r) == 0 else f'<stop offset="{a}" stop-color="{c}" stop-opacity="{r[0]}"/>' for a, c, *r in stops)
    return f'<linearGradient id="{name}" x1="0" y1="0" x2="{to[0]}" y2="{to[1]}" {more}>{s}</linearGradient>'


STEEL = grad("steel", [(0, "#f6f6f8"), (.42, "#c3c4ca"), (.55, "#9a9ba2"), (1, "#6c6d74")])
TUBE = grad("tube", [(0, "#7b7c83"), (.22, "#f4f4f7"), (.5, "#b9bac0"), (.8, "#7a7b82"), (1, "#55565c")], (1, 0))
DARK = grad("dark", [(0, "#4c4c51"), (.5, "#2c2c30"), (1, "#19191b")])


def icon(name, defs, body):
    shade = '<filter id="sh" x="-20%" y="-20%" width="150%" height="150%"><feDropShadow dx="4" dy="6" stdDeviation="5" flood-color="#000" flood-opacity=".5"/></filter>'
    (OUT / f"{name}.svg").write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 380 194" width="1140" height="582"><defs>{shade}{defs}</defs>\n<g filter="url(#sh)">{body}</g>\n</svg>\n', newline="\n")


OUT.mkdir(exist_ok=True)

# Play: the garage's door
slats = "".join(f'<rect x="88" y="{58 + i * 15.2:.1f}" width="204" height="14.2" fill="url(#slat)"/><rect x="88" y="{58 + i * 15.2:.1f}" width="204" height="1.6" fill="#fff" opacity=".28"/>' for i in range(8))
car = "M146 133q-4 0-4-5v-14q0-7 7-9l9-3 13-19q4-6 11-6h16q7 0 11 6l13 19 9 3q7 2 7 9v14q0 5-4 5h-3v9q0 3-3 3h-10q-3 0-3-3v-9h-50v9q0 3-3 3h-10q-3 0-3-3v-9zM169 101h42l-9-13q-2-3-6-3h-12q-4 0-6 3z"
icon("play", grad("lintel", [(0, "#8d8e94"), (.12, "#d9dade"), (.5, "#8f9096"), (1, "#54555a")]) + grad("post", [(0, "#77787e"), (.4, "#c6c7cc"), (1, "#5a5b60")], (1, 0)) + grad("slat", [(0, "#8a8b91"), (.55, "#66676d"), (1, "#434448")]) + grad("deep", [(0, "#000", .75), (.35, "#000", .12), (1, "#000", 0)]),
     f'<path d="M66 16h248q5 0 5 5v158h-258V21q0-5 5-5z" fill="url(#post)"/><path d="M66 16h248q5 0 5 5v27h-258V21q0-5 5-5z" fill="url(#lintel)"/><rect x="61" y="46" width="258" height="2.500" fill="#2b2b2e"/>'
     f'<rect x="82" y="52" width="216" height="127" fill="#1c1c1e"/>{slats}<path d="{car}" fill="#232326" fill-rule="evenodd" opacity=".82"/><path d="{car}" transform="translate(0 1.800)" fill="none" stroke="#fff" stroke-width="1.200" opacity=".16"/>'
     f'<circle cx="153" cy="117" r="5" fill="#d8d9dd" opacity=".75"/><circle cx="229" cy="117" r="5" fill="#d8d9dd" opacity=".75"/><rect x="82" y="52" width="216" height="60" fill="url(#deep)"/>')

# Saves: a memory card, and the arrow that puts it in
icon("saves", DARK + grad("face", [(0, "#47474c"), (.35, "#2f2f33"), (1, "#1f1f22")], (.5, 1)) + grad("side", [(0, "#232326"), (1, "#0b0b0c")]) + grad("arrow", [(0, "#ff5d8a", .1), (.4, "#ff6f98"), (1, "#ff9dba")], (1, 0)),
     '<g transform="matrix(1 .16 0 1 0 -28)">'
     '<path d="M254 21l13-7q5 0 5 5v140q0 4-3 6l-15 10z" fill="url(#side)"/><path d="M139 21l12-8h116l-13 8z" fill="#5d5d63"/><g fill="#000" opacity=".55"><path d="M262 118h9v4h-9zM262 126h9v4h-9zM262 134h9v4h-9z"/></g>'
     '<rect x="136" y="20" width="120" height="155" rx="6" fill="url(#face)"/><rect x="137.200" y="21.200" width="117.600" height="152.600" rx="5" fill="none" stroke="#fff" stroke-opacity=".16" stroke-width="1.600"/>'
     '<g fill="#0e0e10"><circle cx="148" cy="33" r="4.500"/><circle cx="244" cy="33" r="4.500"/></g><g fill="#a9aab1"><circle cx="148" cy="34" r="3"/><circle cx="244" cy="34" r="3"/></g><path d="M196 29l15 9h-30z" fill="#8b8c94"/>'
     + words("8", 161, 88, 58, "#b9c1d2") + words("MB", 197, 88, 27, "#b9c1d2") + words("MEMORY CARD", 161, 105, 12.500, "#9aa1b0", .84) + "</g>"
     '<path d="M96 141h70v-19l50 34-50 34v-19H96l14-15z" fill="url(#arrow)"/><path d="M166 122l50 34" stroke="#ffd3e0" stroke-width="2" opacity=".8"/>')


# Options: four of the menu's own tiles
def tile(x, y, what):
    return f'<g transform="translate({x} {y})"><rect width="92" height="70" rx="3.500" fill="url(#plate)"/><path d="M0 9V3.500Q0 0 3.500 0h85Q92 0 92 3.500V9z" fill="#2c241e"/><rect y="50" width="92" height="20" rx="3" fill="#d6d6db" opacity=".55"/>{what}</g>'


screen = '<rect x="23" y="18" width="46" height="32" rx="3" fill="url(#steel)"/><rect x="27" y="22" width="38" height="24" fill="url(#glass)"/><path d="M46 28v12M40 34h12" stroke="#fff" stroke-width="2.600"/>'
speaker = '<circle cx="42" cy="37" r="21" fill="#2a2a2d"/><circle cx="42" cy="37" r="17.500" fill="url(#steel)"/><circle cx="42" cy="37" r="13.500" fill="#4a4a4f"/><circle cx="42" cy="37" r="6.500" fill="url(#steel)"/><path d="M60 45V20l12-4v24" fill="none" stroke="#fff" stroke-width="3.400"/><path d="M60 24l12-4" stroke="#fff" stroke-width="5"/><ellipse cx="56.500" cy="46" rx="5.500" ry="4.200" fill="#fff"/><ellipse cx="68.500" cy="41" rx="5.500" ry="4.200" fill="#6fdc3c"/>'
helmet = '<path d="M25 42q-3-25 20-26 23 0 23 22v9q0 5-5 5H34q-7 0-9-10z" fill="url(#helm)"/><path d="M45 16q-6 9-4 17l27-1q-1-15-23-16z" fill="#d8333c"/><path d="M40 16q-7 8-5 18" stroke="#fff" stroke-width="3" fill="none"/><path d="M39 31q15-3 29 0v9q-14 4-26 1-4-4-3-10z" fill="#17171a"/><path d="M42 33q12-2 24 0" stroke="#9fc3ea" stroke-width="2" fill="none" opacity=".9"/>'
photo = '<rect x="21" y="17" width="50" height="34" rx="2" fill="#17171a"/><path d="M25 21h42v26H25z" fill="url(#sky)"/><path d="M25 38l12-6 11 4 19-5v16H25z" fill="#7d6a4b"/><path d="M34 42l7-4h12l6 4v3H34z" fill="#26262a"/><path d="M38 11l22 10-22 10z" fill="#5fd235" stroke="#fff" stroke-width="1.600"/>'
icon("options", STEEL + grad("plate", [(0, "#bcbcc2"), (.5, "#98989f"), (1, "#8a8a91")]) + grad("glass", [(0, "#5a7484"), (1, "#22303a")]) + grad("helm", [(0, "#5b86e6"), (.6, "#2546a4"), (1, "#152a6b")]) + grad("sky", [(0, "#4f8fd6"), (.6, "#cfe2f2"), (1, "#cfe2f2")]),
     '<g transform="matrix(1 .07 0 1 0 -13)">' + tile(94, 20, screen) + tile(194, 20, speaker) + tile(94, 98, helmet) + tile(194, 98, photo) + "</g>")

# Exit: the sign over the door
icon("exit", grad("sign", [(0, "#14b32a"), (.48, "#079a1c"), (.52, "#0a8a1b"), (1, "#2fc23b")]) + grad("rim", [(0, "#f4f5f4"), (1, "#8f9691")]) + grad("shine", [(0, "#fff", .5), (1, "#fff", .06)]),
     '<rect x="82" y="38" width="216" height="118" rx="13" fill="url(#rim)"/><rect x="87" y="43" width="206" height="108" rx="9" fill="url(#sign)"/>'
     '<g transform="translate(134 45) scale(1.100)" fill="none" stroke="#effaf0" stroke-linecap="round" stroke-linejoin="round"><circle cx="63" cy="14" r="8.500" fill="#effaf0" stroke="none"/><path d="M55 32L46 53" stroke-width="15"/><path d="M57 29l13 12 16-1" stroke-width="8"/><path d="M53 28l-17 1-9 13" stroke-width="8"/><path d="M48 55l14 12 9 19" stroke-width="10.500"/><path d="M45 55l-6 19-22 1" stroke-width="10.500"/></g>'
     '<path d="M87 95V52q0-9 9-9h188q9 0 9 9v38q-100 14-206 5z" fill="url(#shine)" opacity=".5"/>')

# Z-tune: the first letter of its logo
icon("ztune", grad("black", [(0, "#3a3a3e"), (.5, "#17171a"), (1, "#050506")]) + grad("white", [(0, "#ffffff"), (1, "#c9cbd2")]),
     '<g transform="translate(116 9) scale(1.480)"><path d="M25.800 2h66L68 114H2z" fill="url(#black)" stroke="#d5d6dc" stroke-width="1.600"/><path d="M2 109h67l-1.100 7H.500z" fill="#2f6bff"/><path fill="url(#white)" d="M14.700 103 18.500 87 54.200 27H33.900L37.700 10H78.700L75 26.500 38.800 87H60.700L56.900 103Z"/></g>')

# Mods: a piston on its rod
icon("mods", STEEL + TUBE + grad("hole", [(0, "#222226"), (1, "#5f6067")]),
     '<g transform="rotate(38 190 97)"><path d="M180 78h20l7 62h-34z" fill="url(#tube)"/><path d="M186.500 84h7l2.500 48h-12z" fill="#3b3c41" opacity=".55"/><circle cx="190" cy="152" r="25" fill="url(#tube)"/><circle cx="190" cy="152" r="25" fill="none" stroke="#fff" stroke-opacity=".5" stroke-width="1.500"/><circle cx="190" cy="152" r="14" fill="url(#hole)"/><circle cx="190" cy="152" r="14" fill="none" stroke="#e9eaee" stroke-width="2"/>'
     '<path d="M157 17q0-7 33-7t33 7v60q0 6-8 6h-7q-3-9-18-9t-18 9h-7q-8 0-8-6z" fill="url(#tube)"/><ellipse cx="190" cy="17" rx="33" ry="7" fill="#e6e7eb"/><ellipse cx="190" cy="17.500" rx="25" ry="4.500" fill="#b4b5bc"/>'
     '<g fill="none" stroke-width="4.500"><path d="M157 31q33 10 66 0M157 41q33 10 66 0M157 51q33 10 66 0" stroke="#3a3b40"/><path d="M157 34q33 10 66 0M157 44q33 10 66 0M157 54q33 10 66 0" stroke="#fff" stroke-width="1.200" opacity=".55"/></g><circle cx="190" cy="67" r="6.500" fill="url(#hole)" stroke="#e9eaee" stroke-width="1.500"/></g>')

# Report a bug: a ladybird
legs = "M160 66l-26-12-7-16M150 98l-32 2-12 14M156 128l-26 14-5 18"
icon("report", DARK + '<radialGradient id="wing" cx=".34" cy=".26" r=".95"><stop offset="0" stop-color="#ff7a63"/><stop offset=".35" stop-color="#e02a22"/><stop offset=".8" stop-color="#a30f12"/><stop offset="1" stop-color="#6d080b"/></radialGradient>' + grad("gloss", [(0, "#fff", .75), (1, "#fff", 0)]),
     f'<g transform="rotate(24 190 97)"><g fill="none" stroke="#1d1d20" stroke-width="7" stroke-linecap="round" stroke-linejoin="round"><path d="{legs}"/><path d="{legs}" transform="translate(380 0) scale(-1 1)"/><path d="M178 30q-4-14-16-17M202 30q4-14 16-17" stroke-width="4.500"/></g>'
     '<path d="M162 46q0-24 28-24t28 24v12h-56z" fill="url(#dark)"/><ellipse cx="173" cy="38" rx="6" ry="7.500" fill="#e9eaee"/><ellipse cx="207" cy="38" rx="6" ry="7.500" fill="#e9eaee"/>'
     '<path d="M190 48c38 0 53 26 53 58 0 40-28 70-53 70s-53-30-53-70c0-32 15-58 53-58z" fill="url(#wing)"/><path d="M190 48c19 0 32 6 40 17-22 9-58 9-80 0 8-11 21-17 40-17z" fill="url(#dark)"/>'
     '<path d="M190 70v106" stroke="#2a0506" stroke-width="3.500"/><g fill="#17171a"><circle cx="164" cy="92" r="10"/><circle cx="216" cy="92" r="10"/><circle cx="159" cy="124" r="9"/><circle cx="221" cy="124" r="9"/><circle cx="175" cy="149" r="8"/><circle cx="205" cy="149" r="8"/></g>'
     '<path d="M146 98c2-16 11-27 27-31 7 2-1 9-7 17s-9 22-15 26-6-5-5-12z" fill="url(#gloss)"/></g>')

# Update: a tray, and what comes down into it
icon("update", STEEL + grad("amber", [(0, "#ffe09a"), (.45, "#f3b23a"), (.55, "#dd9418"), (1, "#b87208")]),
     '<path d="M96 112h36v34h116v-34h36v52q0 14-14 14H110q-14 0-14-14z" fill="url(#steel)"/><path d="M97.500 164v-50.500h33v34h119v-34h33" fill="none" stroke="#fff" stroke-opacity=".6" stroke-width="1.600"/>'
     '<path d="M166 14h48q4 0 4 4v52h30q6 0 2 5l-55 58q-5 5-10 0l-55-58q-4-5 2-5h30V18q0-4 4-4z" fill="url(#amber)"/><path d="M164 70V18q0-2.500 2.500-2.500h47" fill="none" stroke="#fff" stroke-opacity=".75" stroke-width="2"/>')


# Campaigns: a cup, won over a career
icon("campaigns", DARK + grad("gold", [(0, "#8a5a06"), (.24, "#ffe9a6"), (.46, "#eab43a"), (.74, "#b57a0e"), (1, "#6f4603")], (1, 0)) + grad("lip", [(0, "#fff3c4"), (1, "#c58a14")]),
     '<g fill="none" stroke="url(#gold)" stroke-width="12"><path d="M147 36h-22q-8 0-7 10 4 36 46 44M233 36h22q8 0 7 10-4 36-46 44"/></g>'
     '<path d="M140 20h100q0 62-28 86-9 8-12 12v24q2 9 18 13h-56q16-4 18-13v-24q-3-4-12-12-28-24-28-86z" fill="url(#gold)"/>'
     '<ellipse cx="190" cy="20" rx="50" ry="8.500" fill="url(#lip)"/><ellipse cx="190" cy="21" rx="41" ry="5" fill="#8a5a06"/>'
     '<path d="M156 30q2 50 22 74" fill="none" stroke="#fff" stroke-width="4" stroke-linecap="round" opacity=".55"/>'
     '<path d="M147 154h86l8 24H139z" fill="url(#dark)"/><path d="M152 154h76v-7q0-4-4-4h-68q-4 0-4 4z" fill="url(#gold)"/><rect x="167" y="160" width="46" height="11" rx="1.500" fill="url(#lip)"/>')

# the memory cards of Saves, upright: with a GT4 save, with a Spec II one, and empty (no label)
def card(name, label):
    body = (f'<path d="M110 14l7 5v131l-7 6z" fill="#0b0b0c"/><rect x="18" y="10" width="93" height="146" rx="6" fill="url(#face)"/><rect x="19" y="11" width="91" height="144" rx="5" fill="none" stroke="#fff" stroke-opacity=".2" stroke-width="1.400"/>'
            '<path d="M64.500 17l11 6.500h-22z" fill="#7d7e86"/><g fill="#0e0e10"><circle cx="28" cy="21" r="3.600"/><circle cx="101" cy="21" r="3.600"/></g><g fill="#9b9ca3"><circle cx="28" cy="21.800" r="2.300"/><circle cx="101" cy="21.800" r="2.300"/></g>'
            f'<path d="M24 32h81v98h-81z" fill="#000" opacity=".22"/>{label}<path d="M18 138h93" stroke="#000" stroke-opacity=".5" stroke-width="1.500"/><path d="M18 139.500h93" stroke="#fff" stroke-opacity=".1"/>')
    shade = '<filter id="sh" x="-20%" y="-20%" width="150%" height="150%"><feDropShadow dx="3" dy="4" stdDeviation="3.500" flood-color="#000" flood-opacity=".5"/></filter>'
    defs = shade + grad("face", [(0, "#4a4a4f"), (.35, "#303034"), (1, "#1f1f22")], (.5, 1)) + grad("paper", [(0, "#fbfaf6"), (1, "#d3d2cd")]) + grad("amber", [(0, "#ffcf6b"), (1, "#d38a12")]) + grad("red", [(0, "#e8443a"), (1, "#9c1614")])
    (OUT / f"{name}.svg").write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 134 168" width="536" height="672"><defs>{defs}</defs>\n<g filter="url(#sh)">{body}</g>\n</svg>\n', newline="\n")


def paper(band, what):
    return f'<rect x="27" y="35" width="75" height="92" rx="2.500" fill="url(#paper)"/><path d="M27 52V37.500q0-2.500 2.500-2.500h70q2.500 0 2.500 2.500V52z" fill="url(#{band})"/>{what}<path d="M35 108h59M35 117h40" stroke="#8d8c88" stroke-width="1.800"/>'


card("card_gt4", paper("amber", f'<g transform="translate(64.500 80) scale(.56) translate(-190 -110)"><path d="{car}" fill="#2a2a2d" fill-rule="evenodd"/><g fill="#fbfaf6"><circle cx="153" cy="117" r="5"/><circle cx="229" cy="117" r="5"/></g></g>'))
card("card_specii", paper("red", words("II", 53.500, 96, 44, "#2a2a2d")))
card("card_empty", '<rect x="27" y="35" width="75" height="92" rx="2.500" fill="none" stroke="#fff" stroke-opacity=".16" stroke-width="1.400" stroke-dasharray="5 4"/>')
