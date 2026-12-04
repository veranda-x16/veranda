#!/usr/bin/env python3
"""gate pdf (DECISIONS V556, V588): Veranda PDF's text and screens checked on
a PC.

usage: check_pdf.py <folder> <rom.bin> <pdfhost> <png folder>
           PDFOUT.TXT (tests/pdf_play.c's main session: every page of
           each file PDFTEST.LST names, in Veranda's set) against
           pdfhost's text of the same file (the same parser compiled on
           the PC, apps/pdf/host.c): equal page by page; the files that
           must be refused are (REFUSED, the box's reason in the console);
           each first page's screen (Sn.RAW) and the moves' and finds'
           (NAV*.RAW, FIND*.RAW) against this file's own drawing of the
           page's text (disp.c's wrap and draw_line: 78 cells of the
           ROM's font, ISO-8859-16's upper half, a match reversed) and
           the status bar's "Page n of m"; a PNG of each
       check_pdf.py doc <folder> <rom.bin> <pdfhost> <name>
           DOC.RAW (Veranda PDF started by the shell with <name>) is the
           first page of <name>

MIT licence (see LICENSE)."""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import vdisk  # noqa: E402
sys.path.insert(0, HERE)
import uitext  # noqa: E402

AREAY, ROWS, TCOLS = 32, 54, 78
STATY0, STATY1, STATX, STATB, STATW = 465, 480, 6, 474, 627
SNAP = 38400 + 4800 + 4
MAXL = 4000
# the files the main session must refuse, and why (ui.c's refuse: DE_*, R_NOTEXT)
REFUSE = {'encrypted.pdf': 2, 'notpdf.pdf': 1, 'scanned.pdf': 11, 'aes256.pdf': 6}


def fail(m):
    print('check_pdf: ' + m)
    sys.exit(1)


def rom_font(rom):
    """disp.c's font_load8: the ROM's ISO set (glyph 0 an inverted @), the
    upper half from ISO-8859-16's (found by its A ogonek)"""
    d = open(rom, 'rb').read()[6 * 16384:7 * 16384]
    sig0 = bytes([0xC3, 0x99, 0x91, 0x91, 0x91, 0x9F, 0xC1, 0xFF])
    siga = bytes([0x18, 0x3C, 0x24, 0x66, 0x7E, 0x66, 0x66, 0x00])
    sigl = bytes([0x18, 0x3C, 0x24, 0x66, 0x7E, 0x66, 0x0C, 0x06])
    f = None
    for a in range(0, 16384, 2048):
        if d[a:a + 8] == sig0 and d[a + 0x41 * 8:a + 0x42 * 8] == siga:
            f = bytearray(d[a:a + 2048])
            break
    if f is None:
        f = bytearray(d[0x800:0x1000])
    for a in range(8, 16384, 8):
        if d[a:a + 8] == sigl:
            f[0xA0 * 8:0x100 * 8] = d[a - 8:a - 8 + 96 * 8]
            break
    return bytes(f)


def host_pages(pdfhost, path):
    """pdfhost's text: a list of pages (the set's bytes), or an error number"""
    out = subprocess.run([pdfhost, path], capture_output=True, check=True).stdout.decode('utf-8')
    m = re.match(r'ERROR (\d+)', out)
    if m:
        return int(m.group(1))
    parts = re.split(r'=== page \d+ of \d+\n', out)
    return [p.encode('iso8859_16') for p in parts[1:]]


def x16_files(path):
    """PDFOUT.TXT: name -> a list of pages or 'REFUSED'"""
    d = open(path, 'rb').read()
    files = {}
    for chunk in d.split(b'##### ')[1:]:
        name, _, body = chunk.partition(b'\n')
        name = name.decode()
        if body.startswith(b'REFUSED\n'):
            files[name] = 'REFUSED'
            continue
        files[name] = re.split(rb'=== page \d+ of \d+\n', body)[1:]
    return files


def wrap(t):
    """disp.c's wrap: each line's start"""
    ls = []
    n = len(t)
    if not n:
        return ls, n
    ls.append(0)
    s = brk = i = col = 0
    while i < n and len(ls) < MAXL:
        c = t[i]
        if c == 10:
            i += 1
            s = i
            col = brk = 0
            if s < n:
                ls.append(s)
            continue
        if col + 1 > TCOLS:
            if c == 32:
                i += 1
                s = i
            elif brk > s:
                s = brk
            else:
                s = i
            col = i - s
            if s < n:
                ls.append(s)
            brk = 0
            continue
        col += 1
        i += 1
        if c == 32:
            brk = i
    return ls, n


