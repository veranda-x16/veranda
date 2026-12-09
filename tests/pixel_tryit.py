#!/usr/bin/env python3
"""gate pixel (DECISIONS V820-V825): Pixel Editor's Try it as VERA shows
it, from an x16emu dump (-dump V): layer 0 a tile map (its registers in
the dump: the map's size, the tiles' size and depth, the scroll), the
sprites over it (their attributes at $1FC00), 320 x 240 (the canvas
mode's scale). tools/vram2png.py draws bitmaps only, and no sprites.

usage: pixel_tryit.py <dump.bin> <out.png> [scale]
       prints the layer and each sprite shown
       pixel_tryit.py --same <before.bin> <after.bin>
       the editor's VRAM before Try it and after it the same: the 1 bpp
       screen, the canvas's picture, the palette, the sprites' attributes,
       the composer's and layers' registers (DC_VIDEO's bit 7 apart: the
       field, which the emulator turns each frame); the rest of VRAM is
       not the editor's (x16emu starts it random)
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
from vram2png import section, rgb, VRAM, COMPOSER, PALETTE   # noqa: E402

W, H = 320, 240


def tile_layer(v):
    """rows of palette entries (None: transparent) of layer 0's tile map"""
    cfg, mbr, tbr, hs0, hs1, vs0, vs1 = v[VRAM + COMPOSER + PALETTE:][:7]
    if cfg & 4:
        raise ValueError('layer 0 is a bitmap, not a tile map')
    bpp = 1 << (cfg & 3)
    mw, mh = 32 << ((cfg >> 4) & 3), 32 << ((cfg >> 6) & 3)
    tw, th = 16 if tbr & 1 else 8, 16 if tbr & 2 else 8
    mbase, tbase = mbr << 9, (tbr >> 2) << 11
    hs, vs = hs0 | (hs1 & 15) << 8, vs0 | (vs1 & 15) << 8
    tbytes = tw * th * bpp // 8
    info = 'layer 0: map %d x %d at $%05X, tiles %d x %d at %d bpp at $%05X, scroll %d, %d' % (
        mw, mh, mbase, tw, th, bpp, tbase, hs, vs)
    out = []
    for y in range(H):
        row = []
        my = (y + vs) % (mh * th)
        for x in range(W):
            mx = (x + hs) % (mw * tw)
            e = mbase + 2 * ((my // th) * mw + mx // tw)
            t = v[e] | (v[e + 1] & 3) << 8
            px, py = mx % tw, my % th
            if v[e + 1] & 4:
                px = tw - 1 - px
            if v[e + 1] & 8:
                py = th - 1 - py
            bit = (py * tw + px) * bpp
            b = v[tbase + t * tbytes + bit // 8]
            c = (b >> (8 - bpp - bit % 8)) & ((1 << bpp) - 1)
            if c and c < 16:
                c += (v[e + 1] >> 4) * 16
            row.append(c or None)
        out.append(row)
    return out, info


def sprites(v, rows):
    """the sprites (z above the layers) drawn into rows; their lines"""
    lines = []
    for n in range(128):
        a = v[0x1FC00 + 8 * n:][:8]
        if not (a[6] >> 2) & 3:
            continue
        addr = (a[0] | (a[1] & 15) << 8) << 5
        bpp = 8 if a[1] & 0x80 else 4
        x = a[2] | (a[3] & 3) << 8
        y = a[4] | (a[5] & 3) << 8
        w, h = 8 << ((a[7] >> 4) & 3), 8 << (a[7] >> 6)
        lines.append('sprite %d: %d x %d at %d bpp from $%05X at %d, %d%s%s' % (
            n, w, h, bpp, addr, x, y, ' flipped across' if a[6] & 1 else '', ' down' if a[6] & 2 else ''))
        for sy in range(h):
            for sx in range(w):
                X, Y = (x + sx) & 1023, (y + sy) & 1023
                if X >= W or Y >= H:
                    continue
                px = w - 1 - sx if a[6] & 1 else sx
                py = h - 1 - sy if a[6] & 2 else sy
                bit = (py * w + px) * bpp
                b = v[addr + bit // 8]
                c = (b >> (8 - bpp - bit % 8)) & ((1 << bpp) - 1)
                if c:
                    if c < 16:
                        c += (a[7] & 15) * 16
                    rows[Y][X] = c
    return lines


KEPT = [(0x00000, 0x02580, 'the 1 bpp screen'), (0x02800, 0x15400, 'the canvas'),
        (0x1FA00, 0x1FC00, 'the palette'), (0x1FC00, 0x20000, 'the sprites\' attributes'),
        (VRAM + 1, VRAM + COMPOSER + PALETTE + 14, 'the registers')]


def same(a, b):
    a, b = section(a), section(b)
    bad = [w for s, e, w in KEPT if a[s:e] != b[s:e]]
    if (a[VRAM] ^ b[VRAM]) & 0x7F:
        bad.append('DC_VIDEO')
    if bad:
        raise SystemExit('pixel_tryit: not as before: ' + ', '.join(bad))
    print('the same: ' + ', '.join(w for _, _, w in KEPT) + ', DC_VIDEO')


def main():
    if sys.argv[1] == '--same':
        return same(sys.argv[2], sys.argv[3])
    from PIL import Image
    v = section(sys.argv[1])
    scale = int(sys.argv[3]) if len(sys.argv) > 3 else 2
    video = v[VRAM]
    if not video & 0x10 or video & 0x20:
        raise SystemExit('pixel_tryit: layer 0 alone is not shown (DC_VIDEO $%02X)' % video)
    rows, info = tile_layer(v)
    print(info)
    if video & 0x40:
        for ln in sprites(v, rows):
            print(ln)
    img = Image.new('RGB', (W * scale, H * scale))
    px = img.load()
    for y in range(H):
        for x in range(W):
            c = rgb(v, rows[y][x] or 0)
            for j in range(scale):
                for i in range(scale):
                    px[x * scale + i, y * scale + j] = c
    img.save(sys.argv[2])


if __name__ == '__main__':
    main()
