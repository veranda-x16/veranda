#!/usr/bin/env python3
"""Veranda Composer's song file, .VCS (DECISIONS V218, V223: 1.1): the reference
reader and writer (apps/composer/file.c writes and reads the same bytes).

usage: vcs.py --dump <song.vcs>       the song as text
       vcs.py --check <song.vcs>      read it, refuse it as Composer would

Layout (little-endian):
  header  16 bytes: "VCS" 0x1A, version 1.0, header size 16 (u16), the
          file's length (u32), flags (u16), reserved (u16)
  chunks  id (4 letters), length (u32), payload, CRC-16 of the payload
          (CCITT: $1021 from $FFFF, the ROM's memory_crc's)
    SONG  title[40], tempo (BPM x 100, u16), time signature (u8 u8), PPQN
          (u16, 96), key, scale (u8 u8), loop start, loop end, end (u32
          ticks), flags (bit 0: loop)
    TRKS  n, then n x 32: id, name[12], kind (0 melodic, 1 drums), its
          instrument's id, volume 0-15, pan (0 L, 1 C, 2 R), mute, solo,
          colour (a palette entry), polyphony cap, FM channels kept, its
          first clip (u16), 8 spare
    INST  n, then each: id, backend (0 FM, 1 FM drum kit), name[16],
          source (the GM program; $FF none), data length (u16), data
          (FM: the 26 registers $20 $38 $40.. $58 $60.. $F8 of a channel;
          the kit: 61 x (26 registers, KC, KF) for notes 27-87)
    PATT  n, then each: id, name[12], length (u16 ticks), count (u16),
          count x 8-byte notes sorted by (tick, pitch): tick, duration
          (u16 u16), pitch, velocity, flags, spare
    CLIP  n (u16), then n x 10: track, pattern, start (u24), offset (u8),
          length in beats (u16), mode (0 loop), spare
    DROW  (1.1) the drum kit's rows: n, then n x 8: source (a GM drum note
          27-87; $80 + a sample slot), volume 0-15, pan, pitch, length,
          cuts off (4 spare), flags (bit 0 mute, bit 1 solo), spare
    REGN  (1.2) the regions: n, then n x 16: track, start, length (u16
          ticks), link (0 none: the regions of one link are copies), name[10]
    SMPL  (1.1) a sample slot with a sound: slot (1-16), mode (0 hit, 1
          note, 2 loop), AUDIO_RATE (32: 12,207 Hz), root note, fine,
          volume (0-3), fade (u16), trim start and end, loop start and end
          (u24 each), name[32], length (u24), the bytes (8-bit signed)
    SECT  (1.1) the arrangement's sections: n, then n x 12: start (u16
          ticks), name[10]
    END_  empty
  1.1 also: SONG gains the key (its root 0-11, + $80 minor), the master
  volume (attenuation 0-15), the swing (50-75 %) and a spare byte, its loop
  start is used; TRKS's spare bytes are Tone's: bright, attack, release
  (signed), vibrato, octave (signed), flat, a patch of its own (1 changed,
  2 with no GM program: INST's source $FF); INST holds the patch under
  Tone's offsets. 1.2 (V226): SONG's loop end is the cycle's end and its
  end the song's; REGN. 1.3 (V229): DROW's bytes 4-5 a row's own length in
  steps (0: the pattern's) and its choke group (0-3); PATT notes' spare byte
  a drum step's repeats less one (bits 0-1) and flam (bit 2). 1.4 (V660):
  a PSG track, TRKS kind 3 (its vibrato byte the wave: 0 pulse, 1 saw, 2
  triangle, 3 noise; Bright the pulse's width), INST backend 3: source its
  preset (0-7), 6 bytes: wave, width (0-63), attack, decay (0-15, 15 the
  fastest), sustain (0-15), release (0-15, 15 the shortest).
  A chunk not known is skipped; counts past the limits, a CRC that does
  not match or a major version other than 1 refuse the file.

MIT licence (see LICENSE).
"""
import os
import struct
import sys

NT = 8
PPQ = 96
NOTE_MAX = 1000
NDRUM = 61
KIT_LEN = NDRUM * 28
HERE = os.path.dirname(os.path.abspath(__file__))


class VcsError(Exception):
    def __init__(self, chunk, why):
        Exception.__init__(self, '%s: %s' % (chunk, why))
        self.chunk = chunk
        self.why = why


def crc16(b, c=0xFFFF):
    for x in b:
        c ^= x << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
    return c


