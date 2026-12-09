#!/usr/bin/env python3
"""Veranda PDF's encoding tables (DECISIONS V552): writes enc.h.

  mkenc.py <enc.h>

For each code 32-255 of PDF's WinAnsiEncoding, StandardEncoding and
MacRomanEncoding, the byte of Veranda's set (ISO-8859-16, DECISIONS V140)
that shows it; and the glyph names a font's /Differences may use (the
Adobe Glyph List's names of every character of the set, of Latin-1, the
quotes, dashes, ligatures ...), sorted, with their bytes. A character the
set lacks: the nearest (its letter without its mark, a quote or dash as
ASCII), or several characters (bytes $80-$8F of a map: multi[], fi, fl
...), or '?'. Also Helvetica's widths (Veranda Write's pdfw.h, the same
author's, MIT) and Times-Roman's for the standard fonts, which carry none.

MIT licence (see LICENSE)."""
import sys
import unicodedata

MULTI = ['fi', 'fl', 'ff', 'ffi', 'ffl', '...', 'TM', '%o', '<<', '>>', 'OE', 'oe', '1/2', '1/4', '3/4', '--']
SPECIAL = {
    0x2018: "'", 0x2019: "'", 0x201A: "'", 0x201B: "'", 0x2039: '<', 0x203A: '>',
    0x201C: '"', 0x201F: '"', 0x2032: "'", 0x2033: '"',
    0x2013: '-', 0x2014: '-', 0x2012: '-', 0x2010: '-', 0x2011: '-', 0x2212: '-', 0x00AD: '-',
    0x2022: '\xb7', 0x2219: '\xb7', 0x25CF: '\xb7', 0x2023: '\xb7',
    0x2026: '...', 0xFB01: 'fi', 0xFB02: 'fl', 0xFB00: 'ff', 0xFB03: 'ffi', 0xFB04: 'ffl',
    0x2122: 'TM', 0x2030: '%o', 0x2020: '+', 0x2021: '+', 0x0192: 'f', 0x02C6: '^', 0x02DC: '~',
    0x2044: '/', 0x2215: '/', 0x0131: 'i', 0x00A0: ' ', 0x2002: ' ', 0x2003: ' ', 0x2009: ' ',
    0x02C7: '?', 0x02D8: '?', 0x02D9: '?', 0x02DA: '?', 0x02DB: '?', 0x02DD: '?',
    0x00BC: '1/4', 0x00BD: '1/2', 0x00BE: '3/4', 0x00D7: 'x', 0x00F7: '/',
    0x00F8: 'o', 0x00D8: 'O', 0x00DE: 'Th', 0x00FE: 'th', 0x00C6: 'AE', 0x00E6: 'ae',
}


def setbyte(u):
    """a Unicode character as a map byte"""
    if u < 0x20:
        return 0
    if 0x20 <= u < 0x7F:
        return u
    try:
        b = chr(u).encode('iso8859_16')[0]
        if b >= 0xA0:
            return b
    except UnicodeEncodeError:
        pass
    s = SPECIAL.get(u)
    if s is None:
        d = unicodedata.normalize('NFKD', chr(u))
        d = ''.join(c for c in d if not unicodedata.combining(c))
        s = d if d and all(0x20 <= ord(c) < 0x7F for c in d) else '?'
    if len(s) == 1:
        return ord(s) if ord(s) < 0x7F else s.encode('iso8859_16')[0]
    if s not in MULTI:
        return ord('?')
    return 0x80 + MULTI.index(s)


