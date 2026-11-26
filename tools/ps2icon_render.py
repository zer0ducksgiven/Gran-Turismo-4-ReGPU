#!/usr/bin/env python3
"""Renders a PS2 memory card save icon (the 3D icon0.ico model) to a transparent PNG.

  ps2icon_render.py <icon.ico> <out.png> [size] [yaw_degrees] [pitch_degrees]

The launcher's icon is GT4's own save icon (assets/icon.png, then assets/gt4.ico via
tools/makeico.py), as the FM2 launcher's is its achievement icon. Format: header {0x10000, shapes,
texture type, 1.0f, vertex count}; per vertex shapes x int16[4] position, int16[4] normal, int16[2]
uv, u8[4] colour; an animation block; then a 128x128 RGB5A1 texture (RLE when type bit 3 is set).
Needs numpy and Pillow.
"""
import math
import struct
import sys

import numpy as np
from PIL import Image


def parse(d):
    magic, shapes, ttype, _one, nverts = struct.unpack_from('<IIIfI', d, 0)
    if magic != 0x10000:
        raise SystemExit('not a PS2 icon')
    pos, verts = 20, []
    for _ in range(nverts):
        shape_pos = []
        for _s in range(shapes):
            x, y, z, _w = struct.unpack_from('<4h', d, pos)
            shape_pos.append((x / 4096.0, y / 4096.0, z / 4096.0))
            pos += 8
        nx, ny, nz, _nw = struct.unpack_from('<4h', d, pos); pos += 8
        u, v = struct.unpack_from('<2h', d, pos); pos += 4
        r, g, b, a = struct.unpack_from('<4B', d, pos); pos += 4
        verts.append((shape_pos[0], (nx / 4096.0, ny / 4096.0, nz / 4096.0), (u / 4096.0, v / 4096.0), (r, g, b, a)))
    # animation: {id, frame length, speed, offset, frame count}, frames {shape, key count, keys x (time, value)}
    _aid, _flen, _speed, _off, frames = struct.unpack_from('<IIfII', d, pos); pos += 20
    for _ in range(frames):
        _shape, keys = struct.unpack_from('<2I', d, pos); pos += 8 + keys * 8
    if ttype & 8:
        size = struct.unpack_from('<I', d, pos)[0]; pos += 4
        end, px = pos + size, []
        while pos < end and len(px) < 16384:
            code = struct.unpack_from('<H', d, pos)[0]; pos += 2
            if code & 0x8000:
                n = 0x10000 - code
                px.extend(struct.unpack_from('<%dH' % n, d, pos)); pos += 2 * n
            else:
                v = struct.unpack_from('<H', d, pos)[0]; pos += 2
                px.extend([v] * code)
        px = (px + [0] * 16384)[:16384]
    else:
        px = list(struct.unpack_from('<16384H', d, pos))
    t = np.array(px, np.uint32).reshape(128, 128)
    tex = np.stack([(t & 31) * 255 // 31, ((t >> 5) & 31) * 255 // 31, ((t >> 10) & 31) * 255 // 31], axis=2).astype(np.float64)
    return verts, tex


def render(verts, tex, size, yaw, pitch, fixed=False):
    """fixed: one scale and centre for every angle (the model's bounding sphere), for animation frames."""
    ss = 4  # supersampling
    S = size * ss
    P = np.array([v[0] for v in verts]); N = np.array([v[1] for v in verts])
    UV = np.array([v[2] for v in verts]); C = np.array([v[3] for v in verts], np.float64)
    cy, sy, cp, sp = math.cos(yaw), math.sin(yaw), math.cos(pitch), math.sin(pitch)
    R = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]) @ np.array([[1, 0, 0], [0, cp, -sp], [0, sp, cp]])
    if fixed:
        c3 = (P.min(0) + P.max(0)) / 2
        scale = 0.9 * S / (2 * np.linalg.norm(P - c3, axis=1).max())
        centre = (c3 @ R.T)[:2]
    P = P @ R.T; N = N @ R.T
    if not fixed:
        # PS2 icon space: y grows downwards; fit the model into the square with a margin
        lo, hi = P[:, :2].min(0), P[:, :2].max(0)
        scale = 0.9 * S / max(hi - lo)
        centre = (lo + hi) / 2
    sx = (P[:, 0] - centre[0]) * scale + S / 2
    sy_ = (P[:, 1] - centre[1]) * scale + S / 2
    light = np.array([-0.4, -0.6, -0.7]); light /= np.linalg.norm(light)
    shade = 0.55 + 0.45 * np.clip(-(N @ light), 0, 1)
    img = np.zeros((S, S, 4)); depth = np.full((S, S), np.inf)
    for i in range(0, len(verts) - 2, 3):
        idx = [i, i + 1, i + 2]
        xs, ys, zs = sx[idx], sy_[idx], P[idx, 2]
        x0, x1 = max(int(xs.min()), 0), min(int(xs.max()) + 1, S)
        y0, y1 = max(int(ys.min()), 0), min(int(ys.max()) + 1, S)
        if x0 >= x1 or y0 >= y1:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
        d = (xs[1] - xs[0]) * (ys[2] - ys[0]) - (xs[2] - xs[0]) * (ys[1] - ys[0])
        if abs(d) < 1e-9:
            continue
        w1 = ((gx - xs[0]) * (ys[2] - ys[0]) - (xs[2] - xs[0]) * (gy - ys[0])) / d
        w2 = ((xs[1] - xs[0]) * (gy - ys[0]) - (gx - xs[0]) * (ys[1] - ys[0])) / d
        w0 = 1 - w1 - w2
        inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
        z = w0 * zs[0] + w1 * zs[1] + w2 * zs[2]
        sub = depth[y0:y1, x0:x1]
        m = inside & (z < sub)
        if not m.any():
            continue
        u = (w0 * UV[i, 0] + w1 * UV[i + 1, 0] + w2 * UV[i + 2, 0]) % 1.0
        v = (w0 * UV[i, 1] + w1 * UV[i + 1, 1] + w2 * UV[i + 2, 1]) % 1.0
        tx = np.clip((u * 128).astype(int), 0, 127); ty = np.clip((v * 128).astype(int), 0, 127)
        col = tex[ty, tx]
        vc = (w0[..., None] * C[i] + w1[..., None] * C[i + 1] + w2[..., None] * C[i + 2]) / 128.0
        sh = (w0 * shade[i] + w1 * shade[i + 1] + w2 * shade[i + 2])[..., None]
        rgb = np.clip(col * vc[..., :3] * sh * 1.15, 0, 255)
        sub[m] = z[m]
        img[y0:y1, x0:x1][m] = np.concatenate([rgb, np.full(rgb.shape[:2] + (1,), 255.0)], axis=2)[m]
    im = Image.fromarray(img.astype(np.uint8), 'RGBA')
    return im.resize((size, size), Image.LANCZOS)


def main():
    src, dst = sys.argv[1], sys.argv[2]
    size = int(sys.argv[3]) if len(sys.argv) > 3 else 256
    yaw = math.radians(float(sys.argv[4])) if len(sys.argv) > 4 else 0.0
    pitch = math.radians(float(sys.argv[5])) if len(sys.argv) > 5 else 0.0
    verts, tex = parse(open(src, 'rb').read())
    render(verts, tex, size, yaw, pitch).save(dst)
    Image.fromarray(tex.astype(np.uint8)).save(dst.rsplit('.', 1)[0] + '_texture.png')
    print('wrote', dst, len(verts), 'vertices')


if __name__ == "__main__":
    main()
