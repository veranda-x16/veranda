#!/usr/bin/env python3
"""Veranda Web's tables (DECISIONS V341): the named entities, the 8-bit
charsets, the folds of what Veranda's set (ISO-8859-16, V140) lacks.
One source for the program and its model: `mktab.py write` makes
apps/web/tables.h (committed), and tests/check_web.py imports this file.

  python3 -I -B apps/web/mktab.py write      tables.h made again
  python3 -I -B apps/web/mktab.py check      tables.h as this file makes it

MIT licence (see LICENSE)."""
import os
import sys

# the named entities (V341; V461: all of HTML 4's 252 and HTML 5's Latin
# Extended-A letters and common names): three tables, looked up in this
# order (ent.c's three builds): ENT_A (overlay 6: the common ones first,
# then Latin-1, the Polish and the other Latin Extended-A letters), ENT_B
# (overlay 14: HTML 4's Greek, arrows, mathematics and symbols), ENT_C
# (overlay 11: HTML 5's punctuation and symbol names). A name is at most
# 10 letters (html.c's NAMEMAX).
import html.entities as _he
_H5 = {k[:-1]: ord(v) for k, v in _he.html5.items() if k.endswith(';') and len(v) == 1}
_A0 = [
    ('amp', 0x26), ('nbsp', 0xA0), ('quot', 0x22), ('lt', 0x3C), ('gt', 0x3E), ('apos', 0x27), ('copy', 0xA9),
    ('rsquo', 0x2019), ('lsquo', 0x2018), ('rdquo', 0x201D), ('ldquo', 0x201C), ('mdash', 0x2014),
    ('ndash', 0x2013), ('hellip', 0x2026), ('bull', 0x2022), ('middot', 0xB7), ('raquo', 0xBB), ('laquo', 0xAB),
    ('reg', 0xAE), ('trade', 0x2122), ('euro', 0x20AC), ('pound', 0xA3), ('cent', 0xA2), ('yen', 0xA5),
    ('sect', 0xA7), ('para', 0xB6), ('deg', 0xB0), ('plusmn', 0xB1), ('times', 0xD7), ('divide', 0xF7),
    ('shy', 0xAD), ('frac12', 0xBD), ('frac14', 0xBC), ('frac34', 0xBE), ('sup1', 0xB9), ('sup2', 0xB2),
    ('sup3', 0xB3), ('micro', 0xB5), ('iexcl', 0xA1), ('iquest', 0xBF), ('curren', 0xA4), ('brvbar', 0xA6),
    ('uml', 0xA8), ('ordf', 0xAA), ('ordm', 0xBA), ('not', 0xAC), ('macr', 0xAF), ('acute', 0xB4),
    ('cedil', 0xB8), ('sbquo', 0x201A), ('bdquo', 0x201E), ('lsaquo', 0x2039), ('rsaquo', 0x203A),
    ('dagger', 0x2020), ('Dagger', 0x2021), ('permil', 0x2030), ('prime', 0x2032), ('Prime', 0x2033),
    ('ensp', 0x2002), ('emsp', 0x2003), ('thinsp', 0x2009), ('zwnj', 0x200C), ('zwj', 0x200D),
    ('lrm', 0x200E), ('rlm', 0x200F), ('minus', 0x2212), ('larr', 0x2190), ('rarr', 0x2192),
    ('uarr', 0x2191), ('darr', 0x2193), ('harr', 0x2194), ('circ', 0x2C6), ('tilde', 0x2DC),
    ('fnof', 0x192), ('ETH', 0xD0), ('THORN', 0xDE), ('szlig', 0xDF), ('eth', 0xF0), ('thorn', 0xFE),
]
# the letters with an accent's name: Latin-1's, then the Polish ones, then
# the rest of Latin Extended-A (HTML 5's names)
_POL = 'Aogon aogon Cacute cacute Eogon eogon Lstrok lstrok Nacute nacute Sacute sacute Zacute zacute Zdot zdot'
_L1 = [(n, u) for n, u in sorted(_he.name2codepoint.items(), key=lambda e: e[1]) if 0xC0 <= u <= 0xFF]
ENT_A = _A0 + [e for e in _L1 if e[0] not in dict(_A0)]
ENT_A += [(n, _H5[n]) for n in _POL.split()]
ENT_A += [(n, u) for n, u in sorted(_H5.items(), key=lambda e: (e[1], e[0]))
          if 0x100 <= u < 0x180 and len(n) <= 10 and n not in dict(ENT_A) and n not in ('imath', 'kgreen', 'napos')]