def gm_names():
    """the 128 names, from apps/musickit/gmnames.h"""
    s = open(os.path.join(HERE, '..', 'apps', 'musickit', 'gmnames.h')).read()
    s = s[s.index('gm_names[] ='):s.index(';', s.index('gm_names[] ='))]
    parts = ''.join(eval(x) for x in __import__('re').findall(r'"(?:[^"\\]|\\.)*"', s))
    return parts.split('\0')


DEF_NAMES = ['Drums', 'Bass', 'Keys', 'Lead', 'Pad', 'Strings', 'Arp', 'Bells']
DEF_PROG = [0, 38, 4, 80, 89, 48, 81, 14]
DEF_COL = [10, 13, 8, 9, 6, 7, 11, 15]
# (V660) the PSG's presets (apps/composer/snd.c's): name, wave, width, attack, decay, sustain, release
PSG_PRESETS = [('Square lead', 0, 63, 15, 8, 10, 10), ('Thin pulse', 0, 16, 15, 6, 8, 9), ('Saw bass', 1, 63, 15, 9, 9, 12),
               ('Triangle pad', 2, 63, 6, 2, 12, 5), ('Chip arp', 0, 32, 15, 11, 4, 13), ('Soft bell', 2, 63, 15, 5, 0, 4),
               ('Noise hat', 3, 63, 15, 13, 0, 14), ('Noise snare', 3, 63, 15, 10, 0, 11)]


def test_patch(n):
    """a patch for songs made here (the program's are the ROM's, captured
    at its start): one carrier (algorithm 7, the others silent), a sine"""
    return bytes([0xC7, 0x00, 1, 1, 1, 1, 0x7F, 0x7F, 0x7F, 0x08 + (n & 7), 0x1F, 0x1F, 0x1F, 0x1F,
                  0, 0, 0, 4, 0, 0, 0, 0, 0x0F, 0x0F, 0x0F, 0x37])


def test_kit():
    k = b''
    for d in range(NDRUM):
        k += test_patch(d) + bytes([0x20 + (d % 80), 0])
    return k


class Song:
    def __init__(self):
        self.title = ''
        self.bpm = 120
        self.beats = 4
        self.bars = 2
        self.loop = 1
        self.tracks = []
        for t in range(NT):
            self.tracks.append(dict(name=DEF_NAMES[t], kind=1 if t == 0 else 0, prog=DEF_PROG[t], vol=12, pan=1,
                                    mute=0, solo=0, colour=DEF_COL[t], patch=test_patch(t), notes=[]))
        self.kit = test_kit()
        self.key, self.master, self.swing, self.lstart = 0x89, 0, 50, 0
        self.drows = [(n, 12, 0, 0) for n in (36, 38, 42, 46, 39, 45, 50, 49)]
        self.sects = []
        self.samples = {}           # slot: dict(mode, root, vol, ts, te, name, data)
        self.lend = 0               # (1.2) the cycle's end, 0 the song's
        self.regions = None         # (1.2) [(track, start, length, link, name)]; None: one a track
        for k in self.tracks:
            k.update(bright=0, attack=0, release=0, vib=0, octave=0, flat=0, custom=0, pname='')

    def psg(self, t, preset):
        """(V660) track t a PSG one, its sound preset (0-7)"""
        p = PSG_PRESETS[preset]
        self.tracks[t].update(kind=3, prog=preset, pname=p[0], psg=bytes(p[1:]), vib=p[1], custom=0)

    def length(self):
        return self.bars * self.beats * PPQ

    def add(self, t, tick, dur, pitch, vel=100):
        self.tracks[t]['notes'].append((tick, dur, pitch, vel, 0, 0))
        self.tracks[t]['notes'].sort(key=lambda n: (n[0], n[2]))


def chunk(cid, payload):
    return cid.encode() + struct.pack('<I', len(payload)) + payload + struct.pack('<H', crc16(payload))


