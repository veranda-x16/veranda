#!/usr/bin/env python3
"""Gate start (tools/gate_start.sh, DECISIONS V620-V629): the start
screen in x16emu dumps (-dump V, or RV / BV: VRAM is the dump's last
section).

usage: check_start.py text <dump> <cols> <out.png>
           VERANDA.PRG's text phase: the text layer at scale 1, palette
           entries 0 and 1 Sunroom's sage and ink, the bar with <cols>
           columns filled (the composed screen), the picture
       check_start.py bitmap <dump> <cols> <out.png> [--min]
           the kernel's (and the shell's) start screen at 640 x 480: the
           bitmap shown, the same colours, the bar's frame, <cols>
           columns filled (--min: at least that many)
       check_start.py same <text.png> <bitmap.png>
           the two pictures the same but for the bar's inside (rows
           SPL_Y .. SPL_Y + 3): the change to the bitmap does not show
       check_start.py desk <dump>
           the desktop after it: not the start screen (palette entry 0 not
           the sage, or the bar's place drawn over), the kernel's byte
           splash 0 (a dump with RAM, -dump RV)
       check_start.py back <dump>
           after a loader error: the text screen as it was (scale 1,
           palette entries 0 and 1 not the start screen's)
       check_start.py frames <gif> <out prefix>
           (V626) every frame of the emulator's recording (-gif, from
           power on to the desktop, a user's theme, paper and picture)
           from the first start screen on: a grid of points (away from
           the word, the bar and the pointer's place; from row 24; 4 for
           the pointer elsewhere) each the sage,
           or the desktop's own pixel; none
           of anything else (the settings' paper, the theme's palette
           over the start screen, the desktop half copied or without its
           colours): the sage until a frame shows another colour; that
           frame the sage or the desktop (10 frames on) at each point
           (one frame cut where it changes), the next the desktop; never
           the start screen again. <prefix>-last.png, -first.png: the
           last frame of the sage and the desktop (or the frames where
           it fails)
       check_start.py word <dump>
           the kernel's "Veranda" (cells 36-42 of text rows 26 and 27) as
           .byte lines for loader/loader.s's SplWord

The geometry is kernel.inc's SPL_*: the bar x 192-447 (32 columns of 8
pixels), its inside rows 242-245 in a frame of 2 pixels (240-247).
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import vram2png  # noqa: E402

VDUMP, VRAM, COMPOSER = 132878, 131072, 256
SAGE, INK = 0x7A8, 0x223
BX, BN, BY = 192, 32, 242
SPLASH = 0x0595


def fail(m):
    print('FAIL  ' + m)
    sys.exit(1)


def vram(path):
    return vram2png.section(path)


def pal(v, i):
    p = v[VRAM + COMPOSER:]
    return p[2 * i] | p[2 * i + 1] << 8


def colours(v, where):
    if (pal(v, 0), pal(v, 1)) != (SAGE, INK):
        fail('%s: palette entries 0 and 1 are $%03X, $%03X, not the sage and the ink' % (where, pal(v, 0), pal(v, 1)))


def save(rows, out):
    from PIL import Image
    img = Image.new('RGB', (640, 480))
    px = img.load()
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            px[x, y] = c
    img.save(out)


def bar(rows, where, cols, atleast=False):
    """the frame's pixels, then how many columns are filled (whole)"""
    ink = vram2png_rgb(INK)
    sage = vram2png_rgb(SAGE)
    for x in range(BX, BX + BN * 8):
        for y in (BY - 2, BY - 1, BY + 4, BY + 5):
            if rows[y][x] != ink:
                fail('%s: the bar\'s frame at %d, %d is not the ink' % (where, x, y))
    for y in range(BY, BY + 4):
        for x in (BX, BX + 1, BX + BN * 8 - 2, BX + BN * 8 - 1):
            if rows[y][x] != ink:
                fail('%s: the bar\'s frame at %d, %d is not the ink' % (where, x, y))
    n = 0
    for c in range(BN):
        px = [rows[y][x] for y in range(BY, BY + 4) for x in range(BX + 8 * c + 2 * (c == 0), BX + 8 * c + 8 - 2 * (c == BN - 1))]
        if all(p == ink for p in px):
            if n != c:
                fail('%s: column %d filled after an empty one' % (where, c))
            n += 1
        elif not all(p == sage for p in px):
            fail('%s: column %d of the bar half filled' % (where, c))
    if n != cols and not (atleast and n >= cols):
        fail('%s: the bar has %d columns filled, not %s%d' % (where, n, 'at least ' if atleast else '', cols))
    return n


def vram2png_rgb(c):
    return ((c >> 8 & 15) * 17, (c >> 4 & 15) * 17, (c & 15) * 17)


def word_seen(rows, where):
    ink = vram2png_rgb(INK)
    n = sum(1 for y in range(208, 224) for x in range(288, 344) if rows[y][x] == ink)
    if n < 100:
        fail('%s: no word "Veranda" above the bar (%d pixels of ink)' % (where, n))
    for y in list(range(0, 200)) + list(range(256, 480)):
        if any(p == ink for p in rows[y]):
            fail('%s: ink on row %d, away from the word and the bar' % (where, y))


