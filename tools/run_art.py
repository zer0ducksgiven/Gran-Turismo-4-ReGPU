"""The challenge run's flat pictures: the scenes of its pop-ups, the ways and rings of its map, and where the map's stops stand.
Written to assets/run/*.png and src/hal/run_art.h (their bytes, and the places).

Run after changing one:  py -3 tools/run_art.py   (needs Pillow, and Microsoft Edge to draw the scenes)
"""
import math
import pathlib
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "assets/run"
EDGE = "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe"
W, H = 960, 440  # a scene (drawn at half of it on the 640 x 480 page)

# ---- the scenes
def car(x, y, s=1.0, body="#c8372d", flip=False, dead=False, glass="#26323f"):
    dark = "#00000030"
    f = -1 if flip else 1
    lamp = "#8a8a80" if dead else "#ffe9a8"
    crack = '<path d="M150 -78 l10 14 -8 8 12 16" stroke="#fff" stroke-width="2.5" fill="none"/>' if dead else ""
    return f'''<g transform="translate({x} {y}) scale({s * f} {s})"><ellipse cx="0" cy="4" rx="178" ry="11" fill="#00000045"/>
<path d="M-168 -14 C-172 -44 -164 -58 -140 -62 L-104 -66 C-80 -100 -58 -112 -12 -112 C40 -112 62 -98 92 -66 L138 -58 C162 -54 170 -42 169 -14 Z" fill="{body}"/>
<path d="M-168 -14 C-170 -30 -169 -36 -167 -42 L168 -42 C170 -34 170 -26 169 -14 Z" fill="{dark}"/>
<path d="M-90 -66 C-70 -92 -52 -101 -16 -101 L-16 -66 Z" fill="{glass}"/><path d="M-6 -101 C36 -101 54 -90 76 -66 L-6 -66 Z" fill="{glass}"/>
<path d="M-70 -72 L-46 -97 L-32 -99 L-58 -72 Z" fill="#ffffff30"/><path d="M10 -72 L28 -98 L40 -96 L24 -72 Z" fill="#ffffff30"/>
<path d="M-11 -64 L-11 -18" stroke="{dark}" stroke-width="3"/><rect x="4" y="-54" width="18" height="5" rx="2.5" fill="{dark}"/>
<path d="M150 -52 L167 -44 L166 -34 L146 -38 Z" fill="{lamp}"/><rect x="-168" y="-50" width="12" height="14" rx="3" fill="#7d1510"/>{crack}
<g fill="#17181b"><circle cx="-100" cy="-14" r="31"/><circle cx="104" cy="-14" r="31"/></g><g fill="#c9ccd1"><circle cx="-100" cy="-14" r="18"/><circle cx="104" cy="-14" r="18"/></g>
<g stroke="#6c7076" stroke-width="4"><path d="M-116 -14h32M-100 -30v32M88 -14h32M104 -30v32"/></g></g>'''


def person(x, y, s, coat, legs="#23262d", skin="#e6b48e", hat="", arm="", head=""):
    return f'''<g transform="translate({x} {y}) scale({s})"><ellipse cx="0" cy="3" rx="44" ry="7" fill="#00000040"/>
<path d="M-24 0 L-20 -92 L20 -92 L26 0 L6 0 L1 -66 L-6 0 Z" fill="{legs}"/><path d="M-34 -88 C-36 -150 -30 -172 0 -174 C30 -172 36 -150 34 -88 Z" fill="{coat}"/>
{arm}<rect x="-8" y="-186" width="16" height="18" fill="{skin}"/><circle cx="0" cy="-202" r="22" fill="{skin}"/>{head}{hat}</g>'''


def hills(c1, c2, y=300):
    return f'<path d="M0 {y} Q180 {y - 90} 380 {y - 30} T760 {y - 50} T960 {y - 20} V440 H0Z" fill="{c1}"/><path d="M0 {y + 30} Q240 {y - 20} 520 {y + 20} T960 {y} V440 H0Z" fill="{c2}"/>'


def road(y=352, c="#43474f"):
    dashes = "".join(f'<rect x="{i * 120 - 20}" y="{y + 50}" width="64" height="7" rx="3" fill="#ffffffb0"/>' for i in range(9))
    return f'<rect y="{y}" width="960" height="{440 - y}" fill="{c}"/><rect y="{y}" width="960" height="5" fill="#ffffff40"/>{dashes}'


def sky(a, b, c=None):
    return f'<defs><linearGradient id="s" x2="0" y2="1"><stop offset="0" stop-color="{a}"/><stop offset="{0.8 if c is None else 0.55}" stop-color="{b}"/>{"" if c is None else f"<stop offset=\'1\' stop-color=\'{c}\'/>"}</linearGradient></defs><rect width="960" height="440" fill="url(#s)"/>'


def check(x, y, n, m, q, a="#17181b", b="#f2f2f2"):
    return "".join(f'<rect x="{x + i * q}" y="{y + j * q}" width="{q + .4}" height="{q + .4}" fill="{a if (i + j) & 1 else b}"/>' for i in range(n) for j in range(m))


def barn(inside):
    boards = "".join(f'<path d="M{x} 130V352" stroke="#00000022" stroke-width="3"/>' for x in range(330, 760, 26))
    return (sky("#f6c667", "#fbe6b3") + '<circle cx="150" cy="120" r="46" fill="#fff4cf"/>' + hills("#b9a25a", "#93853f") +
            f'<path d="M300 352V176L390 92H680L770 176V352Z" fill="#a63a2b"/><path d="M280 182L386 82H684L790 182L772 192L678 104H392L298 192Z" fill="#5d2119"/>{boards}'
            '<rect x="418" y="190" width="236" height="162" fill="#1c1310"/>' + inside +
            '<path d="M418 190L366 202V360L418 352Z" fill="#8a2e22"/><path d="M366 202L418 352M366 360L418 190" stroke="#efe3cf" stroke-width="7"/><path d="M654 190L706 202V360L654 352Z" fill="#8a2e22"/><path d="M706 202L654 352M706 360L654 190" stroke="#efe3cf" stroke-width="7"/>'
            '<rect x="506" y="112" width="60" height="46" fill="#efe3cf"/><rect x="513" y="119" width="46" height="32" fill="#1c1310"/><rect y="352" width="960" height="88" fill="#8a7a3b"/><path d="M418 352H654L760 440H300Z" fill="#a8975a"/>')


