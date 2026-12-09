#!/usr/bin/env python3
"""gate asm (DECISIONS V758): a large source for the speed test, written
the same each time: usage: mkbig.py <out.s> [<blocks>]

Each block is 20 lines of the kind a program has: a label, loads and
stores of named variables and registers, immediate operands with lo/hi
bytes and arithmetic, a branch back to a cheap local, a subroutine call,
a comment line and a data line."""
import sys

out = sys.argv[1]
n = int(sys.argv[2]) if len(sys.argv) > 2 else 100
L = ['; a large source for gate asm\'s speed test (tests/asm/mkbig.py)',
     '.include "veranda.inc"',
     '.include "macros.inc"',
     'COUNT = 10',
     '.segment "CODE"',
     'Start:']
for i in range(n):
    L += ['Block%d:' % i,
          '\t; block %d: a loop over a table' % i,
          '\tldx #COUNT - 1',
          '@loop:\tlda Table%d, x' % i,
          '\tclc',
          '\tadc #<(Value%d + %d)' % (i, i % 7),
          '\tsta r0L',
          '\tlda #>(Value%d + %d)' % (i, i % 7),
          '\tsta r0H',
          '\tLoadW r1, Table%d' % i,
          '\tjsr Sub%d' % (i % 4),
          '\tdex',
          '\tbpl @loop',
          '\tlda Value%d + 1' % i,
          '\tand #$0F | %%1000_0000 >> 4' if False else '\tand #$0F',
          '\tora (r0), y',
          '\tsta $9F20, x',
          '\tbit Value%d' % i]
for k in range(4):
    L += ['Sub%d:\tinc r2L' % k, '\tbne :+', '\tinc r2H', ':\trts']
L += ['\trts', '.segment "RODATA"']
for i in range(n):
    L += ['Table%d:\t.byte %s' % (i, ', '.join(str((i * 7 + j) & 255) for j in range(10)))]
L += ['.segment "BSS"']
for i in range(n):
    L += ['Value%d:\t.res 2' % i]
open(out, 'w').write('\n'.join(L) + '\n')