def frames(gif, out):
    """(V626) the start screen to the desktop, frame by frame (the GIF's
    colours are near, not exact, where a frame has many)"""
    from PIL import Image
    im = Image.open(gif)
    fr = []
    try:
        while True:
            fr.append(im.convert('RGB'))
            im.seek(len(fr))
    except EOFError:
        pass
    sage = vram2png_rgb(SAGE)
    pts = [(x, y) for y in range(24, 480, 12) for x in range(4, 640, 12)
           if not (196 <= y < 300 and 160 <= x < 480)]   # (the word, the bar, the pointer)

    def near(c, d, t):
        return all(abs(i - j) <= t for i, j in zip(c, d))

    def sage_all(i):            # (but for the pointer: a sprite of 16 x 16, 4 points at most)
        px = fr[i].load()
        return sum(1 for p in pts if not near(px[p], sage, 12)) <= 4

    def off(i, r, s=True):      # points of frame i neither the sage (s) nor frame r's
        px, rx = fr[i].load(), fr[r].load()
        return [p for p in pts if not (s and near(px[p], sage, 12)) and not near(px[p], rx[p], 64)]

    def shot(i, j, what):
        fr[i].save(out + '-last.png')
        fr[j].save(out + '-first.png')
        fail('frames: %s; %s-last.png (frame %d), %s-first.png (frame %d)' % (what, out, i, out, j))

    start = next((i for i in range(len(fr)) if sage_all(i)), None)
    if start is None:
        fail('frames: no start screen in %d frames' % len(fr))
    shown = next((i for i in range(start, len(fr)) if not sage_all(i)), None)
    if shown is None or shown + 11 >= len(fr):
        fail('frames: the recording ends before the desktop')
    ref = shown + 10
    for i in range(shown + 1, len(fr)):
        if sage_all(i):
            shot(shown, i, 'frame %d the start screen again, after frame %d showed another colour' % (i, shown))
    lim = len(pts) // 20
    k = off(shown, ref)
    if len(k) > lim:
        px = fr[shown].load()
        shot(shown - 1, shown, 'frame %d (%d after the start screen\'s first) neither the sage nor the desktop at '
             '%d points (first %s: #%02X%02X%02X)' % (shown, shown - start, len(k), k[0], *px[k[0]]))
    k = off(shown + 1, ref, False)
    if len(k) > lim:
        shot(shown, shown + 1, 'frame %d, after the first with the desktop (%d), not the desktop at %d points '
             '(first %s)' % (shown + 1, shown, len(k), k[0]))
    fr[shown - 1].save(out + '-last.png')
    fr[shown + 1].save(out + '-first.png')
    print('ok    %d frames: the sage from frame %d (the text phase on) to %d, the desktop whole at frame %d (%s): '
          '%s-last.png, %s-first.png' % (len(fr), start, shown - 1, shown + 1,
                                         'frame %d cut between the two' % shown, out, out))


def main():
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__)
    if a[0] == 'text':
        v = vram(a[1])
        if v[VRAM] & 0x30 != 0x20:
            fail('text: not the text layer alone (DC_VIDEO $%02X)' % v[VRAM])
        if (v[VRAM + 1], v[VRAM + 2]) != (128, 128):
            fail('text: the scale is %d, %d (not 1)' % (v[VRAM + 1], v[VRAM + 2]))
        colours(v, 'text')
        rows = vram2png.compose(v)
        word_seen(rows, 'text')
        n = bar(rows, 'text', int(a[2]))
        save(rows, a[3])
        print('ok    the text phase: scale 1, sage and ink, "Veranda", the bar with %d of %d columns: %s' % (n, BN, a[3]))
    elif a[0] == 'bitmap':
        v = vram(a[1])
        if not any(v[VRAM] & (0x10 << i) and v[VRAM + COMPOSER + 512 + 7 * i] & 0x04 for i in (0, 1)):
            fail('bitmap: no bitmap layer shown')        # (layer 1 over the tiles from the wallpaper's stage on)
        colours(v, 'bitmap')
        rows = vram2png.compose(v)
        word_seen(rows, 'bitmap')
        n = bar(rows, 'bitmap', int(a[2]), '--min' in a)
        save(rows, a[3])
        print('ok    the start screen at 640 x 480: sage and ink, "Veranda", the bar with %d of %d columns: %s' % (n, BN, a[3]))
    elif a[0] == 'same':
        from PIL import Image
        p, q = Image.open(a[1]).convert('RGB'), Image.open(a[2]).convert('RGB')
        pp, qq = p.load(), q.load()
        diff = [(x, y) for y in range(480) for x in range(640)
                if pp[x, y] != qq[x, y] and not (BY <= y < BY + 4 and BX <= x < BX + BN * 8)]
        if diff:
            fail('the text phase and the bitmap differ at %d pixels outside the bar (first %s)' % (len(diff), diff[0]))
        print('ok    the text phase and the bitmap are the same picture but for the bar\'s progress')
    elif a[0] == 'desk':
        d = open(a[1], 'rb').read()
        v = d[len(d) - VDUMP:]
        if pal(v, 0) == SAGE and pal(v, 1) == INK:
            fail('desk: palette entries 0 and 1 still the start screen\'s')
        if len(d) >= 65536 + VDUMP and d[SPLASH]:
            fail('desk: the kernel\'s byte splash is $%02X, not 0' % d[SPLASH])
        print('ok    the desktop after it: the theme\'s palette, the start screen ended (splash 0)')
    elif a[0] == 'back':
        v = vram(a[1])
        if (v[VRAM + 1], v[VRAM + 2]) != (128, 128) or (pal(v, 0), pal(v, 1)) == (SAGE, INK):
            fail('back: the text screen is not as it was (scale %d, %d; entries $%03X, $%03X)' % (
                v[VRAM + 1], v[VRAM + 2], pal(v, 0), pal(v, 1)))
        print('ok    the text screen as it was: scale 1, BASIC\'s colours')
    elif a[0] == 'frames':
        frames(a[1], a[2])
    elif a[0] == 'word':
        v = vram(a[1])
        for row in (26, 27):
            for cx in range(36, 43):
                g = [v[(row * 8 + r) * 80 + cx] for r in range(8)]
                print('\t.byte ' + ', '.join('$%02X' % b for b in g))
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