def write(s):
    names = gm_names()
    ln = s.length()
    song = s.title.encode('latin-1')[:40].ljust(40, b'\0') + struct.pack(
        '<HBBHBBIIIB', s.bpm * 100, s.beats, 4, PPQ, 0, 0, s.lstart, s.lend or ln, ln, s.loop) + bytes(
        [s.key, s.master, s.swing, 0])
    trks = bytes([NT])
    for t, k in enumerate(s.tracks):
        trks += bytes([t]) + k['name'].encode('latin-1')[:12].ljust(12, b'\0') + bytes(
            [k['kind'], t, k['vol'], k['pan'], k['mute'], k['solo'], k['colour'], 0, 2 if k['kind'] == 1 else 0]) + \
            struct.pack('<H', t) + struct.pack('<bbbBbBBB', k['bright'], k['attack'], k['release'], k['vib'],
                                               k['octave'], k['flat'], k['custom'],
                                               k.get('slot', 1) if k['kind'] == 2 else
                                               k['prog'] if k['custom'] == 2 else 0)
    inst = bytes([NT])
    for t, k in enumerate(s.tracks):
        if k['kind'] == 2:                          # (V243) a sample track: its slot in TRKS
            nm, src, data = 'Sample', 0xFF, b''
        elif k['kind'] == 3:                        # (V660) a PSG sound: its preset, its base
            nm, src, data = k['pname'], k['prog'], k['psg']
        elif k['kind']:
            nm, src, data = 'GM drum kit', 0xFF, s.kit
        elif k['custom']:
            nm, src, data = k['pname'], 0xFF if k['custom'] == 2 else k['prog'], k['patch']
        else:
            nm, src, data = names[k['prog']], k['prog'], k['patch']
        inst += bytes([t, k['kind']]) + nm.encode()[:16].ljust(16, b'\0') + bytes([src]) + \
            struct.pack('<H', len(data)) + data
    patt = bytes([NT])
    for t, k in enumerate(s.tracks):
        patt += bytes([t]) + b'P1'.ljust(12, b'\0') + struct.pack('<HH', ln, len(k['notes']))
        for n in k['notes']:
            patt += struct.pack('<HHBBBB', *n)
    clip = struct.pack('<H', NT)
    for t in range(NT):
        clip += bytes([t, t, 0, 0, 0, 0]) + struct.pack('<H', s.bars * s.beats) + bytes([0, 0])
    drow = bytes([len(s.drows)])
    for r in s.drows:
        n, v, m, so = r[:4]
        sm = r[4] if len(r) > 4 else 0
        st = r[5] if len(r) > 5 else 0
        ch = r[6] if len(r) > 6 else 0
        drow += bytes([0x80 | sm if sm else n, v, 0, 0, st, ch, m | so << 1, n])
    regs = s.regions if s.regions is not None else [(t, 0, ln, 0, k['name'][:9]) for t, k in enumerate(s.tracks)]
    regn = bytes([len(regs)]) + b''.join(struct.pack('<BHHB', t, st, l, lk) + nm.encode('latin-1')[:9].ljust(10, b'\0')
                                         for t, st, l, lk, nm in regs)
    smpl = b''
    for k in sorted(s.samples):
        q = s.samples[k]
        d = bytes(q['data'])
        pay = bytes([k, q['mode'], 32, q['root'], 0, q['vol']]) + struct.pack('<H', 0) + \
            struct.pack('<I', q['ts'])[:3] + struct.pack('<I', q['te'])[:3] + bytes(3) + \
            struct.pack('<I', q['te'])[:3] + q['name'].encode('latin-1')[:15].ljust(32, b'\0') + \
            struct.pack('<I', len(d))[:3] + d
        smpl += chunk('SMPL', pay)
    sect = bytes([len(s.sects)]) + b''.join(struct.pack('<H', st) + nm.encode('latin-1')[:9].ljust(10, b'\0')
                                            for st, nm in s.sects)
    body = chunk('SONG', song) + chunk('TRKS', trks) + chunk('INST', inst) + chunk('PATT', patt) + \
        chunk('DROW', drow) + chunk('SECT', sect) + chunk('REGN', regn) + smpl + \
        chunk('END_', b'')
    return b'VCS\x1a\x01\x04' + struct.pack('<HIHH', 16, 16 + len(body), 0, 0) + body