cap = '<path d="M-24 -208 C-24 -232 24 -232 24 -208 L34 -204 L24 -201 H-24 Z" fill="{}"/>'
SCENES = {
    "barn": barn('<g opacity=".55">' + car(536, 350, 0.62, "#6d7f86", dead=True) + '</g><path d="M418 190H654L600 352H470Z" fill="#ffdf8a" opacity=".10"/>') +
            person(236, 404, 0.95, "#3d6b8f", "#33507a", hat='<path d="M-40 -212H40L24 -222L18 -240H-18L-24 -222Z" fill="#d9b25a"/>', arm='<path d="M28 -150L78 -176" stroke="#3d6b8f" stroke-width="17" stroke-linecap="round"/><circle cx="82" cy="-178" r="10" fill="#e6b48e"/>'),
    "police": sky("#152238", "#3b5b86", "#e0925c") + hills("#1f2f47", "#182437") + road() + car(236, 404, 1.0, "#f1f3f5") + '<path d="M75 372H398V390H75Z" fill="#1f4fa8"/>' +
              '<g transform="translate(232 288)"><rect x="-36" y="-14" width="34" height="16" rx="5" fill="#e23a30"/><rect x="2" y="-14" width="34" height="16" rx="5" fill="#2f7df0"/><circle cx="-20" cy="-8" r="70" fill="#e23a30" opacity=".18"/><circle cx="20" cy="-8" r="70" fill="#2f7df0" opacity=".18"/></g>' +
              car(796, 404, 1.0, "#d9a21b") + person(530, 414, 1.12, "#22345c", "#1a2745", hat=cap.format("#16213d"), arm='<path d="M-28 -148L-62 -204" stroke="#22345c" stroke-width="18" stroke-linecap="round"/><circle cx="-65" cy="-212" r="13" fill="#f5f5f5"/><path d="M26 -146L44 -108" stroke="#22345c" stroke-width="17" stroke-linecap="round"/><rect x="34" y="-116" width="26" height="34" rx="3" fill="#fff7d6"/><path d="M39 -106h16M39 -99h16M39 -92h10" stroke="#777" stroke-width="2"/>', head='<rect x="-21" y="-208" width="42" height="9" rx="4" fill="#15181d"/>'),
    "coin": sky("#241a33", "#5a3353", "#b9534a") + '<g fill="#140f1f"><path d="M0 352V190H90V140H170V230H250V110H330V260H420V352Z"/><path d="M600 352V210H680V150H770V240H850V120H960V352Z"/></g>' +
            "".join(f'<rect x="{x}" y="{y}" width="12" height="16" fill="#ffd77a" opacity=".8"/>' for x, y in ((20, 210), (52, 240), (110, 170), (268, 140), (296, 190), (276, 240), (700, 180), (736, 220), (870, 150), (910, 200), (890, 260))) + road(352, "#33303f") +
            person(300, 414, 1.2, "#efe9df", "#d8d0c2", hat='<path d="M-42 -212H42L25 -220L20 -238C8 -246 -8 -246 -20 -238L-25 -220Z" fill="#efe9df"/><path d="M-23 -219H23V-226H-22Z" fill="#8c1f28"/>', arm='<path d="M-6 -172L0 -110L6 -172Z" fill="#8c1f28"/><path d="M28 -150L74 -176" stroke="#efe9df" stroke-width="17" stroke-linecap="round"/><circle cx="82" cy="-182" r="11" fill="#e6b48e"/>', head='<path d="M-9 -194Q0 -188 10 -195" stroke="#7a4a34" stroke-width="3" fill="none"/>') +
            '<path d="M400 186Q470 40 540 150" stroke="#ffe08a" stroke-width="4" stroke-dasharray="3 13" stroke-linecap="round" fill="none"/><circle cx="480" cy="92" r="46" fill="#ffd34d"/><circle cx="480" cy="92" r="46" fill="none" stroke="#b98410" stroke-width="6"/><circle cx="480" cy="92" r="32" fill="none" stroke="#b98410" stroke-width="3"/><text x="480" y="107" font-family="Georgia" font-weight="bold" font-size="42" fill="#b98410" text-anchor="middle">Cr</text>' + car(720, 404, 1.08, "#2d6f86", True),
    "insurance": sky("#7fb4d6", "#d8ecf4") + '<g fill="#fff" opacity=".85"><ellipse cx="180" cy="84" rx="80" ry="24"/><ellipse cx="230" cy="66" rx="50" ry="26"/><ellipse cx="760" cy="104" rx="90" ry="22"/><ellipse cx="716" cy="86" rx="46" ry="24"/></g>' + hills("#8fbf8a", "#6ea46f") + road() +
                 '<path d="M388 232C400 120 760 120 772 232C742 214 710 214 692 232C664 212 612 212 580 232C548 212 500 212 468 232C450 214 418 214 388 232Z" fill="#2f6fc0"/><path d="M580 136C520 150 480 190 468 232C500 212 548 212 580 232C612 212 664 212 692 232C680 190 640 150 580 136Z" fill="#4c8ee0"/><path d="M580 128V310" stroke="#3b3f47" stroke-width="7"/>' + car(580, 404, 1.12, "#d8463a") +
                 person(222, 414, 1.15, "#3a4252", "#2b303c", arm='<path d="M-7 -172L0 -108L7 -172Z" fill="#fff"/><path d="M-3 -168L0 -122L4 -168Z" fill="#c0392b"/><path d="M28 -150L62 -128" stroke="#3a4252" stroke-width="17" stroke-linecap="round"/><g transform="translate(58 -168) rotate(8)"><rect width="50" height="64" rx="3" fill="#fffdf2"/><path d="M9 14h32M9 24h32M9 34h22" stroke="#9aa0a8" stroke-width="3"/><circle cx="36" cy="49" r="8" fill="#c0392b"/></g>', head='<path d="M-22 -206C-22 -230 22 -230 22 -206C10 -216 -10 -216 -22 -206Z" fill="#4b3322"/><circle cx="-8" cy="-202" r="6" fill="none" stroke="#222" stroke-width="2.5"/><circle cx="9" cy="-202" r="6" fill="none" stroke="#222" stroke-width="2.5"/>'),
    "wallet": sky("#9ccbd8", "#eef3dc") + hills("#8bb07a", "#6b9560", 250) + '<path d="M0 300H960V440H0Z" fill="#4a4e57"/><path d="M0 300H960V312H0Z" fill="#d8d3c4"/><path d="M0 312H960V322H0Z" fill="#a39d8c"/>' + car(806, 306, 0.72, "#3f7d4f", True) +
              '<ellipse cx="410" cy="406" rx="170" ry="16" fill="#00000050"/><g transform="translate(410 330) rotate(-7)"><path d="M-120 -44L-70 -96L10 -70L-44 -34Z" fill="#6fae6a"/><path d="M-88 -52L-30 -104L54 -74L-8 -36Z" fill="#8ccb84"/><path d="M-30 -84L6 -74" stroke="#4d8a4d" stroke-width="5"/><path d="M-150 -40Q-150 -52 -138 -52H132Q146 -52 146 -40V58Q146 70 134 70H-138Q-150 70 -150 58Z" fill="#7a4526"/><path d="M-150 -14Q0 8 146 -14V58Q146 70 134 70H-138Q-150 70 -150 58Z" fill="#935632"/><path d="M-140 60H136" stroke="#d9a878" stroke-width="3" stroke-dasharray="9 7"/><rect x="84" y="-8" width="66" height="34" rx="8" fill="#7a4526"/><circle cx="106" cy="9" r="8" fill="#e2c15a"/></g>',
    "won": sky("#16304f", "#3f77a8", "#ffd08a") + '<path d="M0 262H960V352H0Z" fill="#28384c"/>' + "".join(f'<circle cx="{(i * 53) % 960}" cy="{274 + (i * 37) % 62}" r="11" fill="{["#d9604f", "#e8c15a", "#7fb0d6", "#e9e3d6", "#77b27a"][i % 5]}"/>' for i in range(70)) + '<rect y="334" width="960" height="18" fill="#e9ebee"/>' + road() +
           car(470, 408, 1.35, "#c8372d") + '<path d="M150 60V352" stroke="#e9ebee" stroke-width="12"/><path d="M810 60V352" stroke="#e9ebee" stroke-width="12"/>' + check(150, 50, 22, 2, 30) +
           "".join(f'<rect x="{(i * 97) % 940}" y="{120 + (i * 61) % 170}" width="11" height="7" transform="rotate({i * 47} {(i * 97) % 940} {120 + (i * 61) % 170})" fill="{["#ffd34d", "#ff7a5c", "#8fd0ff", "#fff"][i % 4]}"/>' for i in range(46)),
    "lost": sky("#2a3340", "#6d7885", "#a9adb0") + "".join(f'<path d="M{(i * 71) % 980} {(i * 43) % 330}l-9 30" stroke="#dfe7ee" stroke-width="2.5" opacity=".5"/>' for i in range(70)) + hills("#3d4853", "#323b45") + road(352, "#30343b") +
            '<g transform="translate(676 404)"><ellipse cx="0" cy="4" rx="210" ry="11" fill="#00000050"/><path d="M-200 -58H60V-26H-200Z" fill="#8d949c"/><path d="M60 -26V-132H128L168 -84L188 -76V-26Z" fill="#e3a21a"/><path d="M78 -118H122L150 -84H78Z" fill="#26323f"/><rect x="82" y="-146" width="30" height="13" rx="4" fill="#ff9e2c"/><circle cx="97" cy="-140" r="40" fill="#ff9e2c" opacity=".22"/><path d="M40 -58L-130 -158" stroke="#c9ced4" stroke-width="13" stroke-linecap="round"/><path d="M-130 -158V-112" stroke="#23262b" stroke-width="5"/><g fill="#17181b"><circle cx="-150" cy="-14" r="30"/><circle cx="-84" cy="-14" r="30"/><circle cx="126" cy="-14" r="30"/></g><g fill="#b9bdc3"><circle cx="-150" cy="-14" r="14"/><circle cx="-84" cy="-14" r="14"/><circle cx="126" cy="-14" r="14"/></g></g>' +
            '<g transform="rotate(-13 372 396)">' + car(372, 384, 1.02, "#7f5a50", dead=True, glass="#3a424b") + '</g>',
    "boss": '<defs><radialGradient id="g" cx=".5" cy=".42" r=".75"><stop offset="0" stop-color="#ffdf86"/><stop offset=".42" stop-color="#c2701e"/><stop offset="1" stop-color="#2a1420"/></radialGradient></defs><rect width="960" height="440" fill="url(#g)"/>' + "".join(f'<path d="M480 190L{480 + 900 * math.cos(math.radians(a - 4)):.0f} {190 + 900 * math.sin(math.radians(a - 4)):.0f}L{480 + 900 * math.cos(math.radians(a + 4)):.0f} {190 + 900 * math.sin(math.radians(a + 4)):.0f}Z" fill="#fff3c4" opacity=".16"/>' for a in range(0, 360, 20)) +
            '<path d="M0 376H960V440H0Z" fill="#221821"/>' + check(0, 376, 48, 1, 20) + car(480, 384, 1.35, "#b6202c") + '<g transform="translate(480 150)"><path d="M-92 44L-112 -48L-54 -4L0 -78L54 -4L112 -48L92 44Z" fill="#ffd34d"/><path d="M-92 44H92V64H-92Z" fill="#e0a21c"/><g fill="#fff3c4"><circle cx="-112" cy="-52" r="11"/><circle cx="0" cy="-84" r="13"/><circle cx="112" cy="-52" r="11"/></g><g fill="#c0392b"><circle cx="0" cy="54" r="7"/><circle cx="-48" cy="54" r="6"/><circle cx="48" cy="54" r="6"/></g></g>',
    "over": sky("#20242c", "#3b414c") + '<rect y="340" width="960" height="100" fill="#585d66"/><path d="M130 340V80H830V340Z" fill="#2a2e36"/>' + "".join(f'<path d="M130 {y}H830" stroke="#1f2329" stroke-width="5"/>' for y in range(100, 200, 20)) + '<path d="M130 80H830V96H130Z" fill="#7d838d"/><path d="M480 96L300 340H700Z" fill="#ffe7a6" opacity=".17"/><ellipse cx="480" cy="372" rx="230" ry="30" fill="#ffe7a6" opacity=".16"/><circle cx="480" cy="104" r="13" fill="#fff3c4"/><path d="M270 384C300 366 350 374 380 388C340 400 296 398 270 384Z" fill="#23262c" opacity=".7"/>' +
            '<g transform="translate(620 372)"><path d="M-22 -4L22 -4L14 -58H-14Z" fill="#e8702a"/><path d="M-19 -24H19L16 -38H-16Z" fill="#fff"/><rect x="-32" y="-6" width="64" height="8" rx="3" fill="#c95a1c"/></g><g transform="translate(226 318)"><rect x="-54" y="-54" width="108" height="66" rx="5" fill="#a8322a"/><path d="M-54 -34H54M-54 -14H54" stroke="#7c211b" stroke-width="4"/><g fill="#d9dde2"><rect x="-13" y="-48" width="26" height="5"/><rect x="-13" y="-28" width="26" height="5"/><rect x="-13" y="-8" width="26" height="5"/></g></g>',
    "scrap": sky("#8fa3ad", "#dcd9c8") + hills("#9b9276", "#7f775f", 290) + "".join(car(x, y, 0.62, c, f, True, "#4a5055") for x, y, c, f in ((250, 372, "#8a5a3b", 0), (470, 374, "#6b7d78", 1), (690, 372, "#93805a", 0), (360, 306, "#7a4a42", 0), (580, 308, "#5f6f80", 1), (470, 242, "#8c8156", 0))) +
             '<path d="M830 440V60H852V440Z" fill="#d39b22"/><path d="M560 60H880V82H560Z" fill="#d39b22"/><path d="M600 82V122" stroke="#23262b" stroke-width="6"/><path d="M560 122H640L626 148H574Z" fill="#c0392b"/><rect y="384" width="960" height="56" fill="#6f684f"/>',
}


