#!/usr/bin/env python3
"""Gate picdec (DECISIONS V300): GIF pictures for the SDK's gif.c, and a
reference decoder for them, in Python alone.

    make(kind)      the test pictures (bytes): GIF87a and GIF89a, global and
                    local palettes, transparency, interlace, an image
                    smaller than the screen, the LZW table full (a Clear,
                    or kept), 2-colour codes, short sub-blocks, a second
                    frame, a broken stream
    decode(data)    (w, h, rows of (r, g, b), rows of indices): the first
                    frame as gif.c must give it: the logical screen's size,
                    outside the first image and its transparent colour white
                    (index 0)

Pillow is a second opinion (pillow_same) where it decodes the same way:
no transparency, the image the whole screen.
"""
import io
import random
import struct

KINDS = ['g87', 'trans', 'inter', 'local', 'full', 'deferred', 'tiny', 'anim', 'blocks', 'corrupt']
E_DATA = 3


class Bad(Exception):
    def __init__(self, code):
        Exception.__init__(self, code)
        self.code = code


# ---------------------------------------------------------------- the encoder

def lzw(ix, m, full='clear'):
    """indices -> the code stream's bytes (LSB first); full: 'clear' (a Clear
    when the table is full) or 'keep' (the table kept)"""
    clear, eoi = 1 << m, (1 << m) + 1
    out, acc, nb = bytearray(), 0, 0

    def emit(c, size):
        nonlocal acc, nb
        acc |= c << nb
        nb += size
        while nb >= 8:
            out.append(acc & 255)
            acc >>= 8
            nb -= 8

    def reset():
        return {}, clear + 2, m + 1

    d, nxt, size = reset()
    emit(clear, size)
    w = None
    for k in ix:
        if w is None:
            w = k
            continue
        if (w, k) in d:
            w = d[(w, k)]
            continue
        emit(w, size)
        if nxt < 4096:
            d[(w, k)] = nxt
            nxt += 1
            if nxt > (1 << size) and size < 12:
                size += 1
        elif full == 'clear':
            emit(clear, size)
            d, nxt, size = reset()
        w = k
    if w is not None:
        emit(w, size)
        # (the decoder adds an entry for this code too: the size may grow first)
        if nxt < 4096:
            nxt += 1
            if nxt > (1 << size) and size < 12:
                size += 1
    emit(eoi, size)
    if nb:
        out.append(acc & 255)
    return bytes(out)


def blocks(data, n=255):
    out = bytearray()
    for i in range(0, len(data), n):
        out.append(len(data[i:i + n]))
        out += data[i:i + n]
    return bytes(out + b'\0')


def pal_bytes(pal, bits):
    pal = list(pal) + [(0, 0, 0)] * ((2 << (bits - 1)) - len(pal))
    return bytes(c for rgb in pal for c in rgb)


def gif(sw, sh, frames, gpal=None, ver=b'89a', bsize=255):
    """frames: dicts x, y, w, h, ix (rows of indices), lpal, trans, inter, m, full"""
    gbits = max(1, (len(gpal) - 1).bit_length()) if gpal else 1
    out = b'GIF' + ver + struct.pack('<HHBBB', sw, sh, (0x80 | (gbits - 1)) if gpal else 0, 0, 0)
    if gpal:
        out += pal_bytes(gpal, gbits)
    for f in frames:
        if f.get('loop') is not None:       # (V454) the NETSCAPE block: its loops
            out += b'\x21\xFF\x0BNETSCAPE2.0\x03\x01' + struct.pack('<H', f['loop']) + b'\0'
        if f.get('trans') is not None or len(frames) > 1:
            t = f.get('trans')
            out += b'\x21\xF9\x04' + struct.pack('<BHB', (1 if t is not None else 0) | f.get('disp', 0) << 2,
                                                  f.get('delay', 10), t or 0) + b'\0'
        if f.get('comment'):
            out += b'\x21\xFE' + blocks(f['comment'])
        lp = f.get('lpal')
        lbits = max(1, (len(lp) - 1).bit_length()) if lp else 0
        flags = (0x80 | (lbits - 1) if lp else 0) | (0x40 if f.get('inter') else 0)
        out += b'\x2C' + struct.pack('<HHHHB', f['x'], f['y'], f['w'], f['h'], flags)
        if lp:
            out += pal_bytes(lp, lbits)
        rows = f['ix']
        order = list(range(f['h']))
        if f.get('inter'):
            order = list(range(0, f['h'], 8)) + list(range(4, f['h'], 8)) + list(range(2, f['h'], 4)) + \
                list(range(1, f['h'], 2))
        flat = [v for y in order for v in rows[y]]
        m = f.get('m', 8)
        data = lzw(flat, m, f.get('full', 'clear'))
        if f.get('break'):
            data = bytearray(data)
            for k in range(30, len(data), 5):
                data[k] = 0xFF
            data = bytes(data)
        out += bytes([m]) + blocks(data, bsize)
    return out + b'\x3B'


