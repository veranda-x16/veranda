#!/usr/bin/env python3
"""Gate web (DECISIONS V343, V365): Veranda Web's sizes from its linker maps:
main RAM's end (below the C stack's 512 bytes at $8600: V390, 768 before) and each overlay's
bytes (at most 8,192; overlay 3's BSS below inflate.s's tables at $B400).

  web_sizes.py <folder> <what> [<folder> <what> ...]

MIT licence (see LICENSE)."""
import re
import sys


def sizes(d):
    m = open(d + '/web.map').read()
    seg = {g[0]: (int(g[1], 16), int(g[2], 16)) for g in
           re.findall(r'^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+[0-9A-F]{6}', m, re.M)}
    end = max(seg[s][1] for s in ('CODE', 'RODATA', 'DATA', 'BSS') if s in seg)
    ov = {}
    for s, (a, e) in seg.items():
        g = re.match(r'(?:OVERLAY|OVL)(\d+)', s)
        if g:
            n = int(g.group(1))
            ov[n] = max(ov.get(n, 0), e - 0x9FFF)
    return seg, end, ov


def main():
    a = sys.argv[1:]
    bad = False
    for d, what in zip(a[0::2], a[1::2]):
        seg, end, ov = sizes(d)
        cvt = len(open(d + '/Web.cvt', 'rb').read())
        print('ok    the sizes (%s): Web.cvt %d bytes; main RAM $0801-$%04X (%d bytes free below the C stack\'s 512 at '
              '$8600); overlays %s' % (what, cvt, end, 0x85FF - end, ', '.join('%d: %d' % (k, v) for k, v in sorted(ov.items()))))
        if end > 0x85FF or any(v > 8192 for v in ov.values()):
            print('FAIL  out of room')
            bad = True
        if 'OVL3BSS' in seg and seg['OVL3BSS'][1] >= 0xB400:
            print('FAIL  overlay 3 reaches inflate.s\'s tables at $B400')
            bad = True
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
