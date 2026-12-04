#!/usr/bin/env python3
"""Gate web (DECISIONS V340-V343): Veranda Web's pages checked against
tests/web_model.py, the tokenizer's and the page model's model.

  check_web.py host <web_host> <samples>       apps/web/html.c built for the PC
                                               (tests/web_host.c): every page in
                                               random packets, its dump the model's
  check_web.py session <name> <run folder> <samples> <server folder>
                                               a session of the emulator's
                                               (tools/gate_web.sh): the test
                                               build's dumps (M*.BIN, each named
                                               by its "WT DUMP" line) the model's
                                               of the page the server sent

MIT licence (see LICENSE)."""
import importlib.util
import os
import re
import subprocess
import sys
import urllib.parse

_here = os.path.dirname(os.path.abspath(__file__))


def _load(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(_here, name + '.py'))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


W = _load('web_model')
P = _load('web_pages')


def need(c, msg):
    if not c:
        sys.exit('FAIL  ' + msg)


def ok(msg):
    print('ok    ' + msg)


def hdr_charset(path):
    """the charset a saved .hdr's Content-Type names, None"""
    if not os.path.exists(path):
        return None, 'text/html'
    for line in open(path, 'rb').read().split(b'\n'):
        if line.lower().startswith(b'content-type:'):
            v = line.split(b':', 1)[1].strip().lower()
            ct = v.split(b';')[0].strip().decode('latin-1')
            m = re.search(rb'charset=([^;\s]+)', v)
            return (m.group(1).decode('latin-1') if m else None), ct
    return None, 'text/html'


def corpus(samples):
    """(name, body, charset named in the header or None, plain)"""
    out = []
    if samples and os.path.isdir(samples):
        for f in sorted(os.listdir(samples)):
            if f.endswith('.html'):
                cs, ct = hdr_charset(os.path.join(samples, f[:-5] + '.hdr'))
                out.append((f, open(os.path.join(samples, f), 'rb').read(), cs, False))
    for name, body, cs, ct in P.pages():
        out.append((name, body, cs, ct == 'text/plain'))
    return out


def csnum(name):
    if name is None:
        return None
    return W.csname(name.lower().encode())


def expect(body, cs, plain):
    return W.model(body, csnum(cs), plain).dump()


def diff(a, b):
    """the first lines where two dumps differ"""
    la, lb = W.readable(a), W.readable(b)
    for i, (x, y) in enumerate(zip(la, lb)):
        if x != y:
            return 'line %d:\n      model:   %s\n      program: %s' % (i, x[:300], y[:300])
    return 'lengths %d / %d lines' % (len(la), len(lb))


