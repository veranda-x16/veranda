#!/usr/bin/env python3
"""gate boxes (DECISIONS V240): a dialog box at the default position fits
its texts. The cases, the test program's tables, a model of the kernel's
layout (kernel/c/dlgfit.s) and the check of a screen against it.

usage: boxes.py cases                       the case names
       boxes.py inc <case> <out.inc> [--old] the case's table for tests/boxes.s (--old:
                                            without DB_WIDTH)
       boxes.py check <case> <dump.bin> <out.png> [--old]
                                            the screen against the model (--old:
                                            the kernel before V240; only drawn,
                                            and the words it cut listed)

The model is also tools/check_boxes.py's: layout(texts) gives the box,
each text's lines and the icons' places, measured with the kernel's UI
font (build/kgen/uifont.bin, from tools/mkfont.py --ui).

The check: no ink outside the box and its shadow (the test clears the
screen first); the box's frame where the model puts it; inside the box,
outside the icons and the text field, the ink exactly the model's texts
drawn with the font's glyphs (every word of each text, where the model
wraps it: a word missing, cut or moved shows); the model's lines logged.
"""
import os
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
FONT = os.path.join(ROOT, 'build', 'kgen', 'uifont.bin')

DEF_DB_POS, DB_WIDTH = 0x80, 0x40
OK, CANCEL, YES, NO = 1, 2, 3, 4
DBTXTSTR, DBVARSTR, DBGETSTRING = 11, 12, 13
BOLDON, PLAINTEXT = 24, 27
SET_BOLD, SET_ITALIC, SET_OUTLINE = 0x40, 0x10, 0x08
DEFW, DEFH, MAXW, MAXH = 192, 96, 560, 240