def palette(n, r):
    return [(r.randrange(256), r.randrange(256), r.randrange(256)) for _ in range(n)]


def make(kind):
    r = random.Random(kind)
    if kind == 'g87':                   # GIF87a, 16 colours, bands
        w, h = 64, 40
        ix = [[(x // 4 + y // 5) % 16 for x in range(w)] for y in range(h)]
        return gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=ix, m=4)], palette(16, r), ver=b'87a')
    if kind == 'trans':                 # a transparent colour (white)
        w, h = 120, 60
        ix = [[(x * y // 40) % 32 for x in range(w)] for y in range(h)]
        return gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=ix, m=5, trans=3)], palette(32, r))
    if kind == 'inter':                 # interlaced, an odd height, 256 colours
        w, h = 100, 77
        ix = [[(x * 3 + y * 7 + (x * y) // 9) % 256 for x in range(w)] for y in range(h)]
        return gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=ix, m=8, inter=1)], palette(256, r))
    if kind == 'local':                 # a local palette; the image smaller, at (10, 7)
        sw, sh, w, h = 120, 70, 80, 50
        ix = [[(x // 3) % 64 for x in range(w)] for y in range(h)]
        return gif(sw, sh, [dict(x=10, y=7, w=w, h=h, ix=ix, m=6, lpal=palette(64, r))], palette(4, r))
    if kind in ('full', 'deferred'):    # noise: the table full (a Clear; or kept)
        w, h = 160, 120
        ix = [[r.randrange(256) for x in range(w)] for y in range(h)]
        return gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=ix, m=8, full='clear' if kind == 'full' else 'keep')],
                   palette(256, r))
    if kind == 'tiny':                  # 2 colours (codes from 3 bits)
        w, h = 33, 17
        ix = [[((x - 16) ** 2 + (y - 8) ** 2 < 49) * 1 for x in range(w)] for y in range(h)]
        return gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=ix, m=2)], [(0, 0, 0), (250, 200, 10)])
    if kind == 'anim':                  # two frames, a comment: the first shown
        w, h = 50, 30
        a = [[(x + y) % 8 for x in range(w)] for y in range(h)]
        b = [[(x * y) % 8 for x in range(20)] for y in range(10)]
        return gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=a, m=3, comment=b'Veranda'),
                          dict(x=5, y=5, w=20, h=10, ix=b, m=3)], palette(8, r))
    if kind == 'blocks':                # sub-blocks of 7 bytes
        w, h = 90, 45
        ix = [[(x ^ y) % 128 for x in range(w)] for y in range(h)]
        return gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=ix, m=7)], palette(128, r), bsize=7)
    if kind == 'corrupt':               # codes past the table
        w, h = 64, 64
        ix = [[r.randrange(16) for x in range(w)] for y in range(h)]
        return gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=ix, m=4, **{'break': 1})], palette(16, r))
    raise KeyError(kind)


# ---------------------------------------------------------------- the reference decoder

