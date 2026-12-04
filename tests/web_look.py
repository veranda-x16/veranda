#!/usr/bin/env python3
"""Gate web (DECISIONS V360-V365): the model of Veranda Web's look, pixel for
pixel: the screen the program draws from a page's model (tests/web_model.py's
stream) and its state (the address, the status bar's texts, the line shown,
the focused and visited links, light or dark).

It is veranda-dist/web-design/mock.py's renderer (the mock-ups the user
approved: its Canvas, its fonts, its widgets, its chrome, its Layout),
fed with the exact model's stream instead of Python's html.parser, and
made exact where the mock-up was loose. What changed from mock.py, each
faithful to the approved look:
  - the layout reads the stream's blocks (K F M) and runs; a line's tokens
    are its words and spaces, cut where the style or the link changes,
    as mock.py's runs were;
  - a word wider than the column is cut where the line is full (mock.py
    let it run past the sheet);
  - h1 is drawn at double size when it fits on one line (2 x its bold
    width <= the column), as the plan says (mock.py's test allowed widths
    up to 360 at double size, which wrapped);
  - a line partly in the page area is drawn, clipped at the card row
    (mock.py left such a line out: the program scrolls by moving rows);
  - the quote bar is on every card row of the block's lines (mock.py's
    range missed a list item's last row and covered a heading's gap);
  - the h1 accent tab is on the heading's first line (4 card rows at double
    size) and, when it wraps at its normal size, its second (4 again); a
    heading of one line at its normal size has a tab of 2 (mock.py's 4 ran
    into the blank row and the next block);
  - a picture (stage W4, V391-V395: apps/web/pic.c, picdraw.c) is a row
    of its own, its height the program's (the state's pic= lines: 6 card
    rows until its size is known, then its own), centred in the column:
    its tiles (tests/web_picmodel.py decodes, scales and quantises its file
    the program's way) once shown, else a placeholder (CHROME cards, a
    frame, a hatch moving with the page, a band with the picture symbol
    and two lines saying what it is and what happens); under it its
    alternative text centred in the system font, or a caption made (its
    kind and size, or "Picture"); the full view (view=) the page's area
    with the picture's tiles in its middle;
  - radio buttons are a fixed 10 x 10 circle (mock.py used PIL's ellipse),
    a check box a 10 x 10 square; a text field's width is its size (at
    most 40) x 6 + 4 pixels;
  - Back and Forward without a page to go to are dimmed the same way
    (every other pixel of the arrow cleared; mock.py's Back added dots);
  - the title band's title is cut with "..." past 540 pixels, the
    address line's host past 250;
  - the scroll bar's thumb by integer division;
  - the field's own paper card (mock.py repainted PAPER under a text
    field) is left out: the sheet is PAPER already.
Stage W3 (V370-V377), the same way:
  - a field drawn as the program's table has it (the state's fld= lines: a
    radio button or a check box as clicked, a text field's value as typed);
    the focused field (ffocus=) a text field's cursor after its text (its
    end shown), else its cards on SELECT;
  - the search field (search=, scaret=): its words, their end shown, and a
    cursor while typed into (the address field's way); the bookmark star
    (star=) filled on YELLOW (mock.py's starfull);
  - a page of ours (veranda:Name): a padlock and its name, as a host;
  - Find's match (find=) its cards on SELECT;
  - the Bookmarks page (marks=1): mock.py's scr_places with the program's
    bookmarks (bm= lines: address, name, note, picture, colour) and recent
    pages (rc= lines: title, address): names, addresses and notes cut to
    their tiles, a recent page's title cut with "..." to 380 pixels, the
    help line's text the program's, the tiles from the program's
    (veranda-dist/web-design/png/web-bookmarks).
The menu bar (card rows 0-1) is the kernel's: it is not compared.

  web_look.py render <dump> <state> <out.png>     a screen from a model
                                                  dump (MNN.RAW's form) and
                                                  a state file (key=value)
  web_look.py check <screen.raw> <dump> <state> [diff.png]
                                                  the program's screen (the
                                                  test's snap) the model's,
                                                  card rows 2-59
  web_look.py side <mock.png> <screen.raw> <out.png>
                                                  the approved mock-up and
                                                  the screen side by side

MIT licence (see LICENSE)."""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

# ------------------------------------------------------------------ palette (theme.h)
PAPER, INK, CHROME, SIDEBAR, SELECT, TITLE, YELLOW, RED, GREEN, PURPLE, ORANGE, CYAN, SKY, SKY2, SAGE, DUSK = range(16)
LIGHT = [0xFFF, 0x223, 0xDDE, 0xEEF, 0x9CF, 0xACE, 0xFD5, 0xF87, 0x8D9, 0xB9F, 0xFA5, 0x6CE, 0x36A, 0x8BE, 0x7A8, 0xDAC]
DARK = [0x334, 0xEEF, 0x223, 0x223, 0x357, 0x346, 0xA82, 0xA44, 0x385, 0x649, 0xA62, 0x278, 0x124, 0x247, 0x343, 0x535]


# ------------------------------------------------------------------ fonts
class GeosFont:
    """a GEOS font record (tools/mkfont.py --ext: $20-$7F, then $A0-$FF)"""

    def __init__(self, d):
        self.base = d[0]
        self.setw = d[1] | d[2] << 8
        self.h = d[3]
        idx = d[4] | d[5] << 8
        bm = d[6] | d[7] << 8
        n = (bm - idx) // 2
        self.off = [d[idx + 2 * i] | d[idx + 2 * i + 1] << 8 for i in range(n)]
        self.bits = d[bm:]

    def index(self, b):
        if 32 <= b < 128:
            return b - 32
        if b >= 160:
            return b - 64
        return ord('?') - 32

    def glyph(self, b):
        i = self.index(b)
        return self.off[i], self.off[i + 1] - self.off[i]

    def px(self, row, col):
        return (self.bits[row * self.setw + (col >> 3)] >> (7 - (col & 7))) & 1

    def cw(self, b, bold=False):
        return self.glyph(b)[1] + (1 if bold else 0)

    def width(self, s, bold=False):
        return sum(self.cw(b, bold) for b in s)


def _fonts():
    t = tempfile.mkdtemp(prefix='weblook')
    mk = os.path.join(ROOT, 'tools', 'mkfont.py')
    ui, sy = os.path.join(t, 'ui.bin'), os.path.join(t, 'sys.bin')
    subprocess.run([sys.executable, '-I', '-B', mk, '--ext', '--ui', ui], check=True, stdout=subprocess.DEVNULL)
    subprocess.run([sys.executable, '-I', '-B', mk, '--ext', sy], check=True, stdout=subprocess.DEVNULL)
    a, b = open(ui, 'rb').read(), open(sy, 'rb').read()
    for f in (ui, sy):
        os.remove(f)
    os.rmdir(t)
    return GeosFont(a), GeosFont(b)


UI, SYS = _fonts()          # 12 rows (baseline row 8), 9 rows (baseline row 6)

# the ROM's 8 x 8 glyphs (bank 6: ISO-8859-15's set, its lower half; ISO-8859-16's upper half), found
# by the same signatures the program looks for (apps/web/typekit.s's tk_init)
SIG15 = bytes([0x3C, 0x66, 0xF8, 0x60, 0xF8, 0x66, 0x3C, 0x00])     # ISO-8859-15's $A4 (the euro)
SIG16 = bytes([0x18, 0x3C, 0x24, 0x66, 0x7E, 0x66, 0x0C, 0x06])     # ISO-8859-16's $A1 (A ogonek)


def _rom8(path):
    d = open(path, 'rb').read()[6 * 16384:7 * 16384]
    a = d.find(SIG15)
    b = d.find(SIG16)
    assert a >= 0 and b >= 0, 'the ROM has no ISO-8859-15 or ISO-8859-16 set'
    lo, hi = a - 8 * 0xA4, b - 8
    g = {}
    for c in range(128):
        g[c] = d[lo + 8 * c:lo + 8 * c + 8]
    for c in range(160, 256):
        g[c] = d[hi + 8 * (c - 160):hi + 8 * (c - 160) + 8]
    return g


ROM8 = None


def rom8():
    global ROM8
    if ROM8 is None:
        ROM8 = _rom8(os.environ.get('ROM') or os.environ.get('R49') or
                     os.path.expanduser('~/Downloads/Release.R49.ROM.Image/rom.bin'))
    return ROM8


# ------------------------------------------------------------------ the 16 x 16 pictures (mock.py's)
def pic16(rows):
    out = []
    for r in range(16):
        line = rows[r] if r < len(rows) else ''
        v = 0
        for x, ch in enumerate(line[:16]):
            if ch == '#':
                v |= 0x8000 >> x
        out.append(v)
    return out


