#!/usr/bin/env python3
"""Gate maps (DECISIONS V449): Veranda Maps' screens made again on the PC.

The same steps as the program, in Python: each tile's indices and colours
(the X16's own decoding: a PNG's colours rounded to VERA's 12 bits, an
index each as they come, 255 at most, then the nearest by 3|R| + 4|G| +
2|B|; the modem's: veranda-zimodem's host/vpic, its T4 reply's palettes
and tiles, an index its palette's number times 16 and its entry), the
palette's entries given out as view.c gives them (the same colour's, else
the first free from 21, else the nearest by 3 R^2 + 4 G^2 + 2 B^2), in the
order the session's log says the tiles' LUTs were made and given back;
then a shot's canvas: the bars (the theme's entries), the scale (geo.c's
integer steps), the map's tiles at the view's place, a panel; and the
attribution's line of the 1 bpp screen in the system font.
"""
import io
import os
import struct
import subprocess
import sys
import tempfile

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'apps', 'maps'))
import mkgeo  # noqa: E402

GEO = mkgeo.table()
MAP_Y0, MAP_H, MAP_W, BAR_Y = 16, 200, 320, 216
C_PAPER, C_INK, C_CHROME, C_SELECT, C_GROUND, G_FIRST = 0, 1, 2, 4, 16, 21
GROUND = 0xEED
TQ = [(v * 15 + 127) // 255 for v in range(256)]


# ------------------------------------------------------------------ geo.c
def muldiv(a, b, c):
    return (a * b) // c


T1 = 1 << 24


def diffs(gi):
    return GEO[gi + 1] - GEO[gi], GEO[gi + 2] - 2 * GEO[gi + 1] + GEO[gi]


def fwd(a):
    gi = min(a // 1250000, len(GEO) - 3)
    d1, d2 = diffs(gi)
    t = muldiv(a - gi * 1250000, T1, 1250000)
    u = muldiv(t, T1 - t, T1)
    return gi, d1, GEO[gi] + muldiv(d1, t, T1) - muldiv(d2, u, 2 * T1)


HALF = 1 << 26
NICE = [1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 50000,
        100000, 200000, 500000, 1000000, 2000000, 5000000]


def scale(z, cy):
    """geo_scale: (pixels, text)"""
    y = cy << (19 - z)
    _, d1, _ = fwd(HALF - y if y <= HALF else y - HALF)
    mm = muldiv(156543034, GEO[1], d1) >> z
    mm = mm or 1
    best, bp = 1, 0
    for n in NICE:
        px = muldiv(n, 1000, mm)
        if px > 80:
            break
        best, bp = n, px
    return bp, ('%d km' % (best // 1000)) if best >= 1000 else ('%d m' % best)


def ywork(lat):
    LATMAX = 850511287
    lat = max(-LATMAX, min(LATMAX, lat))
    _, _, f = fwd(abs(lat))
    f = min(f, HALF)
    return HALF + f if lat < 0 else HALF - f


def back(y):
    """a pixel (zoom 19) back to its latitude: geo.c's back"""
    def bk(f):
        a, b = 0, len(GEO) - 2
        while b - a > 1:
            m = (a + b) >> 1
            if GEO[m] <= f:
                a = m
            else:
                b = m
        gi = a
        d1, d2 = diffs(gi)

        def fq(t):
            u = muldiv(t, T1 - t, T1)
            return GEO[gi] + muldiv(d1, t, T1) - muldiv(d2, u, 2 * T1)
        t = min(muldiv(f - GEO[gi], T1, d1), T1 - 1)
        for _ in range(2):
            e = f - fq(t)
            t = t + muldiv(e, T1, d1) if e >= 0 else max(0, t - muldiv(-e, T1, d1))
            t = min(T1 - 1, t)
        return gi * 1250000 + muldiv(t, 1250000, T1)
    return bk(HALF - y) if y <= HALF else -bk(y - HALF)


def xwork(lon):
    return muldiv(lon + 1800000000, 0x8000000, 3600000000)


# ------------------------------------------------------------------ the tiles' indices
def x16_tile(png):
    """(indices 65,536, palette {index: colour}, used set): sink.s's"""
    im = Image.open(io.BytesIO(png))
    assert 'transparency' not in im.info, 'a tile with transparency (the model has no alpha over white)'
    rgb = im.convert('RGB').tobytes()
    cell = {}
    pal = []
    out = bytearray(65536)
    for i in range(65536):
        r, g, b = rgb[3 * i], rgb[3 * i + 1], rgb[3 * i + 2]
        c = TQ[r] << 8 | TQ[g] << 4 | TQ[b]
        k = cell.get(c)
        if k is None:
            if len(pal) < 255:
                k = len(pal)
                pal.append(c)
            else:
                bd, k = 256, 0
                for j, q in enumerate(pal):
                    d = 3 * abs((q >> 8) - (c >> 8)) + 4 * abs(((q >> 4) & 15) - ((c >> 4) & 15)) + 2 * abs((q & 15) - (c & 15))
                    if d < bd:
                        bd, k = d, j
            cell[c] = k
        out[i] = k
    return bytes(out), {i: c for i, c in enumerate(pal)}, set(out)


VPIC = os.environ.get('VPIC_HOST')
_vcache = {}


def vpic_tile(png, level):
    """the modem's T4 reply (VPIC 1.0: one palette; 1.1: up to 15) as indices"""
    key = (hash(png), level)
    if key in _vcache:
        return _vcache[key]
    q = '256,256,1024,15,T4,FFF,R' + (',15' if level == 2 else '')
    prog = os.environ.get('VPIC_HOST10' if level == 1 else 'VPIC_HOST', VPIC)
    assert prog, 'VPIC_HOST (and VPIC_HOST10): veranda-zimodem\'s host/vpic'
    fd, t = tempfile.mkstemp(suffix='.png')
    os.write(fd, png)
    os.close(fd)
    r = subprocess.run([prog, 'convert', t, q], capture_output=True).stdout
    os.remove(t)
    assert r[:2] == b'VP' and r[3] == 0, 'vpic: not a picture'
    form2 = r[2] == 2
    npal = r[17] if form2 else 1
    pal = {}
    o = 32
    for k in range(15):
        pal[1 + k] = r[o + 2 * k] | (r[o + 2 * k + 1] & 15) << 8
    o = 62
    for p_ in range(1, npal):
        for k in range(15):
            pal[p_ * 16 + 1 + k] = r[o + 2 * k] | (r[o + 2 * k + 1] & 15) << 8
        o += 30
    tp = r[o:o + 1024] if form2 else bytes(1024)
    if form2:
        o += 1024
    tiles = r[o:o + 32768]
    out = bytearray(65536)
    for t in range(1024):
        ty, tx = divmod(t, 32)
        pp = tp[t] << 4
        for y in range(8):
            for x in range(8):
                b = tiles[t * 32 + y * 4 + x // 2]
                v = b >> 4 if x % 2 == 0 else b & 15
                out[(ty * 8 + y) * 256 + tx * 8 + x] = pp | v
    res = (bytes(out), pal, set(out))
    _vcache[key] = res
    return res


def vmt(path):
    """a cache file: (header, palette {index: colour} for the 256, used set, indices)"""
    d = open(path, 'rb').read()
    assert d[:4] == b'VMT\x01', path
    pal = {i: struct.unpack_from('<H', d, 32 + 2 * i)[0] for i in range(256)}
    used = {i for i in range(256) if d[544 + i // 8] >> (i % 8) & 1}
    out = bytearray()
    o = 576
    for _ in range(256):
        rowb = bytearray()
        while len(rowb) < 256:
            c = d[o]
            o += 1
            if c < 128:
                rowb += d[o:o + c + 1]
                o += c + 1
            elif c > 128:
                rowb += bytes([d[o]]) * (257 - c)
                o += 1
        out += rowb[:256]
    return d[:32], pal, used, bytes(out)


# ------------------------------------------------------------------ the palette (view.c)
class Palette:
    def __init__(self):
        self.cell = {}
        self.gref = [0] * 256
        self.gcol = [0] * 256
        self.vera = {}                  # entries written (VERA's)
        self.luts = {}                  # tile key: (lut, gu)

    def reset(self):
        self.cell = {}
        self.gref = [0] * 256
        self.vera[C_GROUND] = GROUND

    def gal(self, c, gu):
        e = self.cell.get(c, 0)
        if not e:
            e = next((k for k in range(G_FIRST, 256) if not self.gref[k]), 0)
            if e:
                self.cell[c] = e
                self.gcol[e] = c
                self.vera[e] = c
            else:
                bd, best = 0xFFFF, G_FIRST
                for k in range(G_FIRST, 256):
                    q = self.gcol[k]
                    dr, dg, db = abs((q >> 8) - (c >> 8)), abs(((q >> 4) & 15) - ((c >> 4) & 15)), abs((q & 15) - (c & 15))
                    d = 3 * dr * dr + 4 * dg * dg + 2 * db * db
                    if d < bd:
                        bd, best = d, k
                e = best
        if e not in gu:
            gu.add(e)
            self.gref[e] += 1
        return e

    def make(self, key, pal, used):
        gu = set()
        lut = [C_GROUND] * 256
        for k in range(256):
            if k in used:
                lut[k] = self.gal(pal.get(k, 0) & 0xFFF, gu)
        self.luts[key] = (lut, gu)

    def free(self, key):
        if key not in self.luts:
            return
        _, gu = self.luts.pop(key)
        for e in sorted(gu):
            self.gref[e] -= 1
            if not self.gref[e] and self.cell.get(self.gcol[e]) == e:
                del self.cell[self.gcol[e]]


# ------------------------------------------------------------------ the canvas
class Canvas:
    def __init__(self):
        self.b = bytearray(76800)

    def rect(self, x, y, w, h, c):
        for yy in range(y, y + h):
            self.b[yy * 320 + x:yy * 320 + x + w] = bytes([c]) * w


BX0, BX1 = [2, 220, 268, 304], [34, 260, 282, 318]
PX0, PW, PY0, PTOP, PROW = 20, 280, 24, 15, 12


def bars(cv, z, cy):
    cv.rect(0, 0, 320, 15, C_CHROME)
    cv.rect(0, 15, 320, 1, C_INK)
    for x0, x1 in zip(BX0, BX1):
        w = x1 - x0
        cv.rect(x0, 2, w, 1, C_INK)
        cv.rect(x0, 12, w, 1, C_INK)
        cv.rect(x0, 3, 1, 9, C_INK)
        cv.rect(x0 + w - 1, 3, 1, 9, C_INK)
        cv.rect(x0 + 1, 3, w - 2, 9, C_PAPER)
    cv.rect(0, BAR_Y, 320, 1, C_INK)
    cv.rect(0, BAR_Y + 1, 320, 23, C_CHROME)
    px, txt = scale(z, cy)
    cv.rect(4, 224, px, 2, C_INK)
    cv.rect(4, 220, 1, 6, C_INK)
    cv.rect(4 + px - 1, 220, 1, 6, C_INK)
    return px, txt


def panel(cv, n, sel):
    h = PTOP + n * PROW + 4
    cv.rect(PX0, PY0, PW, h, C_PAPER)
    cv.rect(PX0, PY0, PW, 1, C_INK)
    cv.rect(PX0, PY0 + h - 1, PW, 1, C_INK)
    cv.rect(PX0, PY0, 1, h, C_INK)
    cv.rect(PX0 + PW - 1, PY0, 1, h, C_INK)
    cv.rect(PX0 + 1, PY0 + 1, PW - 2, PTOP - 1, C_CHROME)
    cv.rect(PX0 + 1, PY0 + PTOP, PW - 2, 1, C_INK)
    for i in range(n):
        y = PY0 + PTOP + 2 + i * PROW
        cv.rect(PX0 + 1, y, PW - 2, PROW, C_SELECT if i == sel else C_PAPER)
    return h


def map_tiles(cv, shot, tiles, luts):
    """the live tiles at the view's place (the ground where none is drawn)"""
    vx, vy, z = shot['vx'], shot['vy'], shot['z']
    cv.rect(0, MAP_Y0, MAP_W, MAP_H, C_GROUND)
    for st, lut, tx, ty in shot['live']:
        if st not in (2, 3, 5) or not lut:
            continue
        key = (z, tx, ty)
        idx = tiles[key][3] if len(tiles[key]) > 3 else tiles[key][0]
        lt = luts[key][0]
        sx, sy = tx * 256 - vx, ty * 256 - vy
        for r in range(max(0, -sy), min(256, MAP_H - sy)):
            yy = MAP_Y0 + sy + r
            a, b = max(0, -sx), min(256, MAP_W - sx)
            cv.b[yy * 320 + sx + a:yy * 320 + sx + b] = bytes(lt[idx[r * 256 + c]] for c in range(a, b))


# ------------------------------------------------------------------ the 1 bpp text
_fonts = None


def fonts():
    global _fonts
    if _fonts is None:
        import importlib.util
        s = importlib.util.spec_from_file_location('web_look', os.path.join(HERE, 'web_look.py'))
        m = importlib.util.module_from_spec(s)
        s.loader.exec_module(m)
        _fonts = (m.UI, m.SYS)
    return _fonts


SYS_BASE = 6


def cut(s, font, w):
    s = s[:92]
    if font.width(s) <= w:
        return s
    w -= font.width(b'...')
    while s and font.width(s) > w:
        s = s[:-1]
    return s + b'...'


def text_bits(x, ybase, s, font, base):
    """the 1 bpp pixels (a set of (x, y)) PutString draws"""
    out = set()
    y = ybase - base
    for b in s:
        st, w = font.glyph(b)
        for r in range(font.h):
            for c in range(w):
                if font.px(r, st + c):
                    out.add((x + c, y + r))
        x += w
    return out


def attribution(att):
    _, sysf = fonts()
    return text_bits(4, 229 + SYS_BASE, cut(att, sysf, 312), sysf, SYS_BASE)


def scale_label(px, txt):
    _, sysf = fonts()
    return text_bits(8 + px, 218 + SYS_BASE, txt.encode(), sysf, SYS_BASE)


def ink_at(ink, x, y):
    return ink[y * 40 + x // 8] >> (7 - (x & 7)) & 1


# ------------------------------------------------------------------ the screenshots
def rgb(pal, i):
    lo, hi = pal[2 * i], pal[2 * i + 1]
    return ((hi & 15) * 17, (lo >> 4) * 17, (lo & 15) * 17)


def png(raw, out, scale2=True):
    can, pal, ink = raw[:76800], raw[76800:77312], raw[77312:86912]
    P = [rgb(pal, i) for i in range(256)]
    im = Image.new('RGB', (320, 240))
    px = im.load()
    for y in range(240):
        for x in range(320):
            px[x, y] = P[1] if ink_at(ink, x, y) else P[can[y * 320 + x]]
    if scale2:
        im = im.resize((640, 480), Image.NEAREST)
    im.save(out)
