#!/usr/bin/env python3
"""Gate composer (DECISIONS V219-V224): Veranda Composer's screenshots
audited.

  1. The card rule, as the design's mock-ups were audited (mock.py's
     AUDIT=1): each 8 x 8 card has at most two colours, one of them the
     screen's one ink.
  2. The layout against the approved mock-ups: each card's paper (its
     colour that is not the ink) compared with the mock-up's
     (tests/composer_mockmaps.json: the mock-ups' papers, a card each, as
     palette entries); the share that agree, over the frame (the control
     bar and the view bar) and over the whole screen.

usage: screen_audit.py <shot.png> [<mock name>]      (arrange, roll, drums,
       sounds, samples)
       screen_audit.py --maps <the mock-ups' png folder>  (writes the maps)
MIT licence (see LICENSE)."""
import json
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
MAPS = os.path.join(HERE, 'composer_mockmaps.json')
LIGHT = [0xFFF, 0x223, 0xDDE, 0xEEF, 0x9CF, 0xACE, 0xFD5, 0xF87, 0x8D9, 0xB9F, 0xFA5, 0x6CE, 0x36A, 0x8BE, 0x7A8, 0xDAC]
PAL = [(((v >> 8) & 15) * 17, ((v >> 4) & 15) * 17, (v & 15) * 17) for v in LIGHT]


def nearest(c):
    return min(range(16), key=lambda i: sum((a - b) ** 2 for a, b in zip(PAL[i], c)))


def cards(path):
    """(the ink, [[the card's colours]])"""
    im = Image.open(path).convert('RGB')
    px = im.load()
    cs = [[{px[cx * 8 + x, cy * 8 + y] for y in range(8) for x in range(8)} for cx in range(80)] for cy in range(60)]
    count = {}
    for row in cs:
        for c in row:
            if len(c) == 2:
                for k in c:
                    count[k] = count.get(k, 0) + 1
    ink = max(count, key=count.get)
    return ink, cs


def papers(path):
    ink, cs = cards(path)
    out = []
    for row in cs:
        r = []
        for c in row:
            p = [k for k in c if k != ink]
            r.append(nearest(p[0]) if len(p) == 1 else -1)
        out.append(r)
    return ink, cs, out


def main():
    if sys.argv[1] == '--maps':
        d = sys.argv[2]
        maps = {}
        for n in ('arrange', 'roll', 'drums', 'sounds', 'samples'):
            maps[n] = ''.join('%x' % (p if p >= 0 else 15) if p >= 0 else '.'
                              for row in papers(os.path.join(d, n + '-light.png'))[2] for p in row)
        json.dump(maps, open(MAPS, 'w'), indent=0)
        return
    ink, cs, pp = papers(sys.argv[1])
    bad = sum(1 for row in cs for c in row if len(c) > 2 or (len(c) == 2 and ink not in c))
    if bad:
        print('FAIL  %s: %d cards break the rule (more than two colours, or two without the ink)' % (sys.argv[1], bad))
        sys.exit(1)
    msg = '%s: every card one ink and one paper' % os.path.basename(sys.argv[1])
    if len(sys.argv) > 2:
        m = json.load(open(MAPS))[sys.argv[2]]
        same = tot = fs = ft = 0
        for cy in range(60):
            for cx in range(80):
                want = m[cy * 80 + cx]
                got = pp[cy][cx]
                if want == '.' or got < 0:
                    continue
                hit = int(want, 16) == got
                tot += 1
                same += hit
                if cy in (2, 3, 4, 5, 57, 58, 59) and not (cy >= 57 and cx < 54):
                    ft += 1
                    fs += hit
        msg += '; its papers as the mock-up\'s: %d %% of the frame\'s cards, %d %% of the screen\'s' % (
            100 * fs // max(ft, 1), 100 * same // max(tot, 1))
        if 100 * fs < 90 * max(ft, 1):
            print('FAIL  ' + msg)
            sys.exit(1)
    print(msg)


if __name__ == '__main__':
    main()