ENT_B = [(n, _H5[n]) for n, u in sorted(_he.name2codepoint.items(), key=lambda e: (e[1], e[0]))
         if n not in dict(ENT_A)]  # (HTML 5's code points: lang, rang)
_BN = 94                        # (those past it in overlay 11: its room)
_C5 = ('excl num dollar percnt lpar rpar ast plus comma period sol colon semi equals quest commat lsqb rsqb bsol '
       'lowbar grave lcub rcub verbar vert lbrack rbrack lbrace rbrace half hyphen dash nldr bullet centerdot check '
       'cross star starf phone female male sharp flat copysr AMP LT GT QUOT COPY REG TRADE')
ENT_C = ENT_B[_BN:] + [(n, _H5[n]) for n in _C5.split()]
ENT_B = ENT_B[:_BN]
ENT = ENT_A + ENT_B + ENT_C
assert len(dict(ENT)) == len(ENT)
assert all(n in dict(ENT) for n in _he.name2codepoint)
assert all(_H5[n] == u for n, u in ENT)
# a Greek letter whose capital is 0x20 below it: one entry for both
_GK = {n[0].upper() + n[1:] for n, u in ENT_B if 0x3B1 <= u <= 0x3C9 and dict(ENT_B).get(n[0].upper() + n[1:]) == u - 0x20}
_B1 = [(n, u) for n, u in ENT_B if n not in _GK]
GREEK = {n.lower() for n in _GK}
# the tables' form: a header byte (the name's length, or 0: a letter and an
# accent's name from SFX; in its high nibble the code point's high byte's
# place in PAGES, or 15: a Greek letter, page 3, its capital 0x20 below
# with the name's first letter a capital), the name (or the letter and the
# accent's number), the code point's low byte; $FF ends
SFX = ['acute', 'grave', 'circ', 'uml', 'tilde', 'ring', 'cedil', 'caron', 'ogon', 'macr', 'breve', 'dot', 'strok',
       'dblac', 'slash', 'lig']
PAGES = sorted(set(u >> 8 for _, u in ENT))
assert len(PAGES) < 15


def ent_bytes(lst):
    e = bytearray()
    for n, u in lst:
        assert len(n) <= 10
        pg = (15 if n in GREEK else PAGES.index(u >> 8)) << 4
        if lst is ENT_A and len(n) > 1 and n[1:] in SFX:
            e += bytes([pg, ord(n[0]), SFX.index(n[1:]), u & 255])
        else:
            e += bytes([pg | len(n)]) + n.encode() + bytes([u & 255])
    e.append(0xFF)
    return e


# (without a ";" in text, as HTML 5 still reads them: html.c, the model)
LEGACY = ('amp', 'lt', 'gt', 'quot', 'nbsp', 'copy', 'reg')

# the charsets: 0 UTF-8, 1 windows-1252 (ISO-8859-1 and ASCII read as it, HTML 5's
# rule; the default with none), 2 ISO-8859-2, 3 windows-1250, 4 ISO-8859-16 (the set)
CS_UTF8, CS_W1252, CS_L2, CS_W1250, CS_L16 = range(5)
# (V462) the names WHATWG's Encoding standard gives them, looked up with
# their "-" and "_" left out (cs_norm: "ISO_8859-2", "iso8859-2" and
# "iso88592" are one name)
CSNAMES = [
    ('utf8', CS_UTF8), ('windows1252', CS_W1252), ('iso88591', CS_W1252), ('latin1', CS_W1252),
    ('cp1252', CS_W1252), ('usascii', CS_W1252), ('ascii', CS_W1252), ('iso885915', CS_W1252),
    ('iso88592', CS_L2), ('latin2', CS_L2), ('windows1250', CS_W1250), ('cp1250', CS_W1250),
    ('xcp1250', CS_W1250), ('xcp1252', CS_W1252), ('l1', CS_W1252), ('l2', CS_L2), ('csisolatin1', CS_W1252),
    ('csisolatin2', CS_L2), ('isoir100', CS_W1252), ('isoir101', CS_L2), ('iso88591:1987', CS_W1252),
    ('iso88592:1987', CS_L2), ('cp819', CS_W1252), ('ibm819', CS_W1252), ('ansix3.41968', CS_W1252),
    ('unicode11utf8', CS_UTF8), ('iso885916', CS_L16),
]
CODECS = {CS_W1252: 'cp1252', CS_L2: 'iso8859_2', CS_W1250: 'cp1250'}


