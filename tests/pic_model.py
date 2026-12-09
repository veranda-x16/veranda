#!/usr/bin/env python3
"""Veranda Pictures (DECISIONS V310): a Python model of what the program puts
on the canvas, for gate pictures (tests/check_pictures.py): the size shown,
the scaler (the shared decoders' rules), RGB565, the histogram, the median
cut, the map and palette, the dithering (diffusion, ordered, none), the
theatre, the bars' canvas bytes and the panels. The decoders themselves are
tests/gif_ref.py and tests/bmp_ref.py (gate picdec holds them to the X16's);
(V324) tests/jpeg_ref.py (at 1/2, 1/4 or 1/8 when that is still the size
shown or more; EXIF's orientation after the scaling) and tests/png_ref.py
(alpha over the theatre, Adam7's pixels taken, not averaged, across).

Every rule here is apps/pictures' (main.c, quant.c, pics.s), integer for
integer.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bmp_ref  # noqa: E402
import gif_ref  # noqa: E402
import jpeg_ref  # noqa: E402
import png_ref  # noqa: E402

W, H = 320, 240
THEATRE = 16
PAPER, INK, CHROME = 0, 1, 2
BUTTONS = (4, 28, 52, 92, 116, 140, 164)
DIFFUSE, ORDERED, NONE = 0, 1, 2
BAYER = (0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5)


def kind(name):
    e = name.rsplit('.', 1)[-1].lower() if '.' in name else ''
    return {'gif': 'GIF', 'bmp': 'BMP', 'jpg': 'JPG', 'jpeg': 'JPG', 'png': 'PNG'}.get(e)


def decode(name, data):
    """(w, h, rows of (r, g, b)) as the shared decoders give them"""
    if kind(name) == 'GIF':
        w, h, rows, _ = gif_ref.decode(data)
    else:
        w, h, rows, _ = bmp_ref.decode(data)
    return w, h, rows


def fit_turned(w, h, o):
    """(V324) the size shown (dw, dh) of a picture of w x h stored, turned by o;
    the size its decoder gives (pow_, poh)"""
    t = o >= 5
    dw, dh = fit(h, w) if t else fit(w, h)
    return dw, dh, (dh, dw) if t else (dw, dh)


def window(w, h, o, zoom, zx, zy):
    """(V451) ui.c's ui_fit zoomed: the picture turned w x h at zoom, its
    window (zx, zy kept within it): (dw, dh, zx, zy, (pow_, poh), the
    window in the decoded frame (x, y, w, h))"""
    t = o >= 5
    vw, vh = w * zoom, h * zoom
    dw, dh = min(vw, 320), min(vh, 240)
    zx, zy = min(zx, vw - dw), min(zy, vh - dh)
    fw, fh = (vh, vw) if t else (vw, vh)
    cw, ch = (dh, dw) if t else (dw, dh)
    x, y = {2: (fw - zx - dw, zy), 3: (fw - zx - dw, fh - zy - dh), 4: (zx, fh - zy - dh), 5: (zy, zx),
            6: (zy, fh - zx - dw), 7: (fw - zy - dh, fh - zx - dw), 8: (fw - zy - dh, zx)}.get(o, (zx, zy))
    return dw, dh, zx, zy, (fw, fh), (x, y, cw, ch)


def minimap(cv, vw, vh, zx, zy, dw, dh):
    """(V451) ui.c's minimap: the bottom bar's small map of a zoomed picture"""
    mw, mh = 28, vh * 28 // vw
    if mh > 17:
        mh, mw = 17, vw * 17 // vh
    mw, mh = max(mw, 1), max(mh, 1)
    x0, y0 = 289 + (28 - mw) // 2, 220 + (17 - mh) // 2
    rect(cv, 288, 219, 30, 19, PAPER)
    rect(cv, x0, y0, mw, mh, CHROME)
    rw, rh = dw * mw // vw, dh * mh // vh
    rect(cv, x0 + zx * mw // vw, y0 + zy * mh // vh, max(rw, 1), max(rh, 1), INK)


def fit(w, h):
    if w <= 160 and h <= 120:
        return w * 2, h * 2
    if w <= 320 and h <= 240:
        return w, h
    if w * 240 >= h * 320:
        return 320, max(1, h * 320 // w)
    return max(1, w * 240 // h), 240


JCACHE = {}                               # (a picture decoded once at each reduction)
JPG_PLANES = 0x7000 - 768                 # (V324) the JPEG work area's room for an MCU row ($17C00-$1EBFF)
BG = (0x22, 0x22, 0x33)                   # PNG's alpha over the theatre ($223)


def turn(rows, o):
    """(V324) EXIF's orientation o (1-8) applied to rows (the decoded frame)"""
    h, w = len(rows), len(rows[0])
    if o in (2, 3):
        rows = [r[::-1] for r in rows]
    if o in (3, 4):
        rows = rows[::-1]
    if o >= 5:
        t = [[rows[y][x] for y in range(h)] for x in range(w)]          # (5: transposed)
        if o in (6, 7):
            t = [r[::-1] for r in t]
        if o in (7, 8):
            t = t[::-1]
        rows = t
    return rows