class Screen:
    def __init__(self, font):
        self.font = font
        self.bits = [[0] * 640 for _ in range(480)]

    def cells(self, s, x, y, rev=0):
        for i, c in enumerate(s):
            for r in range(8):
                b = self.font[c * 8 + r] ^ (0xFF if rev else 0)
                for k in range(8):
                    self.bits[y + r][(x + i) * 8 + k] = b >> (7 - k) & 1

    def page(self, t, top, mat=None, mlen=0, pics=False):
        ls, n = wrap(t)
        ls.append(n)
        nl = len(ls) - 1
        for r in range(ROWS):
            k = top + r
            row = []
            h0 = h1 = None
            if k < nl:
                s, e = ls[k], ls[k + 1]
                e = min(e, s + TCOLS + 1)
                while s < e and len(row) < TCOLS:
                    c = t[s]
                    if c == 10:
                        break
                    if mlen and mat <= s < mat + mlen:
                        if h0 is None:
                            h0 = len(row)
                        h1 = len(row) + 1
                    if c == 9:          # (V593: the contents' page number at the right)
                        row += [32] * max(0, TCOLS + 2 - (e - s) - len(row))
                        s += 1
                        continue
                    row.append(32 if c < 32 else c)
                    s += 1
            elif not nl and r == 1:
                row = list((b'  [This page has only pictures.]' if pics else b'  [This page has no text.]'))
            row += [32] * (TCOLS - len(row))
            self.cells(row, 0, AREAY + 8 * r)
            if h0 is not None:
                self.cells(row[h0:h1], h0, AREAY + 8 * r, 1)
        return nl

    def status(self, s):
        uitext.put(self.bits, uitext.fit(s[:63], STATW), STATX, STATB)

    def compare(self, snap, what):
        for y in list(range(AREAY, AREAY + 8 * ROWS)) + list(range(STATY0, STATY1)):
            x1 = 640 if y >= STATY0 else TCOLS * 8
            if snap[y][:x1] != self.bits[y][:x1]:
                x = next(i for i in range(x1) if snap[y][i] != self.bits[y][i])
                fail('%s: the pixel at %d,%d is %d, want %d' % (what, x, y, snap[y][x], self.bits[y][x]))


