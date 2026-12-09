#!/usr/bin/env python3
"""After a session: the desktop's banked overlays are in RAM as the file
has them (DECISIONS V561: a desktop whose info block says its overlays
are pure, APPF_PURE, is kept in RAM banks between its runs; so nothing may
write them but their BSS).

usage: check_pure.py <dump.bin> <SHELL.cvt> [--copy]
       check_pure.py --map <shell.map> <SHELL.cvt>

dump.bin from x16emu -dump BV (the banked RAM, then the VRAM section). The
file's records 1 .. n (not empty) must each be the start of a RAM bank,
in banks that follow one another in the records' order (the place most
of them agree on: a record found nowhere else is shown with its changed
bytes there). Exit 2 when none of them is in RAM at all (another program
was loaded over them) or the dump has no banked RAM. --copy: record 0 too must be in RAM as the file
has it, from the start of a bank on (the kernel's copy of it, kept while
the banks for it are free).
--map: the linker's map has no initialised data in an overlay (OVLnDATA),
and every overlay's variables (OVLnBSS) lie after its record's bytes in
the file (inside the record the loader would not clear them: it clears a
bank from its record's end on).
"""
import re
import sys

VRAM_SECTION = 132878           # x16emu's: 128 KB and 1,806 bytes


def records(data):
    """the file's records: a list of bytes (None: empty)"""
    if data[21] != 1:
        sys.exit('check_pure: not a VLIR file')
    t, pos, out = data[508:762], 762, []
    for i in range(127):
        n, last = t[2 * i], t[2 * i + 1]
        if n == 0 and last == 0:
            break
        if n == 0:
            out.append(None)
            continue
        size = (n - 1) * 254 + last - 1
        out.append(data[pos:pos + size])
        pos += n * 254
    return out


def check_map(path, cvt):
    recs = records(open(cvt, 'rb').read())
    seg, on, bad = {}, False, 0
    for line in open(path):
        if line.startswith('Segment list:'):
            on = True
            continue
        if on:
            m = re.match(r'(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})', line)
            if m:
                seg[m.group(1)] = (int(m.group(2), 16), int(m.group(4), 16))
            elif seg and not line.strip():
                break
    for n, (a, size) in sorted(seg.items()):
        m = re.match(r'OVL(\d+)DATA$', n)
        if m and size:
            print('FAIL  %s: overlay %s has %d bytes of initialised variables (%s)' % (path, m.group(1), size, n))
            bad += 1
        m = re.match(r'OVL(\d+)BSS$', n)
        if m and size:
            i = int(m.group(1))
            r = recs[i] if i < len(recs) else None
            if r is not None and a - 0xA000 < len(r):
                print('FAIL  %s: %s at $%04X is inside record %d (%d bytes): not cleared at a start' % (path, n, a, i, len(r)))
                bad += 1
    print(('FAIL  ' if bad else 'ok    ') + "the shell's overlays have no initialised variables (no OVLnDATA), "
          "and their BSS lies after their records")
    sys.exit(1 if bad else 0)


def main():
    if len(sys.argv) == 4 and sys.argv[1] == '--map':
        check_map(sys.argv[2], sys.argv[3])
    a = [x for x in sys.argv[1:] if not x.startswith('--')]
    if len(a) != 2:
        sys.exit(__doc__)
    d = open(a[0], 'rb').read()
    ram = d[:len(d) - VRAM_SECTION]
    nb = len(ram) // 8192
    if nb < 16:
        print('skip  %s has no banked RAM (x16emu -dump BV)' % a[0])
        sys.exit(2)
    data = open(a[1], 'rb').read()
    if not data[254 + 143 - 2] & 0x10:
        sys.exit('FAIL  %s: its info block does not say pure (flags bit 4)' % a[1])
    recs = records(data)
    # where the overlays are: the first bank most records agree on
    votes = {}
    for i, r in enumerate(recs):
        if i == 0 or r is None:
            continue
        for k in range(nb):
            if ram[k * 8192:k * 8192 + len(r)] == r:
                votes[k - i] = votes.get(k - i, 0) + 1
    if not votes:
        print("skip  the desktop's overlays are not in RAM")
        sys.exit(2)
    first = max(votes, key=lambda k: (votes[k], k))
    bad = 0
    for i, r in enumerate(recs):
        if i == 0 or r is None:
            continue
        k = first + i
        got = ram[k * 8192:k * 8192 + len(r)]
        if got != r:
            diff = [j for j in range(len(r)) if j >= len(got) or got[j] != r[j]]
            print('FAIL  record %d (RAM bank %d): %d of its %d bytes changed, the first at $%04X'
                  % (i, k, len(diff), len(r), 0xA000 + diff[0]))
            bad += 1
    n = sum(1 for i, r in enumerate(recs) if i and r is not None)
    if not bad and '--copy' in sys.argv:
        r = recs[0]
        at = [k for k in range(nb) if ram[k * 8192:k * 8192 + len(r)] == r]
        if at:
            print('ok    record 0 (%d bytes) is kept from RAM bank %d on' % (len(r), at[-1]))
        else:
            print('FAIL  record 0 is not kept in RAM as the file has it')
            bad += 1
    print(('FAIL  ' if bad else 'ok    ') + "the desktop's %d overlays in RAM (banks %d-%d) are the file's bytes after the session"
          % (n, first + 1, first + len(recs) - 1))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