STD_HI = {39: 'quoteright', 96: 'quoteleft', 161: 'exclamdown', 162: 'cent', 163: 'sterling', 164: 'fraction',
          165: 'yen', 166: 'florin', 167: 'section', 168: 'currency', 169: 'quotesingle', 170: 'quotedblleft',
          171: 'guillemotleft', 172: 'guilsinglleft', 173: 'guilsinglright', 174: 'fi', 175: 'fl', 177: 'endash',
          178: 'dagger', 179: 'daggerdbl', 180: 'periodcentered', 182: 'paragraph', 183: 'bullet',
          184: 'quotesinglbase', 185: 'quotedblbase', 186: 'quotedblright', 187: 'guillemotright',
          188: 'ellipsis', 189: 'perthousand', 191: 'questiondown', 193: 'grave', 194: 'acute',
          195: 'circumflex', 196: 'tilde', 197: 'macron', 198: 'breve', 199: 'dotaccent', 200: 'dieresis',
          202: 'ring', 203: 'cedilla', 205: 'hungarumlaut', 206: 'ogonek', 207: 'caron', 208: 'emdash',
          225: 'AE', 227: 'ordfeminine', 232: 'Lslash', 233: 'Oslash', 234: 'OE', 235: 'ordmasculine',
          241: 'ae', 245: 'dotlessi', 248: 'lslash', 249: 'oslash', 250: 'oe', 251: 'germandbls'}

# glyph names: the AGL's for ASCII's punctuation, Latin-1's and the rest
NAMED = {
    'space': 0x20, 'exclam': 0x21, 'quotedbl': 0x22, 'numbersign': 0x23, 'dollar': 0x24, 'percent': 0x25,
    'ampersand': 0x26, 'quotesingle': 0x27, 'parenleft': 0x28, 'parenright': 0x29, 'asterisk': 0x2A,
    'plus': 0x2B, 'comma': 0x2C, 'hyphen': 0x2D, 'period': 0x2E, 'slash': 0x2F, 'zero': 0x30, 'one': 0x31,
    'two': 0x32, 'three': 0x33, 'four': 0x34, 'five': 0x35, 'six': 0x36, 'seven': 0x37, 'eight': 0x38,
    'nine': 0x39, 'colon': 0x3A, 'semicolon': 0x3B, 'less': 0x3C, 'equal': 0x3D, 'greater': 0x3E,
    'question': 0x3F, 'at': 0x40, 'bracketleft': 0x5B, 'backslash': 0x5C, 'bracketright': 0x5D,
    'asciicircum': 0x5E, 'underscore': 0x5F, 'grave': 0x60, 'braceleft': 0x7B, 'bar': 0x7C,
    'braceright': 0x7D, 'asciitilde': 0x7E,
    'nbspace': 0xA0, 'exclamdown': 0xA1, 'cent': 0xA2, 'sterling': 0xA3, 'currency': 0xA4, 'yen': 0xA5,
    'brokenbar': 0xA6, 'section': 0xA7, 'dieresis': 0xA8, 'copyright': 0xA9, 'ordfeminine': 0xAA,
    'guillemotleft': 0xAB, 'logicalnot': 0xAC, 'sfthyphen': 0xAD, 'registered': 0xAE, 'macron': 0xAF,
    'degree': 0xB0, 'plusminus': 0xB1, 'twosuperior': 0xB2, 'threesuperior': 0xB3, 'acute': 0xB4,
    'mu': 0xB5, 'paragraph': 0xB6, 'periodcentered': 0xB7, 'cedilla': 0xB8, 'onesuperior': 0xB9,
    'ordmasculine': 0xBA, 'guillemotright': 0xBB, 'onequarter': 0xBC, 'onehalf': 0xBD,
    'threequarters': 0xBE, 'questiondown': 0xBF, 'multiply': 0xD7, 'divide': 0xF7,
    'AE': 0xC6, 'ae': 0xE6, 'OE': 0x152, 'oe': 0x153, 'germandbls': 0xDF, 'Eth': 0xD0, 'eth': 0xF0,
    'Thorn': 0xDE, 'thorn': 0xFE, 'Oslash': 0xD8, 'oslash': 0xF8, 'Dcroat': 0x110, 'dcroat': 0x111,
    'Lslash': 0x141, 'lslash': 0x142, 'dotlessi': 0x131, 'Euro': 0x20AC, 'trademark': 0x2122,
    'quoteleft': 0x2018, 'quoteright': 0x2019, 'quotesinglbase': 0x201A, 'quotedblleft': 0x201C,
    'quotedblright': 0x201D, 'quotedblbase': 0x201E, 'guilsinglleft': 0x2039, 'guilsinglright': 0x203A,
    'endash': 0x2013, 'emdash': 0x2014, 'bullet': 0x2022, 'ellipsis': 0x2026, 'dagger': 0x2020,
    'daggerdbl': 0x2021, 'perthousand': 0x2030, 'florin': 0x192, 'circumflex': 0x2C6, 'tilde': 0x2DC,
    'minus': 0x2212, 'fraction': 0x2044, 'fi': 0xFB01, 'fl': 0xFB02, 'ff': 0xFB00, 'ffi': 0xFB03,
    'ffl': 0xFB04, 'breve': 0x2D8, 'dotaccent': 0x2D9, 'ring': 0x2DA, 'ogonek': 0x2DB,
    'hungarumlaut': 0x2DD, 'caron': 0x2C7, 'Ydieresis': 0x178, 'Scaron': 0x160, 'scaron': 0x161,
    'Zcaron': 0x17D, 'zcaron': 0x17E, 'nobreakspace': 0xA0, 'middot': 0xB7, 'Scedilla': 0x15E,
    'scedilla': 0x15F, 'Tcedilla': 0x162, 'tcedilla': 0x163,
}
for c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz':
    NAMED[c] = ord(c)
