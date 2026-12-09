#!/usr/bin/env python3
"""Veranda Pictures (DECISIONS V310): the bars' ink, as the approved design
draws it (veranda-dist/web-design/mock.py, pv_bars: the 16 x 16 pictures
there, original), written as apps/pictures/bars.h.

  the top bar      the picture's sign at x 3 (bar_sign: 3 cards x 16 rows)
  the bottom bar   rows 216-239 (bar_ink: 40 cards x 24 rows): the
                   buttons' frames (x .. x + 20, rows 219-237) and their
                   pictures at x + 3, row 221: previous, play, next, zoom,
                   info, wallpaper, folder

usage: mkbars.py            write bars.h beside this file
       mkbars.py --check    bars.h is what this writes
       mkbars.py --png f    a picture of the bottom bar's ink (4x)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

S16 = {
    'picture': ['', '.##############', '.#............#', '.#...........##', '.#..##......#.#', '.#..##.....#..#',
                '.#.......##...#', '.#...#..#.....#', '.#..#.##......#', '.#.#..........#', '.##############'],
    'folder': ['', '', '.#####', '#.....#', '#......#######', '#............#', '#............#', '#............#',
               '#............#', '#............#', '##############'],
    'prev': ['', '', '', '.......#....#', '......##...##', '.....###..###', '....####.####', '.....###..###',
             '......##...##', '.......#....#'],
    'next': ['', '', '', '..#....#', '..##...##', '..###..###', '..####.####', '..###..###', '..##...##', '..#....#'],
    'info': ['', '.....####', '...##....##', '..#...##...#', '.#....##....#', '.#..........#', '.#...###....#',
             '.#....##....#', '..#...##...#', '...##.##.##', '.....####'],
    'zoom': ['', '...####', '..#....#', '.#..##..#', '.#.####.#', '.#.####.#', '.#..##..#', '..#....##', '...#####.#',
             '.........#', '..........#'],
    'play': ['', '', '....#', '....##', '....###', '....####', '....#####', '....####', '....###', '....##', '....#'],
    'wall': ['', '##############', '#..#..#..#..#', '##############', '#.#..#..#..#.#', '##############',
             '#..#..#..#..#', '##############', '#.#..#..#..#.#', '##############'],
}
BUTTONS = [(4, 'prev'), (28, 'play'), (52, 'next'), (92, 'zoom'), (116, 'info'), (140, 'wall'), (164, 'folder')]


def blit(px, name, x, y):
    for r, line in enumerate(S16[name]):
        for c, ch in enumerate(line):
            if ch == '#':
                px.add((x + c, y + r))


def bottom():
    px = set()
    for x, name in BUTTONS:
        for xx in range(x, x + 21):
            px.add((xx, 3))
            px.add((xx, 21))
        for yy in range(3, 22):
            px.add((x, yy))
            px.add((x + 20, yy))
        blit(px, name, x + 3, 5)
    return px


def rows(px, w, h):
    out = []
    for y in range(h):
        for cx in range(w // 8):
            b = 0
            for k in range(8):
                if (cx * 8 + k, y) in px:
                    b |= 0x80 >> k
            out.append(b)
    return out


def carray(name, data, per):
    s = 'static const unsigned char %s[%d] = {\n' % (name, len(data))
    for i in range(0, len(data), per):
        s += '    ' + ', '.join('0x%02X' % b for b in data[i:i + per]) + ',\n'
    return s + '};\n'


def text():
    sign = set()
    blit(sign, 'picture', 3, 0)
    return ('/* Veranda Pictures: the bars\' ink (written by apps/pictures/mkbars.py: change it there).\n'
            '   Raw rows, bit 7 the left pixel. */\n'
            + carray('bar_sign', rows(sign, 24, 16), 3)
            + carray('bar_ink', rows(bottom(), 320, 24), 20))


def main():
    out = os.path.join(HERE, 'bars.h')
    if len(sys.argv) > 1 and sys.argv[1] == '--check':
        if open(out).read() != text():
            sys.exit('mkbars.py: bars.h is not what mkbars.py writes')
        return
    if len(sys.argv) > 2 and sys.argv[1] == '--png':
        from PIL import Image
        px = bottom()
        im = Image.new('1', (320, 24), 1)
        for p in px:
            im.putpixel(p, 0)
        im.resize((1280, 96), Image.NEAREST).save(sys.argv[2])
        return
    open(out, 'w').write(text())


if __name__ == '__main__':
    main()
