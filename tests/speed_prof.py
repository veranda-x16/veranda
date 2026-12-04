#!/usr/bin/env python3
"""The speed bench's profile (tools/speed_bench.sh, DECISIONS V570): where
the cycles of a step go, by routine, from two runs of the emulator with
-memorystats that differ in how often the step ran.

usage: speed_prof.py <stats A> <stats B> <n> [--dbg <shell.dbg> [<bank>=<overlay> ...] [main]]
                                             [--lab <kernel build's k folder> [<bank>=<G|S|...> ...] [res]]

A has the step n times more than B (BENCHDEFS="-DBENCHSTARTS=21" and
"-DBENCHSTARTS=1": 20 starts of the desktop after a program; -DBENCHDRAW and
-DBENCHSTARTS=1: 20 redraws). Every bus cycle is a read or a write of one
address: the difference of the two files' counts, divided by n, is the
cycles of one step at each address (8,000 a millisecond at 8 MHz).

First the areas (zero page, the stack, the shell's main RAM, the resident
core, each RAM bank, each ROM bank). --dbg: the shell's routines from
ld65's debug file (BENCHDEFS="... -g -Wl --dbgfile,shell.dbg"; it knows
each label's segment, the overlays share $A000-$BFFF), for RAM bank
<bank> holding overlay <overlay> (at 512 KB the kept desktop's record n is
in bank 24 + n), "main" the resident part. --lab: the kernel's routines
from kbuild's VICE label files, RAM bank <bank> holding kernel bank G, S
... (at 512 KB: G 54, G2 55, U 56, F 57, S 58, X 59, P 60, T 61, W 62,
C 63), "res" the resident core. Labels local to a routine count as it.
"""
import bisect
import collections
import re
import sys


def load(path):
    per, sec = {}, None
    for l in open(path):
        l = l.rstrip()
        if not l:
            continue
        if l[0] not in 'rw' or l[1] != ' ':
            sec = l.rstrip(':')
            continue
        p = l.split()
        d = per.setdefault(sec, {})
        if ':' in p[1]:
            b, a = p[1].split(':')
            d[(int(b, 16), int(a, 16))] = int(p[2])
        else:
            d[int(p[1], 16)] = int(p[2])
    return per


def area(a):
    return ('zero page' if a < 0x100 else 'the stack' if a < 0x200 else 'low RAM' if a < 0x801
            else "the shell's main RAM" if a < 0x8000 else 'the C stack' if a < 0x8800
            else 'the resident core' if a < 0x9F00 else 'I/O')


def main():
    av = sys.argv[1:]
    if len(av) < 3:
        sys.exit(__doc__)
    A, B, n = load(av[0]), load(av[1]), int(av[2])

    def diff(sec):
        a, b = A.get(sec, {}), B.get(sec, {})
        return {k: a.get(k, 0) - b.get(k, 0) for k in set(a) | set(b)}

    sr, sw = diff('system RAM reads'), diff('system RAM writes')
    br, bw, rr = diff('banked RAM reads'), diff('banked RAM writes'), diff('banked ROM reads')
    tot = sum(sum(d.values()) for d in (sr, sw, br, bw, rr))
    print('a step: %d cycles, %.0f ms' % (tot / n, tot / n / 8000))
    c = collections.Counter()
    for a, v in sr.items():
        c['read  ' + area(a)] += v
    for a, v in sw.items():
        c['write ' + area(a)] += v
    for (b, a), v in br.items():
        c['read  RAM bank %d' % b] += v
    for (b, a), v in bw.items():
        c['write RAM bank %d' % b] += v
    for (b, a), v in rr.items():
        c['read  ROM bank %d' % b] += v
    for k, v in c.most_common():
        if v / n >= 4000:
            print('  %-28s %7.1f ms' % (k, v / n / 8000))

    def attr(d, labels, top=20):
        labels = sorted(set(labels))
        at = [a for a, _ in labels]
        c = collections.Counter()
        for a, v in d.items():
            i = bisect.bisect_right(at, a) - 1
            c[labels[i][1] if i >= 0 else '?'] += v
        for k, v in c.most_common(top):
            if v / n >= 2400:
                print('      %-24s %7.1f ms' % (k, v / n / 8000))

    i = 3
    while i < len(av):
        if av[i] == '--dbg':
            seg, syms = {}, collections.defaultdict(list)
            for l in open(av[i + 1]):
                kind, _, rest = l.partition('\t')
                f = dict(x.split('=', 1) for x in rest.strip().split(',') if '=' in x)
                if kind == 'seg':
                    seg[f['id']] = f['name'].strip('"')
                elif kind == 'sym' and f.get('type') == 'lab' and 'seg' in f and 'val' in f:
                    nm = f['name'].strip('"')
                    if not re.match(r'^(L[0-9A-F]{4}|M[0-9A-F]{4}|S[0-9A-F]{4}|@.*|ic3vo\d)$', nm):
                        syms[f['seg']].append((int(f['val'], 16), nm))
            by = collections.defaultdict(list)
            for sid, L in syms.items():
                by[seg[sid]].extend(L)
            i += 2
            while i < len(av) and not av[i].startswith('--'):
                if av[i] == 'main':
                    d = {a: v for a, v in sr.items() if 0x801 <= a < 0x8000}
                    print("the shell's main RAM: %.1f ms" % (sum(d.values()) / n / 8000))
                    attr(d, [x for s in ('STARTUP', 'ONCE', 'CODE', 'RODATA', 'DATA', 'BSS') for x in by[s]], 30)
                else:
                    b, o = av[i].split('=')
                    d = {a: v for (bb, a), v in br.items() if bb == int(b)}
                    print('RAM bank %s, overlay %s: %.1f ms' % (b, o, sum(d.values()) / n / 8000))
                    attr(d, by['OVERLAY' + o] + by['OVL%sRO' % o] + by['OVL%sBSS' % o])
                i += 1
        elif av[i] == '--lab':
            k = av[i + 1]

            def labs(name):
                L = []
                for l in open('%s/bank_%s.lab' % (k, name)):
                    m = re.match(r'al ([0-9A-F]{6}) \.(\S+)', l)
                    if m and not m.group(2).startswith('@') and not m.group(2).startswith('__'):
                        L.append((int(m.group(1), 16), m.group(2)))
                return L
            i += 2
            while i < len(av) and not av[i].startswith('--'):
                if av[i] == 'res':
                    d = {a: v for a, v in sr.items() if 0x8800 <= a < 0x9F00}
                    print('the resident core: %.1f ms' % (sum(d.values()) / n / 8000))
                    attr(d, [x for x in labs('G') if 0x8800 <= x[0] < 0x9F00])
                else:
                    b, name = av[i].split('=')
                    d = {a: v for (bb, a), v in br.items() if bb == int(b)}
                    print('RAM bank %s, kernel bank %s: %.1f ms' % (b, name, sum(d.values()) / n / 8000))
                    attr(d, [x for x in labs(name) if 0xA000 <= x[0] < 0xC000])
                i += 1
        else:
            sys.exit(__doc__)


main()
