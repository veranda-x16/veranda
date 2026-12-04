#!/usr/bin/env python3
"""Veranda PDF's test files (DECISIONS V556, V588), written here byte by byte
(no PDF library): each covers a part of the reader. Their text is this
file's own (no one else's work).

  mkpdfs.py <folder>

  plain.pdf      uncompressed, one page, Helvetica (WinAnsi): lines that
                 make a paragraph, a heading, a list, Td and T*
  flate.pdf      FlateDecode, three pages: TJ with kerning (word gaps as
                 numbers), Tm, TD, ' and ", a picture (an image XObject),
                 two content streams on page 2, inherited resources
  polish.pdf     Polish: a font with /Differences (Aogonek ... zdotaccent at
                 codes 128-145) and WinAnsi's Latin-1 letters; hex strings
  book.pdf       FlateDecode, 40 pages of generated text (the speed), a
                 page tree of two levels
  repair.pdf     its startxref points nowhere: the reader finds the
                 objects by a scan
  scanned.pdf    three pages of pictures only: "no text" (refused)
  encrypted.pdf  a trailer with /Encrypt (refused); qpdf's when it is there
  objstm.pdf     flate.pdf with its objects in object streams and a
                 cross-reference stream (PDF 1.5); qpdf's when it is there
  notpdf.pdf     not a PDF (refused)
 stage 2:
  xrefstm.pdf    an object stream, a cross-reference stream with PNG Up
                 rows, an incremental update (/Prev, /Index)
  hybrid.pdf     a classic table whose trailer's /XRefStm lists the
                 objects in an object stream
  type0.pdf      a Type0 font (Identity-H) through its ToUnicode CMap
                 (bfchar, bfrange, an array: ligatures), /W and /DW;
                 Polish, quotes, dashes, an ellipsis, a bullet, a letter
                 the set lacks; a subset TrueType font of its own codes
  filters.pdf    ASCII85 and Flate, LZW (EarlyChange 1 and 0),
                 RunLength, ASCIIHex, ASCII85 alone (z), Flate with PNG
                 predictors
  toc.pdf        a table of contents (dot leaders), a table, a list with
                 bullets apart from their text, numbered headings
  office.pdf     LibreOffice's export of a page in Polish (when it is
                 there: else the folder's file is kept)
  web.pdf        a web page in Polish printed by Chromium (Type0 fonts,
                 Identity-H), written again by Ghostscript (object
                 streams, a cross-reference stream); when both are there

MIT licence (see LICENSE)."""
import base64
import hashlib
import os
import re
import shutil
import subprocess
import sys
import zlib


class Pdf:
    def __init__(self):
        self.objs = {}

    def add(self, n, body):
        self.objs[n] = body if isinstance(body, bytes) else body.encode('latin-1')

    def stream(self, n, data, flate=False, extra=''):
        if flate:
            data = zlib.compress(data, 9)
            extra += ' /Filter /FlateDecode'
        self.add(n, b'<< /Length %d%s >>\nstream\n' % (len(data), extra.encode()) + data + b'\nendstream')

    def write(self, path, root=1, startxref_bad=False, trailer_extra=''):
        gen = getattr(self, 'gen', {})     # (stage 3: an object's generation, 0 if not named)
        out = bytearray(b'%PDF-1.4\n%\xe2\xe3\xcf\xd3\n')
        offs = {}
        for n in sorted(self.objs):
            offs[n] = len(out)
            out += b'%d %d obj\n' % (n, gen.get(n, 0)) + self.objs[n] + b'\nendobj\n'
        size = max(self.objs) + 1
        x = len(out)
        out += b'xref\n0 %d\n0000000000 65535 f \n' % size
        for n in range(1, size):
            out += (b'%010d %05d n \n' % (offs[n], gen.get(n, 0))) if n in offs else b'0000000000 65535 f \n'
        out += b'trailer\n<< /Size %d /Root %d 0 R%s >>\nstartxref\n%d\n%%%%EOF\n' % (
            size, root, trailer_extra.encode(), x + 7 if startxref_bad else x)
        open(path, 'wb').write(bytes(out))


def esc(s):
    return s.replace('\\', '\\\\').replace('(', '\\(').replace(')', '\\)')


HELV = '<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>'
HELVB = '<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>'


def plain(path):
    p = Pdf()
    p.add(1, '<< /Type /Catalog /Pages 2 0 R >>')
    p.add(2, '<< /Type /Pages /Kids [3 0 R] /Count 1 >>')
    p.add(3, '<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /Font << /F1 5 0 R '
             '/F2 6 0 R >> >> /Contents 4 0 R >>')
    lines = ['The Veranda PDF reader shows the text of a PDF file in the screen\'s',
             'own font, a page at a time. Lines that belong to one paragraph are',
             'joined again, so that the text wraps at the width of the screen and',
             'nothing is cut at its right edge.']
    c = 'BT /F2 16 Tf 72 720 Td (A plain page) Tj ET\n'
    c += 'BT /F1 11 Tf 13.2 TL 72 690 Td\n'
    for i, l in enumerate(lines):
        c += '(%s) Tj T*\n' % esc(l)
    c += 'ET\n'
    c += 'BT /F1 11 Tf 72 610 Td (Things it reads:) Tj ET\n'
    for i, l in enumerate(['1. Uncompressed and Flate streams', '2. WinAnsi and Differences',
                           '3. Text in (parentheses) and back\\slashes']):
        c += 'BT /F1 11 Tf 90 %d Td (%s) Tj ET\n' % (590 - 14 * i, esc(l))
    p.stream(4, c.encode('latin-1'))
    p.add(5, HELV)
    p.add(6, HELVB)
    p.write(path)


def flate(path):
    p = Pdf()
    p.add(1, '<< /Type /Catalog /Pages 2 0 R >>')
    p.add(2, '<< /Type /Pages /Kids [3 0 R 4 0 R 5 0 R] /Count 3 /Resources << /Font << /F1 10 0 R '
             '/F2 11 0 R >> /XObject << /Im1 12 0 R >> >> /MediaBox [0 0 612 792] >>')
    p.add(3, '<< /Type /Page /Parent 2 0 R /Contents 6 0 R >>')
    p.add(4, '<< /Type /Page /Parent 2 0 R /Contents [7 0 R 8 0 R] >>')
    p.add(5, '<< /Type /Page /Parent 2 0 R /Contents 9 0 R >>')
    c1 = ('BT /F2 18 Tf 1 0 0 1 72 720 Tm (Page one: kerning) Tj ET\n'
          'BT /F1 12 Tf 1 0 0 1 72 690 Tm\n'
          '[(W)120(ords)-250(set)-250(with)-260(TJ)-280(and)-250(kerning:)-300(each)-250(gap)-250(is)-250(a)'
          '-250(number.)] TJ\n'
          '0 -16 TD [(Tight)20(ly)30( kerned)10( letters)15( stay)-5( whole.)] TJ\n'
          'T* (The next line through T*.) Tj\n'
          '(And one through the quote operator.) \'\n'
          '2 0 (And one through the double quote.) "\n'
          'ET\n'
          'q 100 0 0 80 72 400 cm /Im1 Do Q\n'
          'BT /F1 12 Tf 72 380 Td (Text under the picture.) Tj ET\n')
    c2a = 'BT /F2 14 Tf 72 720 Td (Page two, the first stream) Tj ET\n'
    c2b = ('BT /F1 12 Tf 72 690 Td (The second stream of page two goes on here, and it is long enough) Tj\n'
           '0 -14 Td (to be joined with the line before it into one paragraph again.) Tj ET\n')
    c3 = ('0.5 0 0 0.5 0 0 cm BT /F1 24 Tf 144 1440 Td (Page three is drawn at half size by the CTM.) Tj\n'
          '0 -60 Td (A paragraph gap follows.) Tj 0 -28 Td (Then the last line.) Tj ET\n')
    p.stream(6, c1.encode(), flate=True)
    p.stream(7, c2a.encode(), flate=True)
    p.stream(8, c2b.encode(), flate=True)
    p.stream(9, c3.encode(), flate=True)
    p.add(10, HELV)
    p.add(11, HELVB)
    img = bytes((x * 32 + y * 4) & 255 for y in range(8) for x in range(8))
    p.stream(12, img, flate=True, extra=' /Type /XObject /Subtype /Image /Width 8 /Height 8 '
                                       '/ColorSpace /DeviceGray /BitsPerComponent 8')
    p.write(path)