def stand(y, full, seed=3):  # a grandstand, with people or without
    out = f'<path d="M40 {y - 170}L920 {y - 170}L960 {y - 196}H0Z" fill="#b8322a"/><path d="M60 {y - 170}V{y}M330 {y - 170}V{y}M630 {y - 170}V{y}M900 {y - 170}V{y}" stroke="#e4e6ea" stroke-width="9"/>'
    colours = ["#d9604f", "#e8c15a", "#7fb0d6", "#f0eadb", "#77b27a", "#c98bb8"]
    for r in range(5):
        top = y - 132 + r * 27
        out += f'<rect x="0" y="{top + 12}" width="960" height="16" fill="{"#5b6675" if r & 1 else "#6a7687"}"/>'
        for i in range(37):
            x, k = 14 + i * 26 + (r & 1) * 13, (i * 7 + r * 5 + seed) % 11
            if full:
                out += f'<path d="M{x - 9} {top + 16}C{x - 9} {top - 2} {x + 9} {top - 2} {x + 9} {top + 16}Z" fill="{colours[(i * 5 + r * 3) % 6]}"/><circle cx="{x}" cy="{top - 5}" r="7" fill="{["#e6b48e", "#c98f68", "#f0c9a6"][k % 3]}"/>'
                if not k:
                    out += f'<path d="M{x + 8} {top + 6}L{x + 17} {top - 24}" stroke="#e9ebee" stroke-width="3"/><path d="M{x + 17} {top - 26}l24 7l-20 9z" fill="#ffd34d"/>'
            elif i % 2 == 0:
                out += f'<path d="M{x - 8} {top + 14}V{top - 1}H{x + 8}V{top + 14}Z" fill="#3e6fa3"/>'
    return out


