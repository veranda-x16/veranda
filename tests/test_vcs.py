#!/usr/bin/env python3
"""Gate composer (DECISIONS V218), host: tools/vcs.py's round trip and the
malformed files Composer must refuse (or, a chunk not known, read).
MIT licence (see LICENSE)."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import vcs  # noqa: E402


def fail(m):
    print('FAIL  ' + m)
    sys.exit(1)


def song():
    s = vcs.Song()
    s.title = 'Test song'
    s.bpm, s.bars = 125, 4
    for i in range(16):
        s.add(1, i * 96, 48, 40 + i % 12, 100)
        s.add(0, i * 96, 24, 36, 127)
    s.add(2, 0, 384, 60)
    s.tracks[3]['mute'] = 1
    return s


def chunks(b):
    p, out = 16, []
    while p < len(b):
        ln = struct.unpack('<I', b[p + 4:p + 8])[0]
        out.append((b[p:p + 4].decode(), p, ln))
        p += 10 + ln
    return out


def refused(b, chunk, why):
    try:
        vcs.read(b)
    except vcs.VcsError as e:
        if e.chunk != chunk:
            fail('%s: refused at %r, not %r (%s)' % (why, e.chunk, chunk, e))
        return
    fail(why + ': not refused')


def main():
    s = song()
    b = vcs.write(s)
    r = vcs.read(b)
    if vcs.write(r) != b:
        fail('the round trip changes the bytes')
    if struct.unpack('<I', b[8:12])[0] != len(b):
        fail('the header\'s length')
    if r.tracks[1]['notes'] != s.tracks[1]['notes'] or r.bpm != 125 or r.bars != 4 or r.title != 'Test song':
        fail('the round trip changes the song')
    ch = {c: (p, ln) for c, p, ln in chunks(b)}
    # a short chunk: the file ends inside PATT
    p, ln = ch['PATT']
    refused(b[:p + 20], 'PATT', 'a short chunk')
    # a count past the limit: PATT's first count 1001
    q = bytearray(b)
    off = p + 8 + 1 + 15
    q[off:off + 2] = struct.pack('<H', 1001)
    refused(bytes(q), 'PATT', 'a count past the limit')
    # a bad CRC: a note's pitch changed
    q = bytearray(b)
    q[p + 8 + 1 + 17 + 4] ^= 1
    refused(bytes(q), 'PATT', 'a bad CRC')
    # version 2
    q = bytearray(b)
    q[4] = 2
    refused(bytes(q), '', 'version 2')
    # a chunk not known (META) before END_: skipped
    e = ch['END_'][0]
    q = b[:e] + vcs.chunk('META', b'Author: someone') + b[e:]
    q = q[:8] + struct.pack('<I', len(q)) + q[12:]
    if vcs.write(vcs.read(q)) != b:
        fail('a chunk not known is not skipped')
    # notes out of order
    s2 = song()
    s2.tracks[1]['notes'].reverse()
    refused(vcs.write(s2), 'PATT', 'notes out of order')
    # (V660) 1.4: a PSG track (INST backend 3) read back the same
    s3 = song()
    s3.psg(2, 4)
    s3.tracks[2]['release'] = -3
    b3 = vcs.write(s3)
    r3 = vcs.read(b3)
    if b3[4:6] != b'\x01\x04' or vcs.write(r3) != b3 or r3.tracks[2]['kind'] != 3 or r3.tracks[2]['psg'] != \
            bytes(vcs.PSG_PRESETS[4][1:]) or r3.tracks[2]['pname'] != 'Chip arp':
        fail('a PSG track (1.4) not read back the same')
    print('ok    tools/vcs.py: the round trip (the same bytes); refused: a short chunk, a count past the limit, '
          'a bad CRC, version 2, notes out of order; a chunk not known skipped; (1.4) a PSG track read back the same')


main()
