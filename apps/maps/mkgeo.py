#!/usr/bin/env python3
"""Veranda Maps (DECISIONS V442): the Mercator table geo.c interpolates,
written as apps/maps/geotab.h.

  F(i) = round(2^26 / pi * ln(tan(pi/4 + phi/2))), phi = i / 8 degrees,
  i = 0 .. 689 (86 degrees): a latitude's distance from the equator in
  the world's pixels at zoom 18 (F(85.0511) = 2^26, the world's half).

usage: mkgeo.py            write geotab.h beside this file
       mkgeo.py --check    geotab.h is what this writes
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
N = 690


def table():
    return [round(2 ** 26 / math.pi * math.log(math.tan(math.pi / 4 + math.radians(i / 8) / 2))) for i in range(N)]


def text():
    t = table()
    out = ['/* Veranda Maps (DECISIONS V442): written by mkgeo.py (do not edit).',
           '   F(i) = 2^26 / pi * ln(tan(pi / 4 + phi / 2)) at phi = i / 8 degrees. */',
           '#define GEO_N %d' % N,
           'static const unsigned long geotab[GEO_N] = {']
    for i in range(0, N, 6):
        out.append('    ' + ' '.join('%dUL,' % v for v in t[i:i + 6]))
    out.append('};')
    return '\n'.join(out) + '\n'


def main():
    p = os.path.join(HERE, 'geotab.h')
    if sys.argv[1:] == ['--check']:
        if open(p).read() != text():
            print('geotab.h is not what mkgeo.py writes')
            sys.exit(1)
        return
    open(p, 'w').write(text())


if __name__ == '__main__':
    main()