def rain(n, colour="#dfe7ee", opacity=.5):
    return "".join(f'<path d="M{(i * 71) % 980} {(i * 43) % 420}l-10 32" stroke="{colour}" stroke-width="2.5" opacity="{opacity}"/>' for i in range(n))


def tyre(x, y, r, rim="#c9ccd1"):
    return f'<circle cx="{x}" cy="{y}" r="{r}" fill="#1b1c20"/><circle cx="{x}" cy="{y}" r="{r * .62}" fill="{rim}"/><circle cx="{x}" cy="{y}" r="{r * .2}" fill="#5b5f66"/>' + "".join(f'<circle cx="{x + r * .42 * math.cos(math.radians(a)):.1f}" cy="{y + r * .42 * math.sin(math.radians(a)):.1f}" r="{r * .1}" fill="#5b5f66"/>' for a in range(0, 360, 72))


def crate(x, y, w, h, big):
    d = w * .22
    return f'<ellipse cx="{x + w / 2 + d / 2}" cy="{y + 4}" rx="{w * .72}" ry="12" fill="#00000045"/><path d="M{x} {y - h}L{x + d} {y - h - d * .7}H{x + w + d}L{x + w} {y - h}Z" fill="#dcb271"/><path d="M{x + w} {y - h}L{x + w + d} {y - h - d * .7}V{y - d * .7}L{x + w} {y}Z" fill="#a5753c"/><rect x="{x}" y="{y - h}" width="{w}" height="{h}" fill="#c9965a"/>' + \
        "".join(f'<path d="M{x} {y - h + h * k / 4}H{x + w}" stroke="#8a5f30" stroke-width="3"/>' for k in (1, 2, 3)) + f'<path d="M{x + 7} {y - h + 7}H{x + w - 7}V{y - 7}H{x + 7}Z" fill="none" stroke="#a5753c" stroke-width="14"/><path d="M{x + w * .43} {y}V{y - h}L{x + w * .43 + d} {y - h - d * .7}H{x + w * .57 + d}L{x + w * .57} {y - h}V{y}Z" fill="#c8342b"/>' + \
        f'<g transform="translate({x + w / 2 + d / 2} {y - h - d * .35}) scale({.9 if big else .6})"><path d="M0 0C-60 -60 -92 -14 0 0C60 -60 92 -14 0 0Z" fill="#e0483d" stroke="#9c231c" stroke-width="4"/><circle r="11" fill="#9c231c"/></g>'


