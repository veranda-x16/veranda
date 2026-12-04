#!/usr/bin/env python3
"""gate pictures (DECISIONS V310): the folder of pictures Veranda Pictures
opens, drawn here (original: gradients, shapes and noise from a seeded
random generator; no photograph), written with tests/gif_ref.py's and
tests/bmp_ref.py's encoders, Pillow's for the JPEGs and tests/png_ref.py's
for the PNGs.

  Bay at dusk.bmp    640 x 480, 24 bits, bottom-up: a dusk sky, the sun,
                     hills, water (shown at 320 x 240: 236 colours, diffusion)
  Cat.gif            160 x 120, 16 colours, pixel art (shown twice its size;
                     its colours all fit: no dither)
  Dunes.gif          300 x 200, interlaced, 256 colours of a gradient (at
                     its size, on the theatre: 235 colours)
  Field.bmp          400 x 300, 8 bits (a palette of 200), bottom-up
  Harbour.jpg        (V324) 1024 x 768 JPEG, 4:2:0, quality 85 (a photograph's
                     stand-in with grain: decoded at 1/2, 512 x 384, shown
                     at 320 x 240)
  Kite.png           (V324) 150 x 100 RGB, Adam7 (shown twice its size)
  Lake 1024.bmp      1024 x 768, 24 bits (2.4 MB: the card's read speed)
  Map.png            (V324) 300 x 200 RGBA: opaque land, half-transparent
                     water, a transparent margin (alpha over the theatre)
  Old film.jpg       (V324) a progressive JPEG (V453: shown from its first
                     scan, at 1/8 made larger)
  Portrait.jpg       (V324) 640 x 480 JPEG, 4:4:4, EXIF orientation 6 (to
                     be turned a quarter right: shown 180 x 240)
  Tower.bmp          200 x 600, RLE8 (at 80 x 240)
  Zebra wide.gif     1200 x 320 logical screen, a 1100 x 280 image at
                     (40, 20) with a local palette of 64 and a transparent
                     colour (white around it)
  Zoetrope.gif       (V454) an animation, 120 x 90 (shown twice its size),
                     5 frames: a background, then a ball moving over it
                     with each disposal (1 left, 2 the background, 3 what
                     was there), transparency, a local palette, interlace,
                     one frame partly outside the screen; NETSCAPE's loop

usage: pictures_fixture.py <dir>
"""
import io
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bmp_ref  # noqa: E402
import gif_ref  # noqa: E402
import png_ref  # noqa: E402

FILES = ['Bay at dusk.bmp', 'Cat.gif', 'Dunes.gif', 'Field.bmp', 'Harbour.jpg', 'Kite.png', 'Lake 1024.bmp',
         'Map.png', 'Old film.jpg', 'Portrait.jpg', 'Tower.bmp', 'Zebra wide.gif', 'Zoetrope.gif']


def clamp(v):
    return 0 if v < 0 else 255 if v > 255 else int(v)


def scene(w, h, seed, sun=(0.7, 0.35)):
    """a landscape: sky gradient, sun, two hill lines, water, noise"""
    r = random.Random(seed)
    rows = []
    h1 = [0.55 + 0.08 * math.sin(x / w * 7 + 1) + 0.03 * math.sin(x / w * 23) for x in range(w)]
    h2 = [0.68 + 0.05 * math.sin(x / w * 5 + 3) + 0.02 * math.sin(x / w * 31) for x in range(w)]
    sx, sy, sr = sun[0] * w, sun[1] * h, 0.07 * h
    for y in range(h):
        t = y / h
        row = []
        for x in range(w):
            n = r.randrange(-6, 7)
            if t < h1[x]:
                c = (40 + 200 * t + n, 30 + 120 * t * t + n, 110 - 40 * t + n)
                d = math.hypot(x - sx, y - sy)
                if d < sr:
                    c = (255, 230, 170)
                elif d < sr * 3:
                    k = 1 - (d - sr) / (sr * 2)
                    c = (c[0] + 80 * k, c[1] + 60 * k, c[2] + 10 * k)
            elif t < h2[x]:
                c = (60 + 40 * (t - h1[x]) * 4 + n, 50 + 30 * t + n, 80 + n)
            else:
                k = (t - 0.68) * 3
                c = (30 + 60 * k + n + 20 * math.sin(x / 9 + y), 50 + 40 * k + n, 90 + 50 * k + n)
            row.append(tuple(clamp(v) for v in c))
        rows.append(row)
    return rows