def scale(rows, w, h, ow, oh, near=False, win=None):
    """picscale.c's rules: across the mean of the input pixels that end in an
    output pixel, (sum + n / 2) / n; down the nearest row (V324: near, an
    interlaced PNG's: the pixel itself across too); (V451) win (x, y, w, h):
    that window of the output alone"""
    out, accy = [], 0
    oy = 0
    for y in range(h):
        accy += oh
        n = 0
        while accy >= h:
            accy -= h
            n += 1
        if not n:
            continue
        oy += n
        if win and (oy <= win[1] or oy - n >= win[1] + win[3]):
            out += [None] * n
            continue
        row, acc, s, cnt, cur = [], 0, [0, 0, 0], 0, (0, 0, 0)
        for x in range(w):
            p = rows[y][x]
            if near:
                s, cnt = [0, 0, 0], 0
            for k in range(3):
                s[k] += p[k]
            cnt += 1
            acc += ow
            while acc >= w:
                acc -= w
                if cnt:
                    cur = tuple((s[k] + (cnt >> 1)) // cnt for k in range(3))
                    s, cnt = [0, 0, 0], 0
                row.append(cur)
        if win:
            row = row[win[0]:win[0] + win[2]]
        out += [row] * n
    if win:
        out = out[win[1]:win[1] + win[3]]
    return out


def to565(p):
    r, g, b = p
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def colour(v):
    """a stored pixel's 8-bit channels (pics.s's tables)"""
    hi, lo = v >> 8, v & 255
    r = ((hi >> 3) << 3) | (hi >> 5)
    b = ((lo & 31) << 3) | ((lo & 31) >> 2)
    g6 = ((hi & 7) << 3) | (lo >> 5)
    return r, (g6 << 2) | (g6 >> 4), b


def q(v):
    return (v * 15 + 127) // 255


def cell(c):
    return q(c[0]) << 8 | q(c[1]) << 4 | q(c[2])


def quantise(px, full):
    """(pal: entry -> $0RGB, map[4096], collide) as quant.c and hist_run make them"""
    cnt = [0] * 4096
    seen = {}
    for row in px:
        for v in row:
            k = cell(colour(v))
            cnt[k] = min(65535, cnt[k] + 1)
            seen.setdefault(k, set()).add(v)
    dmax = 236 if full else 235
    collide = sum(len(s) for s in seen.values()) > dmax or any(len(s) > 1 for s in seen.values())
    boxes, bcnt = cut(cnt, [0, 15, 0, 15, 0, 15], dmax)
    return colours(cnt, boxes, bcnt, full) + (collide, len(boxes))


def marg(cnt, b):
    m = [[0] * 16 for _ in range(3)]
    for r in range(b[0], b[1] + 1):
        for g in range(b[2], b[3] + 1):
            for bl in range(b[4], b[5] + 1):
                c = cnt[r << 8 | g << 4 | bl]
                if c:
                    m[0][r] += c
                    m[1][g] += c
                    m[2][bl] += c
    return m


def mean(cnt, b, n):
    """(q_mean) a box's colour: (sum + n / 2) / n a channel"""
    m = marg(cnt, b)
    return [(sum(v * m[a][v] for v in range(16)) + (n >> 1)) // n for a in range(3)]


def cut(cnt, box, dmax):
    """quant.c's cut (V457): box cut into at most dmax boxes: (boxes, their counts)"""
    boxes = [list(box)]
    m0 = marg(cnt, boxes[0])
    bcnt = [sum(m0[0])]
    done = [False]
    while len(boxes) < dmax:
        i, best = None, 0
        for j in range(len(boxes)):
            if not done[j] and (i is None or bcnt[j] > best):
                i, best = j, bcnt[j]
        if i is None:
            break
        m = marg(cnt, boxes[i])
        lo = [next((k for k in range(16) if m[a][k]), 16) for a in range(3)]
        hi = [max([k for k in range(16) if m[a][k]], default=0) for a in range(3)]
        a, e = 1, hi[1] - lo[1]
        if hi[0] - lo[0] > e:
            a, e = 0, hi[0] - lo[0]
        if hi[2] - lo[2] > e:
            a, e = 2, hi[2] - lo[2]
        if not e:
            done[i] = True
            continue
        acc, t = 0, lo[a]
        while True:
            acc += m[a][t]
            if acc * 2 >= bcnt[i]:
                break
            t += 1
        if t >= hi[a]:
            t = hi[a] - 1
        t2 = t + 1
        while not m[a][t2]:
            t2 += 1
        cut = (t + t2) >> 1
        left = sum(m[a][lo[a]:cut + 1])
        nb = list(boxes[i])
        boxes[i][2 * a + 1] = cut
        nb[2 * a] = cut + 1
        boxes.append(nb)
        done.append(False)
        bcnt.append(bcnt[i] - left)
        bcnt[i] = left
    return boxes, bcnt


def colours(cnt, boxes, bcnt, full):
    """the palette and the map (pics.s's map_near) of the boxes"""
    pal = {}
    if not full:
        pal[THEATRE] = 0x223
    seeds = []
    for i, b in enumerate(boxes):
        c = mean(cnt, b, bcnt[i])
        e = (20 + i if i else 16) if full else 21 + i
        pal[e] = c[0] << 8 | c[1] << 4 | c[2]
        seeds.append((e, pal[e]))
    # the map: the nearest colour by steps of one (pics.s's map_near)
    mp = [0] * 4096
    queue = []

    def claim(c, e):
        if not mp[c]:
            mp[c] = e
            queue.append(c)
    for e, c in seeds:
        claim(c, e)
    k = 0
    while k < len(queue):
        c = queue[k]
        k += 1
        e = mp[c]
        r, g, b = c >> 8, (c >> 4) & 15, c & 15
        if r > 0:
            claim(c - 256, e)
        if r < 15:
            claim(c + 256, e)
        if g > 0:
            claim(c - 16, e)
        if g < 15:
            claim(c + 16, e)
        if b > 0:
            claim(c - 1, e)
        if b < 15:
            claim(c + 1, e)
    return pal, mp


def clamp(v, lo=0, hi=255):
    return lo if v < lo else hi if v > hi else v


def tw(w, e):
    return (w * e + 8) >> 4


def dither(px, mp, pal, mode):
    """pics.s's dither_run: rows of entries"""
    h, w = len(px), len(px[0])
    p8 = {e: ((v >> 8) * 17, ((v >> 4) & 15) * 17, (v & 15) * 17) for e, v in pal.items()}
    out = [[0] * w for _ in range(h)]
    cur = [[0, 0, 0] for _ in range(w + 2)]
    for y in range(h):
        if mode != DIFFUSE:
            for x in range(w):
                c = colour(px[y][x])
                if mode == ORDERED:
                    o = BAYER[(y & 3) * 4 + (x & 3)] - 8
                    c = tuple(clamp(v + o) for v in c)
                out[y][x] = mp[cell(c)]
            continue
        d = 1 if y % 2 == 0 else -1
        nxt = [[0, 0, 0] for _ in range(w + 2)]
        car, ep, epp = [0, 0, 0], [0, 0, 0], [0, 0, 0]
        xs = range(w) if d == 1 else range(w - 1, -1, -1)
        i = 0
        for x in xs:
            i = x + 1
            c = colour(px[y][x])
            v = [clamp(c[k] + cur[i][k] + car[k]) for k in range(3)]
            e = mp[cell(v)]
            out[y][x] = e
            for k in range(3):
                er = clamp(v[k] - p8[e][k], -120, 120)
                nxt[i - d][k] = tw(3, er) + tw(5, ep[k]) + tw(1, epp[k])
                car[k] = tw(7, er)
                epp[k] = ep[k]
                ep[k] = er
        i += d
        for k in range(3):
            nxt[i - d][k] = tw(5, ep[k]) + tw(1, epp[k])
        cur = nxt
    return out


def rect(cv, x, y, w, h, c):
    for yy in range(y, y + h):
        cv[yy * W + x:yy * W + x + w] = bytes([c]) * w


def bars(cv):
    rect(cv, 0, 0, 320, 15, CHROME)
    rect(cv, 0, 15, 320, 1, INK)
    rect(cv, 0, 216, 320, 1, INK)
    rect(cv, 0, 217, 320, 23, CHROME)
    for x in BUTTONS:
        rect(cv, x, 219, 21, 19, PAPER)


class Picture:
    """one picture as the program shows it (ok: shown, else a panel);
    (V451) view: (zoom, zx, zy), zoomed (1: 100 %, 2: 200 %) the window from
    (zx, zy) of the picture turned"""

    def __init__(self, name, data, view=(0, 0, 0), thumb=False):
        self.name, self.kind = name, kind(name)
        self.view = view
        self.thumb = thumb                  # (V458) a filmstrip's thumbnail: decoded at that size
        self.ok = False
        if self.kind is None:
            return
        try:
            sc = self.load(data)
        except (jpeg_ref.Bad, ValueError, KeyError, IndexError):
            return
        self.ok = True
        self.px = [[to565(p) for p in row] for row in sc]
        if self.thumb:
            return
        self.full = self.dw == W and self.dh == H
        self.pal, self.mp, self.collide, self.boxes = quantise(self.px, self.full)
        self.cache = {}

    def load(self, data):
        """the picture decoded and scaled (the store's rows, dw x dh); w, h its
        size, ow, oh the decoder's (pow_, poh: before EXIF's turn)"""
        self.orient = 1
        self.win = None
        if self.kind == 'JPG':
            j = jpeg_ref.parse(data, True)
            self.prog = j['prog']
            self.orient = j.get('orient', 1)
            self.w, self.h = j['w'], j['h']
            self.exif = {k: j[k] for k in ('make', 'model', 'date') if k in j}
            c = j['comps']
            self.samp = 0 if len(c) == 1 else c[0][1] << 4 | c[0][2]
            self.size(self.w, self.h)
            k = 8 if self.prog else jpeg_ref.scale_to(self.w, self.h, self.ow, self.oh)
            ck = (self.name, len(data), k)
            if ck not in JCACHE:
                JCACHE[ck] = jpeg_ref.decode(data, k, JPG_PLANES, True)
            _, pw, ph, rows = JCACHE[ck]
            if any(len(r) != pw for r in rows):
                raise ValueError('rows')
            return turn(scale(rows, pw, ph, self.ow, self.oh, win=self.win), self.orient)
        if self.kind == 'PNG':
            self.w, self.h, rows = png_ref.decode(data, BG)
            self.size(self.w, self.h)
            return scale(rows, self.w, self.h, self.ow, self.oh, png_ref.interlaced(data), win=self.win)
        self.w, self.h, rows = decode(self.name, data)
        self.size(self.w, self.h)
        return scale(rows, self.w, self.h, self.ow, self.oh, win=self.win)

    def size(self, w, h):
        """the size shown, the decoders' (ow, oh); (V451) zoomed: the window"""
        t = self.orient >= 5
        self.fw, self.fh, (self.ow, self.oh) = fit_turned(w, h, self.orient)
        self.dw, self.dh = self.fw, self.fh
        if self.thumb:                      # (V458) ui_fit's thumbnail: the largest that fits 40 x 30
            tw, th = (h, w) if t else (w, h)
            if tw <= 20 and th <= 15:
                dw, dh = tw * 2, th * 2
            elif tw * 30 >= th * 40:
                dw = min(tw, 40)
                dh = th * dw // tw
            else:
                dh = min(th, 30)
                dw = tw * dh // th
            self.dw, self.dh = max(dw, 1), max(dh, 1)
            self.ow, self.oh = (self.dh, self.dw) if t else (self.dw, self.dh)
            self.vw = self.vh = 0
            return
        z, zx, zy = self.view
        self.vw, self.vh = ((h, w) if t else (w, h))
        self.vw, self.vh = self.vw * z, self.vh * z
        if z:
            self.dw, self.dh, self.zx, self.zy, (self.ow, self.oh), self.win = window(
                h if t else w, w if t else h, self.orient, z, zx, zy)

    def anim(self, data):
        """(V454) anim.c's frames: each composed at the picture's size (canvas
        entries by the picture's map) over the one before, as GIF's disposal
        says; one round"""
        _, _, fr = gif_ref.frames(data)
        pw, ph = self.w, self.h
        white = self.mp[cell((255, 255, 255))]
        fb = [[white] * pw for _ in range(ph)]
        out, pd, prect, saved = [], 0, (0, 0, 0, 0), None
        for f in fr:
            if pd == 2:
                x0, y0, w0, h0 = prect
                for y in range(h0):
                    fb[y0 + y][x0:x0 + w0] = [white] * w0
            elif pd == 3:
                x0, y0, w0, h0 = prect
                for y in range(h0):
                    fb[y0 + y][x0:x0 + w0] = saved[y]
            x0, y0 = f['x'], f['y']
            w0 = 0 if x0 >= pw else min(f['w'], pw - x0)
            h0 = 0 if y0 >= ph else min(f['h'], ph - y0)
            pd = f['disp']
            if pd == 3:
                if w0 * h0 > 0x7000:
                    pd = 2
                else:
                    saved = [fb[y0 + y][x0:x0 + w0] for y in range(h0)]
            amap = [self.mp[cell(c)] for c in f['pal']]
            for r in range(f['h']):
                y = y0 + r
                if y < ph and x0 < pw:
                    row = f['rows'][r]
                    for i in range(w0):
                        if row[i] != f['trans']:
                            fb[y][x0 + i] = amap[row[i]]
            out.append([list(r) for r in fb])
            prect = (x0, y0, w0, h0)
        return out

    def frame_canvas(self, fb, barson):
        """(V454) a frame on the canvas: the nearest pixel (fb.s's fb_blit)"""
        cv = bytearray([THEATRE]) * (W * H)
        left, top = (W - self.dw) >> 1, (H - self.dh) >> 1
        for oy in range(self.dh):
            src = fb[oy * self.h // self.dh]
            cv[(top + oy) * W + left:(top + oy) * W + left + self.dw] = bytes(
                src[ox * self.w // self.dw] for ox in range(self.dw))
        if barson:
            bars(cv)
        return bytes(cv)

    def wall(self):
        """(V457) wall.c's wallpaper: its data (from the CVT's byte 508), its
        name"""
        dw, dh = self.dw, self.dh
        if dw * 3 > dh * 4:
            wch, wcw = dh, dh * 4 // 3
        else:
            wcw, wch = dw, dw * 3 // 4
        wcw, wch = max(wcw, 1), max(wch, 1)
        wx0, wy0 = (dw - wcw) // 2, (dh - wch) // 2

        def means(cy):
            sums = [0] * 240
            for j in range(4):
                row = self.px[wy0 + (cy * 4 + j) * wch // 240]
                acc, x = 0, wx0
                for cx in range(80):
                    for i in range(4):
                        c = colour(row[x])
                        for k in range(3):
                            sums[cx * 3 + k] += c[k]
                        acc += wcw
                        while acc >= 320:
                            acc -= 320
                            x += 1
            return [(v + 8) >> 4 for v in sums]
        cm = [means(cy) for cy in range(60)]
        cnt = [0] * 4096
        for m in cm:
            for cx in range(80):
                k = cell(m[cx * 3:cx * 3 + 3])
                cnt[k] = min(65535, cnt[k] + 1)
        rboxes, _ = cut(cnt, [0, 15, 0, 15, 0, 15], 9)
        cols = []
        for b in rboxes:
            sub, sc = cut(cnt, b, 9)
            cols.append([mean(cnt, sb, sc[i]) for i, sb in enumerate(sub)])
        c8 = [[tuple(v * 17 for v in c) for c in row] for row in cols]

        def dist(a, c):
            return sum((abs(a[k] - c[k]) ** 2) >> 2 for k in range(3))

        def nearest(r, c):
            return min(range(len(c8[r])), key=lambda k: (dist(c, c8[r][k]), k))

        def card(m):
            q = [(v * 15 + 127) // 255 for v in m]
            r = next((i for i, b in enumerate(rboxes) if b[0] <= q[0] <= b[1] and b[2] <= q[1] <= b[3]
                      and b[4] <= q[2] <= b[5]), 0)
            a = nearest(r, m)
            ca = c8[r][a]
            b = nearest(r, [max(0, min(255, 2 * m[k] - ca[k])) for k in range(3)])
            cb = c8[r][b]
            k = 0
            if a != b:                  # (in quarters: wall.c's 16-bit sums)
                d = [((cb[i] - ca[i] + 1024) >> 2) - 256 for i in range(3)]
                num = sum((((m[i] - ca[i] + 1024) >> 2) - 256) * d[i] for i in range(3))
                den = sum(v * v for v in d)
                if num > 0:
                    k = 4 if num * 4 + den // 2 >= den * 4 else (num * 4 + den // 2) // den
            i, j = a, b
            if not k:
                t = i + 1
            elif k == 4:
                t = j + 1
            else:
                if i > j:
                    i, j, k = j, i, 4 - k
                t = 16 + (8 * i - i * (i - 1) // 2 + (j - i - 1)) * 3 + k - 1
            return bytes([t, (2 + r) << 4])
        mp = bytearray()
        for cy in range(60):
            if cy < 2:
                mp += bytes(160)
            else:
                for cx in range(80):
                    mp += card(cm[cy][cx * 3:cx * 3 + 3])

        def tile(t):
            if t < 16:
                return bytes([t << 4 | t]) * 32
            t -= 16
            k, t = t % 3 + 1, t // 3
            i, n = 0, 8
            while t >= n:
                t -= n
                n -= 1
                i += 1
            j = i + 1 + t
            out = bytearray()
            for y in range(8):
                for x in range(0, 8, 2):
                    v = j + 1 if BAYER[(y & 3) * 4 + (x & 3)] < 4 * k else i + 1
                    w = j + 1 if BAYER[(y & 3) * 4 + ((x + 1) & 3)] < 4 * k else i + 1
                    out.append(v << 4 | w)
            return bytes(out)

        def dk(c):
            return (c * 9 + 8) >> 4

        def prow(r, d):
            out = bytearray(32)
            for k, c in enumerate(cols[r]):
                if d:
                    c = [dk(v) for v in c]
                v = c[0] << 8 | c[1] << 4 | c[2]
                out[2 + 2 * k], out[3 + 2 * k] = v & 255, v >> 8
            return bytes(out)
        nr = len(rboxes)
        head = b'VWAL' + bytes([3, 2, 80, 60, 124, 0, 2, nr, 0, 0, 0, 0])
        data = head + b''.join(prow(r, 0) for r in range(nr)) + b''.join(prow(r, 1) for r in range(nr)) + bytes(mp) \
            + b''.join(tile(t) for t in range(124))
        name = self.name[:16]
        if '.' in self.name and self.name.rindex('.') < 16:
            name = self.name[:self.name.rindex('.')]
        name = ''.join('_' if ch in '/:*?="' else ch for ch in name) or 'Picture'
        return data, name

    def info_box(self, cv):
        """(V452) ui.c's info: its box over the canvas"""
        cv = bytearray(cv)
        rect(cv, 40, 56, 240, 112, CHROME)
        rect(cv, 40, 56, 240, 1, INK)
        rect(cv, 40, 167, 240, 1, INK)
        rect(cv, 40, 56, 1, 112, INK)
        rect(cv, 279, 56, 1, 112, INK)
        return bytes(cv)

    def info_lines(self, fsize):
        """(V452) its lines (the time it took: any, '*')"""
        k = {'JPG': 'JPEG', 'PNG': 'PNG', 'GIF': 'GIF', 'BMP': 'BMP'}[self.kind]
        if self.kind == 'JPG':
            k += ', progressive (its first scan), ' if self.prog else ', '
            k += {0: 'grey', 0x22: '4:2:0', 0x21: '4:2:2', 0x11: '4:4:4'}.get(self.samp, '4:4:0')
        elif self.kind == 'PNG':
            k += ', %s, %d bits%s' % ({0: 'grey', 2: 'RGB', 3: 'a palette', 4: 'grey and alpha', 6: 'RGBA'}[self.ctype],
                                     self.depth, ', interlaced' if self.inter else '')
        elif self.kind == 'GIF':
            k += ', %d frames' % self.nframes if self.nframes > 1 else ''
        else:
            k += ', %d bits%s' % (self.depth, ', RLE' if self.comp in (1, 2) else '')
        out = [self.name, k, '%d x %d pixels, %s' % (self.w, self.h, '%d bytes' % fsize if fsize < 1024 else
                                                     '%d KB' % ((fsize + 1023) >> 10)),
               'Shown %d x %d, %d colours' % (self.dw, self.dh, self.boxes), 'Opened in *']
        if self.kind == 'JPG':
            if self.exif.get('date'):
                out.append('Taken ' + self.exif['date'])
            if self.exif.get('make') or self.exif.get('model'):
                out.append((self.exif.get('make', '') + ' ' + self.exif.get('model', '')) if self.exif.get('make')
                           else self.exif.get('model', ''))
        return out

    def canvas(self, mode, barson):
        """the canvas bytes; the palette entries it set"""
        cv = bytearray([THEATRE]) * (W * H)
        if not self.ok:
            rect(cv, 40, 92, 240, 56, CHROME)
            rect(cv, 40, 92, 240, 1, INK)
            rect(cv, 40, 147, 240, 1, INK)
            rect(cv, 40, 92, 1, 56, INK)
            rect(cv, 279, 92, 1, 56, INK)
            bars(cv)
            return bytes(cv), {THEATRE: 0x223}
        m = mode if self.collide else NONE
        if m not in self.cache:
            self.cache[m] = dither(self.px, self.mp, self.pal, m)
        out = self.cache[m]
        left, top = (W - self.dw) >> 1, (H - self.dh) >> 1
        for y in range(self.dh):
            cv[(top + y) * W + left:(top + y) * W + left + self.dw] = bytes(out[y])
        if barson:
            bars(cv)
            if self.view[0]:
                minimap(cv, self.vw, self.vh, self.zx, self.zy, self.dw, self.dh)
        pal = {e: 0 for e in [16] + list(range(21, 256))}
        pal.update(self.pal)
        return bytes(cv), pal


# ---------------------------------------------------------------- (V458) the filmstrip
SY, TY = 176, 181


def sx(k):
    return 6 + k * 44


def tfit(w, h):
    """strip.c's tfit (a quick copy's thumbnail)"""
    if w * 30 >= h * 40:
        tw = min(w, 40)
        th = h * tw // w
    else:
        th = min(h, 30)
        tw = w * th // h
    return max(tw, 1), max(th, 1)


def strip_frame(cv, k, c):
    rect(cv, sx(k) - 1, TY - 1, 42, 1, c)
    rect(cv, sx(k) - 1, TY + 30, 42, 1, c)
    rect(cv, sx(k) - 1, TY, 1, 30, c)
    rect(cv, sx(k) + 40, TY, 1, 30, c)


def strip_draw(cv, first, sel, n):
    """strip.c's strip_draw: the chrome, the slots"""
    rect(cv, 0, SY, 320, 40, CHROME)
    rect(cv, 0, SY, 320, 1, INK)
    for k in range(7):
        if first + k < n:
            rect(cv, sx(k) - 1, TY - 1, 42, 32, INK if first + k == sel else PAPER)
            rect(cv, sx(k), TY, 40, 30, THEATRE)


def thumb_decoded(cv, k, t, cur):
    """a thumbnail decoded (t: Picture(..., thumb=True)) through cur's map"""
    x0, y0 = sx(k) + (40 - t.dw) // 2, TY + (30 - t.dh) // 2
    for y, row in enumerate(t.px):
        cv[(y0 + y) * W + x0:(y0 + y) * W + x0 + t.dw] = bytes(cur.mp[cell(colour(v))] for v in row)


def thumb_quick(cv, k, q, qcv, cur):
    """a thumbnail from picture q's quick copy (its canvas qcv) through cur's map"""
    qdw, qdh = q.dw, q.dh
    ql, qt = (320 - qdw) // 2, (240 - qdh) // 2
    tw, th = tfit(qdw, qdh)
    x0, y0 = sx(k) + (40 - tw) // 2, TY + (30 - th) // 2
    for ty in range(th):
        syy = qt + ty * qdh // th
        acc, sxx, row = 0, ql, []
        for tx in range(tw):
            row.append(cur.mp[q.pal[qcv[syy * W + sxx]]])
            acc += qdw
            while acc >= tw:
                acc -= tw
                sxx += 1
        cv[(y0 + ty) * W + x0:(y0 + ty) * W + x0 + tw] = bytes(row)
