#!/usr/bin/env python3
"""Gate web (DECISIONS V340): a stand-in for the web's simple sites on
localhost, for Veranda Web's test build: HTTP/1.1 with Python's socket
module only, the saved pages of veranda-dist/web-samples with their real
headers (Content-Type, Server, Vary ...; HTTP/2's status line as HTTP/1.1's)
and the gate's own (tests/web_pages.py). No real server is contacted.
Two ports: the plain one, and the stand-in for https (the emulator's modem
makes Zimodem's ATCS a plain connection, so it is plain HTTP too).

usage: web_server.py <folder> <samples>    writes <folder>/ready (the
                                           port, the "https" port), its
                                           log (web.log: a line a request:
                                           the connection, the port, the
                                           request line, Host, User-Agent,
                                           Accept-Encoding, Connection),
                                           and sent/ (each page's body as
                                           the model reads it, before gzip,
                                           and its .meta: the header's
                                           charset, the type)

The paths:
  /                    FrogFind's home (Content-Length); /?q=...: its search
                       results (frogfind-search.html, V378)
  /news                FrogNews: gzip and chunked when asked for gzip
  /68k                 301 to http://127.0.0.1:<port>/news (68k.news's)
  /npr                 301 to https://127.0.0.1:<https port>/ (text.npr.org's
                       http answer)
  (https) /            NPR's front, gzip with a Content-Length
  /read.php?...        301 to read?... (a relative Location, FrogFind's)
  /read?a=npr1&k=...   the simplified NPR article; /read without k: the
                       one-click page for the address a (frogfind-read-cnn.html
                       with a's address in it and in its Continue link)
  /options?...         FrogFind's options (radios), whatever the query
  /img/frogfind.gif    FrogFind's logo (image/gif: not a page)
  /news?a=...          (V395) a FrogNews article (frogfind-news-article.html)
  /thumbnail?...       its picture (frogfind-thumb.jpg, image/jpeg)
  /pics/<name>         the gate's pictures (tests/web_pages.py's PICS)
  /slowpic/<name>      the same, 64 bytes at a time, 0.1 s apart
  /cnn/                CNN Lite's front: gzip with a Content-Length
  /cnn/article         an article: gzip, chunked
  /wiby/?q=...         wiby's search: chunked, not gzip
  /classic             the page with no charset
  /p/<page>            the gate's own pages, gzip when asked
  /raw/<page>          the same, never gzip
  /slow/<sample>       a page 64 bytes at a time, 0.1 s apart
  /drop/<sample>       its Content-Length, then half its body, then the
                       connection closed
  /idle/<sample>       its Content-Length, then 3,000 bytes, then nothing
                       (120 s)
A connection is kept (keep-alive) until the client closes it or nothing
comes for 60 s.
"""
import gzip
import importlib.util
import os
import socket
import sys
import threading
import time
import urllib.parse

FOLDER, SAMPLES = sys.argv[1], sys.argv[2]
_here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _here)
_spec = importlib.util.spec_from_file_location('web_pages', os.path.join(_here, 'web_pages.py'))
P = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(P)
OWN = {n: (b, cs, ct) for n, b, cs, ct in P.pages()}
SENT = os.path.join(FOLDER, 'sent')
os.makedirs(SENT, exist_ok=True)
LOG = open(os.path.join(FOLDER, 'web.log'), 'a', buffering=1)
lock = threading.Lock()
conn_n = [0]


def log(s):
    with lock:
        LOG.write(s + '\n')


def sample(name):
    body = open(os.path.join(SAMPLES, name), 'rb').read()
    hdr = []
    cs, ct = None, 'text/html'
    hp = os.path.join(SAMPLES, name.rsplit('.', 1)[0] + '.hdr')
    if os.path.exists(hp):
        for line in open(hp, 'rb').read().decode('latin-1').split('\n')[1:]:
            line = line.strip('\r')
            if not line or ':' not in line:
                continue
            k = line.split(':', 1)[0].strip().lower()
            if k in ('content-length', 'transfer-encoding', 'content-encoding', 'connection', 'keep-alive'):
                continue
            hdr.append(line)
            if k == 'content-type':
                v = line.split(':', 1)[1].strip().lower()
                ct = v.split(';')[0].strip()
                if 'charset=' in v:
                    cs = v.split('charset=')[1].split(';')[0].strip()
    return body, hdr, cs, ct


def own(name):
    body, cs, ct = OWN[name]
    return body, ['Content-Type: %s%s' % (ct, '; charset=' + cs if cs else '')], cs, ct


