"""The Qualifying button of the menu before a race: a stopwatch over a grey plate, as the buttons beside it are made (112 x
100, the thing taller than its plate, a soft shadow at the bottom right). Drawn from nothing: the stopwatch is a solid shape
under the studio light of tools/auction_icons.py. Written to assets/rygar/qualify_button.png and
src/hal/rygar/qualify_icon.h (its PNG bytes).

Run after changing it:  python3 -I tools/qualify_icon.py   (needs Pillow and numpy; a few seconds)
"""
import io
import math
import pathlib
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from auction_icons import capsule, plate, render, turn  # noqa: E402

W, H, K = 112, 100, 4  # the picture, and how many times larger it is put together
PLATE = (13, 38, 95.5, 88)  # where the plate is, as on the game's own buttons: they stand in one row


def stopwatch():
    tilt = lambda a: np.array([math.sin(math.radians(a)), math.cos(math.radians(a)), 0])
    hand = tilt(48)

    def scene(p):
        r = np.hypot(p[:, 0], p[:, 1])
        case = plate(r - 0.93, p[:, 2], 0.17, 0.07)
        case = np.maximum(case, -plate(r - 0.77, p[:, 2] - 0.20, 0.10, 0.01))  # the dial lies in it
        dial = plate(r - 0.78, p[:, 2] - 0.08, 0.03, 0.005)
        top = capsule(p, tilt(0) * 0.85, tilt(0) * 1.10, 0.11, 0.11)
        q = p - np.array([0, 1.21, 0])
        ribs = 0.012 * np.cos(np.arctan2(q[:, 2], q[:, 0]) * 14)
        top = np.minimum(top, plate(np.hypot(q[:, 0], q[:, 2]) - 0.22 + ribs, q[:, 1], 0.11, 0.035))
        side = np.full(len(p), 9.0)
        for a in (-42, 42):
            side = np.minimum(side, capsule(p, tilt(a) * 0.85, tilt(a) * 1.05, 0.065, 0.065))
            side = np.minimum(side, capsule(p, tilt(a) * 1.07, tilt(a) * 1.13, 0.115, 0.115))
        z = np.array([0, 0, 0.145])
        needle = np.minimum(capsule(p, z - hand * 0.18, z + hand * 0.62, 0.070, 0.045), capsule(p, z, z + 0.001, 0.12, 0.105))
        all_ = np.stack([case, dial, top, side, needle], 1)
        return all_.min(1), all_.argmin(1)

    def colour(p, m):
        r, a = np.hypot(p[:, 0], p[:, 1]), np.degrees(np.arctan2(p[:, 0], p[:, 1])) % 360
        near = lambda step: np.radians(np.abs((a + step / 2) % step - step / 2)) * r  # how far from a mark
        ink = ((near(30) < 0.032) & (r > 0.54) & (r < 0.71)) | ((near(90) < 0.050) & (r > 0.47) & (r < 0.71))
        run = (a < 48) & (r < 0.71)  # the time gone by
        # (more than white: the dial lies in the shade of its rim)
        face = np.where(run[:, None], np.array([1.75, 0.98, 0.10]), np.array([1.45, 1.46, 1.46]))
        face = np.where(ink[:, None], np.array([0.07, 0.08, 0.10]), face)
        base = np.empty((len(p), 3))
        base[:] = (0.80, 0.83, 0.88)
        base = np.where((m == 1)[:, None], face, base)
        base = np.where(((m == 3) | (m == 4))[:, None], np.array([0.86, 0.07, 0.05]), base)
        return base, np.choose(m, [0.62, 0.03, 0.62, 0.08, 0.05]), np.choose(m, [55.0, 30.0, 55.0, 45.0, 40.0])
    return render(scene, turn(8, 32, -10), colour, 1.36, np.array([0.02, 0.13]))


def shadow(shape, blur, dx, dy, dark):
    s = Image.new("L", shape.size, 0)
    s.paste(shape, (round(dx * K), round(dy * K)))
    out = Image.new("RGBA", shape.size, (0, 0, 0, 0))
    out.putalpha(s.filter(ImageFilter.GaussianBlur(blur * K)).point(lambda v: v * dark // 255))
    return out


def button():
    big = (W * K, H * K)
    shape = Image.new("L", big, 0)
    ImageDraw.Draw(shape).rounded_rectangle([v * K for v in PLATE], 6.5 * K, fill=255)
    y, x = np.mgrid[0:H * K, 0:W * K] / K
    # lit from both ends of a diagonal: bright at the top left and the bottom right
    grey = 116 + 71 * np.clip(1 - (y - 38 + 0.25 * (x - 13)) / 48, 0, 1) + 44 * np.clip((x - 45 + 0.7 * (y - 70)) / 60, 0, 1)
    back = Image.fromarray(np.repeat(grey.clip(0, 200).astype("uint8")[..., None], 3, 2)).convert("RGBA")
    back.putalpha(shape)
    side = 92 * K  # the stopwatch's square
    watch = stopwatch()
    a = np.asarray(watch).astype(float)
    a[..., :3] *= a[..., 3:] / 255  # (no dark fringe)
    small = np.stack([np.asarray(Image.fromarray(a[..., c].astype("uint8")).resize((side, side), Image.LANCZOS)).astype(float) for c in range(4)], 2)
    small[..., :3] = np.clip(small[..., :3] * 255 / np.maximum(small[..., 3:], 1), 0, 255)
    thing = Image.new("RGBA", big, (0, 0, 0, 0))
    thing.paste(Image.fromarray(small.round().astype("uint8")), (round(8.5 * K), round(0.5 * K)))
    out = Image.new("RGBA", big, (0, 0, 0, 0))
    out.alpha_composite(shadow(shape, 2.6, 4, 4, 235))
    out.alpha_composite(back)
    out.alpha_composite(shadow(thing.getchannel("A"), 2.2, 3, 3, 190))
    out.alpha_composite(thing)
    a = np.asarray(out).astype(float)
    a[..., :3] *= a[..., 3:] / 255
    a = a.reshape(H, K, W, K, 4).mean((1, 3))
    a[..., :3] = np.clip(a[..., :3] * 255 / np.maximum(a[..., 3:], 1), 0, 255)
    return Image.fromarray(a.round().astype("uint8"))


if __name__ == "__main__":
    b = io.BytesIO()
    button().save(b, "PNG", optimize=True)
    data = b.getvalue()
    (ROOT / "assets/rygar/qualify_button.png").write_bytes(data)
    rows = ",\n".join(", ".join(map(str, data[i:i + 32])) for i in range(0, len(data), 32))
    (ROOT / "src/hal/rygar/qualify_icon.h").write_text(
        "#pragma once\n// The Qualifying button's picture (assets/rygar/qualify_button.png, by tools/qualify_icon.py): PNG bytes\n"
        "namespace hal::rygar\n{\ninline constexpr unsigned char kQualifyButtonPng[] = {\n" + rows + "\n};\n}\n", encoding="utf-8", newline="\n")
    print(len(data), "bytes")
