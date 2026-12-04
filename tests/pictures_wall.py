#!/usr/bin/env python3
"""gate pictures (DECISIONS V457): Use as wallpaper, through the desktop.

usage: pictures_wall.py script <folder> <picture>
       pictures_wall.py check <folder> <picture>

script: SHELL.TST for the shell in <folder>, the card's layout (VERANDA.PRG
and .SYS at the top, the shell in /VERANDA, Pictures.cvt in /VERANDA/APPS,
the picture, named "Wall ...", in /DOCUMENTS, where the shell's window
opens): part 0 a double click on the picture (Veranda Pictures' test
build starts with it: W, then back to the desktop, tests/pictures_play.c),
part 1 (the shell's next start) the end: SHELL DONE and a VRAM dump.

check: the wallpaper Veranda Pictures wrote (/VERANDA/WALLPAPERS/<name>.cvt)
is tests/pic_model.py's byte for byte from its data on (its first block's
date aside), a GEOS document of class Wallpaper V3.0, and WALLPAPER.CFG
(/VERANDA/.SYSTEM) names it: a picture, its folder.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import pic_model  # noqa: E402
import shell_script  # noqa: E402
import vpack  # noqa: E402


def fail(m):
    sys.exit('FAIL  wallpaper: ' + m)


def script(d, name):
    docs = os.path.join(d, 'DOCUMENTS')
    n = os.listdir(docs)
    win = ['..'] + shell_script.listing([x for x in n if os.path.isdir(os.path.join(docs, x))],
                                        [x for x in n if not os.path.isdir(os.path.join(docs, x))])
    p = shell_script.Part()
    p.wait(20)
    p.dbl(*shell_script.cell(win.index(name)))
    p.end(shell_script.END_STOP)
    q = shell_script.Part()
    q.wait(40)
    q.end(shell_script.END_DONE)
    shell_script.write(os.path.join(d, 'SHELL.TST'), [p, q])


def check(d, name):
    data, nm = pic_model.Picture(name, open(os.path.join(d, 'DOCUMENTS', name), 'rb').read()).wall()
    path = os.path.join(d, 'VERANDA', 'WALLPAPERS', nm + '.cvt')
    if not os.path.exists(path):
        fail('no %s' % path)
    got = open(path, 'rb').read()
    info = vpack.parse(got)
    if not info['class'].startswith('Wallpaper   V3.0') or info['structure'] != 'sequential':
        fail('%s: class %r, %s' % (path, info['class'], info['structure']))
    if got[508:] != data:
        i = next((j for j in range(min(len(data), len(got) - 508)) if got[508 + j] != data[j]), None)
        fail('%s is not the model\'s: %d bytes of data, the model %d, the first difference at %s' % (
            path, len(got) - 508, len(data), i))
    cfg = open(os.path.join(d, 'VERANDA', '.SYSTEM', 'WALLPAPER.CFG'), 'rb').read()
    if cfg[:3] != b'WP\x01' or cfg[3] != 0 or cfg[8:8 + len(nm) + 1] != nm.encode() + b'\0' \
            or not cfg[32:].startswith(b'/VERANDA/WALLPAPERS\0'):
        fail('WALLPAPER.CFG: %r' % cfg)
    print('ok    the wallpaper %s.cvt: the model\'s byte for byte (%d bytes of data: %d palette rows, 124 '
          'tiles, the map), class %s; WALLPAPER.CFG names it' % (nm, len(data), data[11], info['class']))


if __name__ == '__main__':
    {'script': script, 'check': check}[sys.argv[1]](sys.argv[2], sys.argv[3])
