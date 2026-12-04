#!/usr/bin/env python3
"""Gate composer (DECISIONS V662, V663): a Standard MIDI File reader for
the checks (types 0 and 1), strict: a chunk's length, running status, the
end of each track.

    smf.read(bytes) -> dict(fmt, div, tracks=[[(tick, kind, ...)]])
    kinds: ('on', ch, note, vel) (a note-on of velocity 0 is 'off'),
           ('off', ch, note, vel), ('prog', ch, p), ('cc', ch, c, v),
           ('meta', type, bytes), ('other', status, bytes)

MIT licence (see LICENSE)."""
import struct


class SmfError(Exception):
    pass


def vlq(b, i):
    v = 0
    for k in range(4):
        c = b[i]
        i += 1
        v = v << 7 | (c & 0x7F)
        if not c & 0x80:
            return v, i
    raise SmfError('a variable-length number past 4 bytes at %d' % i)


def read(b):
    if b[:4] != b'MThd':
        raise SmfError('no MThd')
    ln, fmt, ntrk, div = struct.unpack('>IHHH', b[4:14])
    if ln != 6 or fmt > 1 or div & 0x8000:
        raise SmfError('the header %d %d %04X' % (ln, fmt, div))
    p = 14
    tracks = []
    for n in range(ntrk):
        if b[p:p + 4] != b'MTrk':
            raise SmfError('track %d: no MTrk at %d' % (n, p))
        ln = struct.unpack('>I', b[p + 4:p + 8])[0]
        q, end = p + 8, p + 8 + ln
        if end > len(b):
            raise SmfError('track %d: its length %d past the file' % (n, ln))
        evs, t, st, ended = [], 0, 0, False
        while q < end:
            d, q = vlq(b, q)
            t += d
            c = b[q]
            if c == 0xFF:
                ty = b[q + 1]
                l, q = vlq(b, q + 2)
                evs.append((t, 'meta', ty, b[q:q + l]))
                q += l
                if ty == 0x2F:
                    ended = True
                    break
                continue
            if c in (0xF0, 0xF7):
                l, q = vlq(b, q + 1)
                evs.append((t, 'other', c, b[q:q + l]))
                q += l
                continue
            if c & 0x80:
                st = c
                q += 1
            elif not st:
                raise SmfError('track %d: data without a status at %d' % (n, q))
            ty, ch = st & 0xF0, st & 15
            nd = 1 if ty in (0xC0, 0xD0) else 2
            d1 = b[q]
            d2 = b[q + 1] if nd == 2 else 0
            q += nd
            if ty == 0x90 and d2:
                evs.append((t, 'on', ch, d1, d2))
            elif ty in (0x80, 0x90):
                evs.append((t, 'off', ch, d1, d2))
            elif ty == 0xC0:
                evs.append((t, 'prog', ch, d1))
            elif ty == 0xB0:
                evs.append((t, 'cc', ch, d1, d2))
            else:
                evs.append((t, 'other', st, bytes([d1, d2][:nd])))
        if not ended or q != end:
            raise SmfError('track %d: no end of track at its length\'s end (%d, %d)' % (n, q, end))
        tracks.append(evs)
        p = end
    return dict(fmt=fmt, div=div, tracks=tracks)