def polish(path):
    p = Pdf()
    p.add(1, '<< /Type /Catalog /Pages 2 0 R >>')
    p.add(2, '<< /Type /Pages /Kids [3 0 R] /Count 1 >>')
    p.add(3, '<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /Font << /PL 5 0 R '
             '/W 7 0 R >> >> /Contents 4 0 R >>')
    names = ['Aogonek', 'aogonek', 'Cacute', 'cacute', 'Eogonek', 'eogonek', 'Lslash', 'lslash', 'Nacute',
             'nacute', 'Oacute', 'oacute', 'Sacute', 'sacute', 'Zacute', 'zacute', 'Zdotaccent', 'zdotaccent']
    code = {n: 128 + i for i, n in enumerate(names)}
    letters = {'Ą': 'Aogonek', 'ą': 'aogonek', 'Ć': 'Cacute', 'ć': 'cacute', 'Ę': 'Eogonek', 'ę': 'eogonek',
               'Ł': 'Lslash', 'ł': 'lslash', 'Ń': 'Nacute', 'ń': 'nacute', 'Ó': 'Oacute', 'ó': 'oacute',
               'Ś': 'Sacute', 'ś': 'sacute', 'Ź': 'Zacute', 'ź': 'zacute', 'Ż': 'Zdotaccent', 'ż': 'zdotaccent'}

    def enc(s):
        return bytes(code[letters[ch]] if ch in letters else ord(ch) for ch in s)

    def lit(s):
        b = enc(s)
        return b'(' + b.replace(b'\\', b'\\\\').replace(b'(', b'\\(').replace(b')', b'\\)') + b')'
    c = b'BT /PL 14 Tf 72 760 Td ' + lit('Zażółć gęślą jaźń') + b' Tj ET\n'
    c += b'BT /PL 12 Tf 72 730 Td ' + lit('ZAŻÓŁĆ GĘŚLĄ JAŹŃ') + b' Tj ET\n'
    c += b'BT /PL 12 Tf 72 700 Td <' + enc('Łódź, Kraków, Gdańsk').hex().encode() + b'> Tj ET\n'
    c += b'BT /W 12 Tf 72 670 Td (Caf\xe9, na\xefve, \xfcber, \xc5ngstr\xf6m: WinAnsi\'s Latin-1) Tj ET\n'
    c += b'BT /W 12 Tf 72 640 Td (\x93Quotes\x94 \x96 and an ellipsis\x85 \x80 euro) Tj ET\n'
    p.stream(4, c)
    p.add(5, '<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding 6 0 R >>')
    p.add(6, '<< /Type /Encoding /BaseEncoding /WinAnsiEncoding /Differences [128 %s] >>'
          % ' '.join('/' + n for n in names))
    p.add(7, HELV)
    p.write(path)


WORDS = ('the reader keeps a page of text in its memory and shows it in lines of the screen font while '
         'the next page waits on the card until it is wanted then it is read and its stream inflated '
         'a byte at a time into the lexer which finds the operators that place the text').split()


def book(path, pages=40):
    p = Pdf()
    p.add(1, '<< /Type /Catalog /Pages 2 0 R >>')
    mid = [3, 4]
    p.add(2, '<< /Type /Pages /Kids [3 0 R 4 0 R] /Count %d >>' % pages)
    n = 10
    kids = {3: [], 4: []}
    for k in range(pages):
        parent = 3 if k < pages // 2 else 4
        kids[parent].append(n)
        p.add(n, '<< /Type /Page /Parent %d 0 R /MediaBox [0 0 612 792] /Resources << /Font << /F1 5 0 R '
                 '/F2 6 0 R >> >> /Contents %d 0 R >>' % (parent, n + 1))
        c = 'BT /F2 16 Tf 72 740 Td (Chapter %d) Tj ET\nBT /F1 11 Tf 13 TL 72 710 Td\n' % (k + 1)
        w = 0
        for ln in range(40):
            words = [WORDS[(k * 7 + ln * 5 + i) % len(WORDS)] for i in range(13)]
            c += '(%s) Tj T*\n' % ' '.join(words)
            if ln % 10 == 9:
                c += 'T*\n'
        c += 'ET\n'
        p.stream(n + 1, c.encode(), flate=True)
        n += 2
    for m in mid:
        p.add(m, '<< /Type /Pages /Parent 2 0 R /Kids [%s] /Count %d >>'
              % (' '.join('%d 0 R' % x for x in kids[m]), len(kids[m])))
    p.add(5, HELV)
    p.add(6, HELVB)
    p.write(path)


def repair(path):
    p = Pdf()
    p.add(1, '<< /Type /Catalog /Pages 2 0 R >>')
    p.add(2, '<< /Type /Pages /Kids [3 0 R] /Count 1 >>')
    p.add(3, '<< /Type /Page /Parent 2 0 R /Resources << /Font << /F1 5 0 R >> >> /Contents 4 0 R >>')
    p.stream(4, b'BT /F1 12 Tf 72 700 Td (This file\'s cross-reference table is in the wrong place.) Tj '
                b'0 -14 Td (Veranda PDF finds its objects by a scan.) Tj ET\n', flate=True)
    p.add(5, HELV)
    p.write(path, startxref_bad=True)


def scanned(path):
    p = Pdf()
    p.add(1, '<< /Type /Catalog /Pages 2 0 R >>')
    p.add(2, '<< /Type /Pages /Kids [3 0 R 4 0 R 5 0 R] /Count 3 /Resources << /XObject << /S 7 0 R >> >> >>')
    for k in (3, 4, 5):
        p.add(k, '<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Contents 6 0 R >>')
    p.stream(6, b'q 612 0 0 792 0 0 cm /S Do Q\n')
    img = bytes(((x ^ y) * 37) & 255 for y in range(16) for x in range(16))
    p.stream(7, img, flate=True, extra=' /Type /XObject /Subtype /Image /Width 16 /Height 16 '
                                       '/ColorSpace /DeviceGray /BitsPerComponent 8')
    p.write(path)


def encrypted(path, plainpath):
    if shutil.which('qpdf'):
        subprocess.run(['qpdf', '--encrypt', 'user', 'owner', '128', '--use-aes=y', '--', plainpath, path],
                       check=True)
        return
    p = Pdf()
    p.add(1, '<< /Type /Catalog /Pages 2 0 R >>')
    p.add(2, '<< /Type /Pages /Kids [] /Count 0 >>')
    p.add(3, '<< /Filter /Standard /V 2 /R 3 /Length 128 /P -4 /O <00> /U <00> >>')
    p.write(path, trailer_extra=' /Encrypt 3 0 R')


def objstm(path, plainpath):
    if shutil.which('qpdf'):
        subprocess.run(['qpdf', '--object-streams=generate', '--compress-streams=y', plainpath, path], check=True)
        return
    raise SystemExit('objstm.pdf needs qpdf')


# ---------------------------------------------------------------- stage 2 (V588)

def xs_write(path, objs, root, compress, w=(1, 3, 2), pred=True, update=None, version='1.5'):
    """a file with an object stream (the objects compress names, without
    streams) and a cross-reference stream (W w, PNG Up rows when pred);
    update: {n: body} written after it as an incremental update (its own
    cross-reference stream with /Prev and /Index of the objects changed)"""
    out = bytearray(b'%%PDF-%s\n%%\xe2\xe3\xcf\xd3\n' % version.encode())
    loc = {}                            # n -> (1, offset) or (2, stream, index)
    plain = sorted(n for n in objs if n not in compress)
    stm = max(objs) + 1
    xref_n = stm + 1
    for n in plain:
        loc[n] = (1, len(out))
        out += b'%d 0 obj\n' % n + objs[n] + b'\nendobj\n'
    head, body = b'', b''
    for i, n in enumerate(sorted(compress)):
        head += b'%d %d ' % (n, len(body))
        body += objs[n] + b'\n'
        loc[n] = (2, stm, i)
    data = zlib.compress(head + body, 9)
    loc[stm] = (1, len(out))
    out += (b'%d 0 obj\n<< /Type /ObjStm /N %d /First %d /Length %d /Filter /FlateDecode >>\nstream\n'
            % (stm, len(compress), len(head), len(data)) + data + b'\nendstream\nendobj\n')
    loc[xref_n] = (1, len(out))
    size = xref_n + 1

    def rows(entries):
        r = []
        for e in entries:
            t = e[0]
            f2 = e[1]
            f3 = e[2] if len(e) > 2 else 0
            r.append(bytes([t]) + f2.to_bytes(w[1], 'big') + f3.to_bytes(w[2], 'big'))
        return r

    def xstream(n, entries, extra):
        rs = rows(entries)
        cols = sum(w)
        if pred:                        # PNG Up
            prev = bytes(cols)
            raw = b''
            for r in rs:
                raw += b'\x02' + bytes((a - b) & 255 for a, b in zip(r, prev))
                prev = r
            dp = ' /DecodeParms << /Columns %d /Predictor 12 >>' % cols
        else:
            raw = b''.join(rs)
            dp = ''
        d = zlib.compress(raw, 9)
        return (b'%d 0 obj\n<< /Type /XRef /W [%d %d %d]%s /Length %d /Filter /FlateDecode%s >>\nstream\n'
                % (n, w[0], w[1], w[2], extra.encode(), len(d), dp.encode()) + d + b'\nendstream\nendobj\n')

    ents = [(0, 0, 65535)]
    for n in range(1, size):
        if n not in loc:
            ents.append((0, 0, 0))
        elif loc[n][0] == 1:
            ents.append((1, loc[n][1], 0))
        else:
            ents.append((2, loc[n][1], loc[n][2]))
    x1 = loc[xref_n][1]
    out += xstream(xref_n, ents, ' /Size %d /Root %d 0 R' % (size, root))
    out += b'startxref\n%d\n%%%%EOF\n' % x1
    if update:
        nloc = {}
        for n in sorted(update):
            nloc[n] = len(out)
            out += b'%d 0 obj\n' % n + update[n] + b'\nendobj\n'
        x2n = size
        nloc[x2n] = len(out)
        idx = []
        for n in sorted(nloc):
            idx += [n, 1]
        ents = [(1, nloc[n], 0) for n in sorted(nloc)]
        x2 = len(out)
        out += xstream(x2n, ents, ' /Size %d /Root %d 0 R /Prev %d /Index [%s]'
                       % (x2n + 1, root, x1, ' '.join(map(str, idx))))
        out += b'startxref\n%d\n%%%%EOF\n' % x2
    open(path, 'wb').write(bytes(out))