class Font:
    def __init__(self, path=FONT):
        d = open(path, 'rb').read()
        self.base, self.setw, self.h = d[0], d[1] | d[2] << 8, d[3]
        io, bo = d[4] | d[5] << 8, d[6] | d[7] << 8
        self.idx = [d[io + 2 * i] | d[io + 2 * i + 1] << 8 for i in range(97)]
        self.bm = d[bo:]

    def gcw(self, c):
        """GetCharWidth: codes 0; $80-$FF the UI font's '?' (V141: no high glyphs)"""
        if c < 32:
            return 0
        if c >= 128:
            c = ord('?')
        return self.idx[c - 31] - self.idx[c - 32]

    def glyph(self, c):
        """the glyph's rows of pixels (lists of 0/1)"""
        if c >= 128:
            c = ord('?')
        a, b = self.idx[c - 32], self.idx[c - 31]
        return [[1 if self.bm[r * self.setw + x // 8] & (0x80 >> (x % 8)) else 0 for x in range(a, b)]
                for r in range(self.h)]


def width(f, c, mode):
    w = f.gcw(c)
    if mode & SET_BOLD:
        w += 1
    if mode & SET_OUTLINE:
        w += 2
    return w


def style(c, mode):
    """(mode, bad)"""
    if c == BOLDON:
        return mode | SET_BOLD, False
    if c == 25:
        return mode | SET_ITALIC, False
    if c == 26:
        return mode | SET_OUTLINE, False
    if c == PLAINTEXT:
        return 0, False
    if c in (14, 15, 18, 19):
        return mode, False
    return mode, True


def scan(f, s, sp, avail, mode, cw=False):
    """dlgfit.s's Scan -> (eol, eolW, kind, mode, bad)"""
    q, sw, lsp, bad = sp, 0, None, False
    while True:
        c = s[q] if q < len(s) else 0
        if c == 0:
            return q, sw, 0, mode, bad
        if c == 13:
            return q, sw, 1, mode, bad
        if c < 32:
            mode, b = style(c, mode)
            bad |= b
            q += 1
            continue
        if c == 32 and not cw:
            lsp = (q, sw, mode)
        t = sw + width(f, c, mode)
        if avail >= t:
            sw = t
            q += 1
            continue
        if lsp:
            return lsp[0], lsp[1], 2, lsp[2], bad
        if sw == 0:
            sw = t
            q += 1
        return q, sw, 2, mode, bad


def nxt(s, eol, kind):
    if kind == 1:
        return eol + 1
    while eol < len(s) and s[eol] == 32:
        eol += 1
    return eol


def lay(f, s, avail):
    """dlgfit.s's Lay -> (lines, widest, bad)"""
    sp, mode, n, lw, bad = 0, 0, 0, 0, False
    while n < 255:
        n += 1
        eol, w, kind, mode, b = scan(f, s, sp, avail, mode)
        bad |= b
        lw = max(lw, w)
        if kind == 0:
            break
        sp = nxt(s, eol, kind)
    return n, lw, bad


def r16(v):
    return (v + 15) & ~15


class Box:
    pass


def layout(f, texts, icons=(), wcards=None, sw=640, sh=480):
    """texts: (x, y, bytes) in table order; icons: (card x, y); wcards:
    DB_WIDTH's byte (None: no DB_WIDTH). The kernel's box (kernel/c/dlgfit.s)."""
    B = Box()
    if sw == 320:
        dleft, dtop = 64, 32
    else:
        dleft, dtop = (sw - DEFW) // 2, (sh - DEFH) // 2
    bw, grow, on = DEFW, 0, False
    lh = f.h + 1
    tn, tp = [1] * len(texts), [0] * len(texts)
    if len(texts) <= 8:
        mw = min(MAXW, (sw - 16) & ~15)
        need, bad = 0, False
        for x, y, s in texts:
            n, lw, b = lay(f, s, 0x7FFF)
            bad |= b
            need = max(need, x + 16 + lw)
        if not bad:
            t = wcards * 8 if wcards else need
            t = min(max(r16(t), DEFW), mw)
            bw = t
            rows = (min(MAXH, sh - 16) - DEFH) // lh
            tot = 0
            for i, (x, y, s) in enumerate(texts):
                avail = bw - 16 - x
                if avail < 0:
                    avail = 8
                n = lay(f, s, avail)[0]
                ext = min(n - 1, rows)
                rows -= ext
                tn[i], tp[i] = ext + 1, ext * lh
                tot += tp[i]
            grow = r16(tot)
            on = True
    B.on, B.w, B.grow, B.lh = on, bw, grow, lh
    B.left = dleft - (bw - DEFW) // 2
    B.top = max(8, dtop - grow // 2)
    B.right, B.bot = B.left + bw - 1, B.top + DEFH - 1 + grow
    B.lim = B.left + bw - 16
    dx = (bw - DEFW) // 8

    def dy(a):
        if not on:
            return a
        below = all(ty < a for _, ty, _ in texts)
        return a + (grow if below else sum(p for (_, ty, _), p in zip(texts, tp) if ty < a))

    def dxf(a):
        if not on or a < 6:
            return a
        return a + (dx if a >= 12 else dx // 2)
    B.dy = dy
    B.icons = [((B.left >> 3) + dxf(x), B.top + dy(y)) for x, y in icons]
    # each text's lines: (x, baseline, bytes drawn, mode at its start)
    B.lines = []
    B.cut = False                       # (the last line ended with "...")
    cur = 0
    for i, (x, y, s) in enumerate(texts):
        X, Y = B.left + x, B.top + dy(y)
        if not on:
            B.lines.append((X, Y, s, cur))
            for c in s:
                if c < 32:
                    cur = style(c, cur)[0]
            continue
        sp, n = 0, 1
        while True:
            avail = B.lim - X
            eol, w, kind, m, _ = scan(f, s, sp, avail, cur)
            if kind and n >= tn[i]:
                d = 3 * width(f, ord('.'), cur)
                eol, w, kind, m, _ = scan(f, s, sp, avail - d, cur, True)
                seg = s[sp:eol] + b'...'
                B.cut = True
                B.lines.append((X, Y, seg, cur))
                for c in s[sp:eol]:
                    if c < 32:
                        cur = style(c, cur)[0]
                break
            B.lines.append((X, Y, s[sp:eol], cur))
            for c in s[sp:eol]:
                if c < 32:
                    cur = style(c, cur)[0]
            if kind == 0:
                break
            sp = nxt(s, eol, kind)
            Y += lh
            n += 1
    return B


def render(f, lines, w=640, h=480, clip=None):
    """the lines' ink: a set of (x, y); clip: (left, right) margins"""
    ink = set()
    for x, y, s, mode in lines:
        top = y - f.base
        for c in s:
            if c < 32:
                mode = style(c, mode)[0]
                continue
            g = f.glyph(c)
            gw = f.gcw(c)
            cw = width(f, c, mode)
            if clip and (x + cw - 1 > clip[1]):
                x += cw             # (past rightMargin: not drawn)
                continue
            for r, row in enumerate(g):
                for i, v in enumerate(row[:gw]):
                    if v:
                        ink.add((x + i, top + r))
                        if mode & SET_BOLD:
                            ink.add((x + i + 1, top + r))
            x += cw
    return ink


# ---------------------------------------------------------------- the cases
L10 = 'iso8859_16'


def t(s):
    return s.encode(L10)


LONG = ('The file could not be saved because the SD card is full or write protected. '
        'Free some room on the card, or save the document to another folder, and try again.')
VLONG = ' '.join(['Veranda keeps every program that is put aside in its RAM banks, and with Roomy mode on the '
                  'SD card, so the switcher can bring it back exactly as it was.'] * 8)
POLA = 'Czy na pewno usunąć plik „Zażółć gęślą jaźń.txt”?'
POLB = ('Plik zostanie przeniesiony do kosza; możesz go potem przywrócić z kosza na pulpicie, '
        'dopóki kosz nie zostanie opróżniony.')
CASES = {
    # name: (kind, a, b, DB_WIDTH's byte or None)
    'short': ('okc', 'Quit Veranda Write?', 'Your changes are saved.', None),
    'update1': ('okc', 'Update from GitHub releases?', 'OK: GitHub. Cancel: from a PC on my network.', 0),
    'update2': ('okc', 'Stable releases?', 'OK: Stable (the latest release). Cancel: Test builds.', 0),
    'long': ('msg', 'The document was not saved.', LONG, 0),
    'vlong': ('msg', 'About the switcher', VLONG, 0),
    'polish': ('okc', POLA, POLB, 0),
    'width30': ('msg', 'A box 30 cards wide', LONG, 30),
    'ask': ('ask', '', 'Name of the new folder (letters, digits and spaces, up to 16 characters):', 0),
    'url': ('msg', 'Could not open the page',
            'gemini://gemini.circumlunar.space/docs/specification-of-the-protocol-and-its-very-long-path.gmi', 0),
    'bold': ('txt', '\x18Replace the file "Annual report 2026 (final, corrected).cvt"?\x1b',
             'A file of that name is in this folder already.', None),
    'nowidth': ('okc', 'Update from GitHub releases?', 'OK: GitHub. Cancel: from a PC on my network.', None),
}


def table(name):
    """(texts, icons, wcards, kind, a, b) as the test's table has them"""
    kind, a, b, wc = CASES[name]
    a, b = t(a), t(b)
    if kind == 'ask':
        texts = [(16, 32, b)]
        icons = [(1, 72), (17, 72)]
    elif kind == 'txt':
        texts = [(16, 16, a), (16, 32, b)]
        icons = [(1, 72), (17, 72)]
    else:
        texts = [(16, 32, a), (16, 48, b)]
        icons = [(1, 72)] + ([(17, 72)] if kind == 'okc' else [])
    return texts, icons, wc, kind, a, b


def inc(name, out, old=False):
    texts, icons, wc, kind, a, b = table(name)
    if old:
        wc = None               # (a kernel before V240: no DB_WIDTH)

    def by(label, s):
        s = list(s) + [0]
        return [label + ':'] + ['\t.byte ' + ', '.join(str(c) for c in s[i:i + 32]) for i in range(0, len(s), 32)]
    L = ['; generated by tests/boxes.py inc %s' % name, '.segment "RODATA"', 'CaseName: .byte "%s", 0' % name]
    L += by('StrA', a) + by('StrB', b)
    pos = DEF_DB_POS | 1 | (DB_WIDTH if wc is not None else 0)
    L += ['.segment "DATA"', 'CaseTab: .byte %d' % pos]
    if wc is not None:
        L += ['\t.byte %d' % wc]
    if kind == 'ask':
        L += ['\t.byte DBVARSTR, 16, 32, r6', '\t.byte DBGETSTRING, 16, 48, r5, 16']
    elif kind == 'txt':
        L += ['\t.byte DBTXTSTR, 16, 16', '\t.word StrA', '\t.byte DBTXTSTR, 16, 32', '\t.word StrB']
    else:
        L += ['\t.byte DBVARSTR, 16, 32, r5', '\t.byte DBVARSTR, 16, 48, r6']
    L += ['\t.byte OK, 1, 72']
    if kind in ('okc', 'ask', 'txt'):
        L += ['\t.byte CANCEL, 17, 72']
    L += ['\t.byte 0', 'Buf: .res 20']
    L += ['.segment "CODE"', 'CaseRegs:',
          '\tLoadW r5, %s' % ('Buf' if kind == 'ask' else 'StrA'), '\tLoadW r6, StrB', '\tLoadW r0, CaseTab', '\trts']
    open(out, 'w').write('\n'.join(L) + '\n')


def bits(path):
    d = open(path, 'rb').read()
    VDUMP, VRAM, COMPOSER, PALETTE = 132878, 131072, 256, 512
    v = d[len(d) - VDUMP:]
    layers = [v[VRAM + COMPOSER + PALETTE + 7 * i:][:7] for i in range(2)]
    video = v[VRAM]
    on = [bool(video & 0x10), bool(video & 0x20)]
    bm = [i for i in range(2) if on[i] and layers[i][0] & 0x04]
    base = (layers[bm[-1]][2] >> 2) << 11
    return set((x, y) for y in range(480) for x in range(640) if v[base + y * 80 + x // 8] & (0x80 >> (x % 8)))


def png(ink, out, box=None):
    from PIL import Image
    img = Image.new('L', (640, 480), 255)
    px = img.load()
    for x, y in ink:
        px[x, y] = 0
    if box:
        img = img.crop((max(0, box[0] - 16), max(0, box[1] - 16), min(640, box[2] + 24), min(480, box[3] + 24)))
    img.save(out)


def check(name, dump, out, old=False):
    f = Font()
    texts, icons, wc, kind, a, b = table(name)
    ink = bits(dump)
    errs = []
    if old:
        xs = [x for x, y in ink]
        ys = [y for x, y in ink]
        png(ink, out, (min(xs), min(ys), max(xs), max(ys)))
        print('ok    %s (before V240): drawn, %d ink pixels' % (name, len(ink)))
        return 0
    B = layout(f, texts, icons, wc)
    for x, y, s, m in B.lines:
        print('LINE  %s %d,%d %r' % (name, x, y, s.decode(L10)))
    print('BOX   %s %d,%d-%d,%d (%d x %d cards) grow %d' % (name, B.left, B.top, B.right, B.bot, B.w // 8,
                                                         (B.bot - B.top + 1) // 8, B.grow))
    inbox = lambda x, y: B.left <= x <= B.right and B.top <= y <= B.bot      # noqa: E731
    inshadow = lambda x, y: B.left + 8 <= x <= B.right + 8 and B.top + 8 <= y <= B.bot + 8  # noqa: E731
    out_ = [p for p in ink if not inbox(*p) and not inshadow(*p)]
    if out_:
        errs.append('%d ink pixels outside the box and its shadow, e.g. %s' % (len(out_), sorted(out_)[:3]))
    frame = [(x, y) for x in range(B.left, B.right + 1) for y in (B.top, B.bot)]
    frame += [(x, y) for y in range(B.top, B.bot + 1) for x in (B.left, B.right)]
    gone = [p for p in frame if p not in ink]
    if gone:
        errs.append('the frame: %d pixels missing, e.g. %s' % (len(gone), gone[:3]))
    # inside: the texts exactly, but the icons' and the field's places
    masks = [((cx << 3) - 3, iy - 3, (cx << 3) + 48 + 2, iy + 16 + 2) for cx, iy in B.icons]
    if kind == 'ask':
        fy = B.top + B.dy(48)
        masks.append((B.left + 1, fy - 12, B.right - 1, fy + 6))
    want = render(f, B.lines)

    def masked(x, y):
        return any(l <= x <= r and tp <= y <= bt for l, tp, r, bt in masks)
    got = set(p for p in ink if B.left < p[0] < B.right and B.top < p[1] < B.bot and not masked(*p))
    want = set(p for p in want if not masked(*p))
    miss, extra = want - got, got - want
    if miss or extra:
        errs.append('the texts: %d pixels missing, %d extra (e.g. %s %s)'
                    % (len(miss), len(extra), sorted(miss)[:3], sorted(extra)[:3]))
    tx = [p for p in want if not (B.left < p[0] < B.lim and B.top < p[1] < B.bot)]
    if tx:
        errs.append('the model puts text outside the box\'s text area: %s' % sorted(tx)[:3])
    png(ink, out, (B.left, B.top, B.right, B.bot))
    if errs:
        for e in errs:
            print('FAIL  %s: %s' % (name, e))
        return 1
    print('ok    %s: the box %d x %d cards, %d lines, every word where the model puts it, no ink outside'
          % (name, B.w // 8, (B.bot - B.top + 1) // 8, len(B.lines)))
    return 0


def main():
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__)
    if a[0] == 'cases':
        print(' '.join(CASES))
    elif a[0] == 'inc':
        inc(a[1], a[2], '--old' in a)
    elif a[0] == 'check':
        sys.exit(check(a[1], a[2], a[3], '--old' in a))
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
