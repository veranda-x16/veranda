#!/usr/bin/env python3
"""Veranda Composer's pictures (DECISIONS V219): mkpics.py writes pics.s and
pics.h, the data overlays the program draws its frame and pictures from.

usage: python3 apps/composer/mkpics.py     (after tools/kbuild.py: it reads
       the kernel's fonts, build/kgen/uifont.bin and system.bin)

  overlay 9 (the frame): the control bar's and the view bar's ink, whole
             (80 x 4 and 80 x 3 cards), and the piano roll's tools (64 x 4), drawn as the approved mock-ups draw
             them; the program adds what changes (papers, the display,
             the selected tab, the master volume)
  overlay 10 (the pictures): the 32 x 32 instrument pictures, the 16 x 16
             pictures (drum rows, tools, tabs, samples) and 17 knob faces
             (24 x 24, a sixteenth of the turn apart), and 17 bipolar ones
  overlay 14 (the keyboards): Try it's (Tone), Sounds' and Samples'
             (the pressed key shown by its paper only)

Each picture is its card rows' pixel rows, a row's bytes after another.
The drawing code and every picture are from the design's mock-ups
(composer-design/mock.py, Veranda's own, MIT): original 1-bit drawings.
MIT licence (see LICENSE).
"""
import math
import os
import random
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..', '..')
A = os.path.join(ROOT, 'build', 'kgen')
# ------------------------------------------------------------------ palette (theme.h)
PAPER, INK, CHROME, SIDEBAR, SELECT, TITLE, YELLOW, RED, GREEN, PURPLE, ORANGE, CYAN, SKY, SKY2, SAGE, DUSK = range(16)
LIGHT = [0xFFF, 0x223, 0xDDE, 0xEEF, 0x9CF, 0xACE, 0xFD5, 0xF87, 0x8D9, 0xB9F, 0xFA5, 0x6CE, 0x36A, 0x8BE, 0x7A8, 0xDAC]
DARK = [0x334, 0xEEF, 0x223, 0x223, 0x357, 0x346, 0xA82, 0xA44, 0x385, 0x649, 0xA62, 0x278, 0x124, 0x247, 0x343, 0x535]


def rgb(v):
    return ((v >> 8) & 15) * 17, ((v >> 4) & 15) * 17, (v & 15) * 17


# ------------------------------------------------------------------ fonts
class GeosFont:
    def __init__(self, path):
        d = open(path, 'rb').read()
        self.base = d[0]
        self.setw = d[1] | d[2] << 8
        self.h = d[3]
        idx = d[4] | d[5] << 8
        bm = d[6] | d[7] << 8
        n = (bm - idx) // 2
        self.off = [d[idx + 2 * i] | d[idx + 2 * i + 1] << 8 for i in range(n)]
        self.bits = d[bm:]

    def glyph(self, ch):
        c = ord(ch)
        if c < 32 or c - 31 >= len(self.off):
            c = ord('?')
        s, e = self.off[c - 32], self.off[c - 31]
        return s, e - s

    def px(self, row, col):
        b = self.bits[row * self.setw + (col >> 3)]
        return (b >> (7 - (col & 7))) & 1

    def width(self, s, bold=False):
        return sum(self.glyph(ch)[1] + (1 if bold else 0) for ch in s)


UI = GeosFont(os.path.join(A, 'uifont.bin'))      # 12 rows, baseline row 8
SYS = GeosFont(os.path.join(A, 'system.bin'))     # 9 rows, baseline row 6
BIG = {}

NOTE = {
    'C': ['.###.', '#...#', '#....', '#....', '#....', '#...#', '.###.'],
    'D': ['####.', '#...#', '#...#', '#...#', '#...#', '#...#', '####.'],
    'E': ['#####', '#....', '#....', '####.', '#....', '#....', '#####'],
    'F': ['#####', '#....', '#....', '####.', '#....', '#....', '#....'],
    'G': ['.###.', '#...#', '#....', '#.###', '#...#', '#...#', '.###.'],
    'A': ['.###.', '#...#', '#...#', '#####', '#...#', '#...#', '#...#'],
    'B': ['####.', '#...#', '#...#', '####.', '#...#', '#...#', '####.'],
    '#': ['.#.#', '####', '.#.#', '####', '.#.#', '....', '....'],
    '0': ['.###.', '#...#', '#..##', '#.#.#', '##..#', '#...#', '.###.'],
    '1': ['..#..', '.##..', '..#..', '..#..', '..#..', '..#..', '.###.'],
    '2': ['.###.', '#...#', '....#', '...#.', '..#..', '.#...', '#####'],
    '3': ['####.', '....#', '....#', '.###.', '....#', '....#', '####.'],
    '4': ['...#.', '..##.', '.#.#.', '#..#.', '#####', '...#.', '...#.'],
    '5': ['#####', '#....', '####.', '....#', '....#', '#...#', '.###.'],
    '6': ['.###.', '#....', '#....', '####.', '#...#', '#...#', '.###.'],
    '7': ['#####', '....#', '...#.', '..#..', '.#...', '.#...', '.#...'],
    '8': ['.###.', '#...#', '#...#', '.###.', '#...#', '#...#', '.###.'],
    '9': ['.###.', '#...#', '#...#', '.####', '....#', '....#', '.###.'],
    '-': ['.....', '.....', '.....', '.###.', '.....', '.....', '.....'],
}