def cat():
    """16 colours of pixel art: a cat on a cushion, 160 x 120"""
    pal = [(20, 20, 30), (255, 255, 255), (240, 160, 60), (200, 110, 30), (120, 200, 230), (80, 150, 200),
           (230, 80, 90), (60, 170, 90), (250, 220, 90), (140, 90, 160), (90, 60, 40), (200, 200, 210),
           (110, 110, 120), (255, 200, 200), (40, 90, 60), (170, 230, 140)]
    w, h = 160, 120
    ix = [[4 if y < 80 else 5 for x in range(w)] for y in range(h)]
    for y in range(h):
        for x in range(w):
            if (x - 80) ** 2 / 50 ** 2 + (y - 100) ** 2 / 14 ** 2 < 1:
                ix[y][x] = 6 if (x + y) % 8 else 13
            if (x - 80) ** 2 / 26 ** 2 + (y - 78) ** 2 / 18 ** 2 < 1:
                ix[y][x] = 2 if (x // 6) % 2 else 3
            if (x - 80) ** 2 + (y - 50) ** 2 < 16 ** 2:
                ix[y][x] = 2
            for ex in (73, 87):
                if (x - ex) ** 2 + (y - 47) ** 2 < 9:
                    ix[y][x] = 7
                if (x - ex) ** 2 + (y - 47) ** 2 < 2:
                    ix[y][x] = 0
            if abs(x - 70) + abs(y - 34) < 7 and y < 36 or abs(x - 90) + abs(y - 34) < 7 and y < 36:
                ix[y][x] = 3
            if y > 112:
                ix[y][x] = 10 if (x // 4 + y) % 2 else 12
        if y < 20:
            for x in range(10, 30):
                if (x - 20) ** 2 + (y - 10) ** 2 < 64:
                    ix[y][x] = 8
    return gif_ref.gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=ix, m=4)], pal)


def dunes():
    r = random.Random(5)
    w, h = 300, 200
    pal = [(clamp(250 - i * 0.6), clamp(200 - i * 0.5 + 20 * math.sin(i / 20)), clamp(120 + i * 0.4)) for i in range(256)]
    ix = [[max(0, min(255, int(128 + 100 * math.sin(x / 37 + y / 23) * math.cos(y / 41) + r.randrange(-3, 4))))
           for x in range(w)] for y in range(h)]
    return gif_ref.gif(w, h, [dict(x=0, y=0, w=w, h=h, ix=ix, m=8, inter=1)], pal)


def field():
    r = random.Random(7)
    w, h = 400, 300
    pal = [(clamp(40 + i), clamp(90 + i * 0.7), clamp(30 + (i * 37) % 60)) for i in range(200)]
    rows = [[max(0, min(199, int(100 + 60 * math.sin(x / 15) * math.sin(y / 11) + 30 * (y / h) + r.randrange(-5, 6))))
             for x in range(w)] for y in range(h)]
    return bmp_ref.bmp(w, h, 8, rows, pal)