def cs_norm(s):
    """a charset's name (lower case) without its "-" and "_" (ent.c's cs_find_o)"""
    return s.replace('-', '').replace('_', '')


def table(cs):
    """bytes $80-$FF of charset cs -> 128 code points: WHATWG's indexes
    (V462): the bytes windows-1252 and windows-1250 leave undefined are the
    C1 control of their value (dropped as text)"""
    t = []
    for b in range(0x80, 0x100):
        try:
            t.append(ord(bytes([b]).decode(CODECS[cs])))
        except UnicodeDecodeError:
            t.append(b)
    return t


# what the set lacks, folded: code point -> the set's bytes (b'' nothing);
# looked up after the set itself (so U+201D and U+201E stay the set's)
FOLD = {
    0x2018: b"'", 0x2019: b"'", 0x201A: b"'", 0x201B: b"'", 0x2032: b"'", 0x2039: b'<', 0x203A: b'>',
    0x201C: b'"', 0x201F: b'"', 0x2033: b'"', 0x00AB: b'\xab', 0x00BB: b'\xbb',
    0x2010: b'-', 0x2011: b'-', 0x2012: b'-', 0x2013: b'-', 0x2014: b'-', 0x2015: b'-', 0x2212: b'-',
    0x2026: b'...', 0x2022: b'\xb7', 0x2023: b'\xb7', 0x25CF: b'\xb7', 0x25E6: b'\xb7', 0x2043: b'-',
    0x2002: b' ', 0x2003: b' ', 0x2009: b' ', 0x2007: b' ', 0x202F: b' ', 0x200A: b' ', 0x3000: b' ',
    0x00AD: b'', 0x200B: b'', 0x200C: b'', 0x200D: b'', 0x200E: b'', 0x200F: b'', 0x2060: b'', 0xFEFF: b'',
    0xFE0F: b'',
    0x2122: b'TM', 0x00AE: b'(R)', 0x00A3: b'GBP', 0x00A5: b'JPY', 0x00A2: b'c', 0x00D7: b'x', 0x00F7: b'/',
    0x00B9: b'1', 0x00B2: b'2', 0x00B3: b'3', 0x00BC: b'1/4', 0x00BD: b'1/2', 0x00BE: b'3/4', 0x00B5: b'u',
    0x2190: b'<-', 0x2192: b'->', 0x2191: b'^', 0x2193: b'v', 0x2194: b'<->', 0x2020: b'+', 0x2021: b'+',
    0x2030: b'%.', 0x02C6: b'^', 0x02DC: b'~', 0x0192: b'f', 0x00A4: b'*', 0x00A6: b'|', 0x00A8: b'"',
    0x00AA: b'a', 0x00BA: b'o', 0x00AC: b'-', 0x00AF: b'-', 0x00B4: b"'", 0x00B8: b',', 0x00A1: b'!',
    0x00BF: b'?',
}
# Latin-1 and Latin Extended-A letters without their accents (U+00C0-017F;
# Veranda Gemini's, V124), when the set has not the letter itself
LATIN = (b"AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy"
         b"AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlLlLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs")
assert len(LATIN) == 0x180 - 0xC0


def setbyte(u):
    """u's byte in the set (vrcs's cs_byte), None when it has none"""
    if u < 0x80:
        return u
    if u < 0xA0:
        return None
    try:
        return chr(u).encode('iso8859_16')[0]
    except UnicodeEncodeError:
        return None


def cp_out(u):
    """a code point (not white space) as the set's bytes, as html.c's cp_out"""
    if u < 0x20 or u == 0x7F or 0x80 <= u < 0xA0:
        return b''
    b = setbyte(u)
    if b is not None:
        return bytes([b])
    if u in FOLD:
        return FOLD[u]
    if 0xC0 <= u < 0x180:
        return LATIN[u - 0xC0:u - 0xC0 + 1]
    return b'?'


def c_bytes(b):
    return ', '.join('0x%02X' % x for x in b)


