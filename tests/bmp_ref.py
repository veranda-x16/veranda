#!/usr/bin/env python3
"""Gate picdec (DECISIONS V300): BMP pictures for the SDK's bmp.c, and a
reference decoder for them, in Python alone.

    make(kind)      the test pictures (bytes): 1, 4, 8 bits (palettes, one
                    shorter than the bits allow), 16 (5-5-5), 24, 32;
                    BI_BITFIELDS 16 (5-6-5) and 32 (masks in a version 4
                    header); RLE8 and RLE4 (runs, absolute runs, a delta,
                    the lines' ends, the picture's end early); top-down;
                    version 5's header; odd
                    widths (the rows' padding); refused: OS/2's 12-byte
                    header, a JPEG in a BMP
    decode(data)    (w, h, rows of (r, g, b), rows of indices or None): as
                    bmp.c must give it (a channel of fewer than 8 bits
                    widened to v * 255 / (2^n - 1), as Pillow does; RLE's
                    pixels skipped index 0; alpha not used)

Pillow is a second opinion (pillow_same) where it decodes the same way.
"""
import io
import random
import struct

KINDS = ['b1', 'b4', 'b8', 'b16', 'b24', 'b32', 'b565', 'b32bf', 'top', 'v5', 'rle8', 'rle4', 'rledelta', 'os2', 'jpeg']
E_DATA = 3


class Bad(Exception):
    def __init__(self, code):
        Exception.__init__(self, code)
        self.code = code


# ---------------------------------------------------------------- the writer

