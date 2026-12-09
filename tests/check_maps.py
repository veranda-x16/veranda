#!/usr/bin/env python3
"""Gate maps (DECISIONS V449): a session of Veranda Maps' test build checked.

usage: check_maps.py <session folder> <level> <screenshots folder> [names...]

  level   x16 (stock Zimodem: the X16's own decoder), vpic10, vpic11 (the
          modem's firmware, VPIC 1.0 or 1.1), cache (every tile from the
          cache: no tile asked for), none (no modem)

Every shot (SHOTnn.RAW) is made again by tests/maps_model.py and compared
byte for byte: the canvas (the bars, the scale, the map's tiles through the
palette's entries as the session's log says they were given out, a
panel), the palette entries in use, and the 1 bpp screen's attribution
line and scale text. Each tile file in the cache is its tile's indices and
colours. The stand-in server's log: every tile asked for was in a view
(no tile beyond the view), none twice, the User-Agent (the program's, or
the modem's with its firmware), a second at least between searches.
Screenshots: <names[i]>.png for shot i (else shot-nn.png).
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import maps_model as M  # noqa: E402

UA_X16 = 'VerandaMaps/1.0 (Commander X16)'
UA_MODEM = 'VerandaWeb/1.0 (Commander X16; pictures by the modem)'
STYLE = {0: 'osm', 1: 'topo', 2: 'osm'}


def fail(msg):
    print('FAIL  ' + msg)
    sys.exit(1)


def parse(R):
    ev = []
    for l in open(os.path.join(R, 'log.txt'), encoding='latin-1'):
        i = l.find('MAPS ')
        if i < 0:
            continue
        ev.append(l[i:].rstrip('\n'))
    return ev


def geo():
    """geo.c's integer steps (the model's) against the floating-point Web Mercator"""
    import math
    worst = w60 = 0
    for i in range(-700, 701, 7):
        lat = i / 10 + 0.0123
        e = int(round(lat * 1e7))
        y = M.ywork(e)
        f = (1 - math.log(math.tan(math.pi / 4 + math.radians(e / 1e7) / 2)) / math.pi) / 2 * (1 << 27)
        worst = max(worst, abs(y - f))
        if abs(lat) <= 60:
            w60 = max(w60, abs(y - f))
        back = M.back(y)
        if abs(M.ywork(back) - y) > 1:
            fail('latitude %.7f: back from its pixel %.7f, a pixel %d' % (e / 1e7, back / 1e7, M.ywork(back)))
    if worst > 1.5:
        fail('a latitude\'s pixel %.2f off at zoom 19 (%.2f to 70 degrees)' % (w60, worst))
    for lon in (-179.9999, -122.4194, 0, 21.0122, 179.9999):
        e = int(round(lon * 1e7))
        x = M.xwork(e)
        f = (e / 1e7 + 180) / 360 * (1 << 27)
        if abs(x - f) > 1:
            fail('longitude %f: %d, not %.1f' % (lon, x, f))
    px, txt = M.scale(12, M.ywork(522297000) >> 7)
    print('ok    geo.c\'s steps: latitudes to 60 degrees within %.2f pixel at zoom 19 (%.2f to 70), back to the same pixel within one; '
          'longitudes exact; the scale at Warsaw, zoom 12: %d pixels for %s' % (w60, worst, px, txt))


def age(d, z, x, y, days):
    """the cache file's date made days older"""
    import datetime
    t = datetime.date.today()
    yy = t.year % 100
    md = [0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334]
    n = yy * 365 + (yy + 3) // 4 + md[t.month - 1] + t.day - 1 + (1 if t.month > 2 and yy % 4 == 0 else 0)
    f = os.path.join(d, 'o%d-%d-%d.vmt' % (z, x, y))
    b = bytearray(open(f, 'rb').read())
    v = n - days
    b[14], b[15] = v & 255, v >> 8
    open(f, 'wb').write(b)
    print('      %s made %d days old' % (os.path.basename(f), days))