def read(b):
    """the song, or VcsError (as Composer refuses it)"""
    if len(b) < 16 or b[:4] != b'VCS\x1a':
        raise VcsError('', 'not a Composer song')
    if b[4] != 1:
        raise VcsError('', 'made by a newer Composer')
    if struct.unpack('<H', b[6:8])[0] != 16:
        raise VcsError('', 'damaged')
    s = Song()
    for k in s.tracks:
        k['notes'] = []
    p = 16
    seen = set()
    ins = list(range(NT))
    while True:
        if p + 8 > len(b):
            raise VcsError('', 'damaged')
        cid = b[p:p + 4].decode('latin-1')
        ln = struct.unpack('<I', b[p + 4:p + 8])[0]
        pay = b[p + 8:p + 8 + ln]
        if len(pay) != ln or p + 10 + ln > len(b):
            raise VcsError(cid, 'damaged')
        crc = struct.unpack('<H', b[p + 8 + ln:p + 10 + ln])[0]
        p += 10 + ln
        known = cid in ('SONG', 'TRKS', 'INST', 'PATT', 'CLIP', 'DROW', 'SECT', 'SMPL', 'REGN', 'END_')
        if not known:
            continue
        if crc != crc16(pay):
            raise VcsError(cid, 'a part of the file is damaged')
        if cid == 'END_':
            if ln:
                raise VcsError(cid, 'damaged')
            break
        if cid == 'SONG':
            if ln < 61:
                raise VcsError(cid, 'damaged')
            s.title = pay[:40].split(b'\0')[0].decode('latin-1')
            tempo, num, den, ppq, key, scale, ls, le, end, fl = struct.unpack('<HBBHBBIIIB', pay[40:61])
            s.lend = 0
            if b[5] >= 2:
                if le > end:
                    raise VcsError(cid, 'damaged')
                s.lend = le if le != end else 0
                le = end
            s.bpm, s.beats, s.loop = tempo // 100, num, fl & 1
            bt = num * PPQ if num in (3, 4) else 0
            if not 40 <= s.bpm <= 250 or not bt or ppq != PPQ or not le or le > 0xFFFF or le % bt or le // bt > 128:
                raise VcsError(cid, 'damaged')
            s.bars = le // bt
            s.lstart = ls
            if ls >= le:
                raise VcsError(cid, 'damaged')
            if ln >= 65:
                s.key, s.master, s.swing = pay[61], pay[62] & 15, pay[63] if 50 <= pay[63] <= 75 else 50
        elif cid == 'TRKS':
            n = pay[0]
            if n > NT or ln != 1 + n * 32:
                raise VcsError(cid, 'damaged')
            for i in range(n):
                d = pay[1 + 32 * i:33 + 32 * i]
                t = d[0]
                if t >= NT or d[13] > 3 or d[15] > 15 or d[16] > 2:
                    raise VcsError(cid, 'damaged')
                k = s.tracks[t]
                k.update(name=d[1:13].split(b'\0')[0].decode('latin-1'), kind=d[13], vol=d[15], pan=d[16],
                         mute=d[17] & 1, solo=d[18] & 1, colour=d[19] & 15)
                k['bright'], k['attack'], k['release'], k['vib'], k['octave'], k['flat'], k['custom'] = struct.unpack(
                    '<bbbBbBB', d[24:31])
                k['vib'] &= 7
                k['like'] = d[31] & 127
                if d[13] == 2:
                    k['slot'] = d[31] if 1 <= d[31] <= 16 else 1
                k['flat'] &= 1
                ins[t] = d[14]
        elif cid == 'INST':
            n, q = pay[0], 1
            for i in range(n):
                if q + 21 > ln:
                    raise VcsError(cid, 'damaged')
                iid, be = pay[q], pay[q + 1]
                src = pay[q + 18]
                dl = struct.unpack('<H', pay[q + 19:q + 21])[0]
                data = pay[q + 21:q + 21 + dl]
                if len(data) != dl or be > 3 or (be == 0 and dl != 26) or (be == 1 and dl != KIT_LEN) or (be == 2 and dl) \
                        or (be == 3 and dl != 6):
                    raise VcsError(cid, 'damaged')
                q += 21 + dl
                for t in range(NT):
                    if ins[t] == iid and s.tracks[t]['kind'] != 1 and be == 0:
                        s.tracks[t]['prog'] = src & 127 if src != 0xFF else s.tracks[t].get('like', 0)
                        s.tracks[t]['patch'] = bytes(data)
                        s.tracks[t]['pname'] = pay[q - 19 - dl:q - 3 - dl].split(b'\0')[0].decode('latin-1')
                        s.tracks[t]['custom'] = 2 if src == 0xFF else s.tracks[t]['custom']
                    if ins[t] == iid and s.tracks[t]['kind'] == 3 and be == 3:
                        s.tracks[t].update(prog=src & 127, psg=bytes(data), custom=0,
                                           pname=pay[q - 19 - dl:q - 3 - dl].split(b'\0')[0].decode('latin-1'))
                if be == 1:
                    s.kit = bytes(data)
            if q != ln:
                raise VcsError(cid, 'damaged')
        elif cid == 'PATT':
            n, q = pay[0], 1
            if n > NT:
                raise VcsError(cid, 'damaged')
            for i in range(n):
                t = pay[q]
                plen, cnt = struct.unpack('<HH', pay[q + 13:q + 17])
                if t >= NT or cnt > NOTE_MAX:
                    raise VcsError(cid, 'damaged')
                q += 17
                notes = [struct.unpack('<HHBBBB', pay[q + 8 * j:q + 8 * j + 8]) for j in range(cnt)]
                q += 8 * cnt
                ln_ = s.length()
                for j, nn in enumerate(notes):
                    if nn[0] >= ln_ or not nn[1] or nn[2] > 127 or (j and (notes[j - 1][0], notes[j - 1][2]) >
                                                                      (nn[0], nn[2])):
                        raise VcsError(cid, 'damaged')
                s.tracks[t]['notes'] = [(nn[0], min(nn[1], ln_ - nn[0]), nn[2], nn[3], nn[4] & ~1, nn[5])
                                        for nn in notes]
        elif cid == 'DROW':
            n = pay[0]
            if not n or n > 16 or ln != 1 + 8 * n:
                raise VcsError(cid, 'damaged')
            s.drows = []
            for i in range(n):
                src, note = pay[1 + 8 * i], pay[8 + 8 * i]
                r = (note if src & 0x80 else src, pay[2 + 8 * i] & 15, pay[7 + 8 * i] & 1, pay[7 + 8 * i] >> 1 & 1)
                st, ch = pay[5 + 8 * i], pay[6 + 8 * i] & 3
                st = 0 if st > 16 or st == 1 else st
                if st or ch:
                    r += (src & 0x7F if src & 0x80 else 0, st, ch)
                elif src & 0x80:
                    r += (src & 0x7F,)
                s.drows.append(r)
        elif cid == 'REGN':
            n = pay[0]
            if n > 64 or ln != 1 + 16 * n:
                raise VcsError(cid, 'damaged')
            s.regions = [struct.unpack('<BHHB', pay[1 + 16 * i:7 + 16 * i]) +
                         (pay[7 + 16 * i:17 + 16 * i].split(b'\0')[0].decode('latin-1'),) for i in range(n)]
        elif cid == 'SMPL':
            k = pay[0]
            cnt = pay[52] | pay[53] << 8 | pay[54] << 16
            if not 1 <= k <= 16 or ln != 55 + cnt or not 0 < cnt <= 32767:
                raise VcsError(cid, 'damaged')
            ts = pay[8] | pay[9] << 8
            te = pay[11] | pay[12] << 8
            if te > cnt or ts >= te:
                ts, te = 0, cnt
            s.samples[k] = dict(mode=pay[1] if pay[1] <= 2 else 0, root=pay[3] & 127, vol=pay[5] & 3, ts=ts, te=te,
                                name=pay[20:35].split(b'\0')[0].decode('latin-1'), data=bytes(pay[55:]))
        elif cid == 'SECT':
            n = pay[0]
            if n > 32 or ln != 1 + 12 * n:
                raise VcsError(cid, 'damaged')
            s.sects = [(struct.unpack('<H', pay[1 + 12 * i:3 + 12 * i])[0],
                        pay[3 + 12 * i:13 + 12 * i].split(b'\0')[0].decode('latin-1')) for i in range(n)]
        elif cid == 'CLIP':
            n = struct.unpack('<H', pay[:2])[0]
            if n > 1024 or ln != 2 + 10 * n:
                raise VcsError(cid, 'damaged')
        seen.add(cid)
    if not {'SONG', 'TRKS'} <= seen:
        raise VcsError('', 'damaged')
    return s


def dump(s):
    out = ['title %r, %d BPM, %d/4, %d bars (%d ticks), loop %s' % (s.title, s.bpm, s.beats, s.bars, s.length(),
                                                                     'on' if s.loop else 'off')]
    names = gm_names()
    for t, k in enumerate(s.tracks):
        out.append('track %d %r: %s, volume %d, pan %s%s%s, %d notes' % (
            t + 1, k['name'], 'drums' if k['kind'] == 1 else 'sample' if k['kind'] == 2 else
            'PSG ' + k['pname'] if k['kind'] == 3 else names[k['prog']], k['vol'], 'LCR'[k['pan']],
            ', muted' if k['mute'] else '', ', solo' if k['solo'] else '', len(k['notes'])))
        for n in k['notes']:
            out.append('    tick %5d  length %4d  pitch %3d  velocity %3d' % n[:4])
    return '\n'.join(out)


if __name__ == '__main__':
    if len(sys.argv) != 3 or sys.argv[1] not in ('--dump', '--check'):
        sys.exit(__doc__)
    try:
        song = read(open(sys.argv[2], 'rb').read())
    except VcsError as e:
        sys.exit('refused: %s' % e)
    print(dump(song) if sys.argv[1] == '--dump' else 'ok')