def bmp(w, h, bpp, rows, pal=None, comp=0, masks=None, hsize=40, topdown=False, data=None, ncol=None):
    """rows: top-down rows of indices (bpp <= 8) or of values (16, 32) or of
    (r, g, b) (24); data: the pixel bytes as they are (RLE)"""
    if data is None:
        out = bytearray()
        rb = ((w * bpp + 31) // 32) * 4
        for row in (rows if topdown else rows[::-1]):
            b = bytearray()
            if bpp <= 8:
                acc, n = 0, 0
                for v in row:
                    acc = (acc << bpp) | v
                    n += bpp
                    if n == 8:
                        b.append(acc)
                        acc = n = 0
                if n:
                    b.append(acc << (8 - n))
            elif bpp == 24:
                for r, g, bl in row:
                    b += bytes((bl, g, r))
            elif bpp == 16:
                for v in row:
                    b += struct.pack('<H', v)
            else:
                for v in row:
                    b += struct.pack('<I', v)
            out += b + bytes(rb - len(b))
        data = bytes(out)
    pal = pal or []
    pb = b''.join(bytes((bl, g, r, 0)) for r, g, bl in pal)
    extra = b''
    if hsize == 40 and comp == 3:
        extra = struct.pack('<III', *masks)
    info = struct.pack('<IiiHHIIiiII', hsize, w, -h if topdown else h, 1, bpp, comp, len(data), 2835, 2835,
                       len(pal) if ncol is None else ncol, 0)
    if hsize > 40:
        m = masks or (0, 0, 0)
        info += struct.pack('<IIII', m[0], m[1], m[2], 0)
        info += bytes(hsize - len(info))
    off = 14 + len(info) + len(extra) + len(pb)
    return b'BM' + struct.pack('<IHHI', off + len(data), 0, 0, off) + info + extra + pb + data


def rle8(rows):
    """top-down rows of indices -> RLE8 (bottom-up): runs of equal pixels,
    the rest absolute (3 or more) or runs of 1; a delta over a gap row"""
    out = bytearray()
    for y, row in enumerate(rows[::-1]):
        x = 0
        while x < len(row):
            n = 1
            while x + n < len(row) and row[x + n] == row[x] and n < 255:
                n += 1
            if n >= 2:
                out += bytes((n, row[x]))
                x += n
                continue
            k = 0
            while x + k < len(row) and k < 255 and (x + k + 1 >= len(row) or row[x + k + 1] != row[x + k]):
                k += 1
            if k >= 3:
                out += bytes((0, k)) + bytes(row[x:x + k]) + (b'\0' if k & 1 else b'')
                x += k
            else:
                out += bytes((1, row[x]))
                x += 1
        out += b'\0\0'
    return bytes(out[:-2] + b'\0\1')


def rle4(rows):
    out = bytearray()
    for row in rows[::-1]:
        x = 0
        while x < len(row):
            if x + 1 < len(row) and row[x] != row[x + 1] and x + 8 <= len(row) and (x // 8) % 2:
                k = 8                   # an absolute run of 8 nibbles
                b = bytes((row[x + i] << 4) | row[x + i + 1] for i in range(0, k, 2))
                out += bytes((0, k)) + b + (b'\0' if len(b) & 1 else b'')
                x += k
                continue
            a = row[x]
            bb = row[x + 1] if x + 1 < len(row) else 0
            n = 2
            while x + n < len(row) and n < 254 and row[x + n] == (a if n % 2 == 0 else bb):
                n += 1
            n = min(n, len(row) - x)
            out += bytes((n, (a << 4) | bb))
            x += n
        out += b'\0\0'
    return bytes(out[:-2] + b'\0\1')


def palette(n, r):
    return [(r.randrange(256), r.randrange(256), r.randrange(256)) for _ in range(n)]


def make(kind):
    r = random.Random(kind)
    if kind == 'b1':
        w, h = 37, 20
        rows = [[((x // 3) ^ (y // 2)) & 1 for x in range(w)] for y in range(h)]
        return bmp(w, h, 1, rows, [(10, 20, 30), (240, 230, 100)])
    if kind == 'b4':
        w, h = 50, 30
        rows = [[(x + y) % 16 for x in range(w)] for y in range(h)]
        return bmp(w, h, 4, rows, palette(16, r))
    if kind == 'b8':                    # a palette of 200 (biClrUsed)
        w, h = 70, 41
        rows = [[(x * 3 + y) % 200 for x in range(w)] for y in range(h)]
        return bmp(w, h, 8, rows, palette(200, r))
    if kind == 'b16':                   # 5-5-5
        w, h = 45, 23
        rows = [[((x % 32) << 10) | ((y % 32) << 5) | ((x + y) % 32) for x in range(w)] for y in range(h)]
        return bmp(w, h, 16, rows)
    if kind == 'b24':
        w, h = 61, 33
        rows = [[(x * 4 % 256, y * 7 % 256, (x * y) % 256) for x in range(w)] for y in range(h)]
        return bmp(w, h, 24, rows)
    if kind == 'b32':                   # BGRx
        w, h = 40, 25
        rows = [[(r.randrange(256) << 24) | (x * 6 << 16) | (y * 10 << 8) | 77 for x in range(w)] for y in range(h)]
        return bmp(w, h, 32, rows)
    if kind == 'b565':
        w, h = 47, 21
        rows = [[((x % 32) << 11) | ((y * 3 % 64) << 5) | ((x * y) % 32) for x in range(w)] for y in range(h)]
        return bmp(w, h, 16, rows, comp=3, masks=(0xF800, 0x07E0, 0x001F))
    if kind == 'b32bf':                 # masks R 0xFF00, G 0xFF0000, B 0xFF000000 in a v4 header
        w, h = 33, 19
        rows = [[(((x * 7) % 256) << 8) | (((y * 13) % 256) << 16) | ((x * y % 256) << 24) | 5 for x in range(w)]
                for y in range(h)]
        return bmp(w, h, 32, rows, comp=3, masks=(0xFF00, 0xFF0000, 0xFF000000), hsize=108)
    if kind == 'top':                   # top-down 24-bit
        w, h = 30, 18
        rows = [[(y * 14, x * 8, 128) for x in range(w)] for y in range(h)]
        return bmp(w, h, 24, rows, topdown=True)
    if kind == 'v5':                    # a version 5 header, 8 bits
        w, h = 31, 15
        rows = [[(x * y) % 64 for x in range(w)] for y in range(h)]
        return bmp(w, h, 8, rows, palette(64, r), hsize=124)
    if kind == 'rle8':
        w, h = 64, 30
        rows = [[(x // 5) % 9 if y % 3 else r.randrange(40) for x in range(w)] for y in range(h)]
        return bmp(w, h, 8, rows, palette(40, r), comp=1, data=rle8(rows))
    if kind == 'rle4':
        w, h = 48, 22
        rows = [[(x // 3 + y) % 16 for x in range(w)] for y in range(h)]
        return bmp(w, h, 4, rows, palette(16, r), comp=2, data=rle4(rows))
    if kind == 'rledelta':              # RLE8 with a delta and an early end of line
        w, h = 20, 6
        pal = palette(8, r)
        d = bytes((4, 1)) + b'\0\2\3\1' + bytes((3, 2)) + b'\0\0' + bytes((20, 5)) + b'\0\0' + b'\0\1'
        return bmp(w, h, 8, None, pal, comp=1, data=d)
    if kind == 'os2':
        d = bmp(8, 8, 24, [[(0, 0, 0)] * 8] * 8)
        return d[:14] + struct.pack('<IHHHH', 12, 8, 8, 1, 24) + d[54:]
    if kind == 'jpeg':
        d = bytearray(bmp(8, 8, 24, [[(0, 0, 0)] * 8] * 8))
        d[30] = 4
        return bytes(d)
    raise KeyError(kind)


# ---------------------------------------------------------------- the reference decoder

def widen(v, n):
    """a channel of n bits to 8: v * 255 / (2^n - 1) rounded down (as Pillow
    does), or the top 8 of more"""
    if n == 0:
        return 0
    if n >= 8:
        return (v >> (n - 8)) & 255
    return v * 255 // ((1 << n) - 1)


def maskinfo(m):
    s = 0
    if m:
        while not (m >> s) & 1:
            s += 1
    n = 0
    while (m >> (s + n)) & 1:
        n += 1
    return s, n


def decode(data):
    if data[:2] != b'BM':
        raise Bad(2)
    off = struct.unpack('<I', data[10:14])[0]
    hsize = struct.unpack('<I', data[14:18])[0]
    if hsize not in (40, 52, 56, 108, 124):
        raise Bad(E_DATA)
    w, h, _, bpp, comp, _, _, _, ncol, _ = struct.unpack('<iiHHIIiiII', data[18:54])
    top = h < 0
    h = abs(h)
    if w <= 0 or not h or w > 65535 or h > 65535:
        raise Bad(E_DATA)
    p = 14 + hsize
    masks = None
    if comp == 3 and hsize == 40:
        masks = struct.unpack('<III', data[54:66])
        p += 12
    elif hsize >= 52:
        masks = struct.unpack('<III', data[54:66])
    if comp != 3:
        masks = (0x7C00, 0x03E0, 0x001F) if bpp == 16 else (0xFF0000, 0xFF00, 0xFF)
    ok = (comp == 0 and bpp in (1, 4, 8, 16, 24, 32)) or (comp == 1 and bpp == 8) or (comp == 2 and bpp == 4) or \
        (comp == 3 and bpp in (16, 32))
    if not ok:
        raise Bad(E_DATA)
    pal = [(0, 0, 0)] * 256
    if bpp <= 8:
        n = 1 << bpp
        if ncol and ncol < n:
            n = ncol
        for i in range(n):
            bl, g, r, _ = data[p + 4 * i:p + 4 * i + 4]
            pal[i] = (r, g, bl)
        p += 4 * n
    if p > off:
        raise Bad(E_DATA)
    mi = [maskinfo(m) for m in masks]
    img = [[0] * w for _ in range(h)]   # (indices, or (r, g, b))

    def place(r):
        return r if top else h - 1 - r
    p = off
    if comp in (1, 2):
        x = r = 0
        while True:
            if p + 2 > len(data):
                raise Bad(E_DATA)
            a, b = data[p], data[p + 1]
            p += 2
            if a:
                for i in range(a):
                    if x < w and r < h:
                        img[place(r)][x] = b if comp == 1 else (b & 15 if i & 1 else b >> 4)
                    x += 1
                continue
            if b == 0:
                x, r = 0, r + 1
            elif b == 1:
                break
            elif b == 2:
                x += data[p]
                r += data[p + 1]
                p += 2
            else:
                nb = b if comp == 1 else (b + 1) >> 1
                raw = data[p:p + nb]
                p += nb + (nb & 1)
                for i in range(b):
                    if x < w and r < h:
                        img[place(r)][x] = raw[i] if comp == 1 else (raw[i >> 1] & 15 if i & 1 else raw[i >> 1] >> 4)
                    x += 1
    else:
        rb = ((w * bpp + 31) // 32) * 4
        for r in range(h):
            row = data[p + r * rb:p + (r + 1) * rb]
            if len(row) < rb:
                raise Bad(E_DATA)
            y = place(r)
            for x in range(w):
                if bpp <= 8:
                    bit = x * bpp
                    img[y][x] = (row[bit >> 3] >> (8 - bpp - (bit & 7))) & ((1 << bpp) - 1)
                elif bpp == 24:
                    bl, g, rr = row[3 * x:3 * x + 3]
                    img[y][x] = (rr, g, bl)
                else:
                    k = bpp // 8
                    v = int.from_bytes(row[k * x:k * x + k], 'little')
                    img[y][x] = tuple(widen((v & masks[c]) >> mi[c][0], mi[c][1]) for c in range(3))
    if bpp <= 8:
        return w, h, [[pal[v] for v in row] for row in img], img
    return w, h, img, None


def pillow_same(data):
    from PIL import Image
    w, h, rows, _ = decode(data)
    try:
        im = Image.open(io.BytesIO(data)).convert('RGB')
    except Exception:
        return None
    px = im.load()
    return im.size == (w, h) and all(px[x, y] == rows[y][x] for y in range(h) for x in range(w))


if __name__ == '__main__':
    import sys
    for k in sys.argv[1:] or KINDS:
        d = make(k)
        try:
            w, h, _, _ = decode(d)
            print(k, len(d), w, h, 'pillow', pillow_same(d))
        except Bad as e:
            print(k, len(d), 'refused', e.code)
