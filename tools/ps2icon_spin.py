#!/usr/bin/env python3
"""Renders GT4's save icon turning a full circle, as a horizontal strip of frames for the launcher.

  ps2icon_spin.py <icon.ico> <out.png> [frame_size] [frames] [pitch_degrees]

The launcher's Play page steps through the strip with a CSS animation (wwwroot/app.css, .spin).
Every frame uses the same scale and centre, so the cube doesn't grow and shrink as it turns.
Needs numpy and Pillow.
"""
import importlib.util
import math
import os
import sys

from PIL import Image

# loaded by path: putting tools/ on sys.path would let tools/dis.py shadow the standard library's dis
_spec = importlib.util.spec_from_file_location('ps2icon_render', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'ps2icon_render.py'))
_mod = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(_mod)
parse, render = _mod.parse, _mod.render


def main():
    src, dst = sys.argv[1], sys.argv[2]
    size = int(sys.argv[3]) if len(sys.argv) > 3 else 128
    frames = int(sys.argv[4]) if len(sys.argv) > 4 else 36
    pitch = math.radians(float(sys.argv[5])) if len(sys.argv) > 5 else math.radians(22)
    verts, tex = parse(open(src, 'rb').read())
    sheet = Image.new('RGBA', (size * frames, size))
    for i in range(frames):
        sheet.alpha_composite(render(verts, tex, size, 2 * math.pi * i / frames, pitch, fixed=True), (i * size, 0))
    sheet.save(dst, optimize=True)
    print('wrote', dst, frames, 'frames of', size)


if __name__ == '__main__':
    main()