MARKS = {'ACUTE': 'acute', 'GRAVE': 'grave', 'CIRCUMFLEX': 'circumflex', 'TILDE': 'tilde',
         'DIAERESIS': 'dieresis', 'RING ABOVE': 'ring', 'CEDILLA': 'cedilla', 'OGONEK': 'ogonek',
         'CARON': 'caron', 'BREVE': 'breve', 'DOT ABOVE': 'dotaccent', 'DOUBLE ACUTE': 'hungarumlaut',
         'COMMA BELOW': 'commaaccent', 'MACRON': 'macron'}
for u in list(range(0xC0, 0x100)) + list(range(0x100, 0x180)) + [0x218, 0x219, 0x21A, 0x21B]:
    try:
        n = unicodedata.name(chr(u))
    except ValueError:
        continue
    parts = n.split(' WITH ')
    if len(parts) != 2 or not parts[0].startswith('LATIN '):
        continue
    w = parts[0].split()
    if w[-2] != 'LETTER' or len(w[-1]) != 1:
        continue
    letter = w[-1] if w[1] == 'CAPITAL' else w[-1].lower()
    mark = MARKS.get(parts[1])
    if mark:
        NAMED.setdefault(letter + mark, u)


def table(dec):
    return [setbyte(dec(c)) for c in range(32, 256)]


def win(c):
    if c in (127, 129, 141, 143, 144, 157):
        return 0x2022
    try:
        return ord(bytes([c]).decode('cp1252'))
    except UnicodeDecodeError:
        return 0x2022


def std(c):
    if c in STD_HI:
        return NAMED[STD_HI[c]]
    return c if c < 127 else 0


def mac(c):
    return ord(bytes([c]).decode('mac_roman')) if c != 127 else 0


