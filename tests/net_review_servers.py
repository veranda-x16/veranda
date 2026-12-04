#!/usr/bin/env python3
"""gate net's review sessions (tools/gate_net.sh, DECISIONS V630-V637):
the servers for tests/net_review.c, on the loopback.

usage: net_review_servers.py <folder>     run them; <folder>/ready holds
                                          "<echo port> <http port> <closer port>"

- echo: every connection's bytes sent back as they come;
- http: two HTTP/1.1 servers on one port, at 127.0.0.1 and 127.0.0.2
  (tests/zimreal.py's --hosts gives them names whose last 16 characters
  are the same: the old 16-bit host hash's collision), each answering any
  GET with "200", Content-Length 6, keep-alive, and the body "SERVR1" or
  "SERVR2"; the paths each got, one a line, in <folder>/http1.log and
  http2.log;
- closer: a connection accepted is closed at once.

They run until killed.

MIT licence (see LICENSE)."""
import os
import socket
import sys
import threading
import time


def listener(addr, port=0):
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind((addr, port))
    s.listen(8)
    return s


def main():
    d = sys.argv[1]
    es = listener('127.0.0.1')
    h1 = listener('127.0.0.1')
    hport = h1.getsockname()[1]
    h2 = listener('127.0.0.2', hport)
    cs = listener('127.0.0.1')

    def echo_conn(c):
        while True:
            try:
                b = c.recv(4096)
            except OSError:
                break
            if not b:
                break
            c.sendall(b)
        c.close()

    def http_conn(c, n):
        buf = b''
        while True:
            try:
                b = c.recv(4096)
            except OSError:
                break
            if not b:
                break
            buf += b
            while b'\r\n\r\n' in buf:
                req, buf = buf.split(b'\r\n\r\n', 1)
                path = req.split(b'\r\n')[0].split(b' ')[1].decode('latin-1')
                with open(os.path.join(d, 'http%d.log' % n), 'a') as f:
                    f.write(path + '\n')
                body = b'SERVR%d' % n
                c.sendall(b'HTTP/1.1 200 OK\r\nContent-Length: %d\r\nConnection: keep-alive\r\n\r\n' % len(body) + body)
        c.close()

    def loop(s, f, *a):
        while True:
            c, _ = s.accept()
            threading.Thread(target=f, args=(c,) + a, daemon=True).start()

    def closer(c):
        c.close()

    threading.Thread(target=loop, args=(es, echo_conn), daemon=True).start()
    threading.Thread(target=loop, args=(h1, http_conn, 1), daemon=True).start()
    threading.Thread(target=loop, args=(h2, http_conn, 2), daemon=True).start()
    threading.Thread(target=loop, args=(cs, closer), daemon=True).start()
    with open(os.path.join(d, 'ready.tmp'), 'w') as f:
        f.write('%d %d %d\n' % (es.getsockname()[1], hport, cs.getsockname()[1]))
    os.rename(os.path.join(d, 'ready.tmp'), os.path.join(d, 'ready'))
    while True:
        time.sleep(1)


if __name__ == '__main__':
    main()
