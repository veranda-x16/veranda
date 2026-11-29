#!/usr/bin/env python3
"""Gate composer (DECISIONS V224): models of Veranda Composer's samples, to
check the program's bytes against: apps/composer/imp.c's import (to 8-bit
signed mono, re-sampled once to 12,207 Hz, normalized) and pcm.s's mixer
(two voices, the 8.8 pitch step, 4 volume levels by shifts, the saturated
add). And the test files: a float WAV (refused), an 8-bit stereo WAV, a ZCM.
MIT licence (see LICENSE)."""
import struct

OUT_MAX = 32767
SEMI = [256, 271, 287, 304, 323, 342, 362, 384, 406, 431, 456, 483]


def s8(v):
    v &= 255
    return v - 256 if v & 128 else v


def frames(b):
    """a WAV's or ZCM's frames as signed 8-bit (imp.c's frame()), its rate;
    None refused"""
    if b[:4] == b'RIFF' and b[8:12] == b'WAVE':
        p, fmt = 12, None
        while p + 8 <= len(b):
            cid, ln = b[p:p + 4], struct.unpack('<I', b[p + 4:p + 8])[0]
            if cid == b'fmt ':
                fmt = struct.unpack('<HHIIHH', b[p + 8:p + 24])
            elif cid == b'data':
                if not fmt:
                    return None
                tag, ch, rate, _, _, bits = fmt
                if tag not in (1, 0xFFFE) or bits not in (8, 16) or ch not in (1, 2) or not 4000 <= rate <= 48000:
                    return None
                return decode(b[p + 8:p + 8 + ln], bits, ch), rate
            p += 8 + ln + (ln & 1 if cid != b'fmt ' else 0)
        return None
    if b[0] or b[1] or b[2] or not b[7]:
        return None
    ln = b[3] | b[4] << 8 | b[5] << 16
    bits = 16 if b[6] & 0x20 else 0
    ch = 2 if b[6] & 0x10 else 1
    return decode(b[8:8 + ln], bits, ch), b[7] * 48828 // 128


def decode(d, bits, ch):
    out, i = [], 0
    while i < len(d):
        v = 0
        for c in range(ch):
            if i >= len(d):
                break
            if bits == 16:
                if i + 2 * (ch - c) > len(d):         # (V253: a part frame at the end: none)
                    return out
                v += s8(d[i + 1])
                i += 2
            elif bits == 8:
                v += d[i] - 128
                i += 1
            else:
                v += s8(d[i])
                i += 1
        if ch == 2:
            v >>= 1
        out.append(s8(v))
    return out


def imp(b, room=65535):
    """imp.c's result: the slot's bytes (signed), or None"""
    r = frames(b)
    if r is None:
        return None
    fr, rate = r
    pos = [0]

    def frame():
        if pos[0] >= len(fr):
            eof[0] = True
            return 0
        pos[0] += 1
        return fr[pos[0] - 1]
    eof = [False]
    step = (rate << 16) // 12207
    out, peak, p, ip = [], 0, 0, 1
    prev = frame()
    cur = frame()
    while not eof[0] and len(out) < OUT_MAX and len(out) < room:
        while (p >> 16) >= ip and not eof[0]:
            prev, cur = cur, frame()
            ip += 1
        f = (p >> 8) & 255
        v = s8(prev + (((cur - prev) * f) >> 8))
        peak = max(peak, -v if v < 0 else v)
        out.append(v)
        p += step
    if peak and peak < 120:
        out = [s8((abs(v) * 127 // peak) * (1 if v >= 0 else -1)) for v in out]
    return out


class Mixer:
    """pcm.s: slots {n: dict(data, mode, root, vol)} (the whole sample: no
    trim), two voices"""

    def __init__(self, slots):
        self.slots = slots
        self.v = [None, None]
        self.age = 0

    def hit(self, s, note, vel):
        k = self.slots[s]
        if self.v[0] is None:
            x = 0
        elif self.v[1] is None:
            x = 1
        else:
            x = 1 if s8(self.v[0]['age'] - self.v[1]['age']) >= 0 else 0
        self.age = (self.age + 1) & 255
        lv = min(3, ((vel >> 5) ^ 3) + k['vol'])
        d = s8(note - k['root'])
        if d < 0:
            d = max(d, -12)
            st = SEMI[d + 12] >> 1
        else:
            d = min(d, 24)
            st = SEMI[d % 12] << (d // 12)
        cnt = ((len(k['data']) << 8) // st) & 0xFFFF
        self.v[x] = dict(age=self.age, slot=s, pos=0, frac=0, si=st >> 8, sf=st & 255, vol=lv, cnt=cnt, c0=cnt)

    def mix(self, n):
        buf = [0] * n
        for x in (0, 1):
            v = self.v[x]
            if v is None:
                continue
            data = self.slots[v['slot']]['data']
            for i in range(n):
                if v['cnt'] == 0:
                    if self.slots[v['slot']]['mode'] == 2:
                        v['pos'], v['frac'], v['cnt'] = 0, 0, v['c0']
                    else:
                        self.v[x] = None
                        break
                s = data[v['pos']] if v['pos'] < len(data) else 0
                lv = v['vol']
                if lv:
                    h = s >> 1
                    s = h if lv == 2 else (h >> 1) if lv == 3 else h + (h >> 1)
                if x == 0:
                    buf[i] = s
                else:
                    buf[i] = max(-128, min(127, buf[i] + s))
                f = v['frac'] + v['sf']
                v['frac'] = f & 255
                v['pos'] += v['si'] + (f >> 8)
                v['cnt'] -= 1
        return bytes(b & 255 for b in buf)


def crc16(b, c=0xFFFF):
    for x in b:
        c ^= x << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
    return c


def test_files():
    """(name, bytes) of the import's other cases"""
    import math
    st = b''.join(struct.pack('<BB', 128 + int(100 * math.sin(i / 7.0)), 128 + int(60 * math.sin(i / 3.0)))
                  for i in range(4000))
    w8 = b'RIFF' + struct.pack('<I', 36 + len(st)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, 2, 11025, 44100, 2, 8) + \
        b'data' + struct.pack('<I', len(st)) + st
    z = bytes((int(90 * math.sin(i / 5.0)) & 255) for i in range(3000))
    zcm = bytes([0, 0, 0]) + struct.pack('<I', len(z))[:3] + bytes([0, 21]) + z
    fl = b'RIFF' + struct.pack('<I', 36 + 8) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, 1, 22050, 88200, 4, 32) + \
        b'data' + struct.pack('<I', 8) + bytes(8)
    lg = bytes(128 + int(90 * math.sin(i / 11.0)) for i in range(88200))      # (V253) 2 s at 44.1 kHz
    long_ = b'RIFF' + struct.pack('<I', 36 + len(lg)) + b'WAVEfmt ' + \
        struct.pack('<IHHIIHH', 16, 1, 1, 44100, 44100, 1, 8) + b'data' + struct.pack('<I', len(lg)) + lg
    od = b''.join(struct.pack('<h', int(20000 * math.sin(i / 4.0))) for i in range(500)) + b'\x55'
    odd = b'RIFF' + struct.pack('<I', 36 + len(od) + 1) + b'WAVEfmt ' + \
        struct.pack('<IHHIIHH', 16, 1, 1, 16000, 32000, 2, 16) + b'data' + struct.pack('<I', len(od)) + od + b'\0'
    return [('STEREO8.WAV', w8), ('TEST.ZCM', zcm), ('FLOAT.WAV', fl), ('LONG.WAV', long_), ('ODD16.WAV', odd)]