def main():
    out = ['/* generated by apps/pdf/mkenc.py: the encodings and glyph names */']

    def arr(name, vals, typ='u8'):
        out.append('static const %s %s[%d] = {' % (typ, name, len(vals)))
        for i in range(0, len(vals), 16):
            out.append('    ' + ', '.join('%d' % v for v in vals[i:i + 16]) + ',')
        out.append('};')
    arr('e_win', table(win))
    arr('e_std', table(std))
    arr('e_mac', table(mac))
    names = sorted(NAMED)
    blob = b''
    offs = []
    for n in names:
        offs.append(len(blob))
        blob += n.encode() + b'\0'
    out.append('#define NNAMES %d' % len(names))
    arr('g_off', offs, 'u16')
    arr('g_byte', [setbyte(NAMED[n]) for n in names])
    out.append('static const char g_names[%d] =' % len(blob))
    for i in range(0, len(names), 8):
        out.append('    "' + ''.join(n + '\\0' for n in names[i:i + 8]) + '"')
    out.append(';')
    # Helvetica's widths (1/250 em) by the set's byte: $20-$7F, $A0-$FF
    helv = [70, 70, 89, 139, 139, 222, 167, 48, 83, 83, 97, 146, 70, 83, 70, 70,
            139, 139, 139, 139, 139, 139, 139, 139, 139, 139, 70, 70, 146, 146, 146, 139,
            254, 167, 167, 181, 181, 167, 153, 195, 181, 70, 125, 167, 139, 208, 181, 195,
            167, 195, 181, 167, 153, 181, 167, 236, 167, 167, 153, 70, 70, 70, 117, 139,
            83, 139, 139, 125, 139, 139, 70, 139, 139, 56, 56, 125, 56, 208, 139, 139,
            139, 139, 83, 125, 70, 139, 125, 181, 125, 125, 125, 84, 65, 84, 146, 0,
            70, 167, 139, 139, 139, 83, 167, 139, 125, 184, 167, 139, 153, 83, 125, 153,
            100, 146, 181, 56, 153, 83, 134, 70, 125, 125, 125, 139, 250, 236, 167, 125,
            167, 167, 167, 167, 167, 181, 250, 181, 167, 167, 167, 167, 70, 70, 70, 70,
            181, 181, 195, 195, 195, 195, 195, 167, 181, 181, 181, 181, 181, 167, 153, 153,
            139, 139, 139, 139, 139, 125, 222, 125, 139, 139, 139, 139, 70, 70, 70, 70,
            139, 139, 139, 139, 139, 139, 139, 125, 139, 139, 139, 139, 139, 139, 70, 125]
    arr('w_helv', helv)
    # Times-Roman's (Adobe's core AFM metrics, free to use; the set's
    # letters with marks the AFM lacks as their letter's)
    times = [63, 83, 102, 125, 125, 208, 195, 45, 83, 83, 125, 141, 63, 83, 63, 70, 125, 125, 125, 125, 125,
             125, 125, 125, 125, 125, 70, 70, 141, 141, 141, 111, 230, 181, 167, 167, 181, 153, 139, 181, 181,
             83, 97, 181, 153, 222, 181, 181, 139, 181, 167, 139, 153, 181, 181, 236, 181, 181, 153, 83, 70, 83,
             117, 125, 83, 111, 125, 111, 125, 111, 83, 125, 125, 70, 70, 125, 70, 195, 125, 125, 125, 125, 83,
             97, 70, 125, 125, 181, 125, 125, 111, 120, 50, 120, 135, 0, 63, 181, 111, 153, 125, 111, 139, 125,
             97, 190, 139, 125, 153, 125, 111, 153, 100, 141, 167, 70, 153, 111, 113, 63, 111, 111, 97, 125, 222,
             181, 181, 111, 181, 181, 181, 181, 181, 167, 222, 167, 153, 153, 153, 153, 83, 83, 83, 83, 181, 181,
             181, 181, 181, 181, 181, 139, 181, 181, 181, 181, 181, 153, 153, 125, 111, 111, 111, 111, 111, 111,
             167, 111, 111, 111, 111, 111, 70, 70, 70, 70, 125, 125, 125, 125, 125, 125, 125, 97, 125, 125, 125,
             125, 125, 111, 70, 125]
    arr('w_times', times)
    open(sys.argv[1], 'w').write('\n'.join(out) + '\n')
    # (the multi-character bytes: font.c's multi[] must agree)
    assert MULTI[0] == 'fi' and MULTI[5] == '...'


if __name__ == '__main__':
    main()
