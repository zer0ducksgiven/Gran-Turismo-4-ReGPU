#!/usr/bin/env python3
"""VU1 translation completeness guard (read-only).

Finds every VIF1 MSCAL (0x14) / MSCALF (0x15) word in the EE image (build/core/ram.bin), walks the
VU1 microprogram in build/vu1_micro.bin from each immediate (immediate * 8 = byte address) using the
tools/vudis.py walker (follows branch/BAL targets), and compares every reachable instruction address
with the `case` labels of src/hal/vu1_gen.cpp. Entry addresses that have no translated code are
reported as UNTRANSLATED ENTRIES; reachable addresses without a label are reported separately.

Usage: py -3 tools/check_vu1_coverage.py [--verbose] [--expect 3D50,3EA0] [--ram P] [--micro P] [--gen P]

Exit status: 0 when the untranslated-entry set equals --expect (default: empty), else 1.
Caveat: ram.bin is a snapshot, not the uploaded image (SWARM-PLAN C10); the EE scan is a word scan
(no code/data separation), so a false MSCAL-looking word would add a spurious entry; entries that fall
outside the micro image, or whose address is not 8-aligned-in-range, are ignored.
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import vudis  # noqa: E402


def arg(name, default):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default


def main():
    ram = arg('--ram', os.path.join(ROOT, 'build', 'core', 'ram.bin'))
    micro = arg('--micro', os.path.join(ROOT, 'build', 'vu1_micro.bin'))
    gen = arg('--gen', os.path.join(ROOT, 'src', 'hal', 'vu1_gen.cpp'))
    expect = {int(x, 16) for x in arg('--expect', '').split(',') if x}
    verbose = '--verbose' in sys.argv

    img = open(micro, 'rb').read()
    data = open(ram, 'rb').read()
    labels = {int(m, 16) for m in re.findall(r'^\s*case 0x([0-9A-Fa-f]+):', open(gen).read(), re.M)}

    # The game never stores MSCAL words as literals: they are built as `lui rX, 0x14xx/0x15xx` followed by
    # `ori rY, rX, imm` (e.g. 0x4A8834/0x4A883C). A literal-word scan only hits MIPS branch opcodes (0x15 =
    # BNE), so scan the MIPS code for that pair instead. MSCAL = 0x14, MSCALF = 0x15, bit 31 = interrupt.
    words = struct.unpack('<%dI' % (len(data) // 4), data[:len(data) // 4 * 4])
    imms = {}
    for i, x in enumerate(words):
        if x >> 26 == 0xF and (x >> 8 & 0x7F) in (0x14, 0x15) and (x & 0xFF) == 0:
            rt = x >> 16 & 31
            for j in range(i + 1, min(i + 9, len(words))):
                y = words[j]
                if y >> 26 == 0xD and (y >> 21 & 31) == rt:
                    if (y & 0xFFFF) * 8 < len(img):
                        imms.setdefault(((y & 0xFFFF) * 8, x >> 8 & 0x7F), []).append(i * 4)
                    break
    entries = sorted({e for e, _ in imms})

    queue, seen = list(entries), set(entries)
    reach = set()
    while queue:
        s = queue.pop(0)
        entry = s in entries
        for pc, r in vudis.walk(img, 0, s, entry):
            reach.add(pc)
            tgt = r[4]
            if tgt is not None and tgt not in seen and 0 <= tgt < len(img):
                seen.add(tgt)
                queue.append(tgt)

    bad_entries = [e for e in entries if e not in labels]
    bad_reach = sorted(p for p in reach if p not in labels)
    print('vu1_coverage: %d MSCAL/MSCALF entries, %d reachable instruction addresses, %d case labels'
          % (len(entries), len(reach), len(labels)))
    if verbose:
        for (e, c), where in sorted(imms.items()):
            print('  entry %04X (%s) x%d first at EE %08X%s' % (
                e, 'MSCAL' if c == 0x14 else 'MSCALF', len(where), where[0], '' if e in labels else '  UNTRANSLATED'))
    got = set(bad_entries)
    print('UNTRANSLATED ENTRIES: {%s}' % ', '.join('%04X' % e for e in bad_entries))
    print('unlabelled reachable addresses: %d%s' % (len(bad_reach), (' (first: %s)' % ' '.join(
        '%04X' % p for p in bad_reach[:16])) if bad_reach else ''))
    if got == expect:
        print('vu1_coverage: OK (matches expected {%s})' % ', '.join('%04X' % e for e in sorted(expect)))
        return 0
    print('vu1_coverage: MISMATCH (expected {%s})' % ', '.join('%04X' % e for e in sorted(expect)))
    return 1


if __name__ == '__main__':
    sys.exit(main())
