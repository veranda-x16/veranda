#!/usr/bin/env python3
"""Veranda Web: typekit's fonts (DECISIONS V361), made from tools/mkfont.py's
UI font and system font with their glyphs of $A0-$FF (V141: Gate Sans 12
and 9 are the same glyphs).

  mktk.py <out.s>

For each font, its 193 glyphs (font index: $20-$7F, then $A0-$FF) as
typekit.s draws them: a width each; its rows that have ink (the first
and how many: top << 4 | n), each row one byte (bit 7 the left pixel)
when the glyph is 8 pixels wide or less, else two; the glyph's address.
A row with no ink above or below is not stored: a lower-case letter is
6 or 7 rows, not 12.

MIT licence (see LICENSE)."""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')


def font(args):
    t = tempfile.mkdtemp(prefix='mktk')
    p = os.path.join(t, 'f.bin')
    subprocess.run([sys.executable, '-I', '-B', os.path.join(ROOT, 'tools', 'mkfont.py')] + args + [p], check=True,
                   stdout=subprocess.DEVNULL)
    d = open(p, 'rb').read()
    os.remove(p)
    os.rmdir(t)
    setw = d[1] | d[2] << 8
    h = d[3]
    idx = d[4] | d[5] << 8
    bm = d[6] | d[7] << 8
    n = (bm - idx) // 2
    off = [d[idx + 2 * i] | d[idx + 2 * i + 1] << 8 for i in range(n)]
    bits = d[bm:]
    glyphs = []
    for i in range(n - 1):
        st, w = off[i], off[i + 1] - off[i]
        rows = []
        for r in range(h):
            v = 0
            for c in range(w):
                if (bits[r * setw + ((st + c) >> 3)] >> (7 - ((st + c) & 7))) & 1:
                    v |= 0x8000 >> c
            rows.append(v)
        ink = [r for r in range(h) if rows[r]]
        top = ink[0] if ink else 0
        nr = ink[-1] - ink[0] + 1 if ink else 0
        assert w <= 16 and h <= 16
        glyphs.append((w, top, rows[top:top + nr]))
    return glyphs


def emit(name, glyphs, out):
    out.append('%s_w:' % name)
    for i in range(0, len(glyphs), 16):
        out.append('\t.byte ' + ', '.join('%d' % g[0] for g in glyphs[i:i + 16]))
    out.append('%s_tn:' % name)
    for i in range(0, len(glyphs), 16):
        out.append('\t.byte ' + ', '.join('$%02X' % (g[1] << 4 | len(g[2])) for g in glyphs[i:i + 16]))
    labels = ['%s_g%d' % (name, i) for i in range(len(glyphs))]
    out.append('%s_lo:' % name)
    for i in range(0, len(labels), 8):
        out.append('\t.lobytes ' + ', '.join(labels[i:i + 8]))
    out.append('%s_hi:' % name)
    for i in range(0, len(labels), 8):
        out.append('\t.hibytes ' + ', '.join(labels[i:i + 8]))
    size = 0
    for i, (w, top, rows) in enumerate(glyphs):
        b = []
        for v in rows:
            b.append(v >> 8)
            if w > 8:
                b.append(v & 255)
        size += len(b)
        out.append('%s:%s' % (labels[i], ('\t.byte ' + ', '.join('$%02X' % x for x in b)) if b else ''))
    return size + 4 * len(glyphs)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = ['; made by apps/web/mktk.py (typekit\'s fonts): do not edit', '']
    a = emit('ui', font(['--ext', '--ui']), out)
    b = emit('sy', font(['--ext']), out)
    open(sys.argv[1], 'w').write('\n'.join(out) + '\n')
    print('mktk: the UI font %d bytes, the system font %d' % (a, b))


if __name__ == '__main__':
    main()
