#!/usr/bin/env python3
"""Gate web (DECISIONS V390-V395): the model of Veranda Web's pictures in
pages, for tests/web_look.py: a picture's file decoded by the references
gate picdec holds the X16's decoders to (tests/gif_ref.py, jpeg_ref.py at
its full size, png_ref.py over white), made smaller to the reader's column
(368 pixels across) or the full view's area (624 x 408 and 912 tiles) by
the decoders' rules (pic_model.scale: JPEG's and PNG's mean across and
nearest row down; GIF's the nearest pixel both ways, apps/web/pnear.s and
picgif.c), its pixels in the order the decoders hand them on (a GIF's
rows outside its image first, then its rows as they come: an interlaced
one's passes), then quant.c's and qpx.s's steps integer for integer: the
512 cells' histogram and the colours of 12 bits; 15 or fewer colours: each
its own entry; else the median cut to 15 boxes, each cell's nearest entry,
Floyd-Steinberg left to right ((w e + 8) >> 4, the error clamped to
-120..120, a row's carries 0 at its start, the rows below kept across the
whole picture); the tiles (4 bpp, 8 x 8, entry 0 outside the picture).

MIT licence (see LICENSE)."""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gif_ref  # noqa: E402
import jpeg_ref  # noqa: E402
import pic_model  # noqa: E402
import png_ref  # noqa: E402

