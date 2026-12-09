#!/usr/bin/env python3
"""Veranda Assembler: the built-in symbols as banks of its symbol table
(DECISIONS V751).

usage: mkbuiltin.py <veranda.inc> <x16hw.inc> <out>

Every "NAME = value" of the SDK's veranda.inc (generated from
api/veranda.api) and x16hw.inc, with VERANDA_INC and X16HW_INC, laid out
as sym.c's table: bank 0 the 1,024 chains' heads at $A000 (3 bytes: the
record's address, its bank index), at $AC00 the banks' count and each
one's end (2 bytes), the records from $AC40; a record: the next one's
address and bank index (3), the defining statement (4: 0), the value
(4), the flags (SF_DEF | SF_BUILT), the segment (0), the name's length,
the name. Writes <out>.1, <out>.2 ... (8,192 bytes each, the last one
shorter): the program's overlay records, which the loader puts in RAM
banks; sym_reset copies them into the symbol banks.
"""
import re
import sys

NB = 1024
REC0 = 0xAC40
SF_DEF, SF_BUILT = 0x01, 0x08


def hash_(name):
    h = 0
    for c in name.encode('latin-1'):
        h = ((((h << 3) ^ (h >> 8)) & 0xFFFF) + c) & 0xFFFF
    return h


def symbols(paths):
    out = {}
    for p in paths:
        for ln in open(p, encoding='latin-1'):
            ln = ln.split(';', 1)[0].strip()
            m = re.match(r'^([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(\S+)$', ln)
            if not m:
                continue
            v = m.group(2)
            if v.startswith('$'):
                val = int(v[1:], 16)
            elif v.startswith('%'):
                val = int(v[1:], 2)
            else:
                val = int(v)
            if m.group(1) in out and out[m.group(1)] != val:
                raise SystemExit('mkbuiltin: %s defined twice' % m.group(1))
            out[m.group(1)] = val
    return out


def build(syms):
    banks = [bytearray(8192)]
    ends = [REC0]
    heads = [(0, 0)] * NB
    for name, val in syms.items():
        nb = name.encode('latin-1')
        size = 14 + len(nb)
        if ends[-1] + size > 0xBFFF:            # (a record of at most 8,191 bytes: vpack.py)
            banks.append(bytearray(8192))
            ends.append(0xA000)
        bi, a = len(banks) - 1, ends[-1]
        ends[-1] += size
        h = hash_(name) & (NB - 1)
        na, nbk = heads[h]
        heads[h] = (a, bi)
        rec = bytes([na & 255, na >> 8, nbk]) + bytes(4) + (val & 0xFFFFFFFF).to_bytes(4, 'little') + \
            bytes([SF_DEF | SF_BUILT, 0, len(nb)]) + nb
        o = a - 0xA000
        banks[bi][o:o + size] = rec
    b0 = banks[0]
    for i, (a, bi) in enumerate(heads):
        b0[3 * i:3 * i + 3] = bytes([a & 255, a >> 8, bi])
    b0[0xC00] = len(banks)
    for i, e in enumerate(ends):
        b0[0xC01 + 2 * i:0xC03 + 2 * i] = e.to_bytes(2, 'little')
    out = [bytes(b[:e - 0xA000]) for b, e in zip(banks, ends)]
    return out


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    syms = symbols(sys.argv[1:3])
    syms.setdefault('VERANDA_INC', 1)
    syms.setdefault('X16HW_INC', 1)
    banks = build(syms)
    for i, b in enumerate(banks):
        open('%s.%d' % (sys.argv[3], i + 1), 'wb').write(b)
    print('mkbuiltin: %d symbols in %d banks' % (len(syms), len(banks)))


if __name__ == '__main__':
    main()
