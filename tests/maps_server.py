#!/usr/bin/env python3
"""Gate maps (DECISIONS V449): a stand-in for a tile server and for
Nominatim on localhost, for Veranda Maps' test build. HTTP/1.1 with
Python's socket module only; no real server is contacted.

usage: maps_server.py <folder> [<samples>]   writes <folder>/ready (the port),
                                              its log (maps.log: a line a request:
                                              the time, the path, User-Agent,
                                              Accept), each tile sent as
                                              <folder>/sent/<style>-z-x-y.png

The paths:
  /osm/{z}/{x}/{y}.png    a tile: the sample's (veranda-dist/maps-samples'
                          osm-z-x-y.png, real OpenStreetMap tiles fetched once)
                          when there is one, else one made here (Pillow: land,
                          water, a park, roads, buildings, a label with the
                          tile's numbers, drawn four times larger and made
                          smaller: some 100-200 colours, as OSM's); 404 for
                          the tile (z 14, x mod 7 = 3, y mod 5 = 2)
  /topo/{z}/{x}/{y}.png   another style's tile (always made here)
  /search?q=...           Nominatim's answer: "Warszawa" the sample's
                          (search-warszawa.json) or a made one; "Lodz" three
                          places with Polish names (\\u escapes and raw UTF-8),
                          chunked; anything else []
"""
import io
import json
import os
import socket
import sys
import threading
import time
import urllib.parse

from PIL import Image, ImageDraw

D = SAMPLES = LOG = None
T0 = time.time()

STYLES = {
    'osm': dict(land=(242, 239, 233), water=(170, 211, 223), park=(200, 250, 204), road=(255, 255, 255),
                casing=(190, 180, 170), major=(247, 250, 191), build=(217, 208, 201), text=(40, 40, 50)),
    'topo': dict(land=(245, 241, 222), water=(132, 196, 228), park=(176, 214, 152), road=(250, 250, 250),
                 casing=(120, 110, 100), major=(240, 160, 110), build=(200, 190, 180), text=(60, 50, 40)),
}


