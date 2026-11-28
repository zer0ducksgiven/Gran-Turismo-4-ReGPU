#!/usr/bin/env python3
"""Checks race_check.ps1's runs: every shot must show a track, not a mostly black scene.

    py -3 -P tools/race_check.py RUN_DIR [RUN_DIR ...]

A shot fails when more than half of its scene area (clear of the HUD and captions) is near black
(luma < 16). Calibrated on the Paris night replay: with the track it measured at most 36% dark,
with the track missing (self copies of different sizes sharing one view) 60-100%. The attract
replay's camera varies from run to run, and its darkest night views measured up to 85% below 16
(but at most 44% below 2, mean luma at least 10), so a dark shot fails only when it is also more
than 60% pure black (luma < 2) or its mean luma is below 8. Also fails when a run
crashed, or never reached a race (no `race step mode` line in its log) or took no shots.
"""
import glob
import os
import sys

import numpy as np
from PIL import Image

DARK_LIMIT = 0.5
BLACK_LIMIT = 0.6


def shot_time(f):
    return float(os.path.basename(f).split('_')[-1][:-4])


def check(run):
    bad = []
    log = open(os.path.join(run, 'gt4.log'), errors='ignore').read() if os.path.exists(os.path.join(run, 'gt4.log')) else ''
    if 'crash:' in log:
        bad.append('crashed: ' + next(l for l in log.splitlines() if 'crash:' in l).strip())
    if 'race step mode' not in log:
        bad.append('no race started')
    shots = sorted(glob.glob(os.path.join(run, 'frame_*.png')), key=shot_time)
    if not shots:
        bad.append('no shots')
    tiles = []
    for f in shots:
        im = Image.open(f).convert('RGB')
        luma = np.asarray(im.convert('L').resize((320, 224))).astype(float)[40:180, 20:300]
        dark, black = (luma < 16).mean(), (luma < 2).mean()
        ok = dark <= DARK_LIMIT
        print(f'{os.path.basename(run)} {shot_time(f):6.1f} s: mean {luma.mean():5.1f}, dark {dark:4.0%}, black {black:4.0%} {"ok" if ok else "dark"}')
        if black > BLACK_LIMIT or (not ok and luma.mean() < 8):
            bad.append(f'{shot_time(f):g} s mostly black ({dark:.0%} dark, {black:.0%} pure black): track missing')
        tiles.append(im.resize((256, 180)))
    if tiles:
        sheet = Image.new('RGB', (256 * 4, 180 * ((len(tiles) + 3) // 4)))
        for i, t in enumerate(tiles):
            sheet.paste(t, ((i % 4) * 256, (i // 4) * 180))
        sheet.save(os.path.join(run, 'sheet.png'))
    return bad


def main():
    failed = False
    for run in sys.argv[1:]:
        for b in check(run):
            print(f'FAIL {os.path.basename(run)}: {b}')
            failed = True
    print('race check: ' + ('FAILED' if failed else 'passed'))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