S16 = {k: pic16(v) for k, v in {
    'back': ['', '', '', '......#', '.....##', '....###', '...#########', '..##########', '...#########', '....###', '.....##',
             '......#'],
    'fwd': ['', '', '', '.......#', '.......##', '.......###', '...#########', '...##########', '...#########', '.......###',
            '.......##', '.......#'],
    'reload': ['', '.....#####', '....##...##.#', '...##.....###', '...#.....####', '..##.......', '..#..........', '..#..........',
               '..##......##', '...#......#', '...##....##', '....##..##', '.....####'],
    'stop': ['', '....#######', '...#.......#', '..#.##...##.#', '..#..##.##..#', '..#...###...#', '..#...###...#',
             '..#..##.##..#', '..#.##...##.#', '...#.......#', '....#######'],
    'home': ['', '.......##', '......####', '.....##..##', '....##....##', '...##......##', '..##........##', '...#........#',
             '...#..###...#', '...#..#.#...#', '...#..#.#...#', '...#..#.#...#', '...##########'],
    'star': ['', '.......#', '.......#', '......#.#', '#####.....#####', '.#...........#', '..#.........#', '...#.......#',
             '...#...#...#', '..#..##.##..#', '.#.##.....##.#', '.##.........##'],
    'starfull': ['', '.......#', '......###', '......###', '###############', '.#############', '..###########',
                 '...#########', '...#########', '..####.####', '.###.....###', '.##.........##'],
    'lock': ['', '', '.....###', '....#...#', '....#...#', '...#######', '...#######', '...###.###', '...###.###', '...#######',
             '...#######'],
    'open': ['', '', '.....###', '....#...#', '........#', '...#######', '...#.....#', '...#..#..#', '...#..#..#', '...#.....#',
             '...#######'],
    'find': ['', '...####', '..#....#', '.#......#', '.#......#', '.#......#', '.#......#', '..#....##', '...#####.#', '.........#',
             '..........#', '...........#'],
    'leaf': ['', '..........####', '........##..#', '.......#....#', '......#....#', '.....#....#', '.....#...#', '.....#..#',
             '......##', '.....#', '....#', '...#'],
    'picture': ['', '.##############', '.#............#', '.#...........##', '.#..##......#.#', '.#..##.....#..#',
                '.#.......##...#', '.#...#..#.....#', '.#..#.##......#', '.#.#..........#', '.##############'],
    # (the close box, mock.py's box and two diagonals; the radio button's circle; the check box)
    'close': ['##########', '#........#', '#.#....#.#', '#..#..#..#', '#...##...#', '#...##...#', '#..#..#..#', '#.#....#.#',
              '#........#', '##########'],
    'radio': ['...####', '..#....#', '.#......#', '#........#', '#........#', '#........#', '#........#', '.#......#',
              '..#....#', '...####'],
    'check': ['##########', '#........#', '#........#', '#........#', '#........#', '#........#', '#........#', '#........#',
              '#........#', '##########'],
    'news': ['', '##############', '#............#', '#.#####.####.#', '#.#...#......#', '#.#...#.####.#', '#.#####......#',
             '#.......####.#', '#.###########.#', '#............#', '#.###########.#', '##############'],
    'radioset': ['', '........#', '.......#', '......#', '.##############', '.#............#', '.#.####...##..#',
                 '.#.......#..#.#', '.#.####..#..#.#', '.#........##..#', '.##############'],
    'screen': ['', '.##############', '.#............#', '.#.####......#', '.#............#', '.#.########..#', '.#............#',
               '.#.######....#', '.##############', '.......##', '.....######'],
    'tower': ['', '.......#', '......###', '.....#.#.#', '.......#', '......###', '......#.#', '.....#...#', '.....#...#',
              '....#.....#', '....#.....#', '...#########'],
    'page': ['', '..#########', '..#.......##', '..#.####..#.#', '..#.......####', '..#.######...#', '..#..........#',
             '..#.######...#', '..#..........#', '..#.#####....#', '..#..........#', '..############'],
    # (V465: the offline panel's, mock.py's)
    'wifi': ['', '', '....#######', '..##.......##', '.#...#####...#', '...##.....##', '..#...###...#', '.....#...#', '.......#',
             '......###', '.......#'],
}.items()}
MARKPICS = ['leaf', 'news', 'radioset', 'screen', 'tower', 'page']
ICONS = ['back', 'fwd', 'reload', 'stop', 'home', 'star', 'starfull', 'lock', 'open', 'find', 'leaf', 'picture', 'close',
         'radio', 'check']


# ------------------------------------------------------------------ the screen
class Screen:
    """640 x 480: one bit a pixel (the ink) and a paper a card (80 x 60); a
    picture's cards (tiles): 8 rows of 8 (r, g, b), None the paper"""

    def __init__(self):
        self.ink = bytearray(80 * 480)
        self.paper = bytearray(80 * 60)
        self.tiles = {}
        self.clip = (0, 480, 640)       # rows top .. bottom - 1, x below right

    def set(self, x, y):
        t, b, r = self.clip
        if 0 <= x < r and t <= y < b:
            self.ink[y * 80 + (x >> 3)] |= 0x80 >> (x & 7)

    def card(self, cx, cy, w, h, c):
        t, b, _ = self.clip
        for y in range(cy, cy + h):
            if t <= y * 8 < b:
                for x in range(cx, cx + w):
                    if 0 <= x < 80:
                        self.paper[y * 80 + x] = c
                        self.tiles.pop((x, y), None)

    def hline(self, x0, x1, y, dotted=False):
        for x in range(x0, x1 + 1, 2 if dotted else 1):
            self.set(x, y)

    def vline(self, x, y0, y1):
        for y in range(y0, y1 + 1):
            self.set(x, y)

    def box(self, x0, y0, x1, y1):
        self.hline(x0, x1, y0)
        self.hline(x0, x1, y1)
        self.vline(x0, y0, y1)
        self.vline(x1, y0, y1)

    def fill(self, x0, y0, x1, y1):
        for y in range(y0, y1 + 1):
            self.hline(x0, x1, y)

    def clear(self, c0, c1, y0, y1):
        """the ink of byte columns c0 .. c1 - 1, rows y0 .. y1 - 1"""
        for y in range(y0, y1):
            for c in range(c0, c1):
                self.ink[y * 80 + c] = 0

    def text(self, x, y, s, font, bold=False, scale=1):
        """y the font's top row; s bytes of Veranda's set; the end x"""
        for b in s:
            st, w = font.glyph(b)
            for r in range(font.h):
                for c in range(w):
                    if font.px(r, st + c):
                        for dy in range(scale):
                            for dx in range(scale + (1 if bold else 0)):
                                self.set(x + c * scale + dx, y + r * scale + dy)
            x += (w + (1 if bold else 0)) * scale
        return x

    def cells(self, cx, y, s):
        g = rom8()
        for b in s:
            rows = g.get(b, g[ord('?')])
            for r in range(8):
                for c in range(8):
                    if rows[r] >> (7 - c) & 1:
                        self.set(cx * 8 + c, y + r)
            cx += 1

    def icon(self, x, y, name, dim=False):
        for r, v in enumerate(S16[name]):
            for c in range(16):
                if v & (0x8000 >> c) and not (dim and (x + c + y + r) & 1):
                    self.set(x + c, y + r)

    def image(self, dark=False):
        from PIL import Image
        pal = [((v >> 8) * 17, (v >> 4 & 15) * 17, (v & 15) * 17) for v in (DARK if dark else LIGHT)]
        im = Image.new('RGB', (640, 480))
        px = im.load()
        for y in range(480):
            for x in range(640):
                t = self.tiles.get((x >> 3, y >> 3))
                if t is not None:
                    c = t[y & 7][x & 7]
                    px[x, y] = c if c is not None else pal[PAPER]
                    continue
                px[x, y] = pal[INK] if self.ink[y * 80 + (x >> 3)] & (0x80 >> (x & 7)) else pal[self.paper[(y >> 3) * 80 + (x >> 3)] & 15]
        return im


# ------------------------------------------------------------------ the chrome (mock.py's web_chrome)
TITLEW = 540
HOSTW = 250


def cut(s, font, bold, limit):
    """s cut with "..." to limit pixels"""
    if font.width(s, bold) <= limit:
        return s
    e = font.width(b'...', bold)
    n = 0
    w = 0
    while n < len(s) and w + font.cw(s[n], bold) + e <= limit:
        w += font.cw(s[n], bold)
        n += 1
    return s[:n] + b'...'