def body(s):
    return s if isinstance(s, bytes) else s.encode('latin-1')


def strm(data, flate=True, extra=''):
    if flate:
        data = zlib.compress(data, 9)
        extra += ' /Filter /FlateDecode'
    return b'<< /Length %d%s >>\nstream\n' % (len(data), extra.encode()) + data + b'\nendstream'


def xrefstm(path):
    """objects in an object stream, a cross-reference stream (PNG Up rows),
    and an update with /Prev: page 2's text written again"""
    o = {1: '<< /Type /Catalog /Pages 2 0 R >>',
         2: '<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 /Resources << /Font << /F1 7 0 R /F2 8 0 R >> >> '
            '/MediaBox [0 0 612 792] >>',
         3: '<< /Type /Page /Parent 2 0 R /Contents 5 0 R >>',
         4: '<< /Type /Page /Parent 2 0 R /Contents 6 0 R >>',
         7: HELV, 8: HELVB}
    o = {k: body(v) for k, v in o.items()}
    o[5] = strm(b'BT /F2 16 Tf 72 720 Td (Objects in a stream) Tj ET\n'
                b'BT /F1 11 Tf 13 TL 72 690 Td (This file keeps its pages, fonts and catalogue in an object) Tj T*'
                b' (stream, and its cross-reference table is a stream too, with each row predicted) Tj T*'
                b' (from the one above it, as most programs write them since PDF 1.5.) Tj ET\n')
    o[6] = strm(b'BT /F1 11 Tf 72 700 Td (This text was replaced by an update.) Tj ET\n')
    new6 = strm(b'BT /F2 14 Tf 72 720 Td (Page two, updated) Tj ET\n'
                b'BT /F1 11 Tf 72 690 Td (An incremental update wrote this stream again; its cross-reference) Tj'
                b' 0 -13 Td (stream points back to the first one with /Prev.) Tj ET\n')
    xs_write(path, o, 1, [1, 2, 3, 4, 7, 8], update={6: new6})


def hybrid(path):
    """a hybrid file: a classic table for the objects outside streams, its
    trailer's /XRefStm a cross-reference stream for those in an object
    stream (no predictor, W [1 2 1])"""
    objs = {1: '<< /Type /Catalog /Pages 2 0 R >>',
            2: '<< /Type /Pages /Kids [3 0 R] /Count 1 >>',
            3: '<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /Font << /F1 5 0 R >> >> '
               '/Contents 4 0 R >>',
            5: HELV}
    out = bytearray(b'%PDF-1.4\n%\xe2\xe3\xcf\xd3\n')
    offs = {}
    c = strm(b'BT /F1 12 Tf 72 700 Td (A hybrid file: a classic table, and a stream for the objects that) Tj'
             b' 0 -14 Td (older readers need not find.) Tj ET\n')
    offs[4] = len(out)
    out += b'4 0 obj\n' + c + b'\nendobj\n'
    comp = [1, 2, 3, 5]
    head, bd = b'', b''
    for i, n in enumerate(comp):
        head += b'%d %d ' % (n, len(bd))
        bd += objs[n].encode() + b'\n'
    d = zlib.compress(head + bd)
    offs[6] = len(out)
    out += (b'6 0 obj\n<< /Type /ObjStm /N 4 /First %d /Length %d /Filter /FlateDecode >>\nstream\n'
            % (len(head), len(d)) + d + b'\nendstream\nendobj\n')
    rows = b''
    for n in range(0, 8):
        if n in comp:
            rows += bytes([2]) + (6).to_bytes(2, 'big') + bytes([comp.index(n)])
        elif n in offs:
            rows += bytes([1]) + offs[n].to_bytes(2, 'big') + b'\0'
        elif n == 7:
            rows += bytes([1]) + len(out).to_bytes(2, 'big') + b'\0'
        else:
            rows += b'\0\0\0\xff'
    d = zlib.compress(rows)
    xs = len(out)
    out += (b'7 0 obj\n<< /Type /XRef /W [1 2 1] /Size 8 /Length %d /Filter /FlateDecode >>\nstream\n' % len(d)
            + d + b'\nendstream\nendobj\n')
    x = len(out)
    out += b'xref\n0 8\n0000000000 65535 f \n'
    for n in range(1, 8):
        o = offs.get(n, xs if n == 7 else None)
        out += (b'%010d 00000 n \n' % o) if o is not None else b'0000000000 00000 f \n'
    out += b'trailer\n<< /Size 8 /Root 1 0 R /XRefStm %d >>\nstartxref\n%d\n%%%%EOF\n' % (xs, x)
    open(path, 'wb').write(bytes(out))


def cmap(pairs, ranges=(), arrays=(), two=True):
    """a ToUnicode CMap: bfchar pairs (code, text), bfrange (lo, hi, first
    character), bfrange with arrays (lo, [texts])"""
    def h(c):
        return '<%04X>' % c if two else '<%02X>' % c

    def u(t):
        return '<' + t.encode('utf-16-be').hex().upper() + '>'
    s = ('/CIDInit /ProcSet findresource begin\n12 dict begin\nbegincmap\n'
         '/CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> def\n'
         '/CMapName /Adobe-Identity-UCS def\n/CMapType 2 def\n'
         '1 begincodespacerange\n%s %s\nendcodespacerange\n' % (h(0), h(0xFFFF if two else 0xFF)))
    if pairs:
        s += '%d beginbfchar\n' % len(pairs)
        for c, t in pairs:
            s += '%s %s\n' % (h(c), u(t))
        s += 'endbfchar\n'
    if ranges or arrays:
        s += '%d beginbfrange\n' % (len(ranges) + len(arrays))
        for lo, hi, t in ranges:
            s += '%s %s %s\n' % (h(lo), h(hi), u(t))
        for lo, ts in arrays:
            s += '%s %s [%s]\n' % (h(lo), h(lo + len(ts) - 1), ' '.join(u(t) for t in ts))
        s += 'endbfrange\n'
    s += 'endcmap\nCMapName currentdict /CMap defineresource pop\nend\nend\n'
    return s.encode()


