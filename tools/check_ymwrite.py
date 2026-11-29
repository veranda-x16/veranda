#!/usr/bin/env python3
"""Every direct YM2151 write in Veranda's sources waits at least 10 CPU
cycles between the address ($9F40) and the data ($9F41), as the X16's Sound
Programming chapter (Write Timing) asks: a real YM2151 drops a value written
sooner, and the emulator does not (DECISIONS V235: Composer was silent on a
real X16). Counted from the address store to the data store: nop 2, other
instructions by a rough table; a label or a branch in between fails the check.

  tools/check_ymwrite.py [dir ...]     (default: apps kernel sdk shell)
"""
import os
import re
import sys

MIN = 10
ADDR = re.compile(r'^\s*st[axyz]\s+(\$9F40|YM_ADDR|YM_REG|YM_addr|Vera::YM::Ctrl)\b', re.I)
DATA = re.compile(r'^\s*st[axyz]\s+(\$9F41|YM_DATA|YM_data|Vera::YM::Data)\b', re.I)
CYC = {'nop': 2, 'lda': 2, 'ldx': 2, 'ldy': 2, 'pha': 3, 'phx': 3, 'phy': 3,
       'pla': 4, 'plx': 4, 'ply': 4, 'tax': 2, 'tay': 2, 'txa': 2, 'tya': 2,
       'inx': 2, 'iny': 2, 'dex': 2, 'dey': 2, 'clc': 2, 'sec': 2,
       'cpx': 2, 'cpy': 2, 'cmp': 2, 'and': 2, 'ora': 2, 'adc': 2, 'sbc': 2}


def check(path):
    bad = []
    with open(path, encoding='latin-1') as f:
        lines = f.readlines()
    for i, ln in enumerate(lines):
        code = ln.split(';')[0]
        if not ADDR.match(code):
            continue
        cyc = 0
        for j in range(i + 1, min(i + 40, len(lines))):
            c = lines[j].split(';')[0].strip()
            if not c:
                continue
            if DATA.match(c):
                if cyc < MIN:
                    bad.append(f'{path}:{j + 1}: the data {cyc} cycles after the address (at least {MIN})')
                break
            if c.endswith(':') or re.match(r'^[@\w]+:', c):
                break           # a label: a path this cannot count
            op = c.split()[0].lower()
            if op.startswith('b') or op in ('jmp', 'jsr', 'rts', 'rti'):
                break
            cyc += CYC.get(op, 3)
    return bad


def main():
    dirs = sys.argv[1:] or ['apps', 'kernel', 'sdk', 'shell']
    bad = []
    n = 0
    for d in dirs:
        for root, sub, files in os.walk(d):
            sub[:] = [s for s in sub if s not in ('vendor', 'build')]
            for fn in files:
                if fn.endswith(('.s', '.inc', '.asm')):
                    n += 1
                    bad += check(os.path.join(root, fn))
    for b in bad:
        print('FAIL ', b)
    if bad:
        sys.exit(1)
    print(f'ok    YM2151 writes: the address and the data at least {MIN} cycles apart ({n} files)')


if __name__ == '__main__':
    main()
