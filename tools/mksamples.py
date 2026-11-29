#!/usr/bin/env python3
"""Veranda Composer's sample pack, the Veranda Kit (DECISIONS V224): eight
short sounds synthesised here from sines, noise and a plucked string, so
nothing is taken from anyone's recordings. MIT licence (see LICENSE).

usage: mksamples.py <folder>    KICK.WAV SNARE.WAV HAT.WAV OHAT.WAV CLAP.WAV
                                TOM.WAV CRASH.WAV BASS.WAV (16-bit mono,
                                22,050 Hz: Composer re-samples them once)

The sounds: a kick (a sine swept from 150 to 45 Hz), a snare (a tone and a
noise burst), closed and open hats (noise less its low half, short and
long), a clap (three bursts and a tail), a tom (a sine from 220 to 110 Hz),
a crash (noise, a slow decay) and a plucked bass at C4 (a Karplus-Strong
string), for Note mode. A fixed seed: the same bytes each time.
"""
import math
import os
import struct
import sys

RATE = 22050


class Noise:
    def __init__(self, seed):
        self.s = seed

    def __call__(self):
        self.s = (self.s * 1103515245 + 12345) & 0x7FFFFFFF
        return ((self.s >> 8) & 0xFFFF) / 32768.0 - 1.0


def env(t, d):
    return math.exp(-t / d)


def kick():
    out, ph = [], 0.0
    for i in range(int(RATE * 0.35)):
        t = i / RATE
        f = 45 + 105 * math.exp(-t / 0.04)
        ph += 2 * math.pi * f / RATE
        out.append(math.sin(ph) * env(t, 0.12))
    return out


def snare():
    n, out = Noise(7), []
    for i in range(int(RATE * 0.25)):
        t = i / RATE
        out.append(0.5 * math.sin(2 * math.pi * 185 * t) * env(t, 0.05) + 0.7 * n() * env(t, 0.07))
    return out


def hat(length, d, seed):
    n, out, prev = Noise(seed), [], 0.0
    for i in range(int(RATE * length)):
        t = i / RATE
        x = n()
        out.append((x - prev) * 0.6 * env(t, d))
        prev = x
    return out


def clap():
    n, out = Noise(21), []
    for i in range(int(RATE * 0.3)):
        t = i / RATE
        a = 0.0
        for k in range(3):
            if 0 <= t - k * 0.011 < 0.01:
                a = 1.0
        out.append(n() * (0.8 * a + 0.5 * env(max(0.0, t - 0.033), 0.06) * (t > 0.033)))
    return out


def tom():
    out, ph = [], 0.0
    for i in range(int(RATE * 0.3)):
        t = i / RATE
        ph += 2 * math.pi * (110 + 110 * math.exp(-t / 0.05)) / RATE
        out.append(math.sin(ph) * env(t, 0.1))
    return out


def crash():
    n, out, lp = Noise(99), [], 0.0
    for i in range(int(RATE * 1.0)):
        t = i / RATE
        x = n()
        lp = lp * 0.3 + x * 0.7
        out.append((x - lp * 0.5) * 0.7 * env(t, 0.35))
    return out


def bass():
    n = Noise(5)
    per = int(round(RATE / 261.63))
    buf = [n() for _ in range(per)]
    out = []
    for i in range(int(RATE * 0.8)):
        x = buf[i % per]
        buf[i % per] = 0.5 * (x + buf[(i + 1) % per]) * 0.996
        out.append(x * 0.9)
    return out


def wav(samples):
    d = b''.join(struct.pack('<h', max(-32767, min(32767, int(round(v * 32000))))) for v in samples)
    return b'RIFF' + struct.pack('<I', 36 + len(d)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, 1, RATE, RATE * 2, 2, 16) + \
        b'data' + struct.pack('<I', len(d)) + d


KIT = [('KICK.WAV', kick), ('SNARE.WAV', snare), ('HAT.WAV', lambda: hat(0.08, 0.02, 11)),
       ('OHAT.WAV', lambda: hat(0.42, 0.15, 13)), ('CLAP.WAV', clap), ('TOM.WAV', tom), ('CRASH.WAV', crash),
       ('BASS.WAV', bass)]


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    os.makedirs(sys.argv[1], exist_ok=True)
    for name, f in KIT:
        open(os.path.join(sys.argv[1], name), 'wb').write(wav(f()))


if __name__ == '__main__':
    main()