def type0(path):
    """a Type0 font (Identity-H: two-byte codes, its glyphs' numbers) read
    through its ToUnicode CMap (bfchar, bfrange, bfrange with an array:
    ligatures fi and fl), /W and /DW; a subset TrueType font whose codes
    are its own (no encoding) through its CMap of one byte; quotes, dashes,
    an ellipsis, a bullet, a letter the set lacks (shown as '?')"""
    # the Type0 font's codes: A-Z 36.., a-z 68.., digits 19.., Polish and the rest by the table
    extra = {' ': 3, ',': 15, '.': 17, ':': 29, '-': 16, 'ą': 200, 'ć': 201, 'ę': 202, 'ł': 203, 'ń': 204,
             'ó': 205, 'ś': 206, 'ź': 207, 'ż': 208, 'Ł': 209, 'Ż': 210, 'Ś': 211,
             '“': 300, '”': 301, '‘': 302, '’': 303, '–': 304, '—': 305,
             '…': 306, '•': 307, 'α': 308, ' ': 309, '(': 11, ')': 12}

    def cid(ch):
        if 'A' <= ch <= 'Z':
            return 36 + ord(ch) - 65
        if 'a' <= ch <= 'z':
            return 68 + ord(ch) - 97
        if '0' <= ch <= '9':
            return 19 + ord(ch) - 48
        return extra[ch]
    LIG = {'fi': 400, 'fl': 401}

    def enc(s):
        out, i = [], 0
        while i < len(s):
            if s[i:i + 2] in LIG:
                out.append(LIG[s[i:i + 2]])
                i += 2
                continue
            out.append(cid(s[i]))
            i += 1
        return out

    def hexs(s):
        return '<' + ''.join('%04X' % c for c in enc(s)) + '>'

    def lit(s):                         # a literal string of two-byte codes, escaped
        b = b''.join(c.to_bytes(2, 'big') for c in enc(s))
        return b'(' + b.replace(b'\\', b'\\\\').replace(b'(', b'\\(').replace(b')', b'\\)') + b')'

    pairs = [(c, ch) for ch, c in extra.items() if ch not in '()']
    pairs += [(11, '('), (12, ')')]
    pairs.sort()
    tu = cmap(pairs, ranges=[(36, 61, 'A'), (68, 93, 'a'), (19, 28, '0')], arrays=[(400, ['fi', 'fl'])])
    p = Pdf()
    p.add(1, '<< /Type /Catalog /Pages 2 0 R >>')
    p.add(2, '<< /Type /Pages /Kids [3 0 R] /Count 1 >>')
    p.add(3, '<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /Font << /C0 5 0 R /T1 9 0 R '
             '>> >> /Contents 4 0 R >>')
    c = b'BT /C0 16 Tf 72 780 Td ' + hexs('Fonts of two-byte codes').encode() + b' Tj ET\n'
    lines = ['Zażółć gęślą jaźń, Śląsk i Łeba.',
             '“Quotes” and ‘single ones’ – dashes — an ellipsis…',
             'Every Fine flower, fly by (ligatures fi and fl).',
             '• A bullet, and alpha α which the set lacks.']
    y = 750
    for i, ln in enumerate(lines):
        s = lit(ln) if i == 2 else hexs(ln).encode()
        c += b'BT /C0 12 Tf 72 %d Td ' % y + s + b' Tj ET\n'
        y -= 16
    # TJ with kerning in two-byte codes, words placed apart
    c += (b'BT /C0 12 Tf 72 %d Td [' % y + hexs('Kerned').encode() + b' -300 ' + hexs('words').encode()
          + b' -250 ' + hexs('stay').encode() + b' -280 ' + hexs('apart.').encode() + b'] TJ ET\n')
    y -= 30
    # the subset TrueType font: codes 1.. its own
    word = 'Subset font: its own codes, ąę and ŁŻ.'
    chars = sorted(set(word))
    code = {ch: i + 1 for i, ch in enumerate(chars)}
    b = bytes(code[ch] for ch in word)
    c += b'BT /T1 12 Tf 72 %d Td <' % y + b.hex().encode() + b'> Tj ET\n'
    p.stream(4, c, flate=True)
    p.add(5, '<< /Type /Font /Subtype /Type0 /BaseFont /ABCDEF+VerandaSans /Encoding /Identity-H '
             '/DescendantFonts [6 0 R] /ToUnicode 7 0 R >>')
    p.add(6, '<< /Type /Font /Subtype /CIDFontType2 /BaseFont /ABCDEF+VerandaSans /CIDSystemInfo << /Registry '
             '(Adobe) /Ordering (Identity) /Supplement 0 >> /FontDescriptor 8 0 R /DW 500 /W [3 [278] 15 17 278 '
             '36 [667 667 722 722 667 611 778 722 278 500 667 556 833 722 778 667 778 722 667 611 722 667 944 '
             '667 667 611] 68 93 556 400 401 556] /CIDToGIDMap /Identity >>')
    p.stream(7, tu, flate=True)
    p.add(8, '<< /Type /FontDescriptor /FontName /ABCDEF+VerandaSans /Flags 32 /FontBBox [0 -200 1000 900] '
             '/ItalicAngle 0 /Ascent 900 /Descent -200 /CapHeight 700 /StemV 80 >>')
    p.add(9, '<< /Type /Font /Subtype /TrueType /BaseFont /GHIJKL+VerandaSerif /FirstChar 1 /LastChar %d '
             '/Widths [%s] /FontDescriptor 11 0 R /ToUnicode 10 0 R >>'
          % (len(chars), ' '.join('250' if ch == ' ' else '500' for ch in chars)))
    p.stream(10, cmap([(code[ch], ch) for ch in chars], two=False), flate=True)
    p.add(11, '<< /Type /FontDescriptor /FontName /GHIJKL+VerandaSerif /Flags 34 /FontBBox [0 -200 1000 900] '
              '/ItalicAngle 0 /Ascent 900 /Descent -200 /CapHeight 700 /StemV 80 >>')
    p.write(path)


def lzw_enc(data, early=1):
    """PDF's LZW: a clear code first, codes of 9-12 bits (the first bit the
    highest), the width as the reader sees it (EarlyChange)"""
    bits = []

    def put(code, width):
        bits.extend((code >> (width - 1 - i)) & 1 for i in range(width))
    table = {bytes([i]): i for i in range(256)}
    nxt = 258
    dnext, dfirst, dw = 258, True, 9

    def emit(code):
        nonlocal dnext, dfirst, dw
        put(code, dw)
        if code == 256:
            dnext, dfirst, dw = 258, True, 9
            return
        if not dfirst and dnext < 4096:
            dnext += 1
        dfirst = False
        if dnext + early >= (1 << dw) and dw < 12:
            dw += 1
    emit(256)
    w = b''
    for ch in data:
        wc = w + bytes([ch])
        if wc in table:
            w = wc
            continue
        emit(table[w])
        if nxt < 4096:
            table[wc] = nxt
            nxt += 1
        w = bytes([ch])
    if w:
        emit(table[w])
    emit(257)
    while len(bits) % 8:
        bits.append(0)
    return bytes(int(''.join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8))


def rl_enc(data):
    out, i = bytearray(), 0
    while i < len(data):
        j = i
        while j < len(data) and j - i < 128 and data[j] == data[i]:
            j += 1
        if j - i >= 3:
            out += bytes([257 - (j - i), data[i]])
            i = j
            continue
        j = i
        while j < len(data) and j - i < 128 and not (j + 2 < len(data) and data[j] == data[j + 1] == data[j + 2]):
            j += 1
        out += bytes([j - i - 1]) + data[i:j]
        i = j
    return bytes(out + b'\x80')


