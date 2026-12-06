#!/usr/bin/env python3
"""gate vb_ide: a run starts with no keys (DECISIONS V686).

usage: ide_keyq.py CARD          the session's files (IDE.PLY, the program)
       ide_keyq.py check CARD    what it left: the two runs' lines

A program whose first statement is INPUT, run twice, "The program has
ended" left with Return (a key, not a click) after each run. In the test
build (vb_test) an INPUT that finds no key at all ends the program at
once (vbio.s keys_out), and the player types only into empty queues: so
each run must end at its INPUT without printing. Before V686 the Return
that left the first run's end stayed in the runtime's key queue (vb.s
kq) and the second run's INPUT took it as an empty line: "GOT []".
MIT licence (LICENSE).
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ide_play import Play, RET  # noqa: E402

NAME = 'Keys.bas'


def main(card):
    open(os.path.join(card, NAME), 'w', newline='\n').write(
        'INPUT "Name"; N$\nPRINT "GOT ["; N$; "]"\n')
    p = Play()
    p.W(150)
    p.ctrl('o')
    p.W(30)
    p.K(ord('K'))
    p.W(10)
    p.K(RET)
    p.W(40)
    for _ in range(2):
        p.ctrl('r')
        p.W(60)
        p.K(RET)                        # "The program has ended": back with a key
        p.W(60)
    p.W(30)
    p.stop()
    open(os.path.join(card, 'IDE.PLY'), 'wb').write(p.data())
    return 0


def check(card):
    con = open(os.path.join(card, 'console.txt'), encoding='latin-1').read()
    got = re.findall(r'VB\| GOT \[([^\]\r\n]*)\]', con)
    runs = con.count('IDE MSG The program has ended')
    if got or runs != 2:
        print('INPUT took %r (wanted nothing: no key typed), %d runs ended (wanted 2)' % (got, runs))
        return 1
    return 0


if __name__ == '__main__':
    if sys.argv[1] == 'check':
        sys.exit(check(sys.argv[2]))
    sys.exit(main(sys.argv[1]))