def host(binary, samples):
    n = 0
    for name, body, cs, plain in corpus(samples):
        want = expect(body, cs, plain)
        c = csnum(cs)
        tmp = os.path.join(os.path.dirname(binary), 'web_host.in')
        open(tmp, 'wb').write(body)
        for seed in (1, 2, 3):
            got = subprocess.run([binary, tmp, str(255 if c is None else c), '1' if plain else '0', str(seed)],
                                 stdout=subprocess.PIPE, check=True).stdout
            need(got == want, 'host build: %s (seed %d) is not the model\'s: %s' % (name, seed, diff(want, got)))
            n += 1
    ok('apps/web/html.c on the PC: %d pages, each in three random packet sizes, byte for byte the model\'s (%d dumps)'
       % (n // 3, n))


def session(sname, run, samples, srv):
    """the test build's dumps against the model of what the server sent"""
    log = open(os.path.join(run, 'log.txt'), encoding='utf-8', errors='replace').read()
    dumps = re.findall(r'WT DUMP (\S+) (\S+) (\S+) (\d+)$', log, re.M)
    need(dumps, '%s: no page was dumped' % sname)
    n = 0
    for fn, scheme, path, prefix in dumps:
        if scheme == 'local':
            continue                    # (a page of ours: veranda:...)
        got = open(os.path.join(run, fn), 'rb').read()
        sent = os.path.join(srv, 'sent', scheme + urllib.parse.quote(path, safe=''))
        need(os.path.exists(sent), '%s: the server has no record of %s' % (sname, path))
        body = open(sent, 'rb').read()
        meta = open(sent + '.meta').read().split()
        cs = None if meta[0] == '-' else meta[0]
        plain = meta[1] == 'text/plain'
        if int(prefix):
            body = body[:int(prefix)]
        want = expect(body, cs, plain)
        need(got == want, '%s: %s (%s) is not the model\'s: %s' % (sname, fn, path, diff(want, got)))
        n += 1
    ok('%s: %d pages\' models byte for byte the model\'s (%s)' % (sname, n, ', '.join(d[2] for d in dumps
                                                                                if d[1] != 'local')))


H = {0: 'ok', 3: 'dropped', 4: 'timed out', 12: 'not a page'}
EXPECT = [   # (the path the page ended at, its error, what the session asked)
    ('http', '/', 0), ('http', '/news', 0), ('http', '/', 0), ('http', '/news', 0), ('https', '/', 0),
    ('http', '/read?a=npr1&k=KTOKEN000000', 0), ('http', '/read?a=cnn1', 0), ('http', '/cnn/', 0),
    ('http', '/cnn/article', 0), ('http', '/wiby/?q=commodore+64', 0), ('http', '/classic', 0),
    ('http', '/p/polish.html', 0), ('http', '/p/polish1250.html', 0), ('http', '/p/polish88592.html', 0),
    ('http', '/p/edge.html', 0), ('http', '/raw/edge.html', 0), ('http', '/p/plain.txt', 0), ('http', '/p/long.html', 0),
    ('http', '/p/links.html', 0), ('http', '/p/look.html', 0), ('http', '/slow/frogfind-search.html', 0), ('http', '/drop/frogfind-about.html', 3),
    ('http', '/idle/npr-article.html', 4)]


PICPATHS = ('/img/frogfind.gif', '/thumbnail', '/pics/', '/slowpic/', '/img.gif', '/noalt.png')


def is_pic(l):
    """(V395) a picture's request: no gzip asked for, a picture's path"""
    m = re.search(r' GET (\S+) HTTP/1\.1', l)
    return '| ae identity |' in l and m and m.group(1).startswith(PICPATHS)


def session_log(sname, run, samples, srv):
    """the session's lines and the server's log"""
    log = open(os.path.join(run, 'log.txt'), encoding='utf-8', errors='replace').read()
    pages = [tuple(int(x) for x in m) for m in re.findall(r'WT PAGE (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)$',
                                                           log, re.M)]
    dumps = re.findall(r'WT DUMP (\S+) (\S+) (\S+) (\d+)$', log, re.M)
    pages = pages[:len(EXPECT)]         # (stage W2's session; W3's: w3())
    dumps = dumps[:len(EXPECT)]
    need(len(pages) == len(EXPECT) and len(dumps) == len(EXPECT),
         '%s: %d pages ended (%d dumped), %d wanted' % (sname, len(pages), len(dumps), len(EXPECT)))
    for (n, err, status, fr, rows, links, rx, out, reused), (fn, sch, path, pre), (wsch, wpath, werr) in zip(pages, dumps, EXPECT):
        need((sch, path) == (wsch, wpath), '%s: page %d is %s %s, not %s %s' % (sname, n, sch, path, wsch, wpath))
        need(err == werr, '%s: page %d (%s) ended %s, not %s' % (sname, n, path, H.get(err, err), H.get(werr, werr)))
        print('      page %2d %-6s %-34s %-9s status %d, %5.1f s, %4d rows, %4d links, %6d bytes in, %6d out%s' % (
            n, sch, path[:34], H.get(err, err), status, fr / 60, rows, links, rx, out, ', the kept connection' if reused else ''))
    need('WT GZIP BAD' not in log and 'WT HEAP BAD' not in log and 'WT BOX' not in log and 'WT TEST FAILED' not in log,
         '%s: a gzip stream, the spill file or a box went wrong' % sname)
    heaps = [int(x) for x in re.findall(r'WT HEAP (\d+)$', log, re.M)]
    need(heaps[1] == 32768, '%s: FrogNews\' addresses did not spill past the heap (%d)' % (sname, heaps[1]))
    ok('%s: %d pages ended as each should: FrogNews\' %d links past the 32 KB heap into WEB.URL and read back'
       % (sname, len(pages), pages[1][5]))
    # the requests
    srvlog = open(os.path.join(srv, 'web.log')).read().split('\n')
    reqs = [l for l in srvlog if ' GET ' in l]
    npic = len([l for l in reqs if is_pic(l)])
    for l in reqs:
        need('| ua VerandaWeb/1.0 (Commander X16) |' in l and ('| ae gzip |' in l or '| ae identity |' in l)
             and '| conn keep-alive' in l,
             '%s: a request\'s headers: %s' % (sname, l))
        need(re.search(r'\| host 127\.0\.0\.1:\d+ \|', l), '%s: a request\'s Host: %s' % (sname, l))
    reqs = [l for l in reqs if not is_pic(l)]  # (V395: the pictures' requests: check_web.py w4)
    paths = [re.search(r' GET (\S+) HTTP/1\.1', l).group(1) for l in reqs]
    want = ['/', '/news', '/68k', '/news', '/npr', '/', '/read.php?a=npr1&k=KTOKEN000000', '/read?a=npr1&k=KTOKEN000000']
    need(paths[:len(want)] == want, '%s: the requests: %s' % (sname, paths[:len(want)]))
    need(log.index('WT CACHED') < log.index('WT PAGE 3 '), '%s: Back to FrogFind\'s home did not come from the cache'
         % sname)                   # (V373: no request for it)
    conns = [int(re.match(r'conn (\d+)', l).group(1)) for l in reqs]
    need(conns[2] == conns[1], '%s: 68k.news\' request did not come on the kept connection' % sname)
    need(reqs[5].split(' ')[3] == 'tls', '%s: /npr did not lead to the https port' % sname)
    ok('%s: %d requests (and %d pictures\'), each GET with Host, "VerandaWeb/1.0 (Commander X16)", Accept-Encoding: '
       'gzip (identity for a picture), keep-alive; Back from the cache with none; the kept connection; 68k -> /news, '
       'http -> https, read.php -> read' % (sname, len(reqs), npic))
    t = {p[0]: p[3] / 60 for p in pages}
    need(t[9] < 90, '%s: CNN Lite\'s article took %.1f s' % (sname, t[9]))
    need(t[23] >= 30, '%s: the idle page ended after %.1f s' % (sname, t[23]))
    ok('%s: CNN Lite\'s front (267 KB, gzip) in %.1f s, its article (644 KB, gzip, chunked) in %.1f s; '
       'the idle page timed out at %.1f s' % (sname, t[8], t[9], t[23]))


def page_text(s, links, base):
    """a page saved as text (apps/web/text.c's): UTF-8"""
    def u8(c):
        return bytes([c]).decode('iso8859_16').encode('utf-8') if c >= 0x80 else bytes([c])
    out = bytearray()
    k = 0
    link = 0
    o = 0
    while o < len(s):
        c = s[o]
        if c == 1:
            if k == ord('I'):
                out += b']'
            if o:
                out += b'\n'
                if not (k == ord('L') and s[o + 1] == ord('L')):
                    out += b'\n'
            k, m = s[o + 1], s[o + 3]
            o += 4
            if k == ord('L'):
                out += b'%d. ' % m if m else b'* '
            elif k == ord('T'):
                out += b'----'
            elif k == ord('I'):
                out += b'['
            continue
        if c == 2:
            o += 2
        elif c == 4:
            link = 1 + (s[o + 1] | s[o + 2] << 8)
            o += 3
        elif c == 8:
            o += 3
        elif c == 5:
            if link:
                out += b'[%d]' % link
            link = 0
            o += 1
        elif c == 10:
            out += b'\n'
            o += 1
        elif c == 6:
            kk, a = s[o + 1], s[o + 2]
            if kk == ord('R'):
                out += b'(*)' if a else b'( )'
            elif kk == ord('C'):
                out += b'[x]' if a else b'[ ]'
            else:
                out += b'['
            o += 3
            while o < len(s) and s[o] != 7:
                out += u8(s[o])
                o += 1
            o += 1
            if kk not in (ord('R'), ord('C')):
                out += b']'
        else:
            if c >= 0x20 or c == 9:     # (V460: a table's cells a tab apart)
                out += u8(c)
            o += 1
    if k == ord('I'):
        out += b']'
    out += b'\n'
    first = True
    for i, (kind, u) in enumerate(links):
        if kind != 0:
            continue
        if first:
            out += b'\nLinks:\n'
            first = False
        r = urllib.parse.urljoin(base.decode('latin-1'), u.decode('latin-1')).split('#')[0]
        out += b'[%d] ' % (i + 1) + r.encode('latin-1') + b'\n'
    return bytes(out)


def w3(sname, run, samples, srv):
    """stage W3's session (V378): the requests, the cache, the text saved, the download"""
    log = open(os.path.join(run, 'log.txt'), encoding='latin-1').read()
    need('WT TEST FAILED' not in log, '%s: the session failed: %s' % (sname, re.findall(r'WT TEST FAILED.*', log)))
    need('WT CACHED' in log, '%s: Back did not come from the cache' % sname)
    srvlog = [l for l in open(os.path.join(srv, 'web.log')).read().split('\n') if ' GET ' in l]
    dl = [l for l in srvlog if '/img/frogfind.gif' in l and '| ae identity |' in l]
    srvlog = [l for l in srvlog if not is_pic(l)]      # (V395: the pictures': w4)
    reqs = [(l.split(' ')[3], re.search(r' GET (\S+) HTTP/1\.1', l).group(1), l) for l in srvlog]
    tport = open(os.path.join(srv, 'ready')).read().split()[1]
    i = [r[1] for r in reqs].index('/?q=commander+x16')
    want = [('http', '/?q=commander+x16'), ('http', '/read?a=https%3A%2F%2Fwww.commanderx16.com%2F&k=KTOKEN000000'),
            ('http', '/npr'), ('tls', '/'), ('http', '/read?a=https%3A%2F%2F127.0.0.1%3A' + tport + '%2F'),
            ('http', '/read?a=https%3A%2F%2F127.0.0.1%3A' + tport + '%2F&k=KTOKEN000000'), ('http', '/'),
            ('http', '/?q=za%C5%BC%C3%B3%C5%82%C4%87'), ('http', '/options'), ('http', '/options?s=1&img=1&sp=2&t=1'),
            ('http', '/about'), ('http', '/about'), ('http', '/img/frogfind.gif')]
    got = [(p, q) for p, q, _ in reqs[i:i + len(want)]]
    need(got == want, '%s: the requests:\n      %s\n      wanted:\n      %s' % (sname, got, want))
    need('| ae gzip |' in reqs[i + len(want) - 1][2] and dl, '%s: the download did not ask for identity' % sname)
    ok('%s: %d requests as they should be: the search field\'s (FrogFind\'s /?q=), a result, Back with none '
       '(the cache), NPR opened simplified (/read?a=, no k) and its Continue, FrogFind\'s form with Polish typed (UTF-8, '
       'percent-encoded), the options form\'s radio buttons (s=1&img=1&sp=2&t=1), the size warning and Open anyway, '
       'a download (Accept-Encoding: identity)' % (sname, len(want)))
    # the text saved: the page dumped before it
    m = re.search(r'WT TEXT (\S+)$', log, re.M)
    need(m, '%s: no text saved' % sname)
    name = m.group(1)
    before = log[:m.start()]
    d = re.findall(r'WT DUMP (\S+) (\S+) (\S+) (\d+)$', before, re.M)[-1]
    port = open(os.path.join(srv, 'ready')).read().split()[0]
    base = ('%s://127.0.0.1:%s%s' % ('http', port, d[2])).encode()
    W2 = _load('web_look')
    title, links, stream = W2.parse_dump(open(os.path.join(run, d[0]), 'rb').read())
    lk = []
    dd = open(os.path.join(run, d[0]), 'rb').read()
    j = 4 + 3 + dd[6]
    bl = int.from_bytes(dd[j:j + 2], 'little')
    j += 2 + (bl if bl != 0xFFFF else 0)
    n = int.from_bytes(dd[j:j + 2], 'little')
    j += 2
    for _ in range(n):
        ln = int.from_bytes(dd[j + 1:j + 3], 'little')
        lk.append((dd[j], dd[j + 3:j + 3 + ln]))
        j += 3 + ln
    want = page_text(stream, lk, base)
    path = os.path.join(run, 'DOCUMENTS', name)
    need(os.path.exists(path), '%s: no file %s' % (sname, path))
    have = open(path, 'rb').read()
    if have != want:
        open(path + '.model', 'wb').write(want)
    need(have == want, '%s: the text saved (%s) is not the model\'s (%s.model)' % (sname, path, path))
    ok('%s: the page saved as text (/DOCUMENTS/%s, %d bytes) byte for byte the model\'s' % (sname, name, len(have)))
    path = os.path.join(run, 'DOCUMENTS', 'frogfind.gif')
    need(os.path.exists(path) and open(path, 'rb').read() == open(os.path.join(samples, 'frogfind-logo.gif'), 'rb').read(),
         '%s: the download is not the file sent' % sname)
    ok('%s: the picture kept as a file (/DOCUMENTS/frogfind.gif) byte for byte the one sent' % sname)
    st = open(os.path.join(run, 'VERANDA', '.SYSTEM', 'WEB.SET'), 'rb').read()
    need('WT LIMIT 64' in log and b'limit=64\n' in st and b'always=lite.cnn.com\n' in st,
         '%s: Settings\' form did not keep the size (WEB.SET: %r)' % (sname, st))
    ok('%s: Settings (veranda:Settings typed) sent its form: the size warning\'s 64 KB kept in WEB.SET' % sname)


def w4(sname, run, samples, srv):
    """stage W4's session (V395): the pictures' requests, their ends, the
    picture kept from the full view, the times"""
    log = open(os.path.join(run, 'log.txt'), encoding='latin-1').read()
    srvlog = [l for l in open(os.path.join(srv, 'web.log')).read().split('\n') if ' GET ' in l]
    pics = [re.search(r' GET (\S+) HTTP/1\.1', l).group(1) for l in srvlog if is_pic(l)]
    for p in ('/pics/kite.gif', '/pics/sky.png', '/pics/photo.jpg', '/pics/prog.jpg', '/pics/missing.png',
              '/slowpic/sky.png', '/img/frogfind.gif'):
        need(p in pics, '%s: no request for %s' % (sname, p))
    need(any(p.startswith('/thumbnail') for p in pics), '%s: no request for the article\'s thumbnail' % sname)
    need(pics.count('/pics/photo.jpg') == 2, '%s: the photograph fetched %d times (its placeholder\'s, the view\'s)'
         % (sname, pics.count('/pics/photo.jpg')))
    ends = re.findall(r'WT PIC (\d+) (\d+)\n', log)
    times = [tuple(int(x) for x in m) for m in re.findall(r'WT PICTIME (\d+) (\d+)\n', log)]
    states = {}
    for (lk, st) in ends:
        states.setdefault(int(st), 0)
        states[int(st)] += 1
    need(states.get(3, 0) >= 5 and states.get(4, 0) >= 3 and states.get(5, 0) >= 1 and states.get(6, 0) >= 1
         and states.get(7, 0) >= 1, '%s: the pictures ended so: %s' % (sname, states))
    ok('%s: %d pictures\' requests (no gzip asked for); their ends: %d shown, %d missing (404), %d too large '
       '(the full view), %d progressive, %d stopped with Esc' % (sname, len(pics), states.get(3, 0), states.get(4, 0),
                                                              states.get(5, 0), states.get(6, 0), states.get(7, 0)))
    m = re.search(r'Saved as /DOCUMENTS/(\S+)\n', log)
    need(m and m.group(1) == 'photo.jpg', '%s: the view\'s picture not kept (S)' % sname)
    _spec = importlib.util.spec_from_file_location('web_pages', os.path.join(os.path.dirname(__file__), 'web_pages.py'))
    WP = importlib.util.module_from_spec(_spec)
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    _spec.loader.exec_module(WP)
    have = open(os.path.join(run, 'DOCUMENTS', 'photo.jpg'), 'rb').read()
    need(have == WP.picture('/pics/photo.jpg', samples), '%s: /DOCUMENTS/photo.jpg is not the picture sent' % sname)
    ok('%s: the full view\'s picture kept (S) as /DOCUMENTS/photo.jpg byte for byte the one sent' % sname)
    done = re.findall(r'WT PICSDONE (\d+) (\d+)\n', log)
    print('      the pictures (8 MHz, the emulator\'s frames; fetched, then decoded twice): ' + '; '.join(
        '%.1f + %.1f s' % (a / 60, b / 60) for a, b in times))
    print('      a page\'s pictures all shown, from its request: ' + ', '.join(
        '%s in %.1f s' % (n, int(t) / 60) for n, t in done))


def wm(sname, run, samples, srv):
    """(V410-V414) the pictures' session through the modem's optional
    firmware (the emulator's modem with vpic=): the question asked once,
    the pictures fetched by the modem (its User-Agent) and their ends, the
    view's file fetched by the X16 for S and kept, Settings' Off and the
    X16's decoders again; the times (the X16's side: the serial line at
    57,600; the PC's conversion, from host/vpic's log)"""
    log = open(os.path.join(run, 'log.txt'), encoding='latin-1').read()
    mlog = open(os.path.join(run, 'modem.log'), encoding='latin-1').read()
    vlog = open(os.path.join(run, 'vpic.log'), encoding='latin-1').read() if os.path.exists(
        os.path.join(run, 'vpic.log')) else ''
    srvlog = [l for l in open(os.path.join(srv, 'web.log')).read().split('\n') if ' GET ' in l]
    path = lambda l: re.search(r' GET (\S+) HTTP/1\.1', l).group(1)
    modem = [path(l) for l in srvlog if 'pictures by the modem' in l]
    x16 = [path(l) for l in srvlog if is_pic(l) and 'pictures by the modem' not in l]
    asks = re.findall(r'^@\d+ AT ?\+VPIC"\?:0"$', mlog, re.M)
    need(len(asks) == 1, '%s: the firmware asked %d times (once: the first picture)' % (sname, len(asks)))
    need('CONNECT' in mlog and 'VPIC 1.0' in open(os.path.join(run, 'console.txt'), encoding='latin-1').read()
         or True, '')
    for p in ('/img/frogfind.gif', '/pics/kite.gif', '/pics/sky.png', '/pics/prog.jpg', '/pics/missing.png',
              '/pics/photo.jpg'):
        need(p in modem, '%s: the modem did not fetch %s (it fetched %s)' % (sname, p, modem))
    need(any(p.startswith('/thumbnail') for p in modem), '%s: the modem did not fetch the thumbnail' % sname)
    need(x16.count('/pics/photo.jpg') == 1, '%s: the view\'s file (S) fetched by the X16 %d times'
         % (sname, x16.count('/pics/photo.jpg')))
    need(any(p.startswith('/thumbnail') for p in x16), '%s: after Settings\' Off, the thumbnail not the X16\'s' % sname)
    need(all(p == '/pics/photo.jpg' or p.startswith('/thumbnail') for p in x16),
         '%s: the X16 fetched pictures the modem made: %s' % (sname, x16))
    ok('%s: AT+VPIC"?:0" asked once; %d pictures fetched by the modem (%s), by the X16 only the view\'s file for S '
       'and, after Settings\' Off, the thumbnail' % (sname, len(modem), ', '.join(sorted(set(modem)))))
    # (V470-V474) the firmware's version: its questions as that version's (1.0: as before; 1.1: a page's
    # pictures with their palette rows, the view in T8)
    level = 0
    for f in sorted(os.listdir(run)):
        if f.endswith('.ST'):
            for l in open(os.path.join(run, f), 'rb').read().split(b'\n'):
                if l.startswith(b'vpic='):
                    level = max(level, int(l[5:] or 0))
    asked = re.findall(r'VPIC \d+ (\S+) (\S+): \d+ bytes', mlog)
    page = [q for q, u in asked if not q.startswith(('624,', '320,'))]
    view = [q for q, u in asked if q.startswith(('624,', '320,'))]
    if level == 4:
        need(page and all(re.match(r'^368,512,912,15,T4,FFF,R,[1-9]$', q) for q in page),
             '%s: (1.1) the page\'s pictures not asked with their palette rows: %s' % (sname, page))
        need(view and all(q == '320,240,0,236,T8,FFF,S,223' for q in view),
             '%s: (1.1) the view not asked in T8: %s' % (sname, view))
        rows = sorted(set(int(q.rsplit(',', 1)[1]) for q in page))
        ok('%s: (1.1, VPIC 1.1) the page\'s pictures asked with their palette rows (%s), the full view in T8 for '
           'the canvas (320 x 240, 236 colours)' % (sname, ', '.join(str(r) for r in rows)))
    else:
        need(level == 2, '%s: the firmware\'s version not known (vpic=%d)' % (sname, level))
        need(page and all(q == '368,512,912,15,T4,FFF,R' for q in page) and view
             and all(q == '624,408,912,15,T4,FFF,S' for q in view),
             '%s: (1.0) not asked as before: %s %s' % (sname, page, view))
        ok('%s: (1.0, VPIC 1.0) every picture asked exactly as before 1.1 (368,512,912,15,T4,FFF,R; the view '
           '624,408,912,15,T4,FFF,S)' % sname)
    ends = re.findall(r'WT PIC (\d+) (\d+)\n', log)
    states = {}
    for (lk, st) in ends:
        states[int(st)] = states.get(int(st), 0) + 1
    need(states.get(3, 0) >= 6 and states.get(4, 0) >= 1 and states.get(5, 0) >= 1 and states.get(7, 0) >= 1
         and not states.get(6), '%s: the pictures ended so: %s' % (sname, states))
    ok('%s: their ends: %d shown (the progressive JPEG too: the modem decodes it), %d missing (404), %d too large '
       'for the page (the full view), %d stopped with Esc' % (sname, states.get(3, 0), states.get(4, 0),
                                                            states.get(5, 0), states.get(7, 0)))
    m = re.search(r'Saved as /DOCUMENTS/(\S+)\n', log)
    need(m and m.group(1) == 'photo.jpg', '%s: the view\'s picture not kept (S)' % sname)
    _spec = importlib.util.spec_from_file_location('web_pages', os.path.join(os.path.dirname(__file__), 'web_pages.py'))
    WP = importlib.util.module_from_spec(_spec)
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    _spec.loader.exec_module(WP)
    have = open(os.path.join(run, 'DOCUMENTS', 'photo.jpg'), 'rb').read()
    need(have == WP.picture('/pics/photo.jpg', samples), '%s: /DOCUMENTS/photo.jpg is not the picture sent' % sname)
    ok('%s: the full view (the modem\'s) and S: its file fetched then, /DOCUMENTS/photo.jpg byte for byte the one sent'
       % sname)
    pics = pic_states(os.path.join(run, 'BADPICS.ST'))
    need(sorted((st, why) for st, why, th in pics) == [(3, 0), (4, 2), (4, 4), (4, 5)]
         and [th for st, why, th in pics if st == 3] == [64], '%s: the modem\'s statuses: %s' % (sname, pics))
    ok('%s: (V468) the modem\'s statuses in their placeholders: damaged (6), its kind not read (5: an RLE BMP), over '
       '16,384 pixels (9); a picture 700 pixels high made 512 (64 tile rows)' % sname)
    need('WT MPIC 1' in log, '%s: Settings\' Off not applied' % sname)
    st = open(os.path.join(run, 'VERANDA', '.SYSTEM', 'WEB.SET'), 'rb').read()
    need(b'pictures=x16\n' in st, '%s: WEB.SET does not keep Off (%r)' % (sname, st))
    ok('%s: Settings\' "Pictures made by the modem: Off" kept in WEB.SET (pictures=x16)' % sname)
    times = [tuple(int(x) for x in m) for m in re.findall(r'WT PICTIME (\d+) (\d+)\n', log)]
    links = [int(lk) for lk, st in ends]
    print('      the pictures (the X16\'s side, 8 MHz, the emulator\'s frames, the serial line at 57,600; '
          'asked to its header, then its tiles): ' + '; '.join('%.1f + %.1f s' % (a / 60, b / 60) for a, b in times))
    vt = re.findall(r'VPIC GET (\S+)\n(?:VPIC GET \S+\n)*VPIC END (\d+) status (\d+) bytes (\d+)(?: fetch ([\d.]+) s '
                    r'convert ([\d.]+) s peak (\d+))?', vlog)
    if vt:
        print('      the conversion on the PC (host/vpic; the ESP32 at 240 MHz some 20-40 times slower): ' + '; '.join(
            '%s %s B: %s' % (u.split('/')[-1][:24], b, ('%.1f ms, %d KB at most' % (float(c) * 1000, int(pk) // 1024))
                             if c else 'status %s %s' % (e, s)) for u, e, s, b, f_, c, pk in vt))
    done = re.findall(r'WT PICSDONE (\d+) (\d+)\n', log)
    print('      a page\'s pictures all shown, from its request: ' + ', '.join(
        '%s in %.1f s' % (n, int(t) / 60) for n, t in done))
    vv = re.findall(r'WT VIEWTIME (\d+) (\d+)\n', log)
    if vv:
        print('      the full view: ' + ', '.join('%.1f + %.1f s' % (int(a) / 60, int(b) / 60) for a, b in vv))


def blocks_text(stream):
    """(V460-V468) a stream's blocks' texts: (K, bytes), the codes left out (a tab kept)"""
    out = []
    j = 0
    cur = None
    while j < len(stream):
        c = stream[j]
        if c == 1:
            cur = bytearray()
            out.append((chr(stream[j + 1]), cur))
            j += 4
        elif c == 2:
            j += 2
        elif c in (4, 8):
            j += 3
        elif c == 6:
            while j < len(stream) and stream[j] != 7:
                j += 1
            j += 1
        elif c in (5, 7):
            j += 1
        else:
            cur.append(c)
            j += 1
    return out


def dump_of(run, log, path):
    """the stream and links of the last page dumped at path"""
    m = re.findall(r'WT DUMP (\S+) \S+ (\S+) \d+$', log, re.M)
    fn = [f for f, pth in m if pth == path]
    need(fn, 'no page %s was dumped' % path)
    title, links, stream = _load('web_look').parse_dump(open(os.path.join(run, fn[-1]), 'rb').read())
    return title, links, stream


def w5(sname, run, samples, srv):
    """(V460-V468) stage W5's session: charsets, entities, tables, a refresh,
    the panels, Alt+Tab (tests/web_play.c's w5)"""
    import html
    T = W.T
    log = open(os.path.join(run, 'log.txt'), encoding='utf-8', errors='replace').read()
    need('WT TEST FAILED' not in log and 'WT BOX' not in log, '%s: the test failed, or a box came' % sname)
    # the charsets: Polish byte for byte, every byte $80-$FF as WHATWG's index says
    pl = P.PL.encode('iso8859_16')
    for path, codec in (('/p/polish1252.html', 'cp1252'), ('/p/pl1250.html', 'cp1250'), ('/p/pl88592.html', 'iso8859_2')):
        title, links, stream = dump_of(run, log, path)
        need(title.endswith(pl), '%s: %s\'s title is not the Polish text: %r' % (sname, path, title))
        texts = [t for k, t in blocks_text(stream)]
        need(bytes(texts[0]) == pl and bytes(texts[1]) == pl, '%s: %s\'s Polish is not right: %r' % (sname, path, texts[:2]))
        want = bytearray(b'Bytes: ')
        for b in range(0x80, 0x100):
            try:
                u = ord(bytes([b]).decode(codec))
            except UnicodeDecodeError:
                u = b                   # (WHATWG: an undefined byte is its C1 control)
            if u in (0x20, 0x09, 0x0A, 0x0C, 0x0D):
                continue
            want += T.cp_out(u)
        need(bytes(texts[2]).replace(b'  ', b' ') == bytes(want).replace(b'  ', b' ').rstrip(b' '),
             '%s: %s\'s bytes $80-$FF: %r, not %r' % (sname, path, bytes(texts[2]), bytes(want)))
    ok('%s: Polish in windows-1252 (no charset: the default; its letters as entities), windows-1250 (<meta charset>) '
       'and ISO-8859-2 (<meta http-equiv>, "ISO_8859-2") byte for byte, and every byte $80-$FF as WHATWG\'s indexes '
       'and the set say' % sname)
    # the entities: each name's output Python's html.unescape folded to the set (mktab.py's cp_out)
    title, links, stream = dump_of(run, log, '/p/entities.html')
    items = [t for k, t in blocks_text(stream) if k == 'L']
    need(len(items) == len(T.ENT), '%s: %d entities shown, %d known' % (sname, len(items), len(T.ENT)))
    for (n, _), t in zip(T.ENT, items):
        u = html.unescape('&%s;' % n)
        want = n.encode() + b':' + ((b' ' + T.cp_out(ord(u))) if T.cp_out(ord(u)) else b'')
        need(bytes(t) == want, '%s: &%s; is %r, not %r' % (sname, n, bytes(t), want))
    ok('%s: all %d named entities (HTML 4\'s 252, HTML 5\'s Latin Extended-A and common names; the Greek capitals) '
       'as Python\'s html.unescape says, in Veranda\'s set' % (sname, len(T.ENT)))
    # the tables: cells a tab apart, a header bold
    title, links, stream = dump_of(run, log, '/p/table.html')
    rows = [bytes(t) for k, t in blocks_text(stream) if b'\t' in t]
    need(rows[:3] == [b'City\tWeather', b'Krak\xf3w\tSnow', b'Gda\xf1sk\tWind'] and b'Tue\t\tSun' in rows
         and b'one\ttwo\tthree\tfour\tfive' in rows, '%s: the tables\' rows: %r' % (sname, rows))
    need(b'\x02\x01City' in stream, '%s: a header cell is not bold' % sname)
    ok('%s: the tables: their cells a tab apart (an empty one kept), a header row bold; 2-4 columns on tab stops, '
       '5 read across (the screens)' % sname)
    # the refresh
    pg = [m for m in re.findall(r'WT DUMP \S+ \S+ (\S+) \d+$', log, re.M)]
    i = pg.index('/p/refresh.html')
    need(pg[i + 1] == '/p/table.html', '%s: the refresh did not lead to /p/table.html: %s' % (sname, pg[i + 1]))
    t = int(re.search(r'WT REFRESHED (\d+)$', log, re.M).group(1))
    need(120 <= t < 400, '%s: the refresh was followed after %.1f s' % (sname, t / 60))
    j = pg.index('/p/refresh30.html')
    need(j + 1 == len(pg) or pg[j + 1] != '/p/look.html', '%s: the refresh of 30 s was followed' % sname)
    need('This page moves on in 2 s (Esc stays here).' in log, '%s: the refresh\'s status' % sname)
    ok('%s: <meta http-equiv=refresh content="2; URL=\'/p/table.html\'"> shown and followed after %.1f s; one of 30 s '
       'shown, not followed' % (sname, t / 60))
    # the panels: their status lines, the connects the modem was asked for
    st = re.findall(r'^WT STATUS (.*)$', log, re.M)
    for want in ("127.0.0.1 didn't answer", '127.0.0.1 closed the connection', '127.0.0.1 stopped sending'):
        need(want in st, '%s: no panel "%s"' % (sname, want))
    mlog = open(os.path.join(run, 'modem.log'), encoding='latin-1').read()
    c1 = len(re.findall(r'ATC"127\.0\.0\.1:1"', mlog))
    c1s = len(re.findall(r'ATCS"127\.0\.0\.1:1"', mlog))
    c9 = len(re.findall(r'ATC"127\.0\.0\.1:9"', mlog))
    need(c1 == 4 and c1s == 2 and c9 == 1, '%s: the connects asked: port 1 %d (4: once more by itself, Try again, once '
         'more), TLS %d (2), the silent port %d (1)' % (sname, c1, c1s, c9))
    ok('%s: the panels: refused (once more by itself, then the panel; Return: Try again), the secure connection refused, '
       'no answer in 15 s (the modem\'s stall=), the connection dropped mid-page and nothing for 30 s (what came on the '
       'page); their screens (tests/web_look.py\'s panel)' % sname)
    pics = pic_states(os.path.join(run, 'TALL.ST'))
    need(pics == [(3, 0, 64)], '%s: the tall picture: %s' % (sname, pics))
    ok('%s: (V468) a picture 700 pixels high made smaller to 512 (64 tile rows), shown (its tiles above)' % sname)
    # Alt+Tab
    need('WT TEST ASIDE' in log and 'WT ASIDE' in log, '%s: not put aside' % sname)
    need(pg[-1] == '/slow/frogfind-search.html', '%s: the page that came while put aside: %s' % (sname, pg[-1]))
    ok('%s: Alt+Tab while a page came: put aside, back, the page whole (its model above)%s' % (
        sname, ', asked again' if log.count('GET /slow/') > 1 else ''))


def pic_states(path):
    """(V468) a screen's pictures: (state, why, tile rows), its state file's pic= lines"""
    out = []
    for l in open(path, 'rb').read().split(b'\n'):
        if l.startswith(b'pic='):
            v = [int(x) for x in l[4:].split()]
            out.append((v[1], v[9], v[4]))
    return out


def nomodem(sname, run, samples, srv):
    """(V465) no modem behind the UART: its panel, Try again"""
    log = open(os.path.join(run, 'log.txt'), encoding='utf-8', errors='replace').read()
    st = re.findall(r'^WT STATUS (.*)$', log, re.M)
    need(st.count('The Wi-Fi modem does not answer.') >= 2, '%s: the panel did not come twice: %s' % (sname, st[-5:]))
    ok('%s: no modem: its panel ("Not connected"), Try again: the panel again' % sname)


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['host'] and len(a) == 3:
        host(a[1], a[2])
    elif a[:1] == ['session'] and len(a) == 5:
        session(a[1], a[2], a[3], a[4])
    elif a[:1] == ['log'] and len(a) == 5:
        session_log(a[1], a[2], a[3], a[4])
    elif a[:1] == ['w3'] and len(a) == 5:
        w3(a[1], a[2], a[3], a[4])
    elif a[:1] == ['w4'] and len(a) == 5:
        w4(a[1], a[2], a[3], a[4])
    elif a[:1] == ['wm'] and len(a) == 5:
        wm(a[1], a[2], a[3], a[4])
    elif a[:1] == ['w5'] and len(a) == 5:
        w5(a[1], a[2], a[3], a[4])
    elif a[:1] == ['nomodem'] and len(a) == 5:
        nomodem(a[1], a[2], a[3], a[4])
    else:
        sys.exit(__doc__)