def load_snap(path):
    d = open(path, 'rb').read()
    if len(d) != SNAP:
        fail('%s: %d bytes, not %d' % (path, len(d), SNAP))
    return [[d[y * 80 + x // 8] >> (7 - x % 8) & 1 for x in range(640)] for y in range(480)]


def png(bits, path):
    vdisk.write_png(path, [[(0, 0, 0) if b else (255, 255, 255) for b in row] for row in bits])


def check_screen(font, folder, raw, pages, k, top, what, pngdir, mat=None, mlen=0, status=None):
    sc = Screen(font)
    sc.page(pages[k], top, mat, mlen, pics=b'[picture]' in pages[k])
    if status is not False:
        sc.status(status or 'Page %d of %d' % (k + 1, len(pages)))
    snap = load_snap(os.path.join(folder, raw))
    if pngdir:
        png(snap, os.path.join(pngdir, raw.replace('.RAW', '.png').lower()))
    if status is False:                 # (a status in the set's letters: the UI font has none, V141)
        for y in range(STATY0, STATY1):
            sc.bits[y] = snap[y]
    sc.compare(snap, what)


def main():
    if sys.argv[1] == 'doc':
        folder, rom, pdfhost, name = sys.argv[2:6]
        pages = host_pages(pdfhost, os.path.join(folder, name))
        check_screen(rom_font(rom), folder, 'DOC.RAW', pages, 0, 0, 'DOC.RAW (%s)' % name, None)
        print('check_pdf: the shell\'s document %s: its first page shown' % name)
        return
    folder, rom, pdfhost, pngdir = sys.argv[1:5]
    os.makedirs(pngdir, exist_ok=True)
    font = rom_font(rom)
    console = open(os.path.join(folder, 'console.txt'), 'rb').read().decode('latin-1').replace('\r', '')
    names = [n for n in open(os.path.join(folder, 'PDFTEST.LST')).read().split('\n') if n]
    got = x16_files(os.path.join(folder, 'PDFOUT.TXT'))
    refused = [int(x) for x in re.findall(r'PDF REFUSED (\d+)', console)]
    want_refused = [REFUSE[n] for n in names if n in REFUSE]
    if refused[:len(want_refused)] != want_refused:
        fail('the refusals were %s, want %s' % (refused, want_refused))
    texts = {}
    npages = 0
    for i, n in enumerate(names):
        if n not in got:
            fail('%s: not in PDFOUT.TXT' % n)
        hp = host_pages(pdfhost, os.path.join(folder, n))
        if n in REFUSE:
            if got[n] != 'REFUSED':
                fail('%s: opened, want it refused' % n)
            continue
        if got[n] == 'REFUSED' or isinstance(hp, int):
            fail('%s: refused (pdfhost: %s)' % (n, hp if isinstance(hp, int) else 'opened'))
        if len(got[n]) != len(hp):
            fail('%s: %d pages, pdfhost %d' % (n, len(got[n]), len(hp)))
        for k, (a, b) in enumerate(zip(got[n], hp)):
            if a != b:
                j = next((x for x in range(min(len(a), len(b))) if a[x] != b[x]), min(len(a), len(b)))
                fail('%s page %d: the X16\'s text differs at byte %d: %r, pdfhost %r'
                     % (n, k + 1, j, a[max(0, j - 30):j + 30], b[max(0, j - 30):j + 30]))
        texts[n] = hp
        npages += len(hp)
        check_screen(font, folder, 'S%d.RAW' % (i + 1), hp, 0, 0, '%s page 1' % n, pngdir)
    print('check_pdf: %d files, %d pages: the X16\'s text equals pdfhost\'s, page by page; %d refused '
          '(reasons %s); each first page\'s screen as drawn here' % (len(texts), npages, len(want_refused),
                                                                    want_refused))
    # the moves in write-letter.pdf: page 2, a line down, two screens down
    # (each screen's page and line as the console says; that they follow
    # from the moves: each a page or a line on from the one before)
    wl = texts['write-letter.pdf']
    at = [(int(a) - 1, int(b)) for a, b in re.findall(r'PDF AT PAGE (\d+) LINE (\d+)', console)]
    if len(at) != 3 or at[0] != (1, 0) or at[1] not in ((1, 1), (2, 0)) or at[2] <= at[1]:
        fail('the moves went to %s' % at)
    for (p, top), raw, what in zip(at, ('NAV1.RAW', 'NAV2.RAW', 'NAV3.RAW'),
                                   ('page 2', 'a line down', 'two screens down')):
        check_screen(font, folder, raw, wl, p, top, '%s (page %d line %d)' % (what, p + 1, top), pngdir)
    p, top = at[2]
    # Find: kraków in polish.pdf (case, Polish letters), "chapter 3" in book.pdf, then again
    pl = texts['polish.pdf'][0]
    at = pl.lower().find('kraków'.encode('iso8859_16'))
    check_screen(font, folder, 'FIND1.RAW', texts['polish.pdf'], 0, 0, 'find kraków', pngdir, at, 6, False)
    found = [int(x) for x in re.findall(r'PDF FOUND ON PAGE (\d+)', console)]
    if found != [3, 30]:
        fail('Find "chapter 3" found it on pages %s, want 3, then 30 (Chapter 30)' % found)
    bk = texts['book.pdf'][29]
    at = bk.lower().find(b'chapter 3')
    check_screen(font, folder, 'FIND2.RAW', texts['book.pdf'], 29, 0, 'find again', pngdir, at, 9,
                 '"chapter 3" on page 30')
    print('check_pdf: write-letter.pdf page 2, a line down, two screens down (page %d line %d); Find "kraków" '
          'reversed in polish.pdf; Find "chapter 3" on page 3, Find again on page 30: each screen as drawn here'
          % (p + 1, top))
    # (V596) the contents: their lines and pages as pdfhost's; outline.pdf's
    # screen (the item of page 1 chosen); Down, Down, Return; the page last read
    for f, name in (('TOC1.TXT', 'outline.pdf'), ('TOC2.TXT', 'rc4x.pdf'), ('TOC3.TXT', 'plain.pdf')):
        a = open(os.path.join(folder, f), 'rb').read()
        b = subprocess.run([pdfhost, '-T', os.path.join(folder, name)], capture_output=True, check=True).stdout
        if a != b:
            fail('%s (the contents of %s): %r, pdfhost %r' % (f, name, a[:200], b[:200]))
    toc = open(os.path.join(folder, 'TOC1.TXT'), 'rb').read()
    lines, pgs = toc[:toc.rindex(b'PAGES')], [int(x) for x in toc.split(b'PAGES')[-1].split()]
    sel = max(i for i, x in enumerate(pgs) if 0 < x <= 1)
    ls = [0]
    for i, c in enumerate(lines):
        if c == 10:
            ls.append(i + 1)
    check_screen(font, folder, 'TOC1.RAW', [lines], 0, 0, 'the contents of outline.pdf', pngdir, ls[sel],
                 ls[sel + 1] - ls[sel] - 1, 'Contents: Return goes to the page, Esc goes back.')
    went = re.findall(r'PDF TOC WENT TO PAGE (\d+)', console)
    if went != [str(pgs[sel + 2])]:
        fail('Down, Down and Return in the contents went to page %s, want %d' % (went, pgs[sel + 2]))
    toc_n = [int(x) for x in re.findall(r'PDF TOC (\d+)', console)]
    if toc_n != [len(pgs), len(open(os.path.join(folder, 'TOC2.TXT'), 'rb').read().split(b'PAGES')[-1].split()), 0]:
        fail('the contents had %s items' % toc_n)
    reopened = re.findall(r'PDF REOPENED AT PAGE (\d+)', console)
    if reopened != ['7', '1']:
        fail('book.pdf opened again at pages %s, want 7 (where it was left), then 1' % reopened)
    print('check_pdf: the contents of outline.pdf (%d items), rc4x.pdf (encrypted, named destinations) and '
          'plain.pdf (none) as pdfhost\'s, the screen as drawn here, Return on an item goes to its page; '
          'book.pdf opened again at page 7, where it was left' % len(pgs))


if __name__ == '__main__':
    main()