SCENES.update({
    "shop": sky("#8fc4de", "#e6f1ee") + '<rect y="120" width="960" height="232" fill="#d8cdb8"/><rect y="104" width="960" height="26" fill="#8c2a22"/><path d="M60 180H470V352H60Z" fill="#2b3440"/>' + "".join(tyre(x, y, 34, "#7d838d") for x, y in ((112, 236), (190, 236), (268, 236), (346, 236), (424, 236), (112, 314), (190, 314), (268, 314))) +
            '<rect x="60" y="140" width="410" height="42" rx="4" fill="#ffd34d"/><text x="265" y="171" font-family="Arial" font-weight="bold" font-size="32" fill="#1b1c20" text-anchor="middle">TYRES</text><path d="M560 352V200H740V352Z" fill="#6f5a43"/><rect x="576" y="216" width="148" height="70" fill="#a9d3e2"/>' + road(352, "#5b606a") +
            car(520, 408, 1.25, "#2f6fc0") + '<g transform="translate(528 352) rotate(-5)"><rect x="-54" y="-20" width="108" height="42" rx="8" fill="#ffd34d" stroke="#1b1c20" stroke-width="4"/><text y="11" font-family="Arial" font-weight="bold" font-size="25" fill="#1b1c20" text-anchor="middle">TYRES</text></g>' +
            person(820, 416, 1.15, "#c8372d", "#2b303c", hat=cap.format("#ffd34d"), arm='<path d="M-28 -148L-78 -132" stroke="#c8372d" stroke-width="17" stroke-linecap="round"/><circle cx="-84" cy="-131" r="10" fill="#e6b48e"/>'),
    "friend": '<rect width="960" height="440" fill="#39424f"/><path d="M0 340H960V440H0Z" fill="#6a6f78"/><path d="M0 340H960" stroke="#2a313b" stroke-width="6"/><rect x="50" y="60" width="520" height="150" rx="6" fill="#a5794c"/>' +
              "".join(f'<g transform="translate({x} 135) rotate({a})"><rect x="-7" y="-46" width="14" height="92" rx="6" fill="#d4d8dd"/><circle cy="-50" r="17" fill="#d4d8dd"/><circle cy="-56" r="8" fill="#a5794c"/></g>' for x, a in ((104, 0), (158, 0), (212, 0))) + '<path d="M268 100H352V122H268ZM304 122H318V188H304Z" fill="#c0392b"/><path d="M400 96L520 96L520 108L400 118Z" fill="#d4d8dd"/><rect x="380" y="92" width="34" height="30" rx="6" fill="#e2a52c"/>' + tyre(452, 164, 30) +
              '<path d="M480 40L380 0H580Z" fill="#23262b"/><path d="M480 40L200 440H800Z" fill="#ffe7a6" opacity=".12"/>' + car(300, 404, 1.15, "#8a939d", dead=True) + '<g transform="translate(700 390)"><rect x="-86" y="-64" width="172" height="70" rx="5" fill="#c8372d"/><path d="M-86 -40H86" stroke="#8a221b" stroke-width="5"/><rect x="-18" y="-50" width="36" height="14" rx="3" fill="#ffd34d"/><path d="M-60 -64C-60 -104 60 -104 60 -64" stroke="#23262b" stroke-width="9" fill="none"/></g>' +
              person(850, 416, 1.2, "#3f6f9d", "#2f4f73", hat=cap.format("#2f4f73"), arm='<path d="M-28 -150L-70 -186" stroke="#3f6f9d" stroke-width="18" stroke-linecap="round"/><circle cx="-76" cy="-192" r="11" fill="#e6b48e"/>'),
    "raffle": sky("#3b1d4a", "#8a3560", "#e8a14e") + '<path d="M0 0H960V34' + "".join(f'Q{960 - 40 - i * 80} 84 {960 - 80 - i * 80} 34' for i in range(12)) + 'Z" fill="#c8342b"/>' + "".join(f'<circle cx="{40 + i * 80}" cy="{92 + (i % 2) * 8}" r="9" fill="#ffe08a"/><circle cx="{40 + i * 80}" cy="{92 + (i % 2) * 8}" r="22" fill="#ffe08a" opacity=".2"/>' for i in range(12)) +
              '<path d="M150 392H810L860 440H100Z" fill="#6f4526"/><rect x="150" y="372" width="660" height="22" fill="#935e35"/>' + car(480, 374, 1.45, "#e3b12c") + '<path d="M462 210H498V372H462Z" fill="#c8342b"/><path d="M328 300H640V322H328Z" fill="#c8342b"/><path d="M480 212C380 120 330 196 480 212C580 120 630 196 480 212Z" fill="#e0483d" stroke="#8a221b" stroke-width="5"/><circle cx="480" cy="210" r="17" fill="#8a221b"/>' +
              "".join(f'<rect x="{(i * 97) % 940}" y="{120 + (i * 61) % 230}" width="11" height="7" transform="rotate({i * 47} {(i * 97) % 940} {120 + (i * 61) % 230})" fill="{["#ffd34d", "#ff7a5c", "#8fd0ff", "#fff"][i % 4]}"/>' for i in range(40)),
    "crowd": sky("#69aede", "#d9eef6") + stand(330, True) + '<rect y="326" width="960" height="26" fill="#e9ebee"/>' + check(0, 330, 53, 1, 18) + road() + car(260, 410, 1.05, "#c8372d") + car(700, 410, 1.05, "#2f6fc0"),
    "empty": sky("#7e8a97", "#c5ccd2") + stand(330, False) + '<rect y="326" width="960" height="26" fill="#cfd3d8"/>' + road(352, "#4b5058") + car(640, 410, 1.05, "#8d6a3a") + '<g transform="translate(250 398) rotate(-14)"><path d="M-26 -16L26 -22L30 14L-22 20Z" fill="#f2f0e6"/><path d="M-16 -8L18 -12M-15 0L20 -4M-14 8L10 5" stroke="#9aa0a8" stroke-width="3"/></g><path d="M250 380q30 -20 60 0t60 0" stroke="#e9ebee" stroke-width="3" fill="none" opacity=".6"/>',
    "flat": sky("#e8a45c", "#f8dfae") + hills("#a9875a", "#8d6f48") + road(352, "#4d4a4c") + '<g transform="rotate(4 430 404)">' + car(430, 402, 1.3, "#3f7d4f", True) + '</g><path d="M520 408C520 396 610 394 616 408L610 416H526Z" fill="#1b1c20"/><g transform="translate(262 330)"><path d="M-40 70H44L36 60H-32Z" fill="#c0392b"/><path d="M0 60L-22 28L4 0L28 28Z" fill="none" stroke="#c0392b" stroke-width="9"/></g>' + tyre(720, 384, 40) +
            '<path d="M820 412L856 340L892 412Z" fill="none" stroke="#d8342a" stroke-width="13" stroke-linejoin="round"/><path d="M856 366V386" stroke="#1b1c20" stroke-width="7"/><circle cx="856" cy="398" r="4.5" fill="#1b1c20"/>',
    "storm": sky("#1f2a38", "#4d5c6c", "#83909a") + hills("#33414c", "#283540", 290) + '<g fill="#141c26">' + "".join(f'<ellipse cx="{x}" cy="{y}" rx="{r}" ry="{r * .42}"/>' for x, y, r in ((80, 60, 170), (280, 36, 200), (520, 66, 210), (760, 34, 210), (930, 72, 150), (400, 100, 150), (660, 104, 160), (180, 112, 130))) + '</g><path d="M612 130L566 214H600L560 300L660 194H620L664 130Z" fill="#ffe98a"/><path d="M612 130L566 214H600L560 300L660 194H620L664 130Z" fill="none" stroke="#fff8d8" stroke-width="3"/>' + rain(90) + road(352, "#2d333c") +
             '<ellipse cx="180" cy="420" rx="120" ry="9" fill="#8fa3b5" opacity=".6"/><ellipse cx="760" cy="428" rx="150" ry="8" fill="#8fa3b5" opacity=".6"/>' + car(400, 406, 1.15, "#d8463a") + '<path d="M590 340L960 300V412L590 368Z" fill="#fff6c0" opacity=".20"/>',
    "hitch": sky("#f2a65a", "#f9d9a0") + '<circle cx="730" cy="236" r="66" fill="#fff0c0"/>' + hills("#a8703f", "#87552e", 290) + road(352, "#4b4547") + '<g transform="translate(120 352)"><rect x="-6" y="-130" width="12" height="136" fill="#8d939b"/><rect x="-66" y="-190" width="132" height="66" rx="8" fill="#2f7a4c"/><path d="M-44 -157H36M18 -172L38 -157L18 -142" stroke="#fff" stroke-width="8" fill="none"/></g>' +
             person(350, 420, 1.3, "#c8372d", "#3b4a63", hat='<path d="M-25 -204C-27 -234 27 -234 25 -204C10 -214 -10 -214 -25 -204Z" fill="#ffd34d"/>', arm='<path d="M28 -148L84 -150" stroke="#c8372d" stroke-width="17" stroke-linecap="round"/><path d="M90 -152V-176" stroke="#e6b48e" stroke-width="9" stroke-linecap="round"/><circle cx="90" cy="-150" r="11" fill="#e6b48e"/>') + '<g transform="translate(272 418)"><path d="M-36 0V-54C-36 -74 26 -74 26 -54V0Z" fill="#4f7d5a"/><path d="M-28 -34H18" stroke="#35563d" stroke-width="6"/></g>' + car(740, 408, 1.2, "#2d6f86", True),
    "wheel": sky("#1d1b3a", "#5a2f63", "#d9705a") + "".join(f'<path d="M{i * 96} 0L{i * 96 + 48} 0L{480 + (i * 96 + 24 - 480) * .25:.0f} 150Z" fill="{"#c8342b" if i & 1 else "#f0e6d2"}" opacity=".85"/>' for i in range(10)) + '<path d="M0 372H960V440H0Z" fill="#3a2530"/><path d="M430 250L350 420H400L480 280L560 420H610L530 250Z" fill="#6f4526"/>' +
             "".join(f'<path d="M480 214L{480 + 168 * math.cos(math.radians(a)):.1f} {214 + 168 * math.sin(math.radians(a)):.1f}A168 168 0 0 1 {480 + 168 * math.cos(math.radians(a + 30)):.1f} {214 + 168 * math.sin(math.radians(a + 30)):.1f}Z" fill="{["#d8342a", "#f4efe2", "#2f5fae"][(a // 30) % 3]}"/>' for a in range(0, 360, 30)) + '<circle cx="480" cy="214" r="168" fill="none" stroke="#e2b13a" stroke-width="17"/>' + "".join(f'<circle cx="{480 + 168 * math.cos(math.radians(a)):.1f}" cy="{214 + 168 * math.sin(math.radians(a)):.1f}" r="6" fill="#fff6cf"/>' for a in range(0, 360, 20)) +
             '<circle cx="480" cy="214" r="26" fill="#e2b13a"/><circle cx="480" cy="214" r="11" fill="#8a5f16"/><path d="M480 74L456 24H504Z" fill="#ffd34d" stroke="#7a5310" stroke-width="4"/>' + person(210, 416, 1.2, "#c8342b", "#1d1b3a", hat='<path d="M-32 -214H32V-221H21V-256H-21V-221H-32Z" fill="#1d1b3a"/>', arm='<path d="M28 -150L92 -182" stroke="#c8342b" stroke-width="17" stroke-linecap="round"/><circle cx="99" cy="-186" r="11" fill="#e6b48e"/>') + car(790, 408, 1.0, "#e3b12c"),
    "crates": '<rect width="960" height="440" fill="#55606c"/>' + "".join(f'<path d="M{x} 0V330" stroke="#475059" stroke-width="5"/>' for x in range(30, 960, 44)) + '<path d="M0 330H960V440H0Z" fill="#8b8478"/><path d="M430 0L250 440H830L650 0Z" fill="#fff0c4" opacity=".13"/>' + crate(250, 398, 250, 216, True) + crate(610, 404, 118, 100, False) + person(140, 416, 1.2, "#7a5a36", "#33373f", hat='<path d="M-40 -212H40L24 -222L18 -240H-18L-24 -222Z" fill="#4b3a26"/>', arm='<path d="M28 -150L74 -124" stroke="#7a5a36" stroke-width="17" stroke-linecap="round"/><circle cx="82" cy="-120" r="11" fill="#e6b48e"/>') + '<text x="672" y="370" font-family="Georgia" font-weight="bold" font-size="44" fill="#8a5f30" text-anchor="middle">?</text><text x="312" y="350" font-family="Georgia" font-weight="bold" font-size="84" fill="#8a5f30" text-anchor="middle">?</text>',
    "swap": sky("#7fb9d6", "#e9efda") + hills("#8db77a", "#719a5f", 280) + '<rect y="350" width="960" height="90" fill="#7f8490"/>' + "".join(f'<path d="M{x} 440L{x + 60} 350" stroke="#ffffff90" stroke-width="6"/>' for x in range(20, 960, 210)) + car(220, 404, 1.12, "#c8372d") + '<ellipse cx="740" cy="408" rx="205" ry="12" fill="#00000045"/><path d="M540 404C530 340 560 330 610 322C640 280 690 268 744 270C800 270 838 290 868 324C920 332 946 350 940 404C900 392 880 410 850 400C800 412 760 394 720 404C680 412 640 394 600 402C580 408 560 396 540 404Z" fill="#8a8f9c"/><path d="M610 322C660 330 800 332 868 324M640 330L620 398M744 330V400M850 328L870 398" stroke="#6b707d" stroke-width="5" fill="none"/>' +
            '<g transform="translate(480 196)" stroke-width="20" fill="none" stroke-linecap="round" stroke-linejoin="round"><path d="M-84 -22H70M40 -52L74 -22L40 8" stroke="#d8342a"/><path d="M84 42H-70M-40 12L-74 42L-40 72" stroke="#2f5fae"/></g>' + person(480, 418, 1.0, "#5d4a7a", "#2b303c", hat=cap.format("#3d3054")),
    "keys": sky("#10131f", "#2c3557", "#7a4f7a") + '<g fill="#0b0e17"><path d="M0 352V170H70V120H150V210H240V90H310V240H420V352Z"/><path d="M560 352V200H640V130H730V230H820V100H920V352Z"/></g>' + "".join(f'<rect x="{x}" y="{y}" width="10" height="14" fill="#ffd77a" opacity=".75"/>' for x, y in ((20, 200), (90, 150), (120, 180), (260, 120), (280, 170), (260, 220), (660, 160), (690, 200), (850, 130), (880, 180), (850, 230))) + road(352, "#23262f") + car(190, 410, 1.0, "#c8372d") + car(780, 410, 1.0, "#d9a21b", True) +
            '<path d="M330 0C350 60 380 90 430 112L470 96L520 110C560 100 560 60 540 0Z" fill="#23304f"/><path d="M420 104C440 150 470 160 486 150C512 158 536 132 528 100Z" fill="#e6b48e"/><g transform="translate(482 158)"><circle cy="14" r="22" fill="none" stroke="#d4d8dd" stroke-width="7"/><g transform="translate(0 34) rotate(12)"><rect x="-24" width="48" height="58" rx="12" fill="#17181b"/><rect x="-11" y="14" width="22" height="22" rx="4" fill="#d8342a"/><path d="M-9 58H9V146L0 158L-9 146Z" fill="#d4d8dd"/><path d="M9 80h11v12h-11M9 106h15v12h-15M9 130h9v10h-9" fill="#d4d8dd"/></g></g>',
})