def key(tls, path):
    return ('https' if tls else 'http') + urllib.parse.quote(path, safe='')


def record(path, body, cs, ct, tls=False):
    fn = key(tls, path)
    open(os.path.join(SENT, fn), 'wb').write(body)
    open(os.path.join(SENT, fn + '.meta'), 'w').write('%s %s\n' % (cs or '-', ct))


def send_all(c, b):
    c.sendall(b)


def reply(c, status, hdr, body, gz=False, chunked=False, close=False):
    lines = ['HTTP/1.1 %s' % status] + list(hdr)
    if gz:
        body = gzip.compress(body, 9)
        lines.append('Content-Encoding: gzip')
    if chunked:
        lines.append('Transfer-Encoding: chunked')
    else:
        lines.append('Content-Length: %d' % len(body))
    lines.append('Connection: %s' % ('close' if close else 'keep-alive'))
    send_all(c, ('\r\n'.join(lines) + '\r\n\r\n').encode('latin-1'))
    if chunked:
        i = 0
        k = 1500
        while i < len(body):
            part = body[i:i + k]
            send_all(c, b'%x\r\n' % len(part) + part + b'\r\n')
            i += k
            k = 700 if k == 1500 else 1500
        send_all(c, b'0\r\n\r\n')
    else:
        send_all(c, body)


def redirect(c, loc):
    reply(c, '301 Moved Permanently', ['Server: nginx', 'Location: ' + loc, 'Content-Type: text/html'],
          b'<html><body>Moved</body></html>')


def handle(c, port, tls, req, headers):
    parts = req.split(' ')
    path = parts[1] if len(parts) > 1 else '/'
    gzok = 'gzip' in headers.get('accept-encoding', '')
    u = urllib.parse.urlsplit(path)
    q = urllib.parse.parse_qs(u.query)
    me = '127.0.0.1:%d' % PORT
    if tls:
        if u.path == '/':
            b, h, cs, ct = sample('npr-home.html')
            record(path, b, cs, ct, True)
            return reply(c, '200 OK', h, b, gz=gzok)
        if u.path == '/nx-s1-6054072':
            b, h, cs, ct = sample('npr-article.html')
            record(path, b, cs, ct, True)
            return reply(c, '200 OK', h, b, gz=gzok)
        return reply(c, '404 Not Found', ['Content-Type: text/html'], b'<html><body><h1>Not found</h1></body></html>')
    if u.path == '/68k':
        return redirect(c, 'http://%s/news' % me)
    if u.path == '/npr':
        return redirect(c, 'https://127.0.0.1:%d/' % TPORT)
    if u.path == '/read.php':
        return redirect(c, 'read?' + u.query)
    if u.path == '/read':
        name = 'frogfind-read-npr-full.html' if 'k' in q else 'frogfind-read-cnn.html'
        b, h, cs, ct = sample(name)
        if 'k' not in q and q.get('a'):
            a = q['a'][0]
            b = b.replace(b'https%3A%2F%2Flite.cnn.com%2F2026%2F11%2F28%2Fsport%2Fauburn-alabama-iron-bowl-2026',
                          urllib.parse.quote(a, safe='').encode())
            b = b.replace(b'https://lite.cnn.com/2026/11/28/sport/auburn-alabama-iron-bowl-2026', a.encode())
        record(path, b, cs, ct)
        return reply(c, '200 OK', h, b, gz=gzok)
    if u.path == '/' and q.get('q'):
        b, h, cs, ct = sample('frogfind-search.html')
        record(path, b, cs, ct)
        return reply(c, '200 OK', h, b, gz=gzok)
    pb = P.picture(u.path + ('?' + u.query if u.query else ''), SAMPLES) \
        if u.path.startswith(('/pics/', '/slowpic/', '/thumbnail')) else None
    if pb is not None:                  # (V395) the pictures
        ct = 'image/jpeg' if pb[:2] == b'\xff\xd8' else 'image/png' if pb[:4] == b'\x89PNG' else 'image/bmp' if pb[:2] == b'BM' else 'image/gif'
        if u.path.startswith('/slowpic/'):
            send_all(c, ('HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %d\r\nConnection: keep-alive\r\n\r\n'
                         % (ct, len(pb))).encode('latin-1'))
            for i in range(0, len(pb), 64):
                send_all(c, pb[i:i + 64])
                time.sleep(0.1)
            return
        return reply(c, '200 OK', ['Content-Type: ' + ct], pb, gz=False)
    if u.path == '/news' and q.get('a'):
        b, h, cs, ct = sample('frogfind-news-article.html')
        record(path, b, cs, ct)
        return reply(c, '200 OK', h, b, gz=gzok)
    if u.path == '/img/frogfind.gif':
        b = open(os.path.join(SAMPLES, 'frogfind-logo.gif'), 'rb').read()
        return reply(c, '200 OK', ['Content-Type: image/gif'], b,
                     gz=gzok and 'identity' not in headers.get('accept-encoding', ''))
    simple = {'/': ('frogfind-home.html', False), '/news': ('frogfind-news.html', True),
              '/about': ('frogfind-about.html', False), '/options': ('frogfind-options.html', False),
              '/cnn/': ('cnn-home.html', False), '/cnn/article': ('cnn-article.html', True),
              '/wiby/': ('wiby-search.html' if q.get('q') else 'wiby-home.html', None),
              '/classic': ('classic-crystalinks.html', False)}
    if u.path in simple:
        name, chunk = simple[u.path]
        b, h, cs, ct = sample(name)
        record(path, b, cs, ct)
        if chunk is None:
            return reply(c, '200 OK', h, b, chunked=True)
        return reply(c, '200 OK', h, b, gz=gzok, chunked=chunk)
    for pre in ('/p/', '/raw/'):
        if u.path.startswith(pre) and u.path[len(pre):] in OWN:
            b, h, cs, ct = own(u.path[len(pre):])
            record(path, b, cs, ct)
            return reply(c, '200 OK', h, b, gz=gzok and pre == '/p/')
    for pre in ('/slow/', '/drop/', '/idle/'):
        if u.path.startswith(pre):
            b, h, cs, ct = sample(u.path[len(pre):])
            hd = ('\r\n'.join(['HTTP/1.1 200 OK'] + h + ['Content-Length: %d' % len(b), 'Connection: keep-alive'])
                  + '\r\n\r\n').encode('latin-1')
            send_all(c, hd)
            if pre == '/slow/':
                record(path, b, cs, ct)
                for i in range(0, len(b), 64):
                    send_all(c, b[i:i + 64])
                    time.sleep(0.1)
                return
            n = len(b) // 2 if pre == '/drop/' else 3000
            record(path, b, cs, ct)
            open(os.path.join(SENT, key(False, path) + '.prefix'), 'w').write('%d\n' % n)
            send_all(c, b[:n])
            if pre == '/drop/':
                time.sleep(0.5)
                raise ConnectionAbortedError('dropped')
            time.sleep(120)
            raise ConnectionAbortedError('idle')
    return reply(c, '404 Not Found', ['Content-Type: text/html'], b'<html><body><h1>Not found</h1></body></html>')