def main():
    if sys.argv[1] == '--geo':
        return geo()
    if sys.argv[1] == '--age':
        return age(sys.argv[2], *map(int, sys.argv[3:7]))
    R, level, out = sys.argv[1], sys.argv[2], sys.argv[3]
    names = sys.argv[4:]
    os.makedirs(out, exist_ok=True)
    ev = parse(R)
    sent = os.path.join(R, 'srv', 'sent')
    cdir = os.path.join(R, 'VERANDA', '.SYSTEM', 'MAPS')
    pal = M.Palette()
    pal.reset()
    tiles = {}
    bystyle = {}
    srv = 0
    shots = []
    lives = set()
    nshot = 0
    bad = 0
    srcs = set()
    times = []
    cur = None

    def tile_of(z, x, y, src=None):
        st = STYLE[srv]
        f = os.path.join(sent, '%s-%d-%d-%d.png' % (st, z, x, y))
        if src is None:                 # (drawn from the cache: its file)
            n = os.path.join(cdir, '%s%d-%d-%d.vmt' % ('otc'[srv], z, x, y))
            h, p, u, idx = M.vmt(n)
            return idx, p, u
        b = open(f, 'rb').read()
        if src == 0:
            return M.x16_tile(b)
        return M.vpic_tile(b, src)

    for e in ev:
        w = e.split()
        if w[1] == 'GOT':
            z, x, y, src, srv = map(int, w[2:7])
            tiles[(z, x, y)] = tile_of(z, x, y, src)
            bystyle[(STYLE[srv], z, x, y)] = (tiles[(z, x, y)], src)
            srcs.add(src)
        elif w[1] == 'LUT':
            z, x, y, srv = map(int, w[2:6])
            b = bystyle.get((STYLE[srv], z, x, y))
            tiles[(z, x, y)] = b[0] if b else tile_of(z, x, y)
            t = tiles[(z, x, y)]
            pal.make((z, x, y), t[1], t[2])
        elif w[1] == 'DROP':
            pal.free(tuple(map(int, w[2:5])))
        elif w[1] == 'PALRESET':
            pal.reset()
        elif w[1] == 'TIME':
            times.append((w[2], int(w[3], 16)))
        elif w[1] == 'SHOT':
            n, z, cx, cy, vx, vy, srv, pnl, sel, pn = map(int, w[2:12])
            cur = dict(n=n, z=z, cx=cx, cy=cy, vx=vx, vy=vy, srv=srv, panel=pnl, sel=sel, pn=pn, live=[])
            shots.append(cur)
            # the expected screen: the luts as they are now
            cur['luts'] = {k: (list(v[0]), set(v[1])) for k, v in pal.luts.items()}
            cur['vera'] = dict(pal.vera)
            cur['tiles'] = dict(tiles)      # (a tile of another map may come later under the same numbers)
            cur['gref'] = list(pal.gref)
        elif w[1] == 'LIVE' and cur is not None:
            i, st, lut, tx, ty = map(int, w[2:7])
            cur['live'].append((st, lut, tx, ty))
            lives.add((cur['z'], tx, ty))
        elif w[1] == 'TEXT' and cur is not None:
            cur['text'] = e[10:]

    if not shots:
        fail('%s: no shots' % R)
    att = {0: b'(c) OpenStreetMap contributors',
           1: b'(c) OpenStreetMap contributors, SRTM, (c) OpenTopoMap CC-BY-SA'}
    for s in shots:
        f = os.path.join(R, 'SHOT%02d.RAW' % s['n'])
        raw = open(f, 'rb').read()
        can, vpal, ink = raw[:76800], raw[76800:77312], raw[77312:86912]
        cv = M.Canvas()
        M.map_tiles(cv, s, s['tiles'], s['luts'])
        px, txt = M.bars(cv, s['z'], s['cy'])
        h = M.panel(cv, s['pn'], s['sel']) if s['panel'] else 0
        diff = [i for i in range(76800) if cv.b[i] != can[i]]
        name = names[s['n']] if s['n'] < len(names) else 'shot-%02d' % s['n']
        M.png(raw, os.path.join(out, name + '.png'))
        if diff:
            y, x = divmod(diff[0], 320)
            print('      shot %d (%s): %d canvas bytes not the model\'s, the first at %d, %d: %d, not %d'
                  % (s['n'], name, len(diff), x, y, can[diff[0]], cv.b[diff[0]]))
            d = bytearray(raw)
            d[:76800] = cv.b
            M.png(bytes(d), os.path.join(out, 'model-' + name + '.png'))
            bad += 1
            continue
        # the palette's entries in use
        for e_ in range(256):
            if (e_ >= M.G_FIRST and s['gref'][e_]) or e_ == M.C_GROUND:
                v = vpal[2 * e_] | (vpal[2 * e_ + 1] & 15) << 8
                if v != s['vera'][e_]:
                    print('      shot %d: palette entry %d %03X, not %03X' % (s['n'], e_, v, s['vera'][e_]))
                    bad += 1
                    break
        # the attribution and the scale's text (the 1 bpp screen)
        want = M.attribution(att[s['srv']])
        got = {(x, y) for y in range(228, 240) for x in range(320) if M.ink_at(ink, x, y)}
        if want != got:
            print('      shot %d: the attribution line is not the model\'s (%d pixels, %d)' % (s['n'], len(got), len(want)))
            bad += 1
        want = M.scale_label(px, txt)
        got = {(x, y) for y in range(217, 228) for x in range(120) if M.ink_at(ink, x, y)}
        if want != got:
            print('      shot %d: the scale\'s text is not the model\'s ("%s")' % (s['n'], txt))
            bad += 1
    print('      %d shots, %d tiles, %d LUTs made; sources %s' % (len(shots), len(tiles), sum(1 for e in ev if ' LUT ' in e), sorted(srcs)))
    if bad:
        fail('%s: %d shots not the model\'s' % (R, bad))

    # the cache's files: each its tile's indices and colours
    nv = 0
    for fn in sorted(os.listdir(cdir)):
        m = re.match(r'([otc])(\d+)-(\d+)-(\d+)\.vmt$', fn)
        if not m:
            continue
        key = ({'o': 'osm', 't': 'topo'}.get(m.group(1)),) + tuple(int(v) for v in m.groups()[1:])
        hdr, p, u, idx = M.vmt(os.path.join(cdir, fn))
        if key in bystyle and bystyle[key][1] == hdr[18]:
            t = bystyle[key][0]
            if t[0] != idx or any(p.get(k, 0) != t[1].get(k, 0) for k in t[2]) or u != t[2]:
                fail('%s: not its tile\'s indices and colours' % fn)
            nv += 1
    print('      %d cache files checked against the model' % nv)

    # the server's log
    log = os.path.join(R, 'srv', 'maps.log')
    asked = []
    searches = []
    for l in open(log):
        t, rest = l.split(' ', 1)
        path, ua, acc = rest.rstrip('\n').split('|')
        m = re.match(r'/(osm|topo)/(\d+)/(\d+)/(\d+)\.png$', path)
        if m:
            asked.append((m.group(1), int(m.group(2)), int(m.group(3)), int(m.group(4)), ua))
        elif path.startswith('/search'):
            searches.append((float(t), ua, path))
    for st, z, x, y, ua in asked:
        if (z, x, y) not in lives:
            fail('tile %s %d/%d/%d asked for but never in view' % (st, z, x, y))
        if level == 'x16' and ua != UA_X16:
            fail('tile asked with User-Agent "%s"' % ua)
        if level in ('vpic10', 'vpic11') and ua not in (UA_MODEM, UA_X16):
            fail('tile asked with User-Agent "%s"' % ua)
    keys = [(a[0], a[1], a[2], a[3]) for a in asked]
    dup = {k for k in keys if keys.count(k) > 1}
    if dup and level != 'stale':
        fail('tiles asked for twice: %s' % sorted(dup)[:4])
    if level == 'cache' and asked:
        fail('the cache session asked for %d tiles' % len(asked))
    for i, (t, ua, p) in enumerate(searches):
        if ua != UA_X16:
            fail('a search with User-Agent "%s"' % ua)
        if i and t - searches[i - 1][0] < 1.0:
            fail('two searches %.2f s apart (Nominatim: a second at least)' % (t - searches[i - 1][0]))
        if 'format=jsonv2' not in p:
            fail('a search not jsonv2: %s' % p)
    print('      the server: %d tiles asked for (all in view, none twice), %d searches' % (len(asked), len(searches)))
    for what, c in times:
        print('      time %-6s %6.2f s' % (what, c / 8e6))
    print('ok    %s: %d screens the model\'s' % (os.path.basename(R), len(shots)))


if __name__ == '__main__':
    main()