def made(style, z, x, y):
    """a tile drawn here, PNG bytes (deterministic: the same tile the same bytes)"""
    c = STYLES[style]
    S = 4
    im = Image.new('RGB', (256 * S, 256 * S), c['land'])
    d = ImageDraw.Draw(im)
    h = (x * 7919 + y * 104729 + z * 31) & 0xFFFF
    # water: a band whose place follows the tiles' numbers
    wy = (h % 200) * S
    d.polygon([(0, wy), (256 * S, wy + 60 * S), (256 * S, wy + 110 * S), (0, wy + 40 * S)], fill=c['water'])
    # a park
    px, py = (h >> 3) % 180 * S, (h >> 5) % 180 * S
    d.ellipse([px, py, px + 70 * S, py + 50 * S], fill=c['park'])
    # buildings
    for i in range(12):
        bx = ((h * (i + 3)) >> 2) % 230 * S
        by = ((h * (i + 7)) >> 4) % 230 * S
        d.rectangle([bx, by, bx + 18 * S, by + 12 * S], fill=c['build'])
    # roads: a grid of white streets with a casing, one major road
    for k in range(0, 256, 64):
        o = (k + h % 37) * S
        d.line([(0, o), (256 * S, o + 20 * S)], fill=c['casing'], width=9 * S // 2)
        d.line([(0, o), (256 * S, o + 20 * S)], fill=c['road'], width=3 * S)
        d.line([(o, 0), (o - 15 * S, 256 * S)], fill=c['casing'], width=9 * S // 2)
        d.line([(o, 0), (o - 15 * S, 256 * S)], fill=c['road'], width=3 * S)
    d.line([(0, 200 * S), (256 * S, 30 * S)], fill=c['casing'], width=7 * S)
    d.line([(0, 200 * S), (256 * S, 30 * S)], fill=c['major'], width=5 * S)
    im = im.resize((256, 256), Image.LANCZOS)
    d = ImageDraw.Draw(im)
    d.text((8, 8), '%d/%d/%d' % (z, x, y), fill=c['text'])
    d.rectangle([0, 0, 255, 255], outline=c['casing'])
    p = im.quantize(colors=180, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    b = io.BytesIO()
    p.save(b, 'PNG', optimize=False)
    return b.getvalue()


def tile(style, z, x, y):
    if style == 'osm' and z == 14 and x % 7 == 3 and y % 5 == 2:
        return None
    f = os.path.join(SAMPLES, '%s-%d-%d-%d.png' % (style, z, x, y)) if SAMPLES else None
    if f and os.path.exists(f):
        return open(f, 'rb').read()
    return made(style, z, x, y)


LODZ = ('[{"place_id":1,"licence":"Data \\u00a9 OpenStreetMap contributors, ODbL 1.0.","lat":"51.7687323",'
        '"lon":"19.4569911","display_name":"\\u0141\\u00f3d\\u017a, wojew\\u00f3dztwo \\u0142\\u00f3dzkie, Polska",'
        '"boundingbox":["51.6862","51.8599","19.3205","19.6399"],"name":"\\u0141\\u00f3d\\u017a"},'
        '{"place_id":2,"lat":"51.7576","lon":"19.4307","display_name":"' + 'Łódź Kaliska, Łódź, Polska' + '",'
        '"boundingbox":["51.7556","51.7596","19.4277","19.4337"],"class":"railway"},'
        '{"place_id":3,"lat":"40.7614","lon":"-74.1652","display_name":"Lodz Street, Newark, New Jersey, \\"USA\\"",'
        '"boundingbox":["40.7600","40.7628","-74.1690","-74.1614"],"importance":0.1}]')


def search(q):
    if q == 'Warszawa' and SAMPLES and os.path.exists(os.path.join(SAMPLES, 'search-warszawa.json')):
        return open(os.path.join(SAMPLES, 'search-warszawa.json'), 'rb').read(), False
    if q == 'Warszawa':
        return ('[{"lat":"52.2333742","lon":"21.0711489","display_name":"Warszawa, wojew\\u00f3dztwo mazowieckie, Polska",'
                '"boundingbox":["52.0978497","52.3681531","20.8516882","21.2711512"]}]').encode(), False
    if q == 'Lodz':
        return LODZ.encode('utf-8'), True
    return b'[]', False


def send(c, code, body, ctype, chunked=False):
    h = 'HTTP/1.1 %d %s\r\nContent-Type: %s\r\nServer: maps_server\r\nConnection: close\r\n' % (
        code, 'OK' if code == 200 else 'Not Found', ctype)
    if chunked:
        h += 'Transfer-Encoding: chunked\r\n\r\n'
        out = h.encode()
        for i in range(0, len(body), 100):
            part = body[i:i + 100]
            out += b'%x\r\n' % len(part) + part + b'\r\n'
        out += b'0\r\n\r\n'
    else:
        out = (h + 'Content-Length: %d\r\n\r\n' % len(body)).encode() + body
    c.sendall(out)


def handle(c):
    data = b''
    while b'\r\n\r\n' not in data:
        k = c.recv(4096)
        if not k:
            return
        data += k
    head = data.split(b'\r\n\r\n')[0].decode('latin-1').split('\r\n')
    req = head[0].split(' ')
    hd = {}
    for l in head[1:]:
        if ':' in l:
            a, b = l.split(':', 1)
            hd[a.strip().lower()] = b.strip()
    path = req[1] if len(req) > 1 else '/'
    LOG.write('%.3f %s|%s|%s\n' % (time.time() - T0, path, hd.get('user-agent', ''), hd.get('accept', '')))
    u = urllib.parse.urlsplit(path)
    parts = u.path.strip('/').split('/')
    if len(parts) == 4 and parts[0] in STYLES and parts[3].endswith('.png'):
        z, x, y = int(parts[1]), int(parts[2]), int(parts[3][:-4])
        b = tile(parts[0], z, x, y)
        if b is None:
            send(c, 404, b'no tile', 'text/plain')
            return
        open(os.path.join(D, 'sent', '%s-%d-%d-%d.png' % (parts[0], z, x, y)), 'wb').write(b)
        send(c, 200, b, 'image/png')
        return
    if u.path == '/search':
        q = urllib.parse.parse_qs(u.query).get('q', [''])[0]
        b, ch = search(q)
        send(c, 200, b, 'application/json; charset=utf-8', ch)
        return
    send(c, 404, b'not here', 'text/plain')


def serve(c):
    try:
        c.settimeout(60)
        handle(c)
    except OSError:
        pass
    finally:
        try:
            c.shutdown(socket.SHUT_WR)
            time.sleep(0.2)
        except OSError:
            pass
        c.close()


def main():
    global D, SAMPLES, LOG
    D = sys.argv[1]
    SAMPLES = sys.argv[2] if len(sys.argv) > 2 and os.path.isdir(sys.argv[2]) else None
    os.makedirs(os.path.join(D, 'sent'), exist_ok=True)
    LOG = open(os.path.join(D, 'maps.log'), 'a', buffering=1)
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(('127.0.0.1', 0))
    s.listen(8)
    open(os.path.join(D, 'ready'), 'w').write('%d\n' % s.getsockname()[1])
    while True:
        c, _ = s.accept()
        threading.Thread(target=serve, args=(c,), daemon=True).start()


if __name__ == '__main__':
    if sys.argv[1:2] == ['--tile']:         # (a made tile to a file: --tile style z x y out)
        a = sys.argv[2:]
        open(a[4], 'wb').write(made(a[0], int(a[1]), int(a[2]), int(a[3])))
        sys.exit(0)
    main()