V3 = [(c * 255 + 3) // 7 for c in range(8)]
COLW = 368


def kind_of(d):
    if d[:3] == b'GIF':
        return 1
    if d[:2] == b'\xff\xd8':
        return 2
    if d[:4] == b'\x89PNG':
        return 3
    return 0


def fit(pw, ph, mw, mh, view=False):
    """apps/web/pic.c's fit: the size shown"""
    ow, oh = pw, ph
    if ow > mw:
        oh = ph * mw // pw
        ow = mw
    if oh > mh:
        ow = pw * mh // ph
        oh = mh
    if view:
        while ((ow + 7) >> 3) * ((oh + 7) >> 3) > 912:
            ow = ow * 15 // 16
            oh = ph * ow // pw
    return max(ow, 1), max(oh, 1)


def gif_order(d, ph):
    """the logical rows in the order gif.c hands them on"""
    sw, sh, f = struct.unpack('<HHB', d[6:11])
    p = 13 + (3 * (2 << (f & 7)) if f & 0x80 else 0)
    while d[p] == 0x21:
        p += 2
        while d[p]:
            p += d[p] + 1
        p += 1
    gx, gy, gw, gh, ff = struct.unpack('<HHHHB', d[p + 1:p + 10])
    order = [y for y in range(ph) if y < gy or y - gy >= gh or not gw]
    if not gw or not gh:
        return order
    if ff & 0x40:
        rows = []
        for s, st in ((0, 8), (4, 8), (2, 4), (1, 2)):
            rows += list(range(s, gh, st))
    else:
        rows = list(range(gh))
    return order + [gy + r for r in rows if gy + r < ph]


def emitted(d, mw, mh, view=False):
    """(kind, pw, ph, ow, oh, [(oy, row of (r, g, b))] in the order the
    sink gets them)"""
    k = kind_of(d)
    if k == 1:
        pw, ph, rows, _ = gif_ref.decode(d)
        ow, oh = fit(pw, ph, mw, mh, view)
        out = []
        for y in gif_order(d, ph):
            a, b = y * oh // ph, (y + 1) * oh // ph
            if b > a:
                out.append((a, pic_model.scale([rows[y]], pw, 1, ow, 1, near=True)[0]))
        return k, pw, ph, ow, oh, out
    if k == 2:
        _, pw, ph, rows = jpeg_ref.decode(d, 1)
    else:
        pw, ph, rows = png_ref.decode(d)
    ow, oh = fit(pw, ph, mw, mh, view)
    sc = pic_model.scale(rows, pw, ph, ow, oh)
    out = []
    acc, oy = 0, 0
    for y in range(ph):
        acc += oh
        while acc >= ph:
            acc -= ph
            out.append((oy, sc[oy]))
            oy += 1
    return k, pw, ph, ow, oh, out


def wtab(w, e):
    return (w * e + 8) >> 4


def quantise(rows):
    """quant.c's palette: (exact, entries 1.. as (r, g, b) of 8 bits, the
    cells' entries)"""
    hist = [0] * 512
    cols = []
    over = False
    for _, row in rows:
        for r, g, b in row:
            hist[(r >> 5) * 64 + (g >> 5) * 8 + (b >> 5)] += 1
            if not over:
                c = (r >> 4, g >> 4, b >> 4)
                if c not in cols:
                    if len(cols) < 15:
                        cols.append(c)
                    else:
                        over = True
    if not over:
        return True, [None] + [(r * 17, g * 17, b * 17) for r, g, b in cols], cols

    def cnt(r, g, b):
        return hist[r * 64 + g * 8 + b]

    def shrink(lo, hi):
        n = 0
        mn, mx = [7, 7, 7], [0, 0, 0]
        for r in range(lo[0], hi[0] + 1):
            for g in range(lo[1], hi[1] + 1):
                for b in range(lo[2], hi[2] + 1):
                    k = cnt(r, g, b)
                    if k:
                        n += k
                        for i, v in enumerate((r, g, b)):
                            mn[i] = min(mn[i], v)
                            mx[i] = max(mx[i], v)
        return [mn, mx, n]

    def planes(bx, a):
        pl = [0] * 8
        lo, hi = bx[0], bx[1]
        for r in range(lo[0], hi[0] + 1):
            for g in range(lo[1], hi[1] + 1):
                for b in range(lo[2], hi[2] + 1):
                    pl[(r, g, b)[a]] += cnt(r, g, b)
        return pl

    boxes = [shrink([0, 0, 0], [7, 7, 7])]
    while len(boxes) < 15:
        best, j = 0, None
        for i, bx in enumerate(boxes):
            if any(bx[1][a] > bx[0][a] for a in range(3)) and bx[2] > best:
                best, j = bx[2], i
        if j is None:
            break
        bx = boxes[j]
        a = 1
        sa = bx[1][1] - bx[0][1]
        if bx[1][0] - bx[0][0] > sa:
            a, sa = 0, bx[1][0] - bx[0][0]
        if bx[1][2] - bx[0][2] > sa:
            a = 2
        pl = planes(bx, a)
        s = 0
        p = bx[0][a]
        while p < bx[1][a]:
            s += pl[p]
            if s * 2 >= bx[2]:
                break
            p += 1
        if p == bx[1][a]:
            p -= 1
        lo2, hi2 = list(bx[0]), list(bx[1])
        hi1 = list(bx[1])
        hi1[a] = p
        lo2[a] = p + 1
        boxes[j] = shrink(bx[0], hi1)
        boxes.append(shrink(lo2, hi2))
    pal = [None]
    for bx in boxes:
        c = []
        for a in range(3):
            pl = planes(bx, a)
            s = sum(pl[p] * V3[p] for p in range(8))
            m = (s + bx[2] // 2) // bx[2]
            c.append((m * 15 + 127) // 255 * 17)
        pal.append(tuple(c))
    qmap = []
    for cl in range(512):
        r, g, b = V3[cl >> 6], V3[(cl >> 3) & 7], V3[cl & 7]
        bd, k = 0xFFFF, 1
        for i in range(1, len(pal)):
            d = sum((abs(v - p) >> 1) ** 2 for v, p in zip((r, g, b), pal[i]))
            if d < bd:
                bd, k = d, i
        qmap.append(k)
    return False, pal, qmap


def indices(rows, ow, oh, exact, pal, q):
    """qpx.s's second pass: each output pixel's entry ([oh][ow], 0 never
    drawn)"""
    out = [[0] * ow for _ in range(oh)]
    E = [[0] * (ow + 2) for _ in range(3)]
    for oy, row in rows:
        if exact:
            for x, (r, g, b) in enumerate(row):
                out[oy][x] = q.index((r >> 4, g >> 4, b >> 4)) + 1
            continue
        car, pa, pb = [0, 0, 0], [0, 0, 0], [0, 0, 0]
        for x, p in enumerate(row):
            v = [min(255, max(0, p[k] + E[k][x + 1] + car[k])) for k in range(3)]
            i = q[(v[0] >> 5) * 64 + (v[1] >> 5) * 8 + (v[2] >> 5)]
            for k in range(3):
                e = min(120, max(-120, v[k] - pal[i][k]))
                car[k] = wtab(7, e)
                E[k][x] = pa[k] + wtab(3, e)
                pa[k] = pb[k] + wtab(5, e)
                pb[k] = wtab(1, e)
            out[oy][x] = i
        for k in range(3):
            E[k][ow] = pa[k]
    return out


def picture(d, mw=COLW, mh=512, view=False):       # (V468: a page's, 64 tile rows at most)
    """(kind, pw, ph, ow, oh, tiles: {(tx, ty): 8 rows of 8 (r, g, b) or None})"""
    k, pw, ph, ow, oh, rows = emitted(d, mw, mh, view)
    exact, pal, q = quantise(rows)
    idx = indices(rows, ow, oh, exact, pal, q)
    tiles = {}
    for ty in range((oh + 7) // 8):
        for tx in range((ow + 7) // 8):
            t = []
            for y in range(8):
                rr = []
                for x in range(8):
                    X, Y = tx * 8 + x, ty * 8 + y
                    i = idx[Y][X] if X < ow and Y < oh else 0
                    rr.append(pal[i] if i else None)
                t.append(rr)
            tiles[(tx, ty)] = t
    return k, pw, ph, ow, oh, tiles
