"""The Mac's lists of pipelines to make at the first start, from the caches test runs left beside the game.

    pipeline_seed.py FOLDER_OR_FILE...

Each folder's gt4_pipelines.cache (Metal's pipelines, d3d12_sdl.cpp `ahead`) and gt4_shaders.cache (the renderer's own
pipeline keys) are added to what src/platform/macos/pipeline_seed.inl and pso_seed.inl have. A record names its shaders by
source, entry and macros, so an edit to a shader keeps it; one whose shaders or states are gone is never asked for."""
import re
import struct
import sys
from pathlib import Path

OUT = Path(__file__).resolve().parents[2] / 'src/platform/macos'
NUM = re.compile(r'0x[0-9A-Fa-f]+')


def pipelines(data):
    magic, _, n, _ = struct.unpack_from('<4I', data)
    assert magic == 0x31504C47, 'not a pipeline list'
    return {struct.unpack_from('<Q10I', data, 16 + 48 * i) for i in range(n)}


def psos(data):
    magic, _, _, shaders = struct.unpack_from('<IIQI', data)
    assert magic == 0x34534D47, 'not a Mac shader cache'
    at = 20
    for _ in range(shaders):
        for _ in range(2):  # the name, the code
            size, = struct.unpack_from('<I', data, at)
            at += 4 + size
    n, = struct.unpack_from('<I', data, at)
    return set(struct.unpack_from(f'<{n}I', data, at + 4))


def main():
    pipe_inl, pso_inl = OUT / 'pipeline_seed.inl', OUT / 'pso_seed.inl'
    pipes = {tuple(int(x, 16) for x in NUM.findall(l)) for l in pipe_inl.read_text().splitlines() if l.lstrip().startswith('{')}
    keys = {int(x, 16) for x in NUM.findall(pso_inl.read_text())}
    for arg in map(Path, sys.argv[1:]):
        for f in ([arg / 'gt4_pipelines.cache', arg / 'gt4_shaders.cache'] if arg.is_dir() else [arg]):
            if not f.exists():
                continue
            data = f.read_bytes()
            if data[:4] == b'GLP1':
                pipes |= pipelines(data)
            else:
                keys |= psos(data)
    head = '// written by tools/macos/pipeline_seed.py\n'
    rows = ''.join('    { 0x%016Xull, { { 0x%X, 0x%X }, SDL_GPUPrimitiveType(0x%X), 0x%X, { %s }, SDL_GPUTextureFormat(0x%X), 0x%X } },\n'
                   % (p[0], p[1], p[2], p[3], p[4], ', '.join('SDL_GPUTextureFormat(0x%X)' % c for c in p[5:9]), p[9], p[10]) for p in sorted(pipes))
    pipe_inl.write_text(head + rows, newline='\n')
    keys = sorted(keys)
    pso_inl.write_text(head + ''.join('    ' + ' '.join('0x%08X,' % k for k in keys[i:i + 10]) + '\n' for i in range(0, len(keys), 10)), newline='\n')
    print(len(pipes), 'pipelines,', len(keys), 'keys')


main()
