#!/usr/bin/env python3
"""Gate web (DECISIONS V414, V470-V474): a picture as the modem's optional
firmware makes it (veranda-zimodem's AT+VPIC), for tests/web_look.py: its
file through the firmware's own conversion built for the PC
(veranda-zimodem/host/vpic, VPIC_HOST: the same C as the ESP32's, so the
same bytes), with the numbers Veranda Web asks for (apps/web/mpic.s) and
the memory the gate's modem stand-in gives it (the host's default: the
firmware's pool less the file). The reply's tiles and colours as
tests/web_picmodel.py's picture() gives them.

VPIC 1.1 (V470-V474): a page's picture asked with its palette rows
(PAGE + ",n": the reply's form 2, each tile's palette), the full view in
the canvas (VIEW8: T8, one byte a pixel; view8()).

MIT licence (see LICENSE)."""
import os
import struct
import subprocess
import tempfile
import zlib

PAGE = '368,512,912,15,T4,FFF,R'           # (V468: 512 high at most)
VIEW = '624,408,912,15,T4,FFF,S'
VIEW8 = '320,240,0,236,T8,FFF,S,223'       # (V473: 1.1's view, the canvas)


def host():
    v = os.environ.get('VPIC_HOST') or os.path.expanduser('~/Projects/veranda-zimodem/host/vpic')
    if not os.path.exists(v):
        raise RuntimeError('no vpic host program at %s (VPIC_HOST)' % v)
    return v


def convert(d, params):
    """the modem's reply to the picture d (bytes) asked with params"""
    with tempfile.NamedTemporaryFile(suffix='.pic', delete=False) as f:
        f.write(d)
        name = f.name
    try:
        r = subprocess.run([host(), 'convert', name, params, '-s', '200'], capture_output=True)
    finally:
        os.unlink(name)
    return r.stdout


def reply(d, view=False, nq=0):
    """(nq: 1.1's palette rows asked, 0 1.0's question)"""
    return convert(d, VIEW if view else PAGE + (',%d' % nq if nq else ''))


def parse(r):
    """the reply's fields (vpic.h; form 2's too); its palettes (each 15
    colours (r, g, b) by entry 1-15), each tile's palette, its tiles' bytes;
    whether its CRC is right"""
    u16 = lambda o: struct.unpack('<H', r[o:o + 2])[0]
    h = dict(v=r[2], st=r[3], kind=r[4], flags=r[5], sw=u16(6), sh=u16(8), ow=u16(10), oh=u16(12), tw=r[14], th=r[15],
             n=r[16], npal=r[17] if r[2] == 2 else 1, http=u16(18), bytes=struct.unpack('<I', r[20:24])[0],
             tiles=struct.unpack('<I', r[24:28])[0], form=r[30] if r[2] == 2 else 4)
    crc_ok = len(r) >= 66 + h['tiles'] and struct.unpack('<I', r[62 + h['tiles']:66 + h['tiles']])[0] == (
        zlib.crc32(r[:62 + h['tiles']]) & 0xFFFFFFFF)

    def cols(b):
        out = [None]
        for i in range(15):
            gb, rr = b[2 * i], b[2 * i + 1]
            out.append(((rr & 15) * 17, (gb >> 4) * 17, (gb & 15) * 17))
        return out
    d = r[62:62 + h['tiles']]
    pals = [cols(r[32:62])]
    grp = [0] * (h['tw'] * h['th'])
    if h['v'] == 2 and h['form'] == 4 and h['st'] == 0:
        o = 0
        for _ in range(h['npal'] - 1):
            pals.append(cols(d[o:o + 30]))
            o += 30
        grp = list(d[o:o + h['tw'] * h['th']])
        d = d[o + h['tw'] * h['th']:]
    return h, pals, grp, d, crc_ok


def picture(d, view=False, nq=0):
    """(kind, pw, ph, ow, oh, tiles: {(tx, ty): 8 rows of 8 (r, g, b) or None}), as web_picmodel.picture"""
    h, pals, grp, t, crc_ok = parse(reply(d, view, nq))
    assert h['st'] == 0 and crc_ok, 'the modem\'s conversion failed: %s' % h
    tiles = {}
    i = 0
    for ty in range(h['th']):
        for tx in range(h['tw']):
            pal = pals[grp[ty * h['tw'] + tx]]
            rows = []
            for y in range(8):
                row = []
                for x in range(4):
                    b = t[i]
                    i += 1
                    for v in (b >> 4, b & 15):
                        row.append(pal[v] if v else None)
                rows.append(row)
            tiles[(tx, ty)] = rows
    return h['kind'], h['sw'], h['sh'], h['ow'], h['oh'], tiles


def view8(d):
    """(V473) the full view in the canvas: (the 76,800 pixels' bytes, the
    palette entries it sets {entry: VERA's two bytes}, the header)"""
    r = convert(d, VIEW8)
    h, _, _, data, crc_ok = parse(r)
    assert h['st'] == 0 and crc_ok and h['form'] == 8, 'the modem\'s T8 conversion failed: %s' % h
    n = h['n']
    ent = {}
    for c in range(n):
        ent[16 if c == 0 else 20 + c] = data[2 * c:2 * c + 2]
    return data[2 * n:], ent, h