def decode(data):
    if data[:6] not in (b'GIF87a', b'GIF89a'):
        raise Bad(2)
    sw, sh, f = struct.unpack('<HHB', data[6:11])
    p = 13
    gpal = None
    if f & 0x80:
        n = 2 << (f & 7)
        gpal = [tuple(data[p + 3 * i:p + 3 * i + 3]) for i in range(n)]
        p += 3 * n
    trans = None
    while True:
        if p >= len(data):
            raise Bad(E_DATA)
        t = data[p]
        p += 1
        if t == 0x21:
            label = data[p]
            p += 1
            if label == 0xF9:
                if data[p] != 4:
                    raise Bad(E_DATA)
                if data[p + 1] & 1:
                    trans = data[p + 4]
            while data[p]:
                p += data[p] + 1
            p += 1
            continue
        if t != 0x2C:
            raise Bad(E_DATA)
        x0, y0, w, h, f = struct.unpack('<HHHHB', data[p:p + 9])
        p += 9
        pal = gpal
        if f & 0x80:
            n = 2 << (f & 7)
            pal = [tuple(data[p + 3 * i:p + 3 * i + 3]) for i in range(n)]
            p += 3 * n
        inter = f & 0x40
        m = data[p]
        p += 1
        break
    if pal is None or not 2 <= m <= 8 or not sw or not sh:
        raise Bad(E_DATA)
    stream = bytearray()
    while True:
        if p >= len(data):
            break
        n = data[p]
        p += 1
        if not n:
            break
        stream += data[p:p + n]
        p += n
    # LZW
    clear = 1 << m
    pix = []
    bitpos = 0
    size, nxt = m + 1, clear + 2
    table = {}
    prev = None
    total = w * h

    def string(c):
        s = []
        while c >= clear:
            pre, suf = table[c]
            s.append(suf)
            c = pre
        s.append(c)
        return s[::-1]

    while len(pix) < total:
        if bitpos + size > len(stream) * 8:
            raise Bad(E_DATA)
        c = 0
        for k in range(size):
            c |= ((stream[(bitpos + k) >> 3] >> ((bitpos + k) & 7)) & 1) << k
        bitpos += size
        if c == clear:
            size, nxt, table, prev = m + 1, clear + 2, {}, None
            continue
        if c == clear + 1:
            break
        if prev is None:
            if c >= clear:
                raise Bad(E_DATA)
            pix.append(c)
            prev = c
            continue
        if c > nxt or (c == nxt and nxt == 4096):
            raise Bad(E_DATA)
        if c == nxt:
            s = string(prev)
            s = s + [s[0]]
        else:
            s = string(c)
        pix.extend(s)
        if nxt < 4096:
            table[nxt] = (prev, s[0])
            nxt += 1
            if nxt == (1 << size) and size < 12:
                size += 1
        prev = c
    if len(pix) < total:
        raise Bad(E_DATA)
    pix = pix[:total]
    order = list(range(h))
    if inter:
        order = list(range(0, h, 8)) + list(range(4, h, 8)) + list(range(2, h, 4)) + list(range(1, h, 2))
    img = [None] * h
    for i, y in enumerate(order):
        img[y] = pix[i * w:(i + 1) * w]
    pal = list(pal) + [(0, 0, 0)] * (256 - len(pal))
    rows, idx = [], []
    for y in range(sh):
        row, ir = [], []
        for x in range(sw):
            v = None
            if y0 <= y < y0 + h and x0 <= x < x0 + w:
                v = img[y - y0][x - x0]
                if v == trans:
                    v = None
            row.append((255, 255, 255) if v is None else pal[v])
            ir.append(0 if v is None else v)
        rows.append(row)
        idx.append(ir)
    return sw, sh, rows, idx