def tower():
    w, h = 200, 600
    pal = [(30, 30, 50), (200, 190, 170), (150, 140, 120), (90, 160, 220), (240, 220, 120), (120, 60, 40),
           (60, 120, 70), (255, 255, 255)]
    rows = []
    for y in range(h):
        row = []
        for x in range(w):
            if 70 < x < 130 and y > 120:
                c = 1 if (y // 20 + x // 15) % 3 else 2
                if 90 < x < 110 and (y // 60) % 2 and y % 60 > 20:
                    c = 4
            elif 60 < x < 140 and 100 < y <= 120:
                c = 5
            elif y > 560:
                c = 6
            else:
                c = 3
            row.append(c)
        rows.append(row)
    return bmp_ref.bmp(w, h, 8, rows, pal, comp=1, data=bmp_ref.rle8(rows))


def zebra():
    r = random.Random(11)
    sw, sh, w, h = 1200, 320, 1100, 280
    lpal = [(clamp(30 + 3 * i), clamp(30 + 3 * i), clamp(40 + 2 * i)) for i in range(64)]
    ix = [[(((x + 3 * y // 2) // 25) % 2) * 63 if (x // 140 + y // 70) % 2 else (x * 63 // w) for x in range(w)]
          for y in range(h)]
    for y in range(h):
        for x in range(w):
            if (x - 550) ** 2 + (y - 140) ** 2 < 40 ** 2:
                ix[y][x] = 7
            elif r.random() < 0.01:
                ix[y][x] = r.randrange(64)
    return gif_ref.gif(sw, sh, [dict(x=40, y=20, w=w, h=h, ix=ix, m=6, lpal=lpal, trans=7)],
                       [(0, 0, 0), (255, 255, 255)])


def zoetrope():
    """(V454) 120 x 90, 5 frames (see above)"""
    pal = [(250, 250, 240), (230, 220, 180), (200, 190, 150), (170, 160, 120), (140, 130, 100), (110, 100, 80),
           (80, 70, 60), (60, 50, 40), (220, 60, 50), (240, 120, 40), (60, 90, 200), (40, 160, 90), (20, 20, 30),
           (255, 255, 255), (180, 200, 230), (0, 0, 0)]
    w, h = 120, 90
    bg = [[(x // 15 + y // 15) % 8 for x in range(w)] for y in range(h)]

    def ball(bw, bh, c, edge, t=15):
        return [[c if (x - bw / 2 + 0.5) ** 2 + (y - bh / 2 + 0.5) ** 2 < (min(bw, bh) / 2 - 1) ** 2 else
                 (edge if (x - bw / 2 + 0.5) ** 2 + (y - bh / 2 + 0.5) ** 2 < (min(bw, bh) / 2) ** 2 else t)
                 for x in range(bw)] for y in range(bh)]
    lpal = [(0, 0, 0), (250, 230, 40), (40, 200, 230), (255, 255, 255)]
    b4 = [[1 if (x - 20) ** 2 + (y - 15) ** 2 < 140 else 2 if (x + y) % 5 == 0 else 0 for x in range(40)]
          for y in range(30)]
    frames = [dict(x=0, y=0, w=w, h=h, ix=bg, m=4, delay=10, disp=1, loop=0),
              dict(x=20, y=15, w=40, h=30, ix=ball(40, 30, 8, 12), m=4, trans=15, delay=8, disp=1),
              dict(x=50, y=30, w=40, h=30, ix=ball(40, 30, 9, 12), m=4, trans=15, delay=8, disp=2),
              dict(x=70, y=40, w=40, h=30, ix=b4, m=2, lpal=lpal, trans=0, delay=12, disp=3, inter=1),
              dict(x=90, y=60, w=40, h=40, ix=ball(40, 40, 10, 11), m=4, trans=15, delay=1, disp=1)]
    return gif_ref.gif(w, h, frames, pal)


def image(rows):
    from PIL import Image
    im = Image.new('RGB', (len(rows[0]), len(rows)))
    im.putdata([p for r in rows for p in r])
    return im


def jpeg(rows, grain=0, seed=0, **kw):
    """(V324) a JPEG of rows (Pillow's encoder); grain: a photograph's noise"""
    im = image(rows)
    if grain:
        from PIL import Image, ImageFilter
        r = random.Random(seed)
        n = Image.frombytes('L', im.size, bytes(r.randrange(256) for _ in range(im.width * im.height)))
        im = Image.blend(im, Image.merge('RGB', (n, n, n)).filter(ImageFilter.GaussianBlur(0.6)), grain)
    b = io.BytesIO()
    im.save(b, 'JPEG', **kw)
    return b.getvalue()


def portrait():
    """(V324) 640 x 480 stored, EXIF orientation 6: a tower and a moon, the
    right way up only when turned a quarter right"""
    from PIL import Image
    rows = scene(480, 640, 4, sun=(0.75, 0.12))
    for y in range(640):
        for x in range(190, 290):
            if y > 260 - (20 if 220 < x < 260 else 0):
                rows[y][x] = (170 - y // 8, 150 - y // 10, 130) if (y // 24 + x // 25) % 2 else (120, 100, 90)
    im = image(rows).transpose(Image.ROTATE_90)       # (stored a quarter left)
    e = Image.Exif()
    e[0x0112] = 6
    e[0x010F] = 'Veranda'                       # (V452: the info's camera and date, past the entries)
    e[0x0110] = 'Test camera'
    e[0x0132] = '2026:11:29 10:42:00'
    b = io.BytesIO()
    im.save(b, 'JPEG', quality=90, subsampling=0, exif=e.tobytes())
    return b.getvalue()


def kite():
    """(V324) 150 x 100 RGB, Adam7: a kite on a sky, its tail"""
    w, h = 150, 100
    rows = []
    for y in range(h):
        row = []
        for x in range(w):
            c = (110 + y, 170 + y // 2, 240)
            if abs(x - 75) / 30 + abs(y - 40) / 30 < 1:
                c = (230, 60, 50) if (x < 75) != (y < 40) else (250, 200, 40)
            elif abs(x - 75 - (y - 70) // 2) < 2 and y > 70:
                c = (40, 40, 60)
            row += c
        rows.append(bytes(row))
    return png_ref.png(w, h, 8, 2, rows, interlace=7, choose=lambda y: y % 5)


def map_png():
    """(V324) 300 x 200 RGBA: land opaque, water half-transparent, a
    transparent margin, roads"""
    w, h = 300, 200
    rows = []
    for y in range(h):
        row = []
        for x in range(w):
            if x < 12 or y < 12 or x >= w - 12 or y >= h - 12:
                c = (255, 255, 255, 0)
            elif (x - 200) ** 2 + (y - 120) ** 2 < 60 ** 2:
                c = (40, 110, 220, 128)
            else:
                c = (120 + (x * 7 + y * 3) % 60, 170 - y // 4, 80, 255)
            if abs(x - y * 1.3) < 3 or abs(y - 60) < 2:
                c = (90, 60, 40, 255)
            row += c
        rows.append(bytes(row))
    return png_ref.png(w, h, 8, 6, rows, choose=lambda y: (y * 3) % 5)


def make(name):
    if name == 'Bay at dusk.bmp':
        return bmp_ref.bmp(640, 480, 24, scene(640, 480, 1))
    if name == 'Cat.gif':
        return cat()
    if name == 'Dunes.gif':
        return dunes()
    if name == 'Field.bmp':
        return field()
    if name == 'Harbour.jpg':
        return jpeg(scene(1024, 768, 3, sun=(0.2, 0.25)), grain=0.25, seed=3, quality=85, subsampling=2)
    if name == 'Kite.png':
        return kite()
    if name == 'Old film.jpg':
        return jpeg(scene(320, 240, 6), quality=80, progressive=True)
    if name == 'Portrait.jpg':
        return portrait()
    if name == 'Lake 1024.bmp':
        return bmp_ref.bmp(1024, 768, 24, scene(1024, 768, 2, sun=(0.3, 0.3)))
    if name == 'Map.png':
        return map_png()
    if name == 'Tower.bmp':
        return tower()
    if name == 'Zebra wide.gif':
        return zebra()
    if name == 'Zoetrope.gif':
        return zoetrope()
    raise KeyError(name)


def main():
    d = sys.argv[1]
    os.makedirs(d, exist_ok=True)
    for f in FILES:
        open(os.path.join(d, f), 'wb').write(make(f))


if __name__ == '__main__':
    main()