def button(sc, x, y, w, h, icon=None, paper=PAPER, dim=False):
    sc.card(x, y, w, h, paper)
    X0, Y0, X1, Y1 = x * 8 + 1, y * 8 + 1, (x + w) * 8 - 2, (y + h) * 8 - 2
    sc.box(X0, Y0, X1, Y1)
    sc.hline(X0 + 1, X1, Y1 + 1)
    sc.vline(X1 + 1, Y0 + 1, Y1 + 1)
    cx, cy = (X0 + X1 + 1) // 2, (Y0 + Y1 + 1) // 2
    if icon:
        sc.icon(cx - 8, cy - 7, icon, dim)


def field(sc, x, y, w, h):
    sc.card(x, y, w, h, PAPER)
    sc.box(x * 8 + 1, y * 8 + 1, (x + w) * 8 - 2, (y + h) * 8 - 2)


def title_band(sc, title):
    sc.card(0, 2, 80, 2, TITLE)
    t = cut(title, UI, True, TITLEW)
    sc.text(320 - UI.width(t, True) // 2, 18, t, UI, True)
    sc.icon(626, 19, 'close')
    sc.hline(0, 639, 31)


def split_url(u):
    """the address line's host (bold) and the rest"""
    https = u.startswith(b'https:') or u.startswith(b'veranda:')
    i = u.find(b'://')
    if i < 0:
        if u.startswith(b'veranda:'):
            return True, u[8:], b''
        return https, b'', u
    j = u.find(b'/', i + 3)
    if j < 0:
        return https, u[i + 3:], b''
    return https, u[i + 3:j], u[j:]


def toolbar(sc, st):
    sc.card(0, 4, 80, 3, CHROME)
    button(sc, 1, 4, 3, 3, 'back', dim=not st['back'])
    button(sc, 4, 4, 3, 3, 'fwd', dim=not st['fwd'])
    button(sc, 7, 4, 3, 3, 'stop' if st['busy'] else 'reload', paper=RED if st['busy'] else PAPER)
    button(sc, 10, 4, 3, 3, 'home')
    field(sc, 14, 4, 40, 3)
    https, host, rest = split_url(st['url'])
    sc.icon(14 * 8 + 4, 4 * 8 + 4, 'lock' if https else 'open')
    host = cut(host, UI, True, HOSTW)
    x = sc.text(14 * 8 + 22, 4 * 8 + 6, host, UI, True)
    r = rest
    while UI.width(r) > (54 * 8 - 10) - x and len(r) > 2:
        r = r[:-2]
    if r != rest:
        r = r[:-1] + b'...'
    sc.text(x, 4 * 8 + 6, r, UI)
    button(sc, 54, 4, 3, 3, 'leaf')
    field(sc, 58, 4, 16, 3)
    sc.icon(58 * 8 + 4, 4 * 8 + 4, 'find')
    if not st.get('search') and not st.get('scaret'):
        sc.text(58 * 8 + 22, 4 * 8 + 6, b'Search', UI)
    else:
        w = st.get('search', b'')
        while w and UI.width(w) > 96:
            w = w[1:]
        x = sc.text(58 * 8 + 22, 4 * 8 + 6, w, UI)
        if st.get('scaret'):
            sc.vline(x + 1, 37, 50)
    star = st.get('star')
    button(sc, 75, 4, 3, 3, 'starfull' if star else 'star', paper=YELLOW if star else PAPER)
    sc.hline(0, 639, 55)


def status_bar(sc, left, right, progress):
    sc.card(0, 58, 80, 2, CHROME)
    sc.hline(0, 639, 464)
    sc.text(6, 468, left, SYS)
    if progress is not None:
        on = progress
        sc.card(44, 58, on, 2, GREEN)
        sc.box(44 * 8, 466, 60 * 8 - 1, 477)
    if right:
        sc.text(634 - SYS.width(right), 468, right, SYS)


PAGE_TOP, PAGE_BOT = 7, 57          # the page's card rows
SHOWN = PAGE_BOT - PAGE_TOP + 1     # 51


def sheet(sc):
    sc.card(0, PAGE_TOP, 78, SHOWN, CHROME)
    sc.card(11, PAGE_TOP, 56, SHOWN, PAPER)
    sc.vline(88, PAGE_TOP * 8, PAGE_BOT * 8 + 7)
    sc.vline(535, PAGE_TOP * 8, PAGE_BOT * 8 + 7)
    sc.vline(536, PAGE_TOP * 8 + 2, PAGE_BOT * 8 + 7)


def scrollbar(sc, top, total):
    sc.card(78, PAGE_TOP, 2, SHOWN, CHROME)
    X0, X1 = 625, 638
    sc.vline(624, PAGE_TOP * 8, PAGE_BOT * 8 + 7)
    for r, up in ((PAGE_TOP, True), (PAGE_BOT - 1, False)):
        y = r * 8
        sc.box(X0, y + 1, X1, y + 14)
        cx = (X0 + X1) // 2
        for i in range(4):
            sc.hline(cx - i, cx + i, y + (5 + i if up else 10 - i))
    t0 = (PAGE_TOP + 2) * 8 + 2
    t1 = (PAGE_BOT - 1) * 8 - 3
    if total <= SHOWN:
        a, b = t0, t1
    else:
        a = t0 + (t1 - t0) * top // total
        b = max(a + 12, t0 + (t1 - t0) * (top + SHOWN) // total)
    sc.card(78, a // 8, 2, (b - a) // 8 + 1, SELECT)
    sc.box(X0 + 1, a, X1 - 1, b)
    for yy in range((a + b) // 2 - 2, (a + b) // 2 + 3, 2):
        sc.hline(X0 + 4, X1 - 4, yy)


# ------------------------------------------------------------------ the page: the stream's blocks laid out
X0C, X1C = 16, 61                   # the text's cards: pixels 128 .. 495
COLX = X0C * 8                      # 128
AVAIL = X1C * 8 + 7 - COLX          # 367 (mock.py's X1 - X0)
CLIPX = 63 * 8                      # page ink stops at card 62's end
FIELDMAX = 40

# row kinds (apps/web/web.h's RK_*)
RK_TEXT, RK_PRE, RK_BAND, RK_RULE, RK_IMG = 0, 1, 2, 3, 4


class Row:
    __slots__ = ('y', 'h', 'off', 'x', 'st', 'link', 'k', 'f', 'm', 'rk', 'first', 'last', 'x2', 'made')

    def __repr__(self):
        return 'Row(y=%d h=%d off=%d x=%d st=%d link=%d k=%s f=%02x m=%d rk=%d%s%s%s)' % (
            self.y, self.h, self.off, self.x, self.st, self.link, chr(self.k), self.f, self.m, self.rk,
            ' first' if self.first else '', ' last' if self.last else '', ' x2' if self.x2 else '')


def blocks(s):
    """(header offset, K, F, M, body start, body end)"""
    out = []
    i = 0
    n = len(s)
    while i < n:
        assert s[i] == 1, 'a block expected at %d' % i
        k, f, m = s[i + 1], s[i + 2], s[i + 3]
        j = i + 4
        while j < n and s[j] != 1:
            c = s[j]
            j += 2 if c == 2 else 3 if c in (4, 8) else 1
            if c == 6:
                j += 2          # K A
        out.append((i, k, f, m, i + 4, j))
        i = j
    return out


def tokens(s, a, e, st, link, small_all=False):
    """the tokens of s[a:e]: (kind, start, end, st, link) with kind 'w' a word, ' ' a space, 'n' a line break,
    'W' a field (start at its $06); the style and the link as they are at each"""
    out = []
    i = a
    while i < e:
        c = s[i]
        if c == 2:
            st = s[i + 1]
            i += 2
        elif c == 4:
            link = 1 + (s[i + 1] | s[i + 2] << 8)
            i += 3
        elif c == 5:
            link = 0
            i += 1
        elif c == 8:
            i += 3
        elif c == 10:
            out.append(('n', i, i + 1, st, link))
            i += 1
        elif c == 9:                    # (V460: a table's next cell)
            out.append(('t', i, i + 1, st, link))
            i += 1
        elif c == 6:
            j = i + 3
            while j < e and s[j] != 7:
                j += 1
            out.append(('W', i, min(j + 1, e), st, link))
            i = j + 1
        elif c < 0x20:
            i += 1
        elif c == 0x20:
            out.append((' ', i, i + 1, st, link))
            i += 1
        else:
            j = i
            while j < e and s[j] >= 0x20 and s[j] != 0x20:
                j += 1
            out.append(('w', i, j, st, link))
            i = j
    return out


def tfont(st, small_all):
    return SYS if (st & 4) or small_all else UI


def widget_w(s, t):
    k, a = s[t[1] + 1], s[t[1] + 2]
    if k == ord('T'):
        return min(a, FIELDMAX) * 6 + 8
    if k == ord('S'):
        return UI.width(s[t[1] + 3:t[2] - 1]) + 20
    return 14


def layout(s, pics=None):
    """the rows of a stream (apps/web/lay.c's), and the page's card rows;
    pics: the state's pictures (their rows' heights)"""
    pics = pics or {}
    rows = []
    y = 1
    prev = None
    prevt = 0
    for hd, k, f, m, a, e in blocks(s):
        quote, center, depth = f & 3, bool(f & 4), (f >> 4) & 7
        ind = depth * 16 + quote * 24
        # (V460) a table's rows (paragraphs of 2-4 cells) one after another, a blank row after the last
        tb = sum(1 for t in tokens(s, a, e, 0, 0) if t[0] == 't') if k == ord('P') else 0
        if tb > 3:
            tb = 0
        if (prev == ord('L') and k != ord('L')) or (prevt and not tb):
            y += 1
        prevt = tb
        if k == ord('R'):
            y = pre(rows, s, a, e, y, f)
        elif k == ord('T'):
            r = mkrow(y, 2, a, COLX, 0, 0, k, f, m, RK_RULE)
            r.first = r.last = True
            rows.append(r)
            y += 2
        else:
            bold = k == ord('H')
            small = k == ord('I')
            if k == ord('H') and prev is not None:
                y += 1
            if k == ord('I'):
                y += 1
                center = True
                if a < e and s[a] == 8:     # (the picture's row, V391)
                    lk = s[a + 1] | s[a + 2] << 8
                    h = pics[lk]['m'] if lk in pics else 6
                    r = mkrow(y, h, a, COLX, 0, 0, k, f, lk, RK_IMG)
                    r.first = True
                    rows.append(r)
                    y += h
            scale = 1
            if k == ord('H') and m == 1:
                w = heading_w(s, a, e)
                if 2 * w <= AVAIL - ind:
                    scale = 2
            li = k == ord('L')
            y0 = len(rows)
            y = para(rows, s, a, e, y, ind + (16 if li else 0), center and not li, bold, scale, small, k, f, m)
            if k == ord('I') and len(rows) == y0:   # (no text: a caption made)
                r = mkrow(y, 2, a, COLX, 0, 0, k, f, 1, RK_TEXT)
                r.first = r.last = True
                r.made = True
                rows.append(r)
                y += 2
            if k in (ord('H'), ord('P'), ord('I')) and not tb:
                y += 1
        prev = k
    return rows, y


def heading_w(s, a, e):
    """the bold width of a heading's text (its characters, its fields' texts left out)"""
    w = 0
    i = a
    while i < e:
        c = s[i]
        if c == 2:
            i += 2
        elif c in (4, 8):
            i += 3
        elif c == 6:
            while i < e and s[i] != 7:
                i += 1
            i += 1
        elif c < 0x20:
            i += 1
        else:
            w += UI.cw(c, True)
            i += 1
    return w


def mkrow(y, h, off, x, st, link, k, f, m, rk):
    r = Row()
    r.y, r.h, r.off, r.x, r.st, r.link, r.k, r.f, r.m, r.rk = y, h, off, x, st, link, k, f, m, rk
    r.first = r.last = r.x2 = r.made = False
    return r


def pre(rows, s, a, e, y, f):
    """a preformatted block: a band, its lines (one card row each), a band, a blank row"""
    # its lines: from its first character that is not a line break to its last
    starts = []
    i = a
    st = 0
    first = None
    last = None
    j = a
    while j < e:
        c = s[j]
        if c == 2:
            j += 2
            continue
        if c in (4, 8):
            j += 3
            continue
        if c == 6:
            while j < e and s[j] != 7:
                j += 1
            j += 1
            continue
        if c >= 0x20:
            if first is None:
                first = j
            last = j
        j += 1
    b = mkrow(y, 1, a, COLX, 0, 0, ord('R'), f, 0, RK_BAND)
    b.first = True
    rows.append(b)
    y += 1
    if first is None:
        lines = [a]             # (only line breaks: one empty line)
    else:
        # back to the line's start: after the line break before the first character
        p = first
        while p > a and s[p - 1] != 10:
            p -= 1
        lines = [p]
        j = p
        while j <= last:
            c = s[j]
            if c == 2:
                j += 2
            elif c in (4, 8):
                j += 3
            elif c == 6:
                while j < e and s[j] != 7:
                    j += 1
                j += 1
            else:
                if c == 10:
                    lines.append(j + 1)
                j += 1
    for p in lines:
        rows.append(mkrow(y, 1, p, COLX, 0, 0, ord('R'), f, 0, RK_PRE))
        y += 1
    b = mkrow(y, 1, a, COLX, 0, 0, ord('R'), f, 0, RK_BAND)
    b.last = True
    rows.append(b)
    return y + 2


def para(rows, s, a, e, y, ind, center, bold, scale, small, k, f, m):
    """a block's text wrapped to the column (mock.py's Layout.para)"""
    X0 = COLX + ind
    avail = AVAIL - ind
    lines = []          # (its tokens, its width, the offset after it, its x, the line goes on: a table's cell)
    line = []           # (tok, width)
    w = 0
    st = 0
    link = 0
    toks = tokens(s, a, e, 0, 0)
    # (V460) a paragraph with 2-4 cells: a table's row, its cells at tab stops
    tabs = sum(1 for t in toks if t[0] == 't') if k == ord('P') else 0
    if tabs > 3:
        tabs = 0
    if tabs:
        center = False
        colw = avail // (tabs + 1)
    rx, ravail, cell = X0, avail, 0
    q = 0
    while q < len(toks):
        t = toks[q]
        q += 1
        if t[0] == 'n':
            lines.append((line, w, t[2], rx, False))
            line, w = [], 0
            continue
        if t[0] == 't' and tabs:
            cell += 1
            stop = X0 + cell * colw
            if line:
                wns = w
                for x in reversed(line):
                    if x[0][0] not in ' t':
                        break
                    wns -= x[1]
                lines.append((line, w, t[1], rx, rx + wns + 4 <= stop))
                line, w = [], 0
            rx, ravail = stop, X0 + avail - stop
            continue
        tb = bold or bool(t[3] & 1)
        font = tfont(t[3], small)
        if t[0] == 'W':
            tw = widget_w(s, t)
        elif t[0] == 'P':
            tw = 20
        elif t[0] == 't':               # (a tab not in a table's row: a gap, as a space)
            tw = 12
        else:
            tw = font.width(s[t[1]:t[2]], tb) * scale
        if t[0] in ' t' and not line:
            continue
        if w + tw > ravail and line and t[0] not in ' t':
            while line and line[-1][0][0] in ' t':
                w -= line[-1][1]
                line.pop()
            lines.append((line, w, t[1], rx, False))
            line, w = [], 0
        if t[0] == 'w' and not line and tw > ravail:
            # a word wider than the column: as much as fits, the rest a word of its own
            n = 0
            ww = 0
            while t[1] + n < t[2]:
                cw = font.cw(s[t[1] + n], tb) * scale
                if n and ww + cw > ravail:
                    break
                ww += cw
                n += 1
            if t[1] + n < t[2]:
                line.append(((t[0], t[1], t[1] + n, t[3], t[4]), ww))
                lines.append((line, ww, t[1] + n, rx, False))
                line, w = [], 0
                toks.insert(q, (t[0], t[1] + n, t[2], t[3], t[4]))
                continue
        line.append((t, tw))
        w += tw
    if line:
        lines.append((line, w, e, rx, False))
    out = []
    hmax = 0
    for i, (ln, lw, _, lx, samel) in enumerate(lines):
        while ln and ln[-1][0][0] in ' t':
            lw -= ln[-1][1]
            ln.pop()
        h = 2 * scale
        if any(t[0][0] == 'W' for t in ln):
            h = 3
        x = lx + ((avail - lw) // 2 if center else 0)
        if ln:
            off, st0, lk0 = ln[0][0][1], ln[0][0][3], ln[0][0][4]
        else:
            off, st0, lk0 = None, None, None
        r = mkrow(y, h, off, x, st0, lk0, k, f, m, RK_TEXT)
        r.x2 = scale == 2
        out.append((r, ln))
        hmax = max(hmax, h)
        if not samel:                   # (a table's cell on the same line: the line goes on)
            y += hmax
            hmax = 0
    y += hmax
    # an empty line's start: where it is in the stream (after its line break), its style and link there
    for i, (r, ln) in enumerate(out):
        if r.off is None:
            r.off = lines[i - 1][2] if i else a
            r.st, r.link = state_at(s, a, r.off)
    if out:
        out[0][0].first = True
        out[-1][0].last = True
    if k == ord('H') and m == 1 and scale == 1 and len(out) > 1:
        out[1][0].m |= 0x80     # (the accent tab's second 2 card rows: 4 in all, as mock.py's)
    rows.extend(r for r, _ in out)
    return y


def state_at(s, a, o):
    st = 0
    link = 0
    i = a
    while i < o:
        c = s[i]
        if c == 2:
            st = s[i + 1]
            i += 2
        elif c == 4:
            link = 1 + (s[i + 1] | s[i + 2] << 8)
            i += 3
        elif c == 5:
            link = 0
            i += 1
        elif c == 8:
            i += 3
        elif c == 6:
            while i < o and s[i] != 7:
                i += 1
            i += 1
        else:
            i += 1
    return st, link


# ------------------------------------------------------------------ a row drawn (apps/web/draw.c's)
def wid_index(s):
    """the stream's fields: their $06's places -> their numbers"""
    out = {}
    i = 0
    while i < len(s):
        c = s[i]
        if c == 1:
            i += 4
        elif c == 2:
            i += 2
        elif c in (4, 8):
            i += 3
        elif c == 6:
            out[i] = len(out)
            j = i + 3
            while j < len(s) and s[j] != 7:
                j += 1
            i = j + 1
        else:
            i += 1
    return out


FST = {}            # (the screen being drawn: its fields' state, the focused field, Find's match)


def paint_row(sc, s, rows, i, sy, visited, focus):
    """row i with its top at pixel row sy (the screen's clip already set)"""
    r = rows[i]
    e = block_end(s, r.off)
    if i + 1 < len(rows) and r.off <= rows[i + 1].off < e:
        e = rows[i + 1].off
    cy = sy // 8
    quote, depth = r.f & 3, (r.f >> 4) & 7
    ind = depth * 16 + quote * 24
    if r.rk == RK_IMG:
        picture_row(sc, r, sy)
        return
    if r.made:
        caption(sc, s, r, sy)
        return
    if r.rk == RK_BAND:
        sc.card(X0C - 1, cy, X1C - X0C + 3, 1, CHROME)
    elif r.rk == RK_PRE:
        sc.card(X0C - 1, cy, X1C - X0C + 3, 1, CHROME)
        t = bytearray()
        j = r.off
        while j < len(s) and s[j] not in (1, 10):
            c = s[j]
            if c == 2:
                j += 2
                continue
            if c in (4, 8):
                j += 3
                continue
            if c == 6:
                while j < len(s) and s[j] != 7:
                    j += 1
                j += 1
                continue
            if c >= 0x20:
                t.append(c)
            j += 1
        sc.cells(X0C, sy, bytes(t[:X1C - X0C + 1]))
        if len(t) > X1C - X0C + 1:
            sc.cells(X1C + 1, sy, b'\xbb')
    elif r.rk == RK_RULE:
        y = sy + 7
        mid = (X0C * 8 + X1C * 8 + 7) // 2
        sc.hline(X0C * 8 + 24, mid - 10, y)
        sc.hline(mid + 10, X1C * 8 - 17, y)
        for dx in (-5, 0, 5):
            sc.fill(mid + dx - 1, y - 1, mid + dx, y)
    else:
        if r.k == ord('H') and r.m & 0x7F == 1 and (r.first or r.m & 0x80):
            sc.card(X0C - 2, cy, 1, r.h, ORANGE)
        if r.first and r.k == ord('L'):
            x = COLX + ind + 4
            if r.m == 0:
                sc.fill(x + 2, sy + 7, x + 5, sy + 10)
            else:
                t = b'%d.' % r.m
                sc.text(COLX + ind + 13 - UI.width(t), sy + 2, t, UI)
        paint_text(sc, s, r, e, sy, visited, focus)
        if r.last and r.k == ord('H') and r.m == 2:
            sc.hline(X0C * 8, X1C * 8 + 7, sy + r.h * 8 - 2)
    if quote and r.k != ord('I'):
        sc.card(X0C + depth * 2, cy, 1, r.h, SKY2)


def block_end(s, o):
    i = o
    while i < len(s) and s[i] != 1:
        c = s[i]
        i += 2 if c == 2 else 3 if c in (4, 8) else 1
        if c == 6:
            while i < len(s) and s[i] != 7:
                i += 1
            i += 1
    return i


def paint_text(sc, s, r, e, sy, visited, focus):
    small = r.k == ord('I')
    bold = r.k == ord('H')
    scale = 2 if r.x2 else 1
    toks = tokens(s, r.off, e, r.st, r.link)
    toks = [t for t in toks if t[0] != 'n']
    while toks and toks[-1][0] in ' t':
        toks.pop()
    while toks and toks[0][0] in ' t':
        toks.pop(0)
    x = r.x
    y = sy
    h = r.h
    for t in toks:
        tb = bold or bool(t[3] & 1)
        font = tfont(t[3], small)
        if t[0] == 'W':
            tw = widget_w(s, t)
            widget(sc, s, t, x, y)
            fi = FST.get('widx', {}).get(t[1])
            if fi is not None and FST.get('ffocus') == fi and s[t[1] + 1] != ord('T'):
                sc.card(x // 8, y // 8, (x + tw - 1) // 8 - x // 8 + 1, h, SELECT)
        elif t[0] == 'P':
            tw = 20
            sc.icon(x, y, 'picture')
        elif t[0] == 't':               # (V460: a tab, not a table's: lay.c's gap)
            tw = 12
        else:
            txt = s[t[1]:t[2]]
            tw = font.width(txt, tb) * scale
            ty = y + (2 if font is UI else 4) + (4 if scale == 2 else 0) + (4 if h == 3 else 0)
            sc.text(x, ty, txt, font, tb, scale)
            fm = FST.get('find')
            if fm and fm[0] < t[2] and fm[1] > t[1]:
                x0 = x + font.width(s[t[1]:max(t[1], fm[0])], tb) * scale
                x1 = x + font.width(s[t[1]:min(t[2], fm[1])], tb) * scale
                if x1 > x0:
                    sc.card(x0 // 8, y // 8, (x1 - 1) // 8 - x0 // 8 + 1, h, SELECT)
            lk = t[4]
            if lk:
                vis = (lk - 1) in visited
                if t[0] != ' ':
                    uy = ty + (11 if font is UI else 8) * scale + (1 if scale == 2 else 0)
                    sc.hline(x, x + tw - 1, uy, dotted=vis)
                elif not vis:
                    sc.hline(x, x + tw - 1, ty + (11 if font is UI else 8))
                if focus is not None and focus == lk - 1:
                    sc.card(x // 8, y // 8, (x + tw - 1) // 8 - x // 8 + 1, h, SELECT)
        x += tw


def widget(sc, s, t, x, y):
    k, a = s[t[1] + 1], s[t[1] + 2]
    txt = s[t[1] + 3:t[2] - 1]
    fi = FST.get('widx', {}).get(t[1])
    foc = fi is not None and FST.get('ffocus') == fi
    f = FST.get('fields', {}).get(fi)
    if f is not None:
        if k != ord('T'):
            a = f[0] & 1
        if f[0] >> 4:
            txt = f[1]
    if k == ord('T'):
        w = min(a, FIELDMAX) * 6 + 4
        sc.box(x, y + 3, x + w, y + 20)
        sc.hline(x + 1, x + w, y + 21)
        v = txt
        while v and UI.width(v) > w - 10:
            v = v[1:] if foc else v[:-1]
        e = x + 5
        if v:
            e = sc.text(x + 5, y + 7, v, UI)
        if foc:
            sc.vline(e + 1, y + 6, y + 19)
    elif k == ord('S'):
        w = UI.width(txt) + 14
        sc.box(x, y + 3, x + w, y + 20)
        sc.hline(x + 1, x + w + 1, y + 21)
        sc.vline(x + w + 1, y + 4, y + 21)
        sc.text(x + 7, y + 7, txt, UI)
    else:
        sc.icon(x + 1, y + 3, 'radio' if k == ord('R') else 'check')
        if a:
            sc.fill(x + 4, y + 6, x + 7, y + 9)


# ------------------------------------------------------------------ pictures (apps/web/picdraw.c's; V391-V395)
PICKEYS = ('st', 'sz', 'tw', 'th', 'kind', 'w', 'h', 'n', 'why', 'm', 'prow', 'npal', 'nq')   # (V471: npal, nq)
PI_WAIT, PI_LOAD, PI_DEC, PI_DONE, PI_MISS, PI_BIG, PI_PROG, PI_STOP = range(8)
KNAME = (b'Picture', b'GIF', b'JPEG', b'PNG', b'BMP')
PICSRC = None           # (check_look.py's) a picture's file's bytes by its address's path
_PICS = {}


def kbt(n):
    v = (n * 10 + 512) >> 10
    return b'%d.%d' % (v // 10, v % 10)


def ksize(P):
    return KNAME[P['kind']] + b', %d x %d' % (P['w'], P['h'])


def ptexts(P):
    """the placeholder's two lines (picdraw.c's texts)"""
    st = P['st']
    known = P['kind'] and P['w']
    if st == PI_DEC:
        return ksize(P), b'Drawing picture...'
    if st == PI_MISS:
        return b'Picture missing', {1: b'Not a picture', 2: b'Damaged', 3: b'Not loaded', 4: b'Its kind is not read',
                                    5: b'Over 16,384 pixels'}.get(
            P['why'], b'Status %d' % P['w'])
    if st == PI_BIG:
        a = ksize(P) if known else b'Picture' + (b', ' + kbt(P['n']) + b' KB' if P['n'] else b'')
        return a, b'Click to show it'
    if st == PI_PROG:
        return (b'Interlaced PNG' if P['kind'] == 3 else b'Progressive JPEG'), b'Not shown here'
    if st == PI_LOAD:
        return kbt(P['n']) + b' KB', b'Loading picture...'
    return (ksize(P) if known else b'Picture'), (b'Stopped: click to load' if st == PI_STOP else b'Waiting...')


def pic_bytes(lk):
    """picture lk's file (its address resolved against the page's)"""
    import urllib.parse
    u = FST['links'][lk].decode('latin-1')
    path = urllib.parse.urlsplit(urllib.parse.urljoin(FST['url'].decode('latin-1'), u))
    return PICSRC(path.path + ('?' + path.query if path.query else ''))


def pic_tiles(lk, view=False, modem=False):
    """(V414: modem, a picture whose sz has bit 1: the modem's firmware made it, tests/web_vpicmodel.py;
    V471: its 1.1 (the state's vpic 4) asked for the picture's nq palette rows)"""
    nq = FST['pics'][lk].get('nq', 0) if modem and not view and FST.get('vpic') == 4 else 0
    k = (FST['url'], lk, view, modem, nq)
    if k not in _PICS:
        import web_picmodel
        d = pic_bytes(lk)
        if modem:
            import web_vpicmodel
            _PICS[k] = web_vpicmodel.picture(d, view, nq)
        elif view:
            _PICS[k] = web_picmodel.picture(d, 624, 408, True)
        else:
            _PICS[k] = web_picmodel.picture(d)
    return _PICS[k]


def holder(sc, P, h, sy):
    """a picture's placeholder at screen pixel row sy (picdraw.c's holder)"""
    w = P['tw'] if P['sz'] else 24
    cx = 39 - (w >> 1)
    x0, x1 = cx * 8, (cx + w) * 8 - 1
    y1, mid = sy + h * 8 - 1, sy + h * 4
    t, b, _ = sc.clip
    ra, rb = max(sy, t), min(y1 + 1, b)
    if ra >= rb:
        return
    sc.card(cx, ra >> 3, w, (rb - ra) >> 3, CHROME)
    band = h >= 4 and w >= 18
    top = FST.get('top', 0)
    for y in range(ra, rb):
        if y in (sy, y1):
            continue
        yp = y - PAGE_TOP * 8 + top * 8
        for c in range(w):
            col = cx + c
            if band and y + 10 >= mid and y < mid + 10 and 0 < c < w - 1:
                v = 0
            else:
                v = 0
                for bit in range(8):
                    if (col * 8 + bit + yp) % 6 == 0:
                        v |= 0x80 >> bit
                if c == 0:
                    v &= 0x7F
                if c == w - 1:
                    v &= 0xFE
            sc.ink[y * 80 + col] = v
    sc.hline(x0, x1, sy)
    sc.hline(x0, x1, y1)
    sc.vline(x0, sy, y1)
    sc.vline(x1, sy, y1)
    if not band:
        return
    sc.icon(x0 + 12, mid - 8, 'picture')
    a, b2 = ptexts(P)
    sc.text(x0 + 32, mid - 9, a, SYS)
    sc.text(x0 + 32, mid + 1, b2, SYS)


def put_tiles(sc, tiles, cx, sy, tw, th):
    t, b, _ = sc.clip
    for ty in range(th):
        y = sy + ty * 8
        if t <= y < b:
            for tx in range(tw):
                sc.tiles[(cx + tx, y >> 3)] = tiles[(tx, ty)]
                for r in range(8):
                    sc.ink[(y + r) * 80 + cx + tx] = 0


def picture_row(sc, r, sy):
    """a picture's row (RT_IMG): its tiles, or its placeholder"""
    P = FST['pics'].get(r.m)
    if P is None:
        P = dict(st=PI_WAIT, sz=0, tw=0, th=0, kind=0, w=0, h=0, n=0, why=0, m=r.h, prow=0)
    if P['st'] == PI_DONE and P['prow']:
        _, _, _, ow, oh, tiles = pic_tiles(r.m, False, P['sz'] & 2)
        assert ((ow + 7) // 8, (oh + 7) // 8) == (P['tw'], P['th']), 'the picture\'s size is not the model\'s'
        put_tiles(sc, tiles, 39 - (P['tw'] >> 1), sy, P['tw'], P['th'])
    else:
        holder(sc, P, r.h, sy)


def caption(sc, s, r, sy):
    """a caption made: its kind and size, or "Picture", centred"""
    P = FST['pics'].get(s[r.off + 1] | s[r.off + 2] << 8) if s[r.off] == 8 else None
    txt = ksize(P) if P and P['kind'] and P['w'] else b'Picture'
    sc.text(COLX + ((367 - SYS.width(txt)) >> 1), sy + 4, txt, SYS)


def view_page(sc, st):
    """the full view: the page's area CHROME, the picture in its middle"""
    t0 = sc.clip
    sc.clip = (PAGE_TOP * 8, (PAGE_BOT + 1) * 8, 640)
    sc.card(0, PAGE_TOP, 78, SHOWN, CHROME)
    sc.clear(0, 78, PAGE_TOP * 8, (PAGE_BOT + 1) * 8)
    vi = st['view'] - 1
    lk = None
    for k, P in FST['pics'].items():
        if P.get('i') == vi:
            lk = k
    P = FST['pics'].get(lk)
    if P and P['st'] == PI_DONE and P['prow']:
        _, _, _, ow, oh, tiles = pic_tiles(lk, True, P['sz'] & 2)
        put_tiles(sc, tiles, (78 - P['tw']) >> 1, PAGE_TOP * 8 + ((SHOWN - P['th']) >> 1) * 8, P['tw'], P['th'])
    sc.clip = t0


def paint_page(sc, s, rows, total, top, visited=(), focus=None):
    """the page area: the sheet, the rows from card row top"""
    sheet(sc)
    t0 = sc.clip
    for i, r in enumerate(rows):
        if r.y + r.h <= top or r.y >= top + SHOWN:
            continue
        sc.clip = (PAGE_TOP * 8, (PAGE_BOT + 1) * 8, CLIPX)
        paint_row(sc, s, rows, i, (PAGE_TOP + r.y - top) * 8, visited, focus)
    sc.clip = t0


# ------------------------------------------------------------------ a whole screen
def parse_dump(d):
    assert d[:4] == b'VWM1'
    i = 4
    cs, full, tl = d[i], d[i + 1], d[i + 2]
    i += 3
    title = d[i:i + tl]
    i += tl
    bl = int.from_bytes(d[i:i + 2], 'little')
    i += 2
    if bl != 0xFFFF:
        i += bl
    n = int.from_bytes(d[i:i + 2], 'little')
    i += 2
    links = []
    for _ in range(n):
        ln = int.from_bytes(d[i + 1:i + 3], 'little')
        links.append(d[i + 3:i + 3 + ln])
        i += 3 + ln
    sl = int.from_bytes(d[i:i + 2], 'little')
    return title, links, d[i + 2:i + 2 + sl]


def read_state(path):
    """the test's state file: key=value lines (bytes; texts in Veranda's set)"""
    st = {'fields': {}, 'bm': [], 'rc': []}
    for line in open(path, 'rb').read().split(b'\n'):
        if b'=' in line:
            k, v = line.split(b'=', 1)
            k = k.decode().strip()
            v = v.rstrip(b'\r')
            if k == 'fld':          # its number, its kind, its state (bit 0 checked, bits 4-7 its value's slot), its value
                p = v.split(b' ', 3)
                st['fields'][int(p[0])] = (int(p[2]), p[3] if len(p) > 3 else b'')
            elif k == 'bm':         # address, name, note, picture, colour (tab apart)
                p = v.split(b'\t')
                st['bm'].append((p[0], p[1], p[2], int(p[3]), int(p[4])))
            elif k == 'rc':         # title, address
                p = v.split(b'\t')
                st['rc'].append((p[0], p[1]))
            elif k == 'pic':        # (V395) link st sz tw th kind w h bytes why rows prow
                p = [int(x) for x in v.split()]
                pics = st.setdefault('pics', {})
                pics[p[0]] = dict(zip(PICKEYS, p[1:]), i=len(pics))
            else:
                st[k] = v
    return st


def lines_text(top, total):
    n = (total + 1) // 2
    a = top // 2 + 1
    b = min(n, (top + SHOWN) // 2)
    return b'Lines %d-%d of %d' % (a, b, n)


def screen(stream, title, state):
    """the screen as the program draws it: stream (the page's model), title,
    state (url, left, right, top, focus, visited, back, fwd, busy, progress)"""
    sc = Screen()
    FST.clear()
    FST.update(widx=wid_index(stream), fields=state.get('fields', {}), ffocus=state.get('ffocus'),
               find=state.get('find'), pics=state.get('pics', {}), top=state.get('top', 0),
               links=state.get('links', []), url=state.get('url', b''), vpic=state.get('vpic', 0))
    title_band(sc, title)
    toolbar(sc, state)
    if state.get('marks'):
        rows, total = [], 0
        marks_page(sc, state)
    else:
        rows, total = layout(stream, state.get('pics'))
        if state.get('view'):
            view_page(sc, state)
        else:
            paint_page(sc, stream, rows, total, state['top'], state['visited'], state['focus'])
        scrollbar(sc, state['top'], total)
    if state.get('panel'):
        panel(sc, state)
    status_bar(sc, state['left'], state['right'], state['progress'])
    return sc, rows, total


# ------------------------------------------------------------------ a failed fetch's panel (V465: apps/web/chrome.c's)
PANEL_LINES = {1: (b'Veranda Web needs the Wi-Fi modem (the card).', b'Check its Wi-Fi (Term: AT+CONFIG), then try again.'),
               2: (b'No such host, the server refused, or no Wi-Fi.',), 3: (b'No answer in 15 seconds.',),
               4: (b'Nothing came for 30 seconds.',), 5: (b"It closed before the page's end.",)}
PANEL_HEADS = {2: b" didn't answer", 3: b" didn't answer", 4: b' stopped sending', 5: b' closed the connection'}
PANEL_BUTTONS = {False: ((b'Try again', 'reload'), (b'Open simplified', 'leaf'), (b'Back', 'back')),
                 True: ((b'Try again', 'reload'), (b'Bookmarks', 'star'), (b'Help', 'page'))}


def panel(sc, st):
    """mock.py's panel and button (the mock-ups web-error and web-offline)
    over the page: cards 18-59 by 14-33 (its shadow 60 and 34, their ink
    cleared first), its head, its lines, three buttons"""
    k = st['panel']
    off = k == 1
    host, tls, port = st['phost'], st['ptls'], st['pport']
    sc.clip = (0, 480, 640)
    sc.card(18, 14, 43, 21, PAPER)
    sc.card(18, 14, 42, 3, RED if off else YELLOW)
    sc.clear(18, 61, 112, 280)
    sc.box(144, 112, 479, 271)
    sc.fill(147, 272, 481, 273)
    sc.fill(480, 115, 481, 273)
    sc.hline(144, 479, 136)
    sc.icon(152, 116, 'wifi' if off else 'screen')
    sc.text(174, 118, b'Not connected' if off else host + PANEL_HEADS[k], UI, True)
    if off:
        sc.text(156, 146, PANEL_LINES[1][0], UI)
        sc.text(156, 162, PANEL_LINES[1][1], UI)
    else:
        sc.text(156, 146, b'The modem could not make the secure connection.' if k == 2 and tls else PANEL_LINES[k][0], UI)
        if k >= 4 and st['ppage']:
            sc.text(156, 162, b'What came is on the page.', UI)
        sc.text(156, 194, b'Address: ' + host + b', port %d' % port + (b', TLS' if tls else b''), UI)
    bx = 20
    for i, (lab, ic) in enumerate(PANEL_BUTTONS[off]):
        bw = (UI.width(lab) + 46) // 8
        sc.card(bx, 30, bw, 3, SELECT if i == 0 else PAPER)
        x0, x1 = bx * 8 + 1, (bx + bw) * 8 - 2
        sc.box(x0, 241, x1, 262)
        sc.hline(x0 + 1, x1, 263)
        sc.vline(x1 + 1, 242, 263)
        sx = (x0 + x1 + 1) // 2 - (UI.width(lab) + 18) // 2
        sc.icon(sx, 245, ic)
        sc.text(sx + 18, 247, lab, UI)
        bx += bw + 1


# ------------------------------------------------------------------ the Bookmarks page (apps/web/marks.c's)
MARKS_HELP = b'Home is FrogFind. Ctrl+D or the star adds the page shown, or takes it away.'


def fit(s, lim, font, bold=False, dots=False):
    s = s[:120]
    if font.width(s, bold) <= lim:
        return s
    if dots:
        lim -= font.width(b'...', bold)
    n = len(s)
    while n and font.width(s[:n], bold) > lim:
        n -= 1
    return s[:n] + (b'...' if dots else b'')


def shown(u, ff):
    """an address as a tile or a recent page shows it (marks.c's shown)"""
    if u.startswith(b'veranda:help'):
        return b'Help: Veranda Web'
    i = u.find(b'://')
    if i < 0:
        return b''
    if u.startswith(ff):
        for k in (b'read?a=', b'news?a='):
            j = u.find(k)
            if j >= 0:
                a = bytearray()
                p = j + 7
                while p < len(u) and u[p:p + 1] != b'&' and len(a) < 60:
                    c = u[p]
                    if c == 0x25 and p + 2 < len(u) + 0 and len(u) > p + 2:
                        c = int(u[p + 1:p + 3], 16)
                        p += 2
                    a.append(c)
                    p += 1
                a = bytes(a)
                q = a.find(b'://')
                if q >= 0:
                    h = bytearray()
                    for c in a[q + 3:]:
                        if c in b'/:?' or len(h) >= 40:
                            break
                        h.append(c)
                    return bytes(h) + b' via FrogFind'
                break
    r = u[i + 3:i + 3 + 60]
    if r.endswith(b'/'):
        r = r[:-1]
    return r


def marks_page(sc, st):
    t0 = sc.clip
    sc.clip = (56, 464, 640)
    sc.card(0, PAGE_TOP, 78, SHOWN, CHROME)
    sc.card(78, PAGE_TOP, 2, SHOWN, PAPER)
    sc.clear(0, 80, 56, 464)
    sc.text(48, (PAGE_TOP + 2) * 8 + 2, b'Bookmarks', UI, True, 2)
    sc.text(48, (PAGE_TOP + 6) * 8 + 2, MARKS_HELP, UI)
    ff = st.get('ffbase', b'')
    bm = st.get('bm', [])
    for i, (url, name, note, ic, col) in enumerate(bm):
        cx = 6 + (i % 3) * 23
        cy = PAGE_TOP + 9 + (i // 3) * 11
        x, y = cx * 8, cy * 8
        sc.card(cx, cy, 21, 9, PAPER)
        sc.card(cx, cy, 21, 3, col)
        sc.box(x, y, x + 167, y + 71)
        sc.hline(x + 2, x + 168, y + 72)
        sc.vline(x + 168, y + 2, y + 72)
        sc.hline(x, x + 167, y + 24)
        sc.icon(x + 6, y + 4, MARKPICS[ic])
        sc.text(x + 28, y + 6, fit(name, 136, UI, True), UI, True)
        sc.text(x + 8, y + 34, fit(shown(url, ff), 152, UI), UI)
        sc.text(x + 8, y + 51, fit(note, 152, SYS), SYS)
    top = PAGE_TOP + 9 + 11 * ((len(bm) + 2) // 3) + 1
    rmax = (PAGE_TOP + SHOWN - top - 1) // 2 if top + 3 <= PAGE_TOP + SHOWN else 0
    rmax = min(rmax, 9)
    if rmax:
        y = top * 8
        sc.text(48, y + 2, b'Recent', UI, True)
        sc.hline(48, 576, y + 15)
        for i, (ttl, url) in enumerate(st.get('rc', [])[:rmax]):
            y = (top + 2 + 2 * i) * 8 + 2
            sc.icon(48, y - 2, 'page')
            x = sc.text(68, y, fit(ttl or b'(no title)', 380, UI, dots=True), UI)
            sc.hline(68, x - 1, y + 11)
            sc.text(x + 10, y + 2, fit(shown(url, ff), 600 - x, SYS), SYS)
    sc.clip = t0


def state_of(st):
    def num(k, d=0):
        return int(st[k]) if k in st and st[k] else d
    return {
        'url': st.get('url', b''),
        'left': st.get('left', b''),
        'right': st.get('right', b''),
        'top': num('top'),
        'focus': num('focus') if st.get('focus') not in (None, b'', b'-') else None,
        'visited': {int(v) for v in st.get('visited', b'').split()},
        'back': num('back'),
        'fwd': num('fwd'),
        'busy': num('busy'),
        'progress': num('progress') if st.get('progress') not in (None, b'', b'-') else None,
        'dark': num('dark'),
        'title': st.get('title', b''),
        'star': num('star'),
        'search': st.get('search', b''),
        'scaret': num('scaret'),
        'ffocus': num('ffocus') if st.get('ffocus') not in (None, b'') else None,
        'fields': st.get('fields', {}),
        'find': tuple(int(v) for v in st['find'].split()) if st.get('find') else None,
        'marks': num('marks'),
        'bm': st.get('bm', []),
        'rc': st.get('rc', []),
        'ffbase': st.get('ffbase', b''),
        'pics': st.get('pics', {}),
        'view': num('view'),
        'canvas': num('canvas'),
        'vpic': num('vpic'),
        'panel': num('panel'),
        'phost': st.get('phost', b''),
        'pport': num('pport'),
        'ptls': num('ptls'),
        'ppage': num('ppage'),
    }


def load_raw(path):
    d = open(path, 'rb').read()
    return d[:38400], d[38400:43200], d[43200:43232]


def canvas_raw(raw):
    """(V473) a snap of the full view in the canvas (tests/web_pics.c's
    "VCV1"): the 1 bpp screen (320 x 240), the picture (320 x 240 bytes), the
    palette (256 entries, 2 bytes each); None for another snap"""
    d = open(raw, 'rb').read()
    if d[:4] != b'VCV1':
        return None
    return d[4:4 + 9600], d[4 + 38 * 256:4 + 38 * 256 + 76800], d[4 + 338 * 256:4 + 338 * 256 + 512]


def check_canvas(raw, st, diff=None):
    """(V473) the canvas: no ink, the picture byte for byte the modem's T8 reply
    (tests/web_vpicmodel.py's view8), palette entries 16 and 21 on its colours"""
    bits, px, pal = canvas_raw(raw)
    vi = st['view'] - 1
    lk = [k for k, P in FST['pics'].items() if P.get('i') == vi][0]
    import web_vpicmodel
    want, ent, h = web_vpicmodel.view8(pic_bytes(lk))
    bad = []
    if any(bits):
        bad.append(('ink', sum(1 for b in bits if b)))
    if px != want:
        bad.append(('canvas', sum(1 for a, b in zip(px, want) if a != b)))
    for e, v in sorted(ent.items()):
        if pal[2 * e:2 * e + 2] != v:
            bad.append(('palette', e, pal[2 * e:2 * e + 2], v))
    return bad, h


def canvas_shot(raw):
    """(V473) the canvas as VERA shows it (no ink: the picture), twice its size"""
    from PIL import Image
    bits, px, pal = canvas_raw(raw)
    rgb = [((pal[2 * i + 1] & 15) * 17, (pal[2 * i] >> 4) * 17, (pal[2 * i] & 15) * 17) for i in range(256)]
    im = Image.new('RGB', (320, 240))
    im.putdata([rgb[b] for b in px])
    return im.resize((640, 480), Image.NEAREST)


def check(raw, dump, statefile, diff=None):
    title, links, stream = parse_dump(open(dump, 'rb').read())
    st = state_of(read_state(statefile))
    st['links'] = links
    if canvas_raw(raw) is not None:     # (V473) the full view in the canvas
        FST.clear()
        FST.update(pics=st.get('pics', {}), links=links, url=st.get('url', b''), vpic=st.get('vpic', 0))
        bad, h = check_canvas(raw, st, diff)
        return bad, 240
    sc, rows, total = screen(stream, st['title'], st)
    bits, cards, pal = load_raw(raw)
    pt = raw_tiles(raw)
    bad = []
    for y in range(16, 480):
        for c in range(80):
            if bits[y * 80 + c] != sc.ink[y * 80 + c]:
                bad.append(('ink', c, y, bits[y * 80 + c], sc.ink[y * 80 + c]))
    for cy in range(2, 60):
        for cx in range(80):
            got = pt.get((cx, cy)) if pt else None
            want = sc.tiles.get((cx, cy))
            if got is not None or want is not None:     # (V395: a picture's card: its pixels)
                if got != want:
                    bad.append(('picture', cx, cy))
            elif cards[cy * 80 + cx] != sc.paper[cy * 80 + cx]:
                bad.append(('paper', cx, cy, cards[cy * 80 + cx], sc.paper[cy * 80 + cx]))
    want = DARK if st['dark'] else LIGHT
    got = [pal[2 * i] | pal[2 * i + 1] << 8 for i in range(16)]
    if got[2:] != want[2:]:
        bad.append(('palette', got, want))
    if bad and diff:
        im = sc.image(st['dark'])
        from PIL import Image
        real = shot(raw)
        out = Image.new('RGB', (1280, 480))
        out.paste(real, (0, 0))
        out.paste(im, (640, 0))
        px = out.load()
        for b in bad:
            if b[0] == 'ink':
                for x in range(8):
                    px[b[1] * 8 + x, b[2]] = (255, 0, 255) if (b[3] ^ b[4]) & (0x80 >> x) else px[b[1] * 8 + x, b[2]]
        out.save(diff)
    return bad, total


def raw_tiles(raw):
    """(V395) a snap's pictures: {(cx, cy): 8 rows of 8 (r, g, b), None the
    paper} for the cards whose map entry is a picture's tile (16 or more),
    from the tile map's entries, the tiles and the palette appended to it
    (tests/web_pics.c's wp_raw); None for a snap without them"""
    d = open(raw, 'rb').read()
    o = 43232
    if len(d) < o + 60 * 256 + 124 * 256 + 512:
        return None
    mp = d[o:o + 60 * 256]
    tl = d[o + 60 * 256:o + 60 * 256 + 124 * 256]
    pa = d[o + 60 * 256 + 124 * 256:]
    pal = [((pa[2 * i + 1] & 15) * 17, (pa[2 * i] >> 4) * 17, (pa[2 * i] & 15) * 17) for i in range(256)]
    out = {}
    for cy in range(60):
        for cx in range(80):
            lo, hi = mp[cy * 256 + 2 * cx], mp[cy * 256 + 2 * cx + 1]
            t = lo | (hi & 3) << 8
            if t < 16 or hi & 0x0C:
                continue
            rw = hi >> 4
            rows = []
            for y in range(8):
                r = []
                for x in range(8):
                    b = tl[t * 32 + y * 4 + (x >> 1)]
                    c = b >> 4 if not x & 1 else b & 15
                    r.append(pal[rw * 16 + c] if c else None)
                rows.append(r)
            out[(cx, cy)] = rows
    return out


def shot(raw):
    from PIL import Image
    if canvas_raw(raw) is not None:
        return canvas_shot(raw)
    bits, cards, pal = load_raw(raw)
    pt = raw_tiles(raw) or {}
    rgb = []
    for i in range(16):
        gb, r = pal[2 * i], pal[2 * i + 1]
        rgb.append(((r & 15) * 17, (gb >> 4) * 17, (gb & 15) * 17))
    im = Image.new('RGB', (640, 480))
    px = im.load()
    for y in range(480):
        for x in range(640):
            t = pt.get((x >> 3, y >> 3))
            if t is not None:
                c = t[y & 7][x & 7]
                px[x, y] = c if c is not None else rgb[0]
                continue
            ink = bits[y * 80 + (x >> 3)] & (0x80 >> (x & 7))
            px[x, y] = rgb[1] if ink else rgb[cards[(y >> 3) * 80 + (x >> 3)] & 15]
    return im


def side(mock, raw, out):
    from PIL import Image, ImageDraw
    a = Image.open(mock).convert('RGB')
    b = shot(raw)
    im = Image.new('RGB', (1296, 500), (255, 255, 255))
    im.paste(a, (0, 20))
    im.paste(b, (656, 20))
    d = ImageDraw.Draw(im)
    d.text((4, 4), 'the approved mock-up (veranda-dist/web-design/png)', fill=(0, 0, 0))
    d.text((660, 4), 'Veranda Web (gate web\'s screen)', fill=(0, 0, 0))
    im.save(out)


if __name__ == '__main__':
    a = sys.argv[1:]
    if a and a[0] == 'render':
        title, links, stream = parse_dump(open(a[1], 'rb').read())
        st = state_of(read_state(a[2]))
        sc, _, _ = screen(stream, st['title'], st)
        sc.image(st['dark']).save(a[3])
    elif a and a[0] == 'check':
        bad, total = check(a[1], a[2], a[3], a[4] if len(a) > 4 else None)
        print('%d differences' % len(bad))
        for b in bad[:20]:
            print(b)
        sys.exit(1 if bad else 0)
    elif a and a[0] == 'side':
        side(a[1], a[2], a[3])
    else:
        sys.exit(__doc__)