confetti = lambda top, deep: "".join(f'<rect x="{(i * 97) % 940}" y="{top + (i * 61) % deep}" width="11" height="7" transform="rotate({i * 47} {(i * 97) % 940} {top + (i * 61) % deep})" fill="{["#ffd34d", "#ff7a5c", "#8fd0ff", "#fff"][i % 4]}"/>' for i in range(60))
flat_cap = '<path d="M-26 -206C-28 -232 22 -236 25 -210L36 -203H-24Z" fill="{}"/>'
top_hat = '<path d="M-36 -210H36V-217H22V-256H-22V-217H-36Z" fill="{}"/>'
SCENES.update({
    "champion": '<defs><radialGradient id="g2" cx=".5" cy=".36" r=".8"><stop offset="0" stop-color="#8fc3ea"/><stop offset=".5" stop-color="#2f5f93"/><stop offset="1" stop-color="#121d38"/></radialGradient></defs><rect width="960" height="440" fill="url(#g2)"/>' +
                "".join(f'<path d="M480 190L{480 + 900 * math.cos(math.radians(a)):.0f} {190 + 900 * math.sin(math.radians(a)):.0f}L{480 + 900 * math.cos(math.radians(a + 11)):.0f} {190 + 900 * math.sin(math.radians(a + 11)):.0f}Z" fill="#fff" opacity=".09"/>' for a in range(0, 360, 22)) +
                '<path d="M0 372H960V440H0Z" fill="#1c2336"/><path d="M150 440V392H330V330H630V408H810V440Z" fill="#e9ebee"/><path d="M330 330H630V342H330Z" fill="#c8372d"/>' + check(330, 400, 15, 2, 20) +
                '<g transform="translate(480 176)"><path d="M-58 -92H58C58 -30 40 6 10 18V46H36V62H-36V46H-10V18C-40 6 -58 -30 -58 -92Z" fill="#f2bb35"/><path d="M-58 -80H-88C-90 -40 -70 -18 -42 -14M58 -80H88C90 -40 70 -18 42 -14" stroke="#f2bb35" stroke-width="12" fill="none"/><path d="M-42 -80H-26C-26 -40 -18 -12 -6 4C-32 -10 -42 -40 -42 -80Z" fill="#fff" opacity=".45"/></g>' +
                car(480, 322, 0.72, "#c8372d") + car(214, 426, 0.66, "#2f6fb5") + car(746, 426, 0.66, "#d9a21b", True) + confetti(20, 290),
    "finale": sky("#1b1430", "#6a2f4a", "#f08a4b") + '<path d="M0 282L120 250H840L960 282V352H0Z" fill="#241a2e"/>' + "".join(f'<path d="M{x} 60V300" stroke="#4a4358" stroke-width="8"/><g fill="#fff3c4">' + "".join(f'<circle cx="{x - 26 + 26 * k}" cy="{56 + 20 * j}" r="8"/>' for k in range(3) for j in range(2)) + f'</g><path d="M{x - 40} 84L{x - 190} 352H{x + 190}L{x + 40} 84Z" fill="#fff3c4" opacity=".07"/>' for x in (130, 830)) +
              road(352, "#37333f") + "".join(car(x, y, s, c, f) for x, y, s, c, f in ((212, 372, 0.58, "#2f6fb5", False), (400, 372, 0.58, "#2f8a4a", False), (588, 372, 0.58, "#d9a21b", False), (776, 372, 0.58, "#7b4fa3", False))) + car(480, 428, 1.0, "#c8372d") + check(0, 0, 48, 2, 20),
    "collector": sky("#a9c7dc", "#f0eddc") + hills("#9db586", "#7d9a69", 270) + '<path d="M560 300V168H880V300Z" fill="#efe6d2"/><path d="M536 172L720 92L904 172Z" fill="#8c4b3a"/>' + "".join(f'<rect x="{x}" y="196" width="34" height="48" fill="#7fa3b8"/>' for x in (590, 656, 750, 816)) + '<path d="M702 300V204H738V300Z" fill="#6a4630"/>' + road(352, "#54575c") +
                 car(660, 410, 1.18, "#c8372d") + person(300, 416, 1.16, "#5b2f4f", "#2b2433", hat=top_hat.format("#241d2b"), head='<path d="M-14 -196C-6 -190 6 -190 14 -196" stroke="#6b5a4a" stroke-width="5" fill="none"/><circle cx="9" cy="-205" r="8" fill="none" stroke="#e3c15a" stroke-width="2.5"/>',
                 arm='<path d="M28 -148L86 -140" stroke="#5b2f4f" stroke-width="17" stroke-linecap="round"/><g transform="translate(92 -146)"><rect x="0" y="-16" width="52" height="28" rx="3" fill="#4f9a58"/><rect x="5" y="-22" width="52" height="28" rx="3" fill="#6cbd74"/><circle cx="31" cy="-8" r="8" fill="#e5f4dc"/></g>'),
    "memorial": sky("#39465c", "#8b93a8", "#e7c9a9") + hills("#4d5d57", "#3b4a45", 290) + '<path d="M0 352H960V440H0Z" fill="#43564a"/>' + "".join(f'<path d="M{x} 352V{y}" stroke="#2c3733" stroke-width="12"/><path d="M{x} {y - 70}C{x + 46} {y - 10} {x + 40} {y + 50} {x} {y + 60}C{x - 40} {y + 50} {x - 46} {y - 10} {x} {y - 70}Z" fill="#2f423a"/>' for x, y in ((120, 220), (846, 200))) +
                '<path d="M356 382V160C356 108 604 108 604 160V382Z" fill="#2b2f38"/><path d="M370 372V166C370 124 590 124 590 166V372Z" fill="#383d48"/><path d="M320 372H640V396H320Z" fill="#20232a"/><g transform="translate(480 214)"><circle r="44" fill="none" stroke="#c9ccd1" stroke-width="10"/><path d="M0 0L0 -40M0 0L-36 18M0 0L36 18" stroke="#c9ccd1" stroke-width="9"/><circle r="11" fill="#c9ccd1"/></g><path d="M424 300H536M444 324H516" stroke="#8c93a2" stroke-width="7" stroke-linecap="round"/>' +
                "".join(f'<g transform="translate({x} 404)"><path d="M0 0C-4 -18 -2 -30 0 -40" stroke="#4f8a52" stroke-width="4" fill="none"/><circle cy="-44" r="11" fill="{c}"/><circle cy="-44" r="4" fill="#fff3c4"/></g>' for x, c in ((396, "#d9604f"), (420, "#e9e3da"), (446, "#d9604f"), (552, "#e9e3da"), (576, "#d9604f"))),
})


