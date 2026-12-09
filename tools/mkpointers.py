#!/usr/bin/env python3
"""Veranda's pointer shapes (SetPointer, DECISIONS V51): 16x16 sprites at
4 bpp in sprite palette offset 1 (entries 16-31): 0 transparent, 1 the
outline (entry 17: Look 2's dark slate $112, DECISIONS V74), 2 white (18),
3 grey (19), 4 light grey (20).

usage: mkpointers.py <out.inc> [--png out.png]

Writes ca65 source: PtrRle (the shapes in slot order, 128 bytes each
as the slot has them: the arrow, the I-beam, the crosshair, then the busy
pointer's BUSY_FRAMES frames; DECISIONS V531: run-length coded, a byte a
run of one pixel value: value * 32 + the run's length - 1, runs of 1-32
pixels, left to right, top to bottom, shape after shape; $FF the end;
bank G2's PointerInit unpacks it into the slot), PtrHotX and PtrHotY (each shape's hot spot), PtrPal (entries
17-20, $0RGB). The gates import shapes() to check sprite 0's slot in a
VRAM dump. The pictures are Veranda's own (MIT).
"""
import math
import sys

BUSY_FRAMES = 8
SLOT_OFFSET = 512               # in sprite 0's 2 KB slot: after a 32x32 DrawSprite picture
PAL = [0x112, 0xFFF, 0x889, 0xCCD]      # entries 17-20 (V74: Look 2's slate greys)

ARROW = [                       # Veranda Look 2 (DECISIONS V74): the
    "1000000000000000",         # proposal's pointer_sprite(): a white
    "1100000000000000",         # arrow, a dark outline
    "1210000000000000",
    "1221000000000000",
    "1222100000000000",
    "1222210000000000",
    "1222221000000000",
    "1222222100000000",
    "1222222210000000",
    "1222222221000000",
    "1222221111100000",
    "1221221000000000",
    "1210122100000000",
    "1100122100000000",
    "1000012210000000",
    "0000011110000000",
]

IBEAM = [
    "0000000000000000",
    "0002220222000000",
    "0002112112000000",
    "0000221220000000",
    "0000021200000000",
    "0000021200000000",
    "0000021200000000",
    "0000221220000000",
    "0000211120000000",
    "0000221220000000",
    "0000021200000000",
    "0000021200000000",
    "0000021200000000",
    "0000221220000000",
    "0002112112000000",
    "0002220222000000",
]

CROSS = [
    "0000002220000000",
    "0000002120000000",
    "0000002120000000",
    "0000002120000000",
    "0000002120000000",
    "0000002220000000",
    "2222220002222220",
    "2111110000111120",
    "2222220002222220",
    "0000002220000000",
    "0000002120000000",
    "0000002120000000",
    "0000002120000000",
    "0000002120000000",
    "0000002220000000",
    "0000000000000000",
]


def busy(f):
    """frame f of the busy pointer (V522, Look 3): an hourglass, its two
    caps and its glass outlined dark, the glass white, the sand grey; the
    top's sand runs into the bottom over the eight frames, a grain falling
    through the neck (light grey where it is between two grains)"""
    rows = [[0] * 16 for _ in range(16)]
    for x in range(2, 14):                  # the caps
        rows[0][x] = rows[1][x] = rows[14][x] = rows[15][x] = 1
    # the glass: half-width w(y) for rows 2-13, narrowest at 7-8
    half = {2: 5, 3: 5, 4: 4, 5: 3, 6: 2, 7: 1, 8: 1, 9: 2, 10: 3, 11: 4, 12: 5, 13: 5}
    for y, w in half.items():
        rows[y][7 - w] = rows[y][8 + w] = 1
        for x in range(8 - w, 8 + w):
            rows[y][x] = 2
    top = [3, 4, 5, 6]                      # the top's sand rows, emptied from the top
    bot = [13, 12, 11, 10]                  # the bottom's, filled from the bottom
    gone = f // 2                           # rows of sand moved (0-3)
    for i, y in enumerate(top):
        if i >= gone:
            w = half[y]
            for x in range(8 - w, 8 + w):
                rows[y][x] = 3
    for i, y in enumerate(bot):
        if i < gone + 1:
            w = half[y]
            for x in range(8 - w, 8 + w):
                rows[y][x] = 3
    # the stream through the neck: a grain at one of rows 7-10, by frame
    gy = 7 + (f % 4)
    if rows[gy][7] == 2:
        rows[gy][7] = rows[gy][8] = 3 if f % 2 == 0 else 4
    return [''.join(str(v) for v in r) for r in rows]