def frames(data):
    """(V454) every image of an animation, as Veranda Pictures' anim.c reads
    them: (sw, sh, [dict(x, y, w, h, pal (256), trans (None), disp, delay
    (frames, 60 a second), rows of indices)]); the reading stops at the
    trailer, the file's end or a block not known"""
    sw, sh, f = struct.unpack('<HHB', data[6:11])
    p = 13
    gpal = [(0, 0, 0)] * 256
    if f & 0x80:
        n = 2 << (f & 7)
        gpal = [tuple(data[p + 3 * i:p + 3 * i + 3]) for i in range(n)] + [(0, 0, 0)] * (256 - n)
        p += 3 * n
    out = []
    while True:
        disp, trans, delay = 0, None, 6
        while p < len(data) and data[p] == 0x21:
            label = data[p + 1]
            p += 2
            if label == 0xF9 and data[p] == 4:
                fl, d, t = data[p + 1], data[p + 2] | data[p + 3] << 8, data[p + 4]
                disp = (fl >> 2) & 7
                trans = t if fl & 1 else None
                d = 10 if d < 2 else min(d, 425)
                delay = (d * 3 + 2) // 5
                p += 1                  # (its block's size: then the blocks to their end)
                p += 4
            while data[p]:
                p += data[p] + 1
            p += 1
        if p >= len(data) or data[p] != 0x2C:
            return sw, sh, out
        x0, y0, w, h, fl = struct.unpack('<HHHHB', data[p + 1:p + 10])
        p += 10
        pal = list(gpal)
        if fl & 0x80:
            n = 2 << (fl & 7)
            pal[:n] = [tuple(data[p + 3 * i:p + 3 * i + 3]) for i in range(n)]
            p += 3 * n
        m = data[p]
        p += 1
        stream = bytearray()
        while data[p]:
            stream += data[p + 1:p + 1 + data[p]]
            p += data[p] + 1
        p += 1
        pix = lzw_decode(bytes(stream), m, w * h)
        order = list(range(h))
        if fl & 0x40:
            order = list(range(0, h, 8)) + list(range(4, h, 8)) + list(range(2, h, 4)) + list(range(1, h, 2))
        img = [None] * h
        for i, y in enumerate(order):
            img[y] = pix[i * w:(i + 1) * w]
        out.append(dict(x=x0, y=y0, w=w, h=h, pal=pal, trans=trans, disp=disp, delay=delay, rows=img))


def lzw_decode(stream, m, total):
    """the LZW codes (LSB first) to total indices"""
    clear = 1 << m
    pix, bitpos = [], 0
    size, nxt, table, prev = m + 1, clear + 2, {}, None

    def string(c):
        s = []
        while c >= clear:
            pre, suf = table[c]
            s.append(suf)
            c = pre
        s.append(c)
        return s[::-1]
    while len(pix) < total:
        if bitpos + size > len(stream) * 8:
            raise Bad(E_DATA)
        c = 0
        for k in range(size):
            c |= ((stream[(bitpos + k) >> 3] >> ((bitpos + k) & 7)) & 1) << k
        bitpos += size
        if c == clear:
            size, nxt, table, prev = m + 1, clear + 2, {}, None
            continue
        if c == clear + 1:
            break
        if prev is None:
            pix.append(c)
            prev = c
            continue
        if c == nxt:
            st = string(prev)
            st = st + [st[0]]
        else:
            st = string(c)
        pix.extend(st)
        if nxt < 4096:
            table[nxt] = (prev, st[0])
            nxt += 1
            if nxt == (1 << size) and size < 12:
                size += 1
        prev = c
    if len(pix) < total:
        raise Bad(E_DATA)
    return pix[:total]


def pillow_same(data):
    """Pillow's first frame equal to decode's (None: not comparable)"""
    from PIL import Image
    w, h, rows, _ = decode(data)
    im = Image.open(io.BytesIO(data))
    if 'transparency' in im.info or im.size != (w, h) or im.tile[0][1][:2] != (0, 0) or \
            tuple(im.tile[0][1][2:]) != (w, h):
        return None
    px = im.convert('RGB').load()
    return all(px[x, y] == rows[y][x] for y in range(h) for x in range(w))


if __name__ == '__main__':
    import sys
    for k in sys.argv[1:] or KINDS:
        d = make(k)
        try:
            w, h, _, _ = decode(d)
            print(k, len(d), w, h, 'pillow', pillow_same(d))
        except Bad as e:
            print(k, len(d), 'refused', e.code)