def serve(c, port, tls):
    with lock:
        conn_n[0] += 1
        n = conn_n[0]
    c.settimeout(60)
    buf = b''
    try:
        while True:
            while b'\r\n\r\n' not in buf:
                d = c.recv(4096)
                if not d:
                    return
                buf += d
            head, buf = buf.split(b'\r\n\r\n', 1)
            lines = head.decode('latin-1').split('\r\n')
            headers = {}
            for line in lines[1:]:
                if ':' in line:
                    k, v = line.split(':', 1)
                    headers[k.strip().lower()] = v.strip()
            log('conn %d port %s %s | host %s | ua %s | ae %s | conn %s' % (
                n, 'tls' if tls else 'http', lines[0], headers.get('host', ''), headers.get('user-agent', ''),
                headers.get('accept-encoding', ''), headers.get('connection', '')))
            handle(c, port, tls, lines[0], headers)
    except (OSError, ConnectionAbortedError) as e:
        log('conn %d closed: %s' % (n, e))
    finally:
        try:
            c.close()
        except OSError:
            pass


def listen(s, tls):
    while True:
        c, _ = s.accept()
        threading.Thread(target=serve, args=(c, s.getsockname()[1], tls), daemon=True).start()


s1 = socket.socket()
s1.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s1.bind(('127.0.0.1', 0))
s1.listen(8)
s2 = socket.socket()
s2.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s2.bind(('127.0.0.1', 0))
s2.listen(8)
PORT, TPORT = s1.getsockname()[1], s2.getsockname()[1]
threading.Thread(target=listen, args=(s2, True), daemon=True).start()
open(os.path.join(FOLDER, 'ready'), 'w').write('%d %d\n' % (PORT, TPORT))
listen(s1, False)