def draw_scenes(names):
    if len(names) > 8:  # (a page taller than that is cut off)
        return [draw_scenes(names[i:i + 8]) for i in range(0, len(names), 8)]
    page = "".join(f'<svg width="{W}" height="{H}" viewBox="0 0 {W} {H}" style="display:block">{SCENES[n].replace("url(#s)", f"url(#s{i})").replace(chr(34) + "s" + chr(34) + " x2", f"{chr(34)}s{i}{chr(34)} x2")}</svg>' for i, n in enumerate(names))
    with tempfile.TemporaryDirectory() as d:
        f, shot = pathlib.Path(d) / "p.html", pathlib.Path(d) / "p.png"
        f.write_text(f'<!doctype html><meta charset="utf-8"><body style="margin:0">{page}</body>', encoding="utf-8")
        subprocess.run([EDGE, "--headless", "--disable-gpu", "--hide-scrollbars", f"--user-data-dir={d}/u", f"--window-size={W},{H * len(names)}", f"--screenshot={shot}", f.as_uri()], check=True, capture_output=True, timeout=60)
        sheet = Image.open(shot).convert("RGB")
    for i, n in enumerate(names):
        sheet.crop((0, H * i, W, H * (i + 1))).save(OUT / f"scene_{n}.png", optimize=True)


# ---- the map: where the stops stand (their feet), a little out of line, and the ways between them
STEPS, LANES = 6, 3
OFF = [[(0, 6), (-4, 0), (3, -4)], [(5, -8), (2, 8), (-4, 4)], [(-3, 4), (5, -6), (4, 6)], [(4, -6), (-4, 6), (0, -6)], [(-4, 8), (4, -4), (-5, 4)], [(2, -4), (-3, 6), (4, -2)]]
NODES = [[(50 + 83 * s + OFF[s][l][0], 142 + 82 * l + OFF[s][l][1]) for l in range(LANES)] for s in range(STEPS)]
BOSS = (578, 236)
K = 3  # drawn so much bigger than on the page