def make():
    o = ['/* Veranda Web: the tables (DECISIONS V341), made by apps/web/mktab.py: do not edit.',
         '   MIT licence (see LICENSE). */', '']
    # the entities (V461): ENT_A in overlay 6, ENT_B in 14, ENT_C in 11 (ent.c's three builds)
    o.append('#ifdef WEB_ENT')
    o.append('/* the named entities (%d; %d with ENT_B, their capitals besides; %d with ENT_C): a header (the length,'
             % (len(ENT_A), len(_B1), len(ENT_C)))
    o.append('   or 0: a letter and an accent\'s name of ent_sfx; the code point\'s high byte\'s place in ent_hi in')
    o.append('   its high nibble, 15: a Greek letter, its capital too), the name, the code point\'s low byte; $FF ends */')
    for k, lst in enumerate((ENT_A, _B1, ENT_C)):
        e = ent_bytes(lst)
        x = ('', '_b', '_c')[k]
        o.append(('#if !defined(ENT_B) && !defined(ENT_C)', '#elif defined(ENT_B)', '#else')[k])
        o.append('const unsigned char ent_hi%s[%d] = { %s };' % (x, len(PAGES), c_bytes(PAGES)))
        if not k:
            sx = bytearray()
            for y in SFX:
                sx += bytes([len(y)]) + y.encode()
            sx.append(0)
            o.append('const unsigned char ent_sfx[%d] = {' % len(sx))
            for i in range(0, len(sx), 16):
                o.append('    ' + c_bytes(sx[i:i + 16]) + ',')
            o.append('};')
        o.append('const unsigned char ent_tab%s[%d] = {' % (x, len(e)))
        for i in range(0, len(e), 16):
            o.append('    ' + c_bytes(e[i:i + 16]) + ',')
        o.append('};')
    o.append('#endif')
    o.append('#endif')
    o.append('#ifdef WEB_CS')
    leg = bytearray()
    for n in LEGACY:
        leg += bytes([len(n)]) + n.encode()
    leg.append(0)
    o.append('/* the names read without their ";" in text */')
    o.append('static const unsigned char ent_legacy[%d] = { %s };' % (len(leg), c_bytes(leg)))
    o.append('')
    # the 8-bit charsets
    for cs in (CS_W1252, CS_L2, CS_W1250):
        t = table(cs)
        o.append('/* %s: bytes $80-$FF as code points */' % CODECS[cs])
        o.append('static const unsigned int cs_%s[128] = {' % CODECS[cs])
        for i in range(0, 128, 8):
            o.append('    ' + ', '.join('0x%04X' % v for v in t[i:i + 8]) + ',')
        o.append('};')
    o.append('#endif')
    o.append('#ifdef WEB_CSN')
    nb = bytearray()
    for n, cs in CSNAMES:
        nb += bytes([len(n)]) + n.encode() + bytes([cs])
    nb.append(0)
    o.append('/* charset names: the length, the name, its number (CS_*); 0 ends */')
    o.append('static const unsigned char cs_names[%d] = {' % len(nb))
    for i in range(0, len(nb), 16):
        o.append('    ' + c_bytes(nb[i:i + 16]) + ',')
    o.append('};')
    o.append('#endif')
    o.append('')
    o.append('#ifdef WEB_CS')
    # the folds: the code point (low, high), the count, the bytes; a count of 0xFF ends
    f = bytearray()
    for u in sorted(FOLD):
        r = FOLD[u]
        f += bytes([u & 255, u >> 8, len(r)]) + r
    f += b'\0\0\xff'
    o.append('/* the folds (%d): the code point, the count, the set\'s bytes; a count of $FF ends */' % len(FOLD))
    o.append('static const unsigned char fold_tab[%d] = {' % len(f))
    for i in range(0, len(f), 16):
        o.append('    ' + c_bytes(f[i:i + 16]) + ',')
    o.append('};')
    o.append('/* U+00C0-017F without their accents */')
    o.append('static const char fold_latin[%d] = "%s";' % (len(LATIN) + 1, LATIN.decode()))
    o.append('#endif')
    return '\n'.join(o) + '\n'


if __name__ == '__main__':
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tables.h')
    if sys.argv[1:] == ['write']:
        open(path, 'w').write(make())
    elif sys.argv[1:] == ['check']:
        if open(path).read() != make():
            sys.exit('FAIL  apps/web/tables.h is not what mktab.py makes')
        print('ok    apps/web/tables.h is mktab.py\'s')
    else:
        sys.exit(__doc__)