def png_rows(data, cols):
    """PNG predictors over rows of cols bytes, each row's type in turn (0-4)"""
    data += b' ' * (-len(data) % cols)
    out, prev = bytearray(), bytes(cols)
    for r in range(len(data) // cols):
        row = data[r * cols:(r + 1) * cols]
        t = r % 5
        enc = bytearray()
        for i, x in enumerate(row):
            a = row[i - 1] if i else 0
            b = prev[i]
            c = prev[i - 1] if i else 0
            if t == 0:
                p = 0
            elif t == 1:
                p = a
            elif t == 2:
                p = b
            elif t == 3:
                p = (a + b) >> 1
            else:
                pp = a + b - c
                pa, pb, pc = abs(pp - a), abs(pp - b), abs(pp - c)
                p = a if pa <= pb and pa <= pc else b if pb <= pc else c
            enc.append((x - p) & 255)
        out += bytes([t]) + enc
        prev = row
    return bytes(out)


def filters(path):
    """each page's stream through other filters: ASCII85 then Flate,
    LZW (EarlyChange 1, then 0), RunLength, ASCIIHex, Flate with PNG
    predictors"""
    def text(title, n):
        c = 'BT /F2 14 Tf 72 720 Td (%s) Tj ET\nBT /F1 11 Tf 13 TL 72 696 Td\n' % title
        for ln in range(n):
            c += '(%s) Tj T*\n' % ' '.join(WORDS[(ln * 7 + i) % len(WORDS)] for i in range(12))
        c += 'ET\n% aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n'
        return c.encode()
    p = Pdf()
    p.add(1, '<< /Type /Catalog /Pages 2 0 R >>')
    kids = [3, 4, 5, 6, 7, 8, 9]
    p.add(2, '<< /Type /Pages /Kids [%s] /Count %d /Resources << /Font << /F1 20 0 R /F2 21 0 R >> >> '
             '/MediaBox [0 0 612 792] >>' % (' '.join('%d 0 R' % k for k in kids), len(kids)))
    for i, k in enumerate(kids):
        p.add(k, '<< /Type /Page /Parent 2 0 R /Contents %d 0 R >>' % (10 + i))
    a85 = base64.a85encode(zlib.compress(text('ASCII85 and Flate', 30) + b'%\0\0\0\0\0\0\0\0\n'),
                           wrapcol=72) + b'~>'
    p.add(10, b'<< /Length %d /Filter [/ASCII85Decode /FlateDecode] >>\nstream\n' % len(a85) + a85
          + b'\nendstream')
    d = lzw_enc(text('LZW, EarlyChange 1', 30))
    p.add(11, b'<< /Length %d /Filter /LZWDecode >>\nstream\n' % len(d) + d + b'\nendstream')
    d = lzw_enc(text('LZW, EarlyChange 0', 30), early=0)
    p.add(12, b'<< /Length %d /Filter [/LZWDecode] /DecodeParms [<< /EarlyChange 0 >>] >>\nstream\n' % len(d) + d
          + b'\nendstream')
    d = rl_enc(text('RunLength', 12))
    p.add(13, b'<< /Length %d /Filter /RunLengthDecode >>\nstream\n' % len(d) + d + b'\nendstream')
    d = text('ASCIIHex', 8).hex().encode() + b'>'
    p.add(14, b'<< /Length %d /Filter /AHx >>\nstream\n' % len(d) + d + b'\nendstream')
    d = zlib.compress(png_rows(text('Flate with PNG predictors', 20), 37), 9)
    p.add(15, b'<< /Length %d /Filter /FlateDecode /DecodeParms << /Predictor 15 /Columns 37 >> >>\nstream\n'
          % len(d) + d + b'\nendstream')
    d = base64.a85encode(text('ASCII85 alone', 6) + b'%\0\0\0\0\0\0\0\0\0\0\0\0\n', wrapcol=60) + b'~>'
    p.add(16, b'<< /Length %d /Filter /A85 >>\nstream\n' % len(d) + d + b'\nendstream')
    p.add(20, HELV)
    p.add(21, HELVB)
    p.write(path)


def toc(path):
    """a table of contents (dot leaders, page numbers at the right; one
    entry without dots), a list with bullets placed apart from their
    text and items of two lines, numbered headings, a table"""
    p = Pdf()
    p.add(1, '<< /Type /Catalog /Pages 2 0 R >>')
    p.add(2, '<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 /Resources << /Font << /F1 7 0 R /F2 8 0 R >> >> '
             '/MediaBox [0 0 612 792] >>')
    p.add(3, '<< /Type /Page /Parent 2 0 R /Contents 5 0 R >>')
    p.add(4, '<< /Type /Page /Parent 2 0 R /Contents 6 0 R >>')
    entries = [(0, '1', 'Introduction to the reader of PDF files', 1), (1, '1.1', 'Opening a file from the card', 2),
               (1, '1.2', 'Moving from one page to the next', 4), (0, '2', 'What it reads and what it leaves out', 7),
               (1, '2.1', 'Fonts with codes of two bytes each', 8), (1, '2.2', 'Streams compressed in other ways', 11),
               (0, '3', 'Sizes', 13)]
    c = 'BT /F2 16 Tf 72 720 Td (Contents) Tj ET\n'
    y = 690
    for lv, num, title, pg in entries:
        x = 72 + 18 * lv
        c += 'BT /F1 11 Tf %d %d Td (%s  %s) Tj ET\n' % (x, y, num, title)
        if title != 'Sizes':
            c += 'BT /F1 11 Tf %d %d Td (%s) Tj ET\n' % (x + 290 - 18 * lv, y, ' .' * 22)
        c += 'BT /F1 11 Tf 520 %d Td (%d) Tj ET\n' % (y, pg)
        y -= 16
    y -= 20
    c += 'BT /F2 12 Tf 72 %d Td (A table) Tj ET\n' % y
    y -= 18
    for row in [('Filter', 'Name', 'Stage'), ('Flate', 'FlateDecode', 'one'), ('LZW', 'LZWDecode', 'two'),
                ('ASCII85', 'ASCII85Decode', 'two')]:
        c += 'BT /F1 11 Tf 72 %d Td (%s) Tj 120 0 Td (%s) Tj 160 0 Td (%s) Tj ET\n' % (y, row[0], row[1], row[2])
        y -= 14
    p.stream(5, c.encode(), flate=True)
    c = 'BT /F2 14 Tf 72 720 Td (2.1 Fonts with codes of two bytes each) Tj ET\n'
    c += ('BT /F1 11 Tf 13 TL 72 696 Td (Office programs and web browsers often write their text in fonts whose) '
          'Tj T* (codes are two bytes long, with a table that gives each code its character.) Tj ET\n')
    items = [['The reader reads the table of each such font once, when a page first', 'uses it, and keeps it.'],
             ['Letters it cannot show become a question mark.'],
             ['Ligatures are written as their letters again, so that Find still finds', 'the words with them.']]
    y = 650
    for it in items:
        c += 'BT /F1 11 Tf 80 %d Td (\x95) Tj ET\n' % y
        for k, ln in enumerate(it):
            c += 'BT /F1 11 Tf 96 %d Td (%s) Tj ET\n' % (y, ln)
            y -= 13
        y -= 3
    y -= 14
    c += 'BT /F2 12 Tf 72 %d Td (2.2 Streams compressed in other ways) Tj ET\n' % y
    y -= 18
    for k, ln in enumerate(['1. ASCII85, the text form of binary data, before Flate.',
                            '2. LZW, as the first PDF files had it; and RunLength for the old ones that',
                            'used it for their pages.', '3. ASCIIHex.']):
        c += 'BT /F1 11 Tf %d %d Td (%s) Tj ET\n' % (72 if ln[0].isdigit() else 86, y, ln)
        y -= 13
    p.stream(6, c.encode('latin-1'), flate=True)
    p.add(7, HELV)
    p.add(8, HELVB)
    p.write(path)


FODT = '''<?xml version="1.0" encoding="UTF-8"?>
<office:document xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0"
 xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0"
 xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0"
 xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0"
 xmlns:style2="urn:oasis:names:tc:opendocument:xmlns:style:1.0"
 office:version="1.2" office:mimetype="application/vnd.oasis.opendocument.text">
 <office:font-face-decls>
  <style:font-face style:name="Liberation Serif" svg:font-family="'Liberation Serif'"
   xmlns:svg="urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0"/>
 </office:font-face-decls>
 <office:styles>
  <style:style style:name="Standard" style:family="paragraph">
   <style:text-properties style:font-name="Liberation Serif" fo:font-size="12pt"/>
  </style:style>
  <style:style style:name="Heading" style:family="paragraph">
   <style:text-properties style:font-name="Liberation Serif" fo:font-size="18pt" fo:font-weight="bold"/>
  </style:style>
 </office:styles>
 <office:body>
  <office:text>
   <text:p text:style-name="Heading">Notatki z podróży po Polsce</text:p>
   <text:p text:style-name="Standard">Wyjechaliśmy z Gdańska wcześnie rano, kiedy mgła jeszcze leżała nad
   Motławą. Pociąg do Krakowa był pełny, więc całą drogę staliśmy przy oknie i patrzyliśmy na pola, lasy
   i małe stacje, na których nikt nie wsiadał ani nie wysiadał.</text:p>
   <text:p text:style-name="Standard">W Krakowie zjedliśmy obiad w małej restauracji przy Rynku: żurek,
   pierogi z kapustą i grzybami, a na deser szarlotkę. Kelner powiedział, że jesień to najpiękniejsza pora
   roku w tym mieście, i chyba miał rację.</text:p>
   <text:p text:style-name="Standard">Źródła, które czytałem przed wyjazdem: przewodnik, mapa i stary
   zeszyt z notatkami mojego dziadka. Zażółć gęślą jaźń; ŻÓŁTA ŁÓDŹ, ĆMA I ŚLIMAK.</text:p>
  </office:text>
 </office:body>
</office:document>
'''


def office(path):
    """LibreOffice's export of a short text in Polish (its own subset
    TrueType fonts: codes of their own, read through ToUnicode); only
    when LibreOffice is there (else the file kept is the one in the
    folder)"""
    exe = shutil.which('soffice') or shutil.which('libreoffice')
    if not exe:
        return
    import tempfile
    with tempfile.TemporaryDirectory() as t:
        src = os.path.join(t, 'office.fodt')
        open(src, 'w', encoding='utf-8').write(FODT)
        subprocess.run([exe, '-env:UserInstallation=file://' + os.path.join(t, 'profile'), '--headless',
                        '--convert-to', 'pdf', '--outdir', t, src], check=True, capture_output=True)
        shutil.copy(os.path.join(t, 'office.pdf'), path)


HTML = '''<!doctype html><html lang="pl"><head><meta charset="utf-8"><title>Strona</title>
<style>body{font-family:"Liberation Sans",sans-serif;font-size:12pt;margin:2cm} h1{font-size:18pt}</style></head><body>
<h1>Lista zakupów i “cytaty”</h1>
<p>Przeglądarka zapisuje tekst czcionką o dwubajtowych kodach. Ten akapit jest dość długi, żeby zawinąć się
na dwie lub trzy linie – i sprawdzić, czy czytnik złączy je z powrotem w jeden akapit… Officially, the
fine flowers float.</p>
<ul><li>Chleb żytni, masło i ser</li><li>Jabłka, gruszki — i śliwki</li><li>Mąka pszenna (1 kg)</li></ul>
<p>Koniec: zażółć gęślą jaźń. ŹDŹBŁO, ŁĄKA, ŻABA.</p>
</body></html>
'''


def web(path):
    """a page printed by Chromium (Skia: Type0 fonts), then written again
    by Ghostscript (object streams); only when both are there"""
    exe = shutil.which('chromium') or shutil.which('google-chrome')
    if not exe or not shutil.which('gs'):
        return
    import tempfile
    with tempfile.TemporaryDirectory() as t:
        src = os.path.join(t, 'web.html')
        open(src, 'w', encoding='utf-8').write(HTML)
        subprocess.run([exe, '--headless', '--no-sandbox', '--disable-gpu', '--no-pdf-header-footer',
                        '--user-data-dir=' + os.path.join(t, 'profile'), '--print-to-pdf=' + os.path.join(t, 'c.pdf'),
                        src], check=True, capture_output=True, timeout=120)
        subprocess.run(['gs', '-q', '-dNOPAUSE', '-dBATCH', '-sDEVICE=pdfwrite', '-sOutputFile=' + path,
                        os.path.join(t, 'c.pdf')], check=True)


# ---------------------------------------------------------------- stage 3 (V596)
# The standard security handler written here from PDF's algorithms (MD5 by
# hashlib; RC4 and AES-128 here, the S-box made from its definition): an
# owner password, an empty user password.

PAD = bytes.fromhex('28bf4e5e4e758a4164004e56fffa01082e2e00b6d0683e802f0ca9fe6453697a')


def md5(b):
    return hashlib.md5(b).digest()


def rc4(key, data):
    s = list(range(256))
    j = 0
    for i in range(256):
        j = (j + s[i] + key[i % len(key)]) & 255
        s[i], s[j] = s[j], s[i]
    i = j = 0
    out = bytearray()
    for c in data:
        i = (i + 1) & 255
        j = (j + s[i]) & 255
        s[i], s[j] = s[j], s[i]
        out.append(c ^ s[(s[i] + s[j]) & 255])
    return bytes(out)


def gmul(a, b):
    r = 0
    while b:
        if b & 1:
            r ^= a
        a = ((a << 1) ^ 0x11B) if a & 0x80 else a << 1
        b >>= 1
    return r


def _sbox():
    inv = [0] * 256
    for a in range(1, 256):
        inv[a] = next(b for b in range(1, 256) if gmul(a, b) == 1)
    box = []
    for a in range(256):
        s = inv[a]
        r = s
        for k in range(1, 5):
            r ^= ((s << k) | (s >> (8 - k))) & 255
        box.append(r ^ 0x63)
    return box


SBOX = _sbox()


def aes_keys(key):
    w = [list(key[i:i + 4]) for i in range(0, 16, 4)]
    rc = 1
    for i in range(4, 44):
        t = list(w[i - 1])
        if i % 4 == 0:
            t = [SBOX[x] for x in t[1:] + t[:1]]
            t[0] ^= rc
            rc = gmul(rc, 2)
        w.append([a ^ b for a, b in zip(w[i - 4], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(11)]


def aes_block(rks, b):
    s = [x ^ k for x, k in zip(b, rks[0])]
    for r in range(1, 11):
        s = [SBOX[x] for x in s]
        s = [s[((c + rr) % 4) * 4 + rr] for c in range(4) for rr in range(4)]
        if r < 10:
            m = []
            for c in range(4):
                a = s[4 * c:4 * c + 4]
                m += [gmul(a[0], 2) ^ gmul(a[1], 3) ^ a[2] ^ a[3], a[0] ^ gmul(a[1], 2) ^ gmul(a[2], 3) ^ a[3],
                      a[0] ^ a[1] ^ gmul(a[2], 2) ^ gmul(a[3], 3), gmul(a[0], 3) ^ a[1] ^ a[2] ^ gmul(a[3], 2)]
            s = m
        s = [x ^ k for x, k in zip(s, rks[r])]
    return bytes(s)


assert aes_block(aes_keys(bytes(range(16))), bytes.fromhex('00112233445566778899aabbccddeeff')).hex() \
    == '69c4e0d86a7b0430d8cdb78070b4c55a'        # (FIPS-197's example)


def aes_cbc(key, iv, data):
    n = 16 - len(data) % 16
    data += bytes([n]) * n
    rks = aes_keys(key)
    out = bytearray(iv)
    prev = iv
    for i in range(0, len(data), 16):
        prev = aes_block(rks, bytes(a ^ b for a, b in zip(data[i:i + 16], prev)))
        out += prev
    return bytes(out)


class Sec:
    """r 2 (RC4, 40 bits), 3 (RC4, bits), 4 (AESV2 when aes; meta: the
    metadata encrypted)"""

    def __init__(self, r, bits=128, aes=False, meta=True, owner=b'owner', fid=None, p=-3904):
        self.r, self.aes, self.meta, self.p = r, aes, meta, p
        self.n = 5 if r == 2 else bits // 8
        self.id = fid or md5(b'Veranda PDF %d %d %d' % (r, bits, aes))
        h = md5((owner + PAD)[:32])
        if r >= 3:
            for _ in range(50):
                h = md5(h[:self.n])
        o = rc4(h[:self.n], PAD)
        if r >= 3:
            for i in range(1, 20):
                o = rc4(bytes(x ^ i for x in h[:self.n]), o)
        self.O = o
        k = md5(PAD + o + p.to_bytes(4, 'little', signed=True) + self.id + (b'' if meta or r < 4 else b'\xff' * 4))
        if r >= 3:
            for _ in range(50):
                k = md5(k[:self.n])
        self.key = k[:self.n]
        if r == 2:
            self.U = rc4(self.key, PAD)
        else:
            u = md5(PAD + self.id)
            for i in range(20):
                u = rc4(bytes(x ^ i for x in self.key), u)
            self.U = u + bytes(range(16))

    def enc(self, n, g, data):
        k = md5(self.key + n.to_bytes(3, 'little') + g.to_bytes(2, 'little') + (b'sAlT' if self.aes else b''))
        k = k[:min(self.n + 5, 16)]
        if self.aes:
            return aes_cbc(k, md5(b'iv %d %d %d' % (n, g, len(data))), data)
        return rc4(k, data)

    def dict(self):
        o = '<%s>' % self.O.hex()
        if self.r == 2:
            return '<< /Filter /Standard /V 1 /R 2 /O %s /U <%s> /P %d >>' % (o, self.U.hex(), self.p)
        if self.r == 3:
            return '<< /Filter /Standard /V 2 /R 3 /Length %d /O %s /U <%s> /P %d >>' % (
                self.n * 8, o, self.U.hex(), self.p)
        return ('<< /Filter /Standard /V 4 /R 4 /Length 128 /CF << /StdCF << /AuthEvent /DocOpen /CFM /%s '
                '/Length 16 >> >> /StmF /StdCF /StrF /StdCF /O %s /U <%s> /P %d%s >>'
                % ('AESV2' if self.aes else 'V2', o, self.U.hex(), self.p,
                   '' if self.meta else ' /EncryptMetadata false'))


def lit(b):
    """a literal string: ( ) \\ escaped, CR and LF as \\r \\n, some bytes as
    octal (\\ddd), the rest as they are"""
    o = bytearray(b'(')
    for k, c in enumerate(b):
        if c in b'()\\':
            o += b'\\' + bytes([c])
        elif c == 13:
            o += b'\\r'
        elif c == 10:
            o += b'\\n'
        elif c < 32 or (c >= 127 and k % 3 == 0):
            o += b'\\%03o' % c
        else:
            o.append(c)
    return bytes(o + b')')


def strings(body, f, hexs):
    """the strings of an object's text through f (written again as hex
    strings when hexs, else as literal ones)"""
    out = bytearray()
    i = 0
    esc_ = {ord('n'): 10, ord('r'): 13, ord('t'): 9, ord('b'): 8, ord('f'): 12}
    while i < len(body):
        c = body[i]
        if c == ord('('):
            depth, j, s = 1, i + 1, bytearray()
            while True:
                ch = body[j]
                if ch == ord('\\'):
                    e = body[j + 1]
                    j += 2
                    if e in esc_:
                        s.append(esc_[e])
                    elif 48 <= e <= 55:
                        v, k = e - 48, 1
                        while k < 3 and 48 <= body[j] <= 55:
                            v, j, k = v * 8 + body[j] - 48, j + 1, k + 1
                        s.append(v & 255)
                    elif e not in (10, 13):
                        s.append(e)
                    continue
                if ch == ord('('):
                    depth += 1
                elif ch == ord(')'):
                    depth -= 1
                    if not depth:
                        break
                s.append(ch)
                j += 1
            e = f(bytes(s))
            out += b'<' + e.hex().encode() + b'>' if hexs else lit(e)
            i = j + 1
        elif c == ord('<') and body[i + 1:i + 2] != b'<':
            j = body.index(b'>', i)
            e = f(bytes.fromhex(body[i + 1:j].decode()))
            out += b'<' + e.hex().encode() + b'>' if hexs else lit(e)
            i = j + 1
        elif c == ord('<'):
            out += b'<<'
            i += 2
        else:
            out.append(c)
            i += 1
    return bytes(out)


def enc_write(p, sec, path, plain=()):
    """p's objects encrypted (those in plain left as they are: a metadata
    stream that is not encrypted), the /Encrypt dictionary, the /ID"""
    q = Pdf()
    q.gen = dict(getattr(p, 'gen', {}))
    for n, body in p.objs.items():
        g = q.gen.get(n, 0)
        f = (lambda n_, g_: lambda s: sec.enc(n_, g_, s))(n, g)
        k = body.find(b'stream\n')
        if n in plain:
            q.objs[n] = body
        elif k >= 0 and body.endswith(b'\nendstream'):
            data = sec.enc(n, g, body[k + 7:-10])
            d = re.sub(rb'/Length \d+', b'/Length %d' % len(data), body[:k])
            q.objs[n] = strings(d, f, n % 2) + b'stream\n' + data + b'\nendstream'
        else:
            q.objs[n] = strings(body, f, n % 2)
    e = max(p.objs) + 1
    q.add(e, sec.dict())
    q.write(path, trailer_extra=' /Encrypt %d 0 R /ID [<%s> <%s>]' % (e, sec.id.hex(), sec.id.hex()))


PLN = ['Aogonek', 'aogonek', 'Cacute', 'cacute', 'Eogonek', 'eogonek', 'Lslash', 'lslash', 'Nacute',
       'nacute', 'Oacute', 'oacute', 'Sacute', 'sacute', 'Zacute', 'zacute', 'Zdotaccent', 'zdotaccent']
PLC = dict(zip('ĄąĆćĘęŁłŃńÓóŚśŹźŻż', range(128, 146)))


def pl(s):
    """a line in Polish for the font F2 (its Differences at 128-145)"""
    b = bytes(PLC[c] if c in PLC else ord(c) for c in s)
    return b'(' + b.replace(b'\\', b'\\\\').replace(b'(', b'\\(').replace(b')', b'\\)') + b')'


def doc(pages, cat='', flate=(), gen=None):
    """pages: each a list of (font, line); objects 1 the catalog (cat added),
    2 the pages, 3 Helvetica (WinAnsi), 4 Helvetica with Polish letters, 5
    its encoding, page k 100 + 2k, its content 101 + 2k (Flate when k in
    flate); gen: {object: its generation}"""
    p = Pdf()
    p.gen = dict(gen or {})
    p.add(1, '<< /Type /Catalog /Pages 2 0 R%s >>' % cat)
    p.add(2, '<< /Type /Pages /Kids [%s] /Count %d >>' % (' '.join('%d %d R' % (100 + 2 * k, p.gen.get(100 + 2 * k, 0))
                                                                for k in range(len(pages))), len(pages)))
    p.add(3, HELV)
    p.add(4, '<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding 5 0 R >>')
    p.add(5, '<< /Type /Encoding /BaseEncoding /WinAnsiEncoding /Differences [128 %s] >>'
          % ' '.join('/' + n for n in PLN))
    for k, lines in enumerate(pages):
        c = b''
        y = 740
        for f, t in lines:
            s = pl(t) if f == 2 else b'(' + esc(t).encode('latin-1') + b')'
            c += b'BT /F%d %d Tf 72 %d Td %s Tj ET\n' % (f, 16 if y == 740 else 11, y, s)
            y -= 24 if y == 740 else 14
        n = 100 + 2 * k
        p.add(n, '<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /Font << /F1 3 0 R '
                 '/F2 4 0 R >> >> /Contents %d %d R >>' % (n + 1, p.gen.get(n + 1, 0)))
        p.stream(n + 1, c, flate=k in flate)
    return p


def page_ref(p, k):
    return '%d %d R' % (100 + 2 * k, getattr(p, 'gen', {}).get(100 + 2 * k, 0))


def utf16(s):
    return '<FEFF%s>' % s.encode('utf-16-be').hex().upper()


def rc4_40(path):
    """RC4 with a key of 40 bits (R2): two pages, the second Flate"""
    p = doc([[(1, 'Encrypted with RC4, 40 bits'), (1, 'This file has an owner password and an empty user'),
              (1, 'password, so it opens without one: its streams are decrypted first.'),
              (2, 'Zażółć gęślą jaźń: szyfrowanie RC4.')],
             [(1, 'Page two'), (1, 'A Flate stream, decrypted and then inflated.'),
              (2, 'Łódź, Kraków, Gdańsk i Poznań.')]], flate=(1,))
    enc_write(p, Sec(2), path)


def rc4_128(path):
    """RC4 with 128 bits (R3), and the contents: titles in PDFDocEncoding,
    named destinations in a name tree (its keys encrypted too; a node whose
    /Limits hold none of the names wanted)"""
    pages = [[(1, 'Chapter %d' % (k + 1)), (1, 'The text of page %d, encrypted with RC4 and a key of 128 bits.' % (k + 1)),
              (2, 'Strona %d: żółw, źdźbło, łąka.' % (k + 1))] for k in range(4)]
    p = doc(pages, cat=' /Outlines 20 0 R /Names << /Dests 30 0 R >>', flate=(0, 2))
    p.add(20, '<< /Type /Outlines /First 21 0 R /Last 23 0 R /Count 4 >>')
    p.add(21, b'<< /Title (Rozdzia\\233 1: \\225\\363dka) /Dest (chapter.1) /Parent 20 0 R /Next 22 0 R '
              b'/First 24 0 R /Last 24 0 R /Count 1 >>')
    p.add(24, '<< /Title (1.1 The first section) /Dest (section.1) /Parent 21 0 R >>')
    p.add(22, '<< /Title (Chapter 2 \\(two\\)) /Dest (chapter.2) /Parent 20 0 R /Prev 21 0 R /Next 23 0 R >>')
    p.add(23, '<< /Title (Section 2) /A << /S /GoTo /D (section.2) >> /Parent 20 0 R /Prev 22 0 R >>')
    p.add(30, '<< /Kids [31 0 R 32 0 R 35 0 R] >>')
    p.add(31, '<< /Limits [(chapter.1) (chapter.2)] /Names [(chapter.1) [%s /Fit] (chapter.2) 33 0 R] >>'
          % page_ref(p, 0))
    p.add(33, '[%s /XYZ 0 842 0]' % page_ref(p, 1))
    p.add(32, '<< /Limits [(section.1) (section.2)] /Names [(section.1) << /D [%s /Fit] >> (section.2) 34 0 R] >>'
          % page_ref(p, 2))
    p.add(34, '<< /D [%s /Fit] >>' % page_ref(p, 3))
    p.add(35, '<< /Limits [(table.1) (table.9)] /Kids [36 0 R] >>')
    p.add(36, '<< /Limits [(table.1) (table.9)] /Names [(table.1) [%s /Fit]] >>' % page_ref(p, 0))
    enc_write(p, Sec(3), path)


def aes128(path):
    """AES-128 (V4, AESV2): titles in UTF-16BE (Polish), the metadata not
    encrypted (/EncryptMetadata false), an object of generation 1, a long
    stream (several of the reader's 240-byte steps), one of a length that
    is 16's multiple, one shorter than a block, ASCII85 and Flate"""
    long_ = [(1, 'Line %02d of a long stream that is not compressed, so it takes many steps.' % i)
             for i in range(40)]
    pages = [[(1, 'AES-128')] + long_[:30],
             [(1, 'Page two'), (2, 'Zażółć gęślą jaźń, łódź i pszczoły.'), (1, 'Its stream is ASCII85 and Flate.')],
             [(1, 'Page three'), (1, 'Its stream has an object of generation 1.')]]
    p = doc(pages, cat=' /Outlines 20 0 R /Metadata 40 0 R', gen={105: 1})
    # page 1: its stream padded to a multiple of 16, a second stream of 4 bytes
    c = p.objs[101]
    k = c.find(b'stream\n')
    data = c[k + 7:-10]
    data += b' ' * (-len(data) % 16)
    p.add(101, b'<< /Length %d >>\nstream\n' % len(data) + data + b'\nendstream')
    p.objs[100] = p.objs[100].replace(b'/Contents 101 0 R', b'/Contents [101 0 R 16 0 R]')
    p.stream(16, b'q Q\n')
    # page 2: ASCII85 then Flate
    c = p.objs[103]
    k = c.find(b'stream\n')
    a85 = base64.a85encode(zlib.compress(c[k + 7:-10], 9), wrapcol=72) + b'~>'
    p.add(103, b'<< /Length %d /Filter [/ASCII85Decode /FlateDecode] >>\nstream\n' % len(a85) + a85 + b'\nendstream')
    p.stream(40, b'<x:xmpmeta xmlns:x="adobe:ns:meta/"></x:xmpmeta>', extra=' /Type /Metadata /Subtype /XML')
    p.add(20, '<< /Type /Outlines /First 21 0 R /Last 22 0 R /Count 3 >>')
    p.add(21, '<< /Title %s /Dest [%s /Fit] /Parent 20 0 R /Next 22 0 R >>' % (utf16('Wstęp'), page_ref(p, 0)))
    p.add(22, '<< /Title %s /Dest [%s /Fit] /Parent 20 0 R /Prev 21 0 R /First 23 0 R /Last 23 0 R >>'
          % (utf16('Zażółć gęślą jaźń'), page_ref(p, 1)))
    p.add(23, '<< /Title %s /Dest [%s /Fit] /Parent 22 0 R >>' % (utf16('Ostatnia strona – „cytat”'), page_ref(p, 2)))
    enc_write(p, Sec(4, aes=True, meta=False), path, plain=(40,))


def outline(path):
    """the contents without encryption: levels (deeper than shown), /Dest
    arrays, a GoTo action inline and as an object, a name (PDF 1.1's
    /Dests), a destination object, a title as a string object, UTF-16BE
    and PDFDocEncoding (octal escapes), an item with no page (a URI)"""
    pages = [[(1, 'Part %d' % (k + 1)), (1, 'The text of page %d of the outline test.' % (k + 1))]
             for k in range(6)]
    p = doc(pages, cat=' /Outlines 20 0 R /Dests 50 0 R /PageMode /UseOutlines')
    p.add(20, '<< /Type /Outlines /First 21 0 R /Last 27 0 R /Count 6 >>')
    p.add(21, '<< /Title %s /Dest [%s /XYZ 0 842 0] /Parent 20 0 R /Next 22 0 R /First 23 0 R /Last 24 0 R '
              '/Count 2 >>' % (utf16('Wstęp — introduction'), page_ref(p, 0)))
    p.add(23, '<< /Title (1.1 Zakres) /Dest [%s /Fit] /Parent 21 0 R /Next 24 0 R >>' % page_ref(p, 0))
    p.add(24, b'<< /Title (1.2 \\225\\363dka i \\215wiatr\\216 \\205) /A << /S /GoTo /D [%s /Fit] >> '
              b'/Parent 21 0 R /Prev 23 0 R >>' % page_ref(p, 1).encode())
    p.add(22, '<< /Title (Rozdzia\\233 2) /Dest /chap3 /Parent 20 0 R /Prev 21 0 R /Next 25 0 R /First 26 0 R '
              '/Last 28 0 R /Count -2 >>')
    p.add(26, '<< /Title (2.1 An action object) /A 41 0 R /Parent 22 0 R /Next 28 0 R >>')
    p.add(28, '<< /Title 42 0 R /Dest 43 0 R /Parent 22 0 R /Prev 26 0 R >>')
    p.add(25, '<< /Title (A web link) /A << /S /URI /URI (http://example.com/) >> /Parent 20 0 R /Prev 22 0 R '
              '/Next 27 0 R >>')
    p.add(27, '<< /Title (Deep) /Dest [%s /Fit] /Parent 20 0 R /Prev 25 0 R /First 60 0 R /Last 60 0 R >>'
          % page_ref(p, 5))
    for d in range(9):                  # (levels 2 to 10)
        p.add(60 + d, '<< /Title (Level %d) /Dest [%s /Fit] /Parent %d 0 R%s >>'
              % (d + 2, page_ref(p, 5), 27 if not d else 59 + d, ' /First %d 0 R /Last %d 0 R' % (61 + d, 61 + d)
                 if d < 8 else ''))
    p.add(41, '<< /S /GoTo /D [%s /XYZ null null null] >>' % page_ref(p, 3))
    p.add(42, '(A title that is a string object)')
    p.add(43, '[%s /FitH 800]' % page_ref(p, 4))
    p.add(50, '<< /chap3 [%s /Fit] >>' % page_ref(p, 2))
    p.write(path)


def aesobj(path, outlinepath):
    """the outline test through qpdf: object streams (the items' strings
    not encrypted on their own), a cross-reference stream, AES-128 and an
    empty user password (when qpdf is there: else the folder's file)"""
    if shutil.which('qpdf'):
        subprocess.run(['qpdf', '--static-id', '--object-streams=generate', '--encrypt', '', 'owner', '128',
                        '--use-aes=y', '--', outlinepath, path], check=True)


def aes256(path):
    """AES-256 (V5, R6): refused (its key is not made here: the file's
    dictionary is enough)"""
    p = Pdf()
    p.add(1, '<< /Type /Catalog /Pages 2 0 R >>')
    p.add(2, '<< /Type /Pages /Kids [] /Count 0 >>')
    p.add(3, '<< /Filter /Standard /V 5 /R 6 /Length 256 /CF << /StdCF << /AuthEvent /DocOpen /CFM /AESV3 '
             '/Length 32 >> >> /StmF /StdCF /StrF /StdCF /O <%s> /U <%s> /OE <%s> /UE <%s> /Perms <%s> /P -3904 >>'
          % ('00' * 48, '00' * 48, '00' * 32, '00' * 32, '00' * 16))
    p.write(path, trailer_extra=' /Encrypt 3 0 R /ID [<%s> <%s>]' % ('11' * 16, '11' * 16))


STAGE3 = ('rc4.pdf', 'rc4x.pdf', 'aes.pdf', 'outline.pdf', 'aesobj.pdf', 'aes256.pdf')


def main():
    d = sys.argv[1]
    os.makedirs(d, exist_ok=True)
    j = lambda n: os.path.join(d, n)  # noqa: E731
    if sys.argv[2:] == ['stage3']:      # (only stage 3's: the others' tools write new IDs each time)
        rc4_40(j('rc4.pdf'))
        rc4_128(j('rc4x.pdf'))
        aes128(j('aes.pdf'))
        outline(j('outline.pdf'))
        aesobj(j('aesobj.pdf'), j('outline.pdf'))
        aes256(j('aes256.pdf'))
        return
    plain(j('plain.pdf'))
    flate(j('flate.pdf'))
    polish(j('polish.pdf'))
    book(j('book.pdf'))
    repair(j('repair.pdf'))
    scanned(j('scanned.pdf'))
    encrypted(j('encrypted.pdf'), j('plain.pdf'))
    objstm(j('objstm.pdf'), j('flate.pdf'))
    open(j('notpdf.pdf'), 'w').write('This is a plain text file with a .pdf name.\n')
    xrefstm(j('xrefstm.pdf'))
    hybrid(j('hybrid.pdf'))
    type0(j('type0.pdf'))
    filters(j('filters.pdf'))
    toc(j('toc.pdf'))
    office(j('office.pdf'))
    web(j('web.pdf'))
    rc4_40(j('rc4.pdf'))
    rc4_128(j('rc4x.pdf'))
    aes128(j('aes.pdf'))
    outline(j('outline.pdf'))
    aesobj(j('aesobj.pdf'), j('outline.pdf'))
    aes256(j('aes256.pdf'))


if __name__ == '__main__':
    main()