def way(a, b, bend):
    """dashes from one stop's foot to the next's, as (x, y, w, h) on the page and the picture"""
    dx, dy = b[0] - a[0], b[1] - a[1]
    long = math.hypot(dx, dy)
    n = (-dy / long, dx / long)
    at = lambda t: (a[0] + dx * t + n[0] * bend * math.sin(math.pi * t), a[1] + dy * t + n[1] * bend * math.sin(math.pi * t))
    start, end = 24 / long, 1 - (24 if b != BOSS else 46) / long
    dashes, gap = [], 10.5
    count = max(2, round((end - start) * long / gap))
    for i in range(count):
        t0 = start + (end - start) * (i + 0.18) / count
        t1 = start + (end - start) * (i + 0.76) / count
        dashes.append((at(t0), at(t1)))
    xs, ys = [p[0] for d in dashes for p in d], [p[1] for d in dashes for p in d]
    x, y = math.floor(min(xs) - 4), math.floor(min(ys) - 4)
    w, h = math.ceil(max(xs) + 4) - x, math.ceil(max(ys) + 4) - y
    q = 4
    m = Image.new("L", (w * K * q, h * K * q), 0)
    d = ImageDraw.Draw(m)
    r = 1.9 * K * q
    for p0, p1 in dashes:
        c = [((p[0] - x) * K * q, (p[1] - y) * K * q) for p in (p0, p1)]
        d.line(c, fill=255, width=round(2 * r))
        for px, py in c:
            d.ellipse((px - r, py - r, px + r, py + r), fill=255)
    m = m.resize((w * K, h * K), Image.LANCZOS)
    img = Image.new("RGBA", m.size, (255, 255, 255, 0))
    img.putalpha(m)
    return (x, y, w, h), img


def ring(rough):
    """the ring under a stop: smooth (it can be chosen), or drawn round it by hand (it has been)"""
    w, h, q = 72 * K, 34 * K, 4
    m = Image.new("L", (w * q, h * q), 0)
    d = ImageDraw.Draw(m)
    turns = 1.9 if rough else 1.0
    last = None
    for i in range(400):
        a = 2 * math.pi * turns * i / 399 + 0.6
        r = 1 + (0.055 * math.sin(a * 1.5 + 0.4) - 0.09 * i / 399 if rough else 0)
        p = (w * q / 2 + math.cos(a) * r * 31 * K * q, h * q / 2 + math.sin(a) * r * 13.4 * K * q)
        t = (1.5 + 0.7 * math.sin(a * 0.9) if rough else 2.0) * K * q
        if last:
            d.line([last, p], fill=255, width=round(2 * t * 0.75))
        d.ellipse((p[0] - t * .75, p[1] - t * .75, p[0] + t * .75, p[1] + t * .75), fill=255)
        last = p
    m = m.resize((w, h), Image.LANCZOS)
    if not rough:  # a glow about it
        m = Image.eval(Image.merge("L", [m]).filter(ImageFilter.GaussianBlur(9)), lambda v: min(255, v * 2)) if False else Image.composite(Image.new("L", m.size, 255), m.filter(ImageFilter.GaussianBlur(8)).point(lambda v: min(255, v * 14 // 10)), m)
    img = Image.new("RGBA", m.size, (255, 255, 255, 0))
    img.putalpha(m)
    return img


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    draw_scenes(list(SCENES))
    ways = []
    for s in range(STEPS - 1):
        for a in range(LANES):
            for b in range(LANES):
                if abs(a - b) <= 1:
                    ways.append((s, a, b, *way(NODES[s][a], NODES[s + 1][b], (6 if (s + a) & 1 else -6) if a == b else (7 if b > a else -7))))
    for a in range(LANES):
        ways.append((STEPS - 1, a, 0, *way(NODES[STEPS - 1][a], BOSS, (0, 0, 0)[a])))
    blobs, text = [], "#pragma once\n// The challenge run's pictures and its map, by tools/run_art.py\nnamespace run_art\n{\n"
    for n in SCENES:
        img = Image.open(OUT / f"scene_{n}.png")
        for side, x in (("l", 0), ("r", W // 2)):  # in halves: the game's pages take no picture wider than the screen
            img.crop((x, 0, x + W // 2, H)).quantize(256, dither=Image.Dither.FLOYDSTEINBERG).save(OUT / "half.png", optimize=True)
            blobs.append((f"image/run/{n}_{side}.png", (OUT / "half.png").read_bytes()))
    (OUT / "half.png").unlink()
    for n, img in (("ring", ring(False)), ("done", ring(True))):
        img.save(OUT / f"{n}.png", optimize=True)
        blobs.append((f"image/run/{n}.png", (OUT / f"{n}.png").read_bytes()))
    rows = []
    for s, a, b, box, img in ways:
        img.save(OUT / "way.png", optimize=True)
        blobs.append((f"image/run/way{s}{a}{b}.png", (OUT / "way.png").read_bytes()))
        rows.append("{ %d, %d, %d, %d, %d, %d, %d }" % (s, a, b, *box))
    (OUT / "way.png").unlink()
    text += "struct Spot { int x, y; };\ninline constexpr Spot kNodes[%d][%d] = { %s }, kBoss{ %d, %d };\n" % (STEPS, LANES, ", ".join("{ " + ", ".join("{ %d, %d }" % p for p in c) + " }" for c in NODES), *BOSS)
    text += "struct Way { int step, from, to, x, y, w, h; };\ninline constexpr Way kWays[] = { %s };\n" % ", ".join(rows)
    for i, (_, data) in enumerate(blobs):
        text += "inline constexpr unsigned char kPng%d[] = {\n%s\n};\n" % (i, "\n".join(",".join(map(str, data[k:k + 64])) + "," for k in range(0, len(data), 64)))
    text += "struct Blob { const char* path; const unsigned char* png; unsigned size; };\ninline constexpr Blob kPictures[] = {\n" + "\n".join('{ "%s", kPng%d, sizeof kPng%d },' % (p, i, i) for i, (p, _) in enumerate(blobs)) + "\n};\n}\n"
    (ROOT / "src/hal/run_art.h").write_text(text, encoding="utf-8", newline="\n")
    print(len(blobs), "pictures,", sum(len(d) for _, d in blobs) // 1024, "KB")
    # a look at the map alone
    look = Image.new("RGBA", (640 * 2, 480 * 2), (212, 212, 212, 255))
    for s, a, b, (x, y, w, h), img in ways:
        t = Image.new("RGBA", img.size, (70, 70, 74, 255)); t.putalpha(img.getchannel("A"))
        t = t.resize((w * 2, h * 2)); look.alpha_composite(t, (x * 2, y * 2))
    if len(sys.argv) > 1:
        look.convert("RGB").save(pathlib.Path(sys.argv[1]) / "ways.png")


if __name__ == "__main__":
    main()