def shapes():
    """[(name, rows, hot x, hot y)] in slot order"""
    s = [('arrow', ARROW, 0, 0), ('ibeam', IBEAM, 6, 8), ('cross', CROSS, 7, 7)]
    s += [('busy%d' % f, busy(f), 7, 7) for f in range(BUSY_FRAMES)]
    return s


def packed(rows):
    out = bytearray()
    for r in rows:
        assert len(r) == 16, r
        for i in range(8):
            out.append((int(r[2 * i]) << 4) | int(r[2 * i + 1]))
    return bytes(out)


def runs(sh):
    """(V531) the shapes' pixels run-length coded, as PointerInit unpacks
    them: a byte a run (value * 32 + length - 1, 1-32 pixels), $FF last"""
    px = [int(c) for _, rows, _, _ in sh for r in rows for c in r]
    out, i = bytearray(), 0
    while i < len(px):
        j = i
        while j < len(px) and px[j] == px[i] and j - i < 32:
            j += 1
        assert px[i] < 7
        out.append(px[i] << 5 | (j - i - 1))
        i = j
    return bytes(out + b'\xFF')


def unruns(rle):
    """the slot's bytes (two pixels a byte, the first in the high half)"""
    px = []
    for b in rle[:-1]:
        px += [b >> 5] * ((b & 31) + 1)
    return bytes(px[i] << 4 | px[i + 1] for i in range(0, len(px), 2))


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sh = shapes()
    o = ['; generated by tools/mkpointers.py: Veranda\'s pointer shapes (16x16, 4 bpp)',
         'PTR_SHAPES = %d' % len(sh), 'PTR_BUSY_FRAMES = %d' % BUSY_FRAMES,
         'PTR_SLOT_OFFSET = %d' % SLOT_OFFSET, '.ifdef PTR_DATA', 'PtrRle:']
    rle = runs(sh)
    assert unruns(rle) == b''.join(packed(s[1]) for s in sh)
    for i in range(0, len(rle), 16):
        o.append('\t.byte ' + ', '.join('$%02X' % v for v in rle[i:i + 16]))
    o.append('PtrHotX:\t.byte ' + ', '.join(str(s[2]) for s in sh))
    o.append('PtrHotY:\t.byte ' + ', '.join(str(s[3]) for s in sh))
    o.append('PtrPal:\t.word ' + ', '.join('$%04X' % p for p in PAL))
    o.append('.endif')
    open(sys.argv[1], 'w').write('\n'.join(o) + '\n')
    if '--png' in sys.argv:
        from PIL import Image
        cols = {0: (0, 160, 160), 1: (0, 0, 0), 2: (255, 255, 255), 3: (136, 136, 136), 4: (204, 204, 204)}
        img = Image.new('RGB', (len(sh) * 20 * 4, 20 * 4), (0, 160, 160))
        for i, (_, rows, _, _) in enumerate(sh):
            for y, r in enumerate(rows):
                for x, ch in enumerate(r):
                    for a in range(4):
                        for b in range(4):
                            img.putpixel(((i * 20 + 2 + x) * 4 + a, (2 + y) * 4 + b), cols[int(ch)])
        img.save(sys.argv[sys.argv.index('--png') + 1])


if __name__ == '__main__':
    main()