# ------------------------------------------------------------------ the canvas
class Canvas:
    W, H = 640, 480

    def __init__(self, paper=PAPER):
        self.paper = [[paper] * 80 for _ in range(60)]
        self.ink = Image.new('1', (self.W, self.H), 0)
        self.d = ImageDraw.Draw(self.ink)
        self.sprites = []       # (kind, args): drawn over everything (VERA sprites)

    # --- papers (cards)
    def card(self, cx, cy, w, h, c):
        for y in range(cy, cy + h):
            for x in range(cx, cx + w):
                if 0 <= x < 80 and 0 <= y < 60:
                    self.paper[y][x] = c

    # --- ink
    def set(self, x, y, v=1):
        if 0 <= x < self.W and 0 <= y < self.H:
            self.ink.putpixel((x, y), v)

    def hline(self, x0, x1, y, v=1, step=1):
        for x in range(x0, x1 + 1, step):
            self.set(x, y, v)

    def vline(self, x, y0, y1, v=1, step=1):
        for y in range(y0, y1 + 1, step):
            self.set(x, y, v)

    def box(self, x0, y0, x1, y1, v=1):
        self.hline(x0, x1, y0, v); self.hline(x0, x1, y1, v)
        self.vline(x0, y0, y1, v); self.vline(x1, y0, y1, v)

    def rbox(self, x0, y0, x1, y1, v=1):
        """a frame with its corners cut (Veranda's buttons)"""
        self.hline(x0 + 1, x1 - 1, y0, v); self.hline(x0 + 1, x1 - 1, y1, v)
        self.vline(x0, y0 + 1, y1 - 1, v); self.vline(x1, y0 + 1, y1 - 1, v)

    def fill(self, x0, y0, x1, y1, v=1):
        if x1 >= x0 and y1 >= y0:
            self.d.rectangle([x0, y0, x1, y1], fill=v)

    def pattern(self, x0, y0, x1, y1, kind='50'):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if kind == '50' and (x + y) & 1 == 0:
                    self.set(x, y)
                elif kind == '25' and x % 2 == 0 and y % 2 == 0:
                    self.set(x, y)
                elif kind == '12' and x % 4 == 0 and y % 2 == 0:
                    self.set(x, y)
                elif kind == 'diag' and (x + y) % 4 == 0:
                    self.set(x, y)

    def text(self, x, y, s, font=None, bold=False, v=1):
        """y is the font's top row; returns the end x"""
        font = font or UI
        for ch in s:
            st, w = font.glyph(ch)
            for r in range(font.h):
                for c in range(w):
                    if font.px(r, st + c):
                        self.set(x + c, y + r, v)
                        if bold:
                            self.set(x + c + 1, y + r, v)
            x += w + (1 if bold else 0)
        return x

    def ctext(self, cx, y, s, font=None, bold=False, v=1):
        font = font or UI
        return self.text(cx - font.width(s, bold) // 2, y, s, font, bold, v)

    def big(self, x, y, s):
        for ch in s:
            if ch == ':':
                self.fill(x + 2, y + 5, x + 3, y + 7); self.fill(x + 2, y + 14, x + 3, y + 16)
                x += 7
                continue
            for r, word in enumerate(BIG[ch]):
                for c in range(16):
                    if word & (1 << (15 - c)):
                        self.set(x + c, y + r)
            x += 14
        return x

    def small(self, x, y, s, v=1):
        for ch in s:
            g = NOTE[ch]
            for r, line in enumerate(g):
                for c, p in enumerate(line):
                    if p == '#':
                        self.set(x + c, y + r - (0 if ch != '#' else 1), v)
            x += len(g[0]) + 1
        return x

    def blit(self, pic, x, y, v=1):
        """pic: a '1' image; its set pixels written as v"""
        w, h = pic.size
        for yy in range(h):
            for xx in range(w):
                if pic.getpixel((xx, yy)):
                    self.set(x + xx, y + yy, v)



# ------------------------------------------------------------------ icons (original, 1 bit)
def pic(w, h):
    im = Image.new('1', (w, h), 0)
    return im, ImageDraw.Draw(im)


def ic_piano():
    im, d = pic(32, 32)
    d.rectangle([2, 8, 29, 27], outline=1)
    for x in range(6, 29, 4):
        d.line([x, 9, x, 26], fill=1)
    for x in (5, 9, 17, 21, 25):
        d.rectangle([x, 9, x + 2, 18], fill=1)
    d.line([2, 8, 29, 8], fill=1); d.rectangle([2, 4, 29, 7], outline=1)
    return im


def ic_drums():
    im, d = pic(32, 32)
    d.ellipse([7, 14, 25, 30], outline=1)          # bass drum
    d.ellipse([12, 19, 20, 26], outline=1)
    d.rectangle([1, 12, 8, 17], outline=1)          # snare
    d.line([1, 14, 8, 14], fill=1)
    d.line([24, 6, 31, 4], fill=1); d.line([22, 7, 31, 6], fill=1)   # cymbal
    d.line([27, 6, 27, 14], fill=1)
    d.line([3, 3, 9, 10], fill=1); d.line([9, 2, 6, 10], fill=1)     # sticks
    return im


def ic_bass():
    im, d = pic(32, 32)
    d.ellipse([3, 16, 17, 30], outline=1)
    d.ellipse([7, 12, 17, 22], outline=1)
    d.ellipse([8, 21, 12, 25], fill=1)
    d.line([12, 20, 27, 5], fill=1); d.line([13, 21, 28, 6], fill=1)
    d.rectangle([26, 1, 30, 6], fill=1)
    for i in range(4):
        d.point([25 + i, 3 + (i & 1)], fill=0)
    return im


def ic_keys():
    im, d = pic(32, 32)
    d.rectangle([1, 10, 30, 24], outline=1)
    for x in range(5, 30, 4):
        d.line([x, 15, x, 24], fill=1)
    for x in (4, 8, 16, 20, 24):
        d.rectangle([x, 15, x + 1, 20], fill=1)
    d.rectangle([3, 12, 6, 13], fill=1); d.rectangle([9, 12, 10, 13], fill=1)
    d.line([14, 12, 28, 12], fill=1)
    d.line([4, 24, 4, 29], fill=1); d.line([27, 24, 27, 29], fill=1)
    return im


def ic_lead():
    im, d = pic(32, 32)
    d.rectangle([1, 3, 30, 28], outline=1)
    pts = [(3, 22), (8, 22), (8, 9), (13, 9), (13, 22), (18, 22), (18, 9), (23, 9), (23, 22), (28, 22)]
    d.line(pts, fill=1, width=2)
    return im


def ic_pad():
    im, d = pic(32, 32)
    d.ellipse([3, 12, 15, 24], outline=1); d.ellipse([10, 6, 24, 20], outline=1)
    d.ellipse([18, 11, 29, 23], outline=1)
    d.rectangle([5, 18, 27, 23], fill=0); d.line([7, 24, 25, 24], fill=1)
    d.line([4, 19, 6, 23], fill=1); d.line([28, 19, 26, 23], fill=1)
    for x in (8, 14, 20, 26):
        d.line([x, 27, x - 2, 30], fill=1)
    return im


def ic_strings():
    im, d = pic(32, 32)
    d.ellipse([8, 14, 22, 30], outline=1); d.ellipse([10, 5, 20, 17], outline=1)
    d.rectangle([11, 15, 19, 18], fill=0)
    d.line([11, 15, 11, 18], fill=1); d.line([19, 15, 19, 18], fill=1)
    d.line([15, 0, 15, 26], fill=1)
    d.line([13, 20, 13, 22], fill=1); d.line([17, 20, 17, 22], fill=1)
    d.line([1, 27, 30, 9], fill=1)
    return im


def ic_arp():
    im, d = pic(32, 32)
    for i in range(5):
        x, y = 2 + i * 6, 26 - i * 5
        d.rectangle([x, y, x + 4, y + 3], fill=1)
    d.line([4, 8, 14, 8], fill=1); d.line([14, 8, 11, 5], fill=1); d.line([14, 8, 11, 11], fill=1)
    return im


def ic_bells():
    im, d = pic(32, 32)
    d.arc([7, 4, 25, 24], 180, 360, fill=1)
    d.line([7, 14, 5, 24], fill=1); d.line([25, 14, 27, 24], fill=1)
    d.line([4, 24, 28, 24], fill=1); d.line([4, 25, 28, 25], fill=1)
    d.ellipse([13, 25, 19, 30], fill=1)
    d.line([16, 1, 16, 4], fill=1)
    return im


def ic_sample():
    im, d = pic(32, 32)
    d.rectangle([6, 6, 25, 29], outline=1)                 # a jar
    d.rectangle([4, 2, 27, 5], fill=1)
    random.seed(4)
    for x in range(8, 24):
        a = int(9 * math.exp(-(x - 8) / 6.0) * abs(math.sin(x * 1.7))) + 1
        d.line([x, 17 - a, x, 17 + a], fill=1)
    return im


def ic_brass():
    im, d = pic(32, 32)
    d.polygon([(22, 6), (30, 2), (30, 18), (22, 14)], outline=1)
    d.rectangle([4, 9, 22, 11], outline=1)
    d.line([4, 10, 1, 10], fill=1)
    d.arc([6, 9, 20, 23], 0, 180, fill=1)
    for x in (10, 13, 16):
        d.rectangle([x, 4, x + 1, 8], fill=1)
    return im


def ic_guitar():
    im, d = pic(32, 32)
    d.ellipse([2, 16, 16, 30], outline=1); d.ellipse([6, 10, 16, 20], outline=1)
    d.rectangle([5, 17, 15, 21], fill=0)
    d.line([3, 19, 5, 17], fill=1); d.line([16, 19, 15, 17], fill=1)
    d.ellipse([7, 20, 11, 24], outline=1)
    d.line([10, 22, 28, 4], fill=1)
    d.rectangle([26, 1, 30, 5], outline=1)
    return im


def ic_organ():
    im, d = pic(32, 32)
    for i, h in enumerate([20, 24, 28, 24, 20, 16]):
        x = 2 + i * 5
        d.rectangle([x, 30 - h, x + 3, 29], outline=1)
        d.line([x, 30 - h + 3, x + 3, 30 - h + 3], fill=1)
    return im


def ic_choir():
    im, d = pic(32, 32)
    for cx in (9, 22):
        d.ellipse([cx - 5, 3, cx + 5, 13], outline=1)
        d.ellipse([cx - 2, 8, cx + 2, 11], fill=1)
        d.arc([cx - 8, 15, cx + 8, 35], 180, 360, fill=1)
    return im


def ic_pipe():
    im, d = pic(32, 32)
    d.line([2, 26, 28, 6], fill=1); d.line([4, 28, 30, 8], fill=1)
    for i in range(4):
        x, y = 9 + i * 5, 21 - int(i * 3.8)
        d.ellipse([x, y, x + 2, y + 2], fill=1)
    return im


def ic_fx():
    im, d = pic(32, 32)
    for cx, cy, r in ((10, 11, 8), (23, 21, 6), (25, 6, 3)):
        d.line([cx - r, cy, cx + r, cy], fill=1); d.line([cx, cy - r, cx, cy + r], fill=1)
        d.line([cx - r // 2, cy - r // 2, cx + r // 2, cy + r // 2], fill=1)
        d.line([cx - r // 2, cy + r // 2, cx + r // 2, cy - r // 2], fill=1)
    return im


def ic_chrom():
    im, d = pic(32, 32)
    for i in range(6):
        x = 2 + i * 5
        d.rectangle([x, 6 + i * 2, x + 3, 24 - i], outline=1)
    d.line([14, 30, 24, 22], fill=1); d.ellipse([23, 19, 27, 23], fill=1)
    return im


def ic_reed():
    im, d = pic(32, 32)
    d.line([10, 2, 10, 20], fill=1); d.line([14, 2, 14, 20], fill=1)
    d.arc([10, 12, 26, 30], 90, 180, fill=1); d.arc([14, 16, 22, 26], 90, 180, fill=1)
    d.arc([14, 12, 30, 30], 0, 90, fill=1)
    d.line([26, 22, 26, 12], fill=1); d.line([30, 22, 30, 12], fill=1)
    d.rectangle([8, 0, 16, 2], fill=1)
    return im


def ic_ethnic():
    im, d = pic(32, 32)
    d.ellipse([4, 14, 20, 30], outline=1)
    d.line([12, 14, 26, 1], fill=1); d.line([14, 15, 28, 2], fill=1)
    d.ellipse([10, 20, 14, 24], fill=1)
    return im


def ic_percs():
    im, d = pic(32, 32)
    d.ellipse([3, 6, 15, 12], outline=1); d.line([3, 9, 3, 26], fill=1); d.line([15, 9, 15, 26], fill=1)
    d.arc([3, 20, 15, 30], 0, 180, fill=1)
    d.ellipse([18, 12, 29, 17], outline=1); d.line([18, 15, 18, 28], fill=1); d.line([29, 15, 29, 28], fill=1)
    d.arc([18, 24, 29, 31], 0, 180, fill=1)
    return im


def ic_sfx():
    im, d = pic(32, 32)
    d.polygon([(3, 12), (9, 12), (17, 5), (17, 27), (9, 20), (3, 20)], outline=1)
    for r in (5, 9, 13):
        d.arc([17 - r, 16 - r, 17 + r, 16 + r], -45, 45, fill=1)
    return im


def ic_ensemble():
    im, d = pic(32, 32)
    d.ellipse([2, 12, 12, 26], outline=1); d.line([7, 0, 7, 22], fill=1)
    d.ellipse([18, 12, 28, 26], outline=1); d.line([23, 0, 23, 22], fill=1)
    d.line([0, 28, 31, 18], fill=1)
    return im


ICONS = {
    'piano': ic_piano, 'drums': ic_drums, 'bass': ic_bass, 'keys': ic_keys, 'lead': ic_lead,
    'pad': ic_pad, 'strings': ic_strings, 'arp': ic_arp, 'bells': ic_bells, 'sample': ic_sample,
    'brass': ic_brass, 'guitar': ic_guitar, 'organ': ic_organ, 'choir': ic_choir, 'pipe': ic_pipe,
    'fx': ic_fx, 'chrom': ic_chrom, 'reed': ic_reed, 'ethnic': ic_ethnic, 'percs': ic_percs,
    'sfx': ic_sfx, 'ensemble': ic_ensemble,
}


def icon(name, size=32):
    im = ICONS[name]()
    if size != 32:
        im = im.resize((size, size), Image.NEAREST if size > 32 else Image.LANCZOS)
        if size < 32:
            im = im.convert('L').point(lambda p: 255 if p > 90 else 0).convert('1')
    return im


# small 16 x 16 pictures (drum rows, tools, tabs): hand drawn
def p16(rows):
    im, _ = pic(max(16, max(len(r) for r in rows)), max(16, len(rows)))
    for y, line in enumerate(rows):
        for x, ch in enumerate(line):
            if ch == '#':
                im.putpixel((x, y), 1)
    return im


S16 = {
    'kick': ['................', '.....######.....', '...##......##...', '..#..........#..', '.#....####....#.', '.#...#....#...#.',
             '#...#......#...#', '#...#..##..#...#', '#...#..##..#...#', '#...#......#...#', '.#...#....#...#.', '.#....####....#.',
             '..#..........#..', '...##......##...', '.....######.....', '................'],
    'snare': ['..#.........#...', '...#.......#....', '....#.....#.....', '.....#...#......', '................', '.##############.',
              '#..............#', '##############.#', '#.#.#.#.#.#.#.##', '#..............#', '#.#.#.#.#.#.#..#', '#..............#',
              '.##############.', '................', '................', '................'],
    'hat': ['................', '.......##.......', '..############..', '.#............#.', '..############..', '.......##.......',
            '.......##.......', '..############..', '.#............#.', '..############..', '.......##.......', '.......##.......',
            '.......##.......', '.......##.......', '.....######.....', '................'],
    'ohat': ['................', '.......##.......', '..############..', '.#............#.', '..############..', '.......##.......',
             '..##..........##', '...############.', '..#............#', '...############.', '.......##.......', '.......##.......',
             '.......##.......', '.......##.......', '.....######.....', '................'],
    'clap': ['................', '....#....#......', '.....#..#.......', '..#..........#..', '......####......', '.....#....#.....',
             '....#.#..#.#....', '....#.#..#.#....', '....#.#..#.#....', '....#......#....', '....#......#....', '.....#....#.....',
             '......#..#......', '......#..#......', '......####......', '................'],
    'tom': ['................', '................', '...##########...', '..#..........#..', '..##########.#..', '..#..........#..',
            '..#..........#..', '..#..........#..', '..#..........#..', '..#..........#..', '...##########...', '....#......#....',
            '...#........#...', '..#..........#..', '................', '................'],
    'crash': ['................', '................', '.......##.......', '..############..', '##............##', '..############..',
              '.......##.......', '.......##.......', '.......##.......', '.......##.......', '.......##.......', '.......##.......',
              '......####......', '.....#....#.....', '....#......#....', '................'],
    'wave': ['................', '................', '.......#........', '.......#........', '...#...##.......', '...#..###.......',
             '..##..####..#...', '#####.#####.####', '..##..####..#...', '...#..###.......', '...#...##.......', '.......#........',
             '.......#........', '................', '................', '................'],
    'pencil': ['...........##...', '..........#..#..', '.........#...#..', '........#.#.#...', '.......#...#....', '......#...#.....',
               '.....#...#......', '....#...#.......', '...#...#........', '..##..#.........', '..#.##..........', '.###............',
               '.##.............', '................', '................', '................'],
    'arrow': ['....#...........', '....##..........', '....#.#.........', '....#..#........', '....#...#.......', '....#....#......',
              '....#.....#.....', '....#......#....', '....#....###....', '....#.#..#......', '....##.#..#.....', '....#..#..#.....',
              '.........#..#...', '.........####...', '................', '................'],
    'eraser': ['................', '................', '........####....', '.......#...##...', '......#...#.#...', '.....#...#..#...',
               '....#...#..#....', '...#...#..#.....', '..#...#..#......', '..#..#..#.......', '..##...#........', '...#..#.........',
               '....##..........', '..############..', '................', '................'],
    'brush': ['............##..', '...........##...', '..........##....', '.........##.....', '........##......', '.......##.......',
              '.....####.......', '....#####.......', '...######.......', '..#####.........', '.####...........', '###.............',
              '................', '#...#...#...#...', '.#.#.#.#.#.#.#..', '..#...#...#...#.'],
    'tracks': ['................', '################', '#..............#', '#.######.......#', '#..............#', '################',
               '#..............#', '#....#######....#', '#..............#', '################', '#..............#', '#.###....####..#',
               '#..............#', '################', '................', '................'],
    'notes': ['................', '##############..', '#.......#.....#.', '#.####..#.....#.', '#.......#.....#.', '#.......######..',
              '#....####.....#.', '#.............#.', '#..####.......#.', '#.............#.', '#.......#####.#.', '#.............#.',
              '##############..', '................', '................', '................'],
    'pads': ['................', '.######.######..', '.#....#.#....#..', '.#.##.#.#....#..', '.#.##.#.#....#..', '.#....#.#....#..',
             '.######.######..', '................', '.######.######..', '.#....#.#....#..', '.#....#.#.##.#..', '.#....#.#.##.#..',
             '.#....#.#....#..', '.######.######..', '................', '................'],
    'shelf': ['................', '.##.#..###.##...', '.##.#..###.##...', '.##.##.###.##...', '.##.##.###.##...', '.##.##.###.##...',
              '################', '................', '.#.##.###..#.##.', '.#.##.###..#.##.', '.#.##.###..#.##.', '.#.##.###..#.##.',
              '.#.##.###..#.##.', '################', '................', '................'],
    'mixer': ['................', '..#....#....#...', '..#....#....#...', '..#...###...#...', '..#...###...#...', '..#....#....#...',
              '.###...#....#...', '.###...#...###..', '..#....#...###..', '..#....#....#...', '..#....#....#...', '..#....#....#...',
              '..#....#....#...', '..#....#....#...', '................', '................'],
    'knobs': ['................', '...####....###..', '..#....#..#...#.', '.#...#..#.#.#.#.', '.#..#...#.#..##.', '.#......#..###..',
              '..#....#........', '...####.....###.', '...........#...#', '..###......##..#', '.#...#.....#...#', '.#.#.#......###.',
              '.#.#.#..........', '..###...........', '................', '................'],
    'speaker': ['................', '......#.........', '.....##.....#...', '....#.#..#...#..', '####..#...#...#.', '#.....#...#...#.',
                '#.....#.#..#..#.', '#.....#.#..#..#.', '#.....#...#...#.', '####..#...#...#.', '....#.#..#...#..', '.....##.....#...',
                '......#.........', '................', '................', '................'],
    'metro': ['......##........', '......##........', '.....#..#....#..', '.....#..#...#...', '....#....#.#....', '....#....##.....',
              '...#....#.#.....', '...#...#...#....', '..#...#.....#...', '..#..#......#...', '.#..........#...', '.#...####....#..',
              '#...#....#...#..', '##############..', '................', '................'],
    'hit': ['................', '................', '................', '.......#........', '......###.......', '.....#####......',
            '....#######.....', '...#########....', '....#######.....', '.....#####......', '......###.......', '.......#........',
            '................', '................', '................', '................'],
    'loop': ['................', '................', '.....######.....', '....#......#....', '...#........#...', '...#........#...',
             '.###........#...', '..#.........#...', '...#.......###..', '...#........#...', '....#......#....', '.....######.....',
             '................', '................', '................', '................'],
    'oneshot': ['................', '................', '....#...........', '....##..........', '....#.#.........', '....#..#........',
                '....#...#.......', '....#....#......', '....#...#.......', '....#..#........', '....#.#.........', '....##..........',
                '....#...........', '................', '................', '................'],
    'play': ['................', '................', '.....#..........', '.....##.........', '.....###........', '.....####.......',
             '.....#####......', '.....######.....', '.....#####......', '.....####.......', '.....###........', '.....##.........',
             '.....#..........', '................', '................', '................'],
    'star': ['................', '.......#........', '.......#........', '......#.#.......', '#####.....#####.', '.#...........#..',
             '..#.........#...', '...#.......#....', '...#...#...#....', '..#..##.##..#...', '.#.##.....##.#..', '.##.........##..',
             '................', '................', '................', '................'],
    'mic': ['.....####.......', '....#....#......', '....#.##.#......', '....#....#......', '....#.##.#......', '....#....#......',
            '..#.#....#.#....', '..#..####..#....', '...#.......#....', '....#######.....', '.......#........', '.......#........',
            '.....#####......', '................', '................', '................'],
}


S16 = {k: p16(v) for k, v in S16.items()}


# ------------------------------------------------------------------ widgets
def button(cv, x, y, w, h, label='', on=False, paper=None, icon16=None, bold=False, font=None):
    """card-aligned button: x, y, w, h in cards"""
    font = font or UI
    cv.card(x, y, w, h, paper if paper is not None else (SELECT if on else PAPER))
    X0, Y0, X1, Y1 = x * 8 + 1, y * 8 + 1, (x + w) * 8 - 2, (y + h) * 8 - 2
    cv.rbox(X0, Y0, X1, Y1)
    cv.hline(X0 + 2, X1, Y1 + 1)                 # shadow
    cv.vline(X1 + 1, Y0 + 2, Y1)
    cx = (X0 + X1) // 2
    if icon16 is not None and label:
        tw = 16 + 3 + font.width(label, bold or on)
        sx = cx - tw // 2
        cv.blit(S16[icon16], sx, (Y0 + Y1) // 2 - 7)
        cv.text(sx + 19, (Y0 + Y1) // 2 - font.h // 2 + 1, label, font, bold or on)
    elif icon16 is not None:
        cv.blit(S16[icon16], cx - 7, (Y0 + Y1) // 2 - 7)
    elif label:
        cv.ctext(cx + 1, (Y0 + Y1) // 2 - font.h // 2 + 1, label, font, bold or on)


def small_btn(cv, x, y, label, on=False):
    """a 2 x 2 card toggle (M, S): inverted when on (not colour alone)"""
    cv.card(x, y, 2, 2, PAPER)
    X0, Y0 = x * 8 + 1, y * 8 + 1
    if on:
        cv.fill(X0, Y0, X0 + 13, Y0 + 13)
        cv.text(X0 + 4, Y0 + 2, label, UI, True, v=0)
    else:
        cv.rbox(X0, Y0, X0 + 13, Y0 + 13)
        cv.text(X0 + 4, Y0 + 2, label, UI, False)


def knob(cv, x, y, val, label, valtext, paper=None, bipolar=False):
    """a 3 x 3 card knob at card x, y; label above (2 rows) and value under (2 rows); val 0..1"""
    if paper is not None:
        cv.card(x - 2, y - 2, 7, 7, paper)
    cx, cy = x * 8 + 12, y * 8 + 12
    cv.ctext(cx, y * 8 - 14, label, UI)
    r = 10
    cv.d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=1)
    cv.d.ellipse([cx - r + 1, cy - r + 1, cx + r - 1, cy + r - 1], outline=0)
    # scale dots from 225 deg to -45 deg
    for i in range(11):
        a = math.radians(225 - i * 27)
        px_, py_ = cx + round(math.cos(a) * 13), cy - round(math.sin(a) * 13)
        cv.set(px_, py_)
    # the value arc as a thicker ring part
    a0 = 225
    a1 = 225 - val * 270
    if bipolar:
        a0 = 90
    lo, hi = sorted((a0, a1))
    t = lo
    while t <= hi:
        a = math.radians(t)
        for rr in (r + 1, r + 2):
            cv.set(cx + round(math.cos(a) * rr), cy - round(math.sin(a) * rr))
        t += 2
    a = math.radians(a1)
    cv.d.line([cx, cy, cx + round(math.cos(a) * (r - 2)), cy - round(math.sin(a) * (r - 2))], fill=1, width=2)
    cv.ctext(cx, y * 8 + 26, valtext, SYS)


def hslider(cv, x0, x1, y, val, knob_w=5):
    cv.hline(x0, x1, y)
    cv.hline(x0, x0 + int((x1 - x0) * val), y + 1)
    k = x0 + int((x1 - x0) * val)
    cv.fill(k - knob_w // 2, y - 3, k + knob_w // 2, y + 4, 0)
    cv.box(k - knob_w // 2, y - 3, k + knob_w // 2, y + 4)


def menubar(cv, title):
    cv.card(0, 0, 80, 2, CHROME)
    cv.card(0, 0, 2, 2, CYAN)
    cv.d.line([4, 3, 8, 12], fill=1); cv.d.line([5, 3, 9, 12], fill=1)
    cv.d.line([12, 3, 8, 12], fill=1); cv.d.line([13, 3, 9, 12], fill=1)
    x = cv.text(20, 2, 'Composer', UI, True) + 12
    for m in ('File', 'Edit', 'Song', 'Track', 'View'):
        x = cv.text(x, 2, m, UI) + 12
    cv.ctext(400, 2, title, UI, True)
    cv.blit(S16['speaker'], 508, 0)
    cv.text(536, 2, 'Sat 28 Nov  07:52', UI)
    cv.hline(0, 639, 15)


def control_bar(cv, playing=True, pos='003:2', tone_on=True):
    cv.card(0, 2, 80, 4, CHROME)
    cv.hline(0, 639, 47)
    # left: panel toggles
    button(cv, 0, 2, 4, 4, icon16='shelf')
    button(cv, 4, 2, 4, 4, icon16='knobs', on=tone_on)
    # transport
    tx = 15
    button(cv, tx, 2, 4, 4)                                   # rewind
    X, Y = tx * 8 + 9, 2 * 8 + 9
    cv.fill(X, Y, X + 1, Y + 11)
    cv.d.polygon([(X + 8, Y), (X + 8, Y + 11), (X + 2, Y + 5)], fill=1)
    cv.d.polygon([(X + 14, Y), (X + 14, Y + 11), (X + 8, Y + 5)], fill=1)
    button(cv, tx + 4, 2, 4, 4)                               # stop
    X = (tx + 4) * 8 + 10
    cv.fill(X, Y + 1, X + 9, Y + 10)
    button(cv, tx + 8, 2, 5, 4, on=playing, paper=GREEN if playing else PAPER)   # play
    X = (tx + 8) * 8 + 14
    cv.d.polygon([(X, Y - 1), (X, Y + 12), (X + 11, Y + 5)], fill=1)
    button(cv, tx + 13, 2, 4, 4, paper=YELLOW)                # cycle, on
    X = (tx + 13) * 8 + 7
    cv.d.arc([X, Y, X + 16, Y + 11], 200, 340, fill=1, width=2)
    cv.d.arc([X, Y, X + 16, Y + 11], 20, 160, fill=1, width=2)
    cv.d.polygon([(X + 13, Y - 1), (X + 17, Y + 3), (X + 12, Y + 4)], fill=1)
    cv.d.polygon([(X + 3, Y + 12), (X - 1, Y + 8), (X + 4, Y + 7)], fill=1)
    button(cv, tx + 17, 2, 4, 4)                              # record (V2: dimmed)
    X = (tx + 17) * 8 + 16
    cv.d.ellipse([X - 6, Y - 1, X + 6, Y + 11], outline=1)
    cv.pattern(X - 4, Y + 1, X + 4, Y + 9, '50')
    # the display
    dx = 38
    cv.card(dx, 2, 24, 4, SKY2)
    cv.rbox(dx * 8, 17, (dx + 24) * 8 - 1, 46)
    x = cv.big(dx * 8 + 6, 22, pos)
    cv.small(dx * 8 + 8, 44 - 7, '')
    cv.text(x + 8, 18, '120', UI, True)
    cv.text(x + 8 + UI.width('120', True) + 3, 18, 'bpm', UI)
    cv.text(x + 8, 31, '4/4', UI)
    cv.text(x + 36, 31, 'A minor', UI)
    # metronome, count-in
    button(cv, 63, 2, 4, 4, icon16='metro')
    # master volume
    cv.blit(S16['speaker'], 68 * 8 + 2, 2 * 8 + 9)
    hslider(cv, 71 * 8, 78 * 8 + 4, 32, 0.7)
    cv.text(71 * 8, 18, 'Master', SYS)


TABS = [('Tracks', 'tracks'), ('Notes', 'notes'), ('Drums', 'pads'), ('Sounds', 'shelf'), ('Samples', 'wave'), ('Mixer', 'mixer')]


def view_bar(cv, sel, status):
    cv.card(0, 57, 80, 3, CHROME)
    cv.hline(0, 639, 456)
    x = 0
    for name, ic in TABS:
        w = 9
        if name == sel:
            cv.card(x, 57, w, 3, PAPER)
            cv.vline(x * 8, 456, 479); cv.vline((x + w) * 8 - 1, 456, 479)
            cv.hline(x * 8 + 1, (x + w) * 8 - 2, 456, 0)
        tw = 16 + 4 + UI.width(name, name == sel)
        sx = x * 8 + (w * 8 - tw) // 2
        cv.blit(S16[ic], sx, 461)
        cv.text(sx + 20, 463, name, UI, name == sel)
        if name != sel:
            cv.vline((x + w) * 8 - 1, 460, 476)
        x += w
    cv.text(x * 8 + 10, 459, status[0], SYS)
    cv.text(x * 8 + 10, 469, status[1], SYS)


def keyboard(cv, xc, yc, wc, hc, lo=48, pressed=(), white_w=12):
    """a piano strip in ink; pressed keys get the selection paper on their lower cards"""
    X0, Y0 = xc * 8, yc * 8
    Y1 = (yc + hc) * 8 - 1
    W = wc * 8
    n_white = W // white_w
    cv.card(xc, yc, wc, hc, PAPER)
    note = lo
    whites = []
    while len(whites) < n_white:
        if note % 12 in (0, 2, 4, 5, 7, 9, 11):
            whites.append(note)
        note += 1
    for i, nt in enumerate(whites):
        x = X0 + i * white_w
        cv.vline(x, Y0, Y1)
        if nt in pressed:
            c0 = (x + 7) // 8
            c1 = (x + white_w) // 8
            cv.card(c0, yc + (hc * 3) // 5, max(1, c1 - c0), hc - (hc * 3) // 5, SELECT)
        if nt % 12 == 0:
            cv.small(x + 2, Y1 - 9, 'C' + str(nt // 12 - 1))
    cv.box(X0, Y0, X0 + n_white * white_w, Y1)
    for i, nt in enumerate(whites):
        if (nt % 12) in (0, 2, 5, 7, 9) and i < len(whites) - 1:
            x = X0 + i * white_w + white_w - white_w // 3
            cv.fill(x, Y0, x + (2 * white_w) // 3 - 1, Y0 + (Y1 - Y0) * 3 // 5)


# ------------------------------------------------------------------ the pictures for the program
def ctrl_static(cv):
    """the control bar's ink that never changes (control_bar less the
    display's contents and the master volume's knob)"""
    cv.hline(0, 639, 47)
    button(cv, 0, 2, 4, 4, icon16='shelf')
    button(cv, 4, 2, 4, 4, icon16='knobs')
    tx = 15
    button(cv, tx, 2, 4, 4)
    X, Y = tx * 8 + 9, 2 * 8 + 9
    cv.fill(X, Y, X + 1, Y + 11)
    cv.d.polygon([(X + 8, Y), (X + 8, Y + 11), (X + 2, Y + 5)], fill=1)
    cv.d.polygon([(X + 14, Y), (X + 14, Y + 11), (X + 8, Y + 5)], fill=1)
    button(cv, tx + 4, 2, 4, 4)
    X = (tx + 4) * 8 + 10
    cv.fill(X, Y + 1, X + 9, Y + 10)
    button(cv, tx + 8, 2, 5, 4)
    X = (tx + 8) * 8 + 14
    cv.d.polygon([(X, Y - 1), (X, Y + 12), (X + 11, Y + 5)], fill=1)
    button(cv, tx + 13, 2, 4, 4)
    X = (tx + 13) * 8 + 7
    cv.d.arc([X, Y, X + 16, Y + 11], 200, 340, fill=1, width=2)
    cv.d.arc([X, Y, X + 16, Y + 11], 20, 160, fill=1, width=2)
    cv.d.polygon([(X + 13, Y - 1), (X + 17, Y + 3), (X + 12, Y + 4)], fill=1)
    cv.d.polygon([(X + 3, Y + 12), (X - 1, Y + 8), (X + 4, Y + 7)], fill=1)
    button(cv, tx + 17, 2, 4, 4)
    X = (tx + 17) * 8 + 16
    cv.d.ellipse([X - 6, Y - 1, X + 6, Y + 11], outline=1)
    cv.pattern(X - 4, Y + 1, X + 4, Y + 9, '50')
    dx = 38
    cv.rbox(dx * 8, 17, (dx + 24) * 8 - 1, 46)
    button(cv, 63, 2, 4, 4, icon16='metro')
    cv.blit(S16['speaker'], 68 * 8 + 2, 2 * 8 + 9)
    cv.text(71 * 8, 18, 'Master', SYS)


def roll_header(cv):
    """the piano roll's tools (cards 16-79, rows 6-9): the mock-up's, less
    what changes (the snap's, the scale's and a new note's values: drawn by
    the program; a chosen tool's paper)"""
    for k, (ic, lab) in enumerate((('pencil', 'Draw'), ('arrow', 'Select'), ('eraser', 'Erase'), ('brush', 'Ramp'))):
        button(cv, 16 + k * 8, 6, 8, 2, lab, icon16=ic, font=SYS)
    cv.text(16 * 8 + 4, 68, 'Snap', SYS)
    button(cv, 20, 8, 6, 2)
    cv.text(27 * 8, 68, 'Scale', SYS)
    button(cv, 31, 8, 9, 2)
    button(cv, 48, 6, 9, 2, 'Quantize', font=SYS)
    button(cv, 57, 6, 9, 2, 'Transpose', font=SYS)
    cv.text(42 * 8, 68, 'New note', SYS)
    button(cv, 49, 8, 7, 2)
    button(cv, 67, 6, 6, 2, 'Prev', font=SYS)
    button(cv, 73, 6, 6, 2, 'Next', font=SYS)
    button(cv, 67, 8, 3, 2, '-')
    button(cv, 70, 8, 3, 2, '+')
    cv.text(74 * 8, 68, 'zoom', SYS)
    cv.hline(16 * 8, 639, 79)


def knob_face(val, bipolar=False):
    """a knob 24 x 24, as the mock-ups' knob in its 3 x 3 cards: its ring,
    the scale's dots, the value's arc (from the left end, or from the top
    when bipolar; val 0-1), the pointer"""
    im, d = pic(24, 24)
    cx = cy = 12
    r = 8
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=1)
    for i in range(11):
        a = math.radians(225 - i * 27)
        im.putpixel((min(23, cx + round(math.cos(a) * 11)), min(23, cy - round(math.sin(a) * 11))), 1)
    a1 = 225 - val * 270
    a0 = 90 if bipolar else 225
    lo, hi = sorted((a0, a1))
    t = lo
    while t <= hi:
        a = math.radians(t)
        for rr in (r + 1, r + 2):
            im.putpixel((min(23, cx + round(math.cos(a) * rr)), min(23, cy - round(math.sin(a) * rr))), 1)
        t += 2
    a = math.radians(a1)
    d.line([cx, cy, cx + round(math.cos(a) * (r - 2)), cy - round(math.sin(a) * (r - 2))], fill=1, width=2)
    return im


def rows_of(im):
    """a 1-bit picture's bytes, a pixel row after another"""
    w, h = im.size
    out = bytearray()
    for y in range(h):
        for bx in range(0, w, 8):
            b = 0
            for k in range(8):
                if bx + k < w and im.getpixel((bx + k, y)):
                    b |= 0x80 >> k
            out.append(b)
    return out


def region(cv, cx, cy, w, h):
    return rows_of(cv.ink.crop((cx * 8, cy * 8, (cx + w) * 8, (cy + h) * 8)))


I32 = ['piano', 'chrom', 'organ', 'guitar', 'bass', 'strings', 'ensemble', 'brass', 'reed', 'pipe', 'lead', 'pad',
       'fx', 'ethnic', 'percs', 'sfx', 'drums', 'sample', 'keys', 'arp', 'bells', 'choir']
I16 = ['kick', 'snare', 'hat', 'ohat', 'clap', 'tom', 'crash', 'wave', 'pencil', 'arrow', 'eraser', 'brush',
       'tracks', 'notes', 'pads', 'shelf', 'mixer', 'knobs', 'speaker', 'metro', 'hit', 'loop', 'oneshot', 'play',
       'star', 'mic']


def main():
    recs = {9: [], 10: []}
    cv = Canvas()
    ctrl_static(cv)
    recs[9].append(('CTRL', 80, 4, region(cv, 0, 2, 80, 4)))
    cv = Canvas()
    view_bar(cv, None, ('', ''))
    recs[9].append(('VIEW', 80, 3, region(cv, 0, 57, 80, 3)))
    cv = Canvas()
    roll_header(cv)
    recs[9].append(('ROLLHDR', 64, 4, region(cv, 16, 6, 64, 4)))
    for n in I32:
        recs[10].append(('I32_' + n.upper(), 4, 4, rows_of(ICONS[n]())))
    for n in I16:
        recs[10].append(('I16_' + n.upper(), 2, 2, rows_of(S16[n].crop((0, 0, 16, 16)))))
    for i in range(17):
        recs[10].append(('KNOB%d' % i, 3, 3, rows_of(knob_face(i / 16.0))))
    for i in range(17):
        recs[10].append(('KNOBB%d' % i, 3, 3, rows_of(knob_face(i / 16.0, True))))
    recs[14] = []
    for name, wc, hc, lo, ww in (('KBD_TRY', 24, 7, 48, 12), ('KBD_SND', 58, 7, 36, 16), ('KBD_SMP', 53, 4, 48, 12)):
        cv = Canvas()
        keyboard(cv, 0, 0, wc, hc, lo=lo, white_w=ww)
        recs[14].append((name, wc, hc, region(cv, 0, 0, wc, hc)))
    s = ['; pics.s -- Veranda Composer\'s pictures: written by mkpics.py (do not edit)', '']
    h = ['/* pics.h -- Veranda Composer\'s pictures: written by mkpics.py (do not edit):',
         '   each one\'s address in its overlay\'s bank, its width and height in cards */',
         '#ifndef PICS_H', '#define PICS_H']
    for ov, rl in recs.items():
        s.append('.segment "OVERLAY%d"' % ov)
        a = 0xA000
        h.append('#define PICS_OVL%d %d' % (ov, ov))
        for name, w, hh, data in rl:
            assert len(data) == w * hh * 8, name
            h.append('#define P_%s 0x%04X  /* overlay %d, %d x %d */' % (name, a, ov, w, hh))
            s.append('; %s: %d x %d cards' % (name, w, hh))
            for i in range(0, len(data), 16):
                s.append('\t.byte ' + ', '.join('$%02X' % b for b in data[i:i + 16]))
            a += len(data)
        assert a <= 0xC000, ov
        s.append('')
    h.append('#define P_I32(n) (P_I32_PIANO + 128 * (n))   /* I32 order: %s */' % ' '.join(I32))
    h.append('#define P_I16(n) (P_I16_KICK + 32 * (n))     /* I16 order: %s */' % ' '.join(I16))
    h.append('#define P_KNOB(n) (P_KNOB0 + 72 * (n))')
    h.append('#define P_KNOBB(n) (P_KNOBB0 + 72 * (n))   /* bipolar: the arc from the top */')
    for i, n in enumerate(I32):
        h.append('#define PI_%s %d' % (n.upper(), i))
    for i, n in enumerate(I16):
        h.append('#define PS_%s %d' % (n.upper(), i))
    h.append('#endif')
    open(os.path.join(HERE, 'pics.s'), 'w').write('\n'.join(s) + '\n')
    open(os.path.join(HERE, 'pics.h'), 'w').write('\n'.join(h) + '\n')
    print('pics.s, pics.h: ' + ', '.join('overlay %d %d bytes' % (ov, sum(len(r[3]) for r in rl)) for ov, rl in recs.items()))


if __name__ == '__main__':
    main()
