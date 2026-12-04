#!/usr/bin/env python3
"""Gate composer (DECISIONS V218): the songs the test build opens, written
by tools/vcs.py into a folder (the card's DOCUMENTS):
  ENG1.VCS  120 BPM, 4/4, 2 bars, looping: kick on the beats, hats on the
            eighths a 1/32 late, a bass with 1/32 starts and a note cut at
            the loop's end, three-note chords, a muted track
  ENG2.VCS  60 BPM, 3/4, 1 bar, not looping (it stops by itself)
  ENG3.VCS  250 BPM, 4/4, 1 bar: long notes on three tracks, more than the
            6 channels they share (stealing)
  CRC.VCS   ENG1 with a note's byte changed (PATT's CRC), V2.VCS version
            2, UNK.VCS ENG1 with a chunk not known (META) before END_
  LONG.VCS  (V330) 72 bars (Tracks: a card a bar): eight tracks with
            regions and notes over bars 41-72, to the timeline's right
            end (x 512-623); LONGE.VCS the same tracks with no notes
  PSG.VCS   (V660) PSG tracks beside FM ones (psg_song)
  IMP.MID   (V663) a MIDI file to import (imp_mid)
  EDIT.VCS  (V664, V665) drum steps and regions to edit (edit_song)
usage: composer_files.py <folder>
MIT licence (see LICENSE)."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import vcs  # noqa: E402
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import mksamples  # noqa: E402
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import samples_model  # noqa: E402


def eng1():
    s = vcs.Song()
    s.title = 'Engine one'
    s.bpm, s.beats, s.bars, s.loop = 120, 4, 2, 1
    for b in range(8):
        s.add(0, b * 96, 24, 36, 120)
    for e in range(16):
        s.add(0, e * 48 + 12, 12, 42, 80)
    for i, (t, d, p) in enumerate([(12, 36, 33), (60, 24, 36), (108, 48, 40), (204, 84, 33), (300, 60, 45),
                                   (396, 12, 33), (420, 132, 38), (600, 96, 40), (700, 200, 43)]):
        s.add(1, t, d, p, 100)
    for t in (0, 384):
        for p in (60, 64, 67):
            s.add(2, t, 360, p, 90)
    s.add(3, 0, 96, 72)
    s.tracks[3]['mute'] = 1
    return s


def psg_song():
    """(V660) PSG.VCS: 120 BPM, 4/4, 2 bars, looping: FM kick and bass, a
    PSG lead (Square lead) in eighths, PSG hats (Noise hat) in sixteenths at
    the left, a PSG pad (Triangle pad, Tone's Attack -2) of three-note chords"""
    s = vcs.Song()
    s.title = 'PSG one'
    s.bpm, s.beats, s.bars, s.loop = 120, 4, 2, 1
    for b in range(8):
        s.add(0, b * 96, 24, 36, 120)
    for i, p in enumerate((33, 33, 36, 38)):
        s.add(1, i * 192, 180, p, 100)
    s.psg(2, 0)
    s.tracks[2]['name'] = 'Chip'
    for i, p in enumerate((72, 76, 79, 76, 74, 77, 81, 77, 72, 76, 79, 84, 83, 79, 76, 74)):
        s.add(2, i * 48, 40, p, 64 + 4 * i)
    s.psg(3, 6)
    s.tracks[3].update(name='Hats', vol=9, pan=0)
    for i in range(32):
        s.add(3, i * 24, 6, 84, 100 if i % 4 == 0 else 70)
    s.psg(4, 3)
    s.tracks[4].update(name='Pad', attack=-2)
    for t in (0, 384):
        for p in (60, 64, 67):
            s.add(4, t, 360, p, 90)
    return s


def vlq(v):
    b = [v & 0x7F]
    v >>= 7
    while v:
        b.insert(0, 0x80 | (v & 0x7F))
        v >>= 7
    return bytes(b)


def smf(tracks, div, fmt=1):
    """(V663) a Standard MIDI File: tracks [[(tick, bytes)]] (any order:
    sorted here, stable)"""
    out = b'MThd' + struct.pack('>IHHH', 6, fmt, len(tracks), div)
    for evs in tracks:
        evs = sorted(evs, key=lambda e: e[0])
        body, last = b'', 0
        for t, e in evs:
            body += vlq(t - last) + e
            last = t
        body += vlq(0) + b'\xff\x2f\x00'
        out += b'MTrk' + struct.pack('>I', len(body)) + body
    return out


def imp_mid():
    """(V663) IMP.MID: type 1, 480 a quarter note, 100 BPM, 3/4: Piano
    (channel 1: program 5 then 7, volume 100, pan 20; chords, a note 7
    ticks late, a note past bar 128), Bass (channel 2, program 33, running
    status, note-ons of velocity 0 as offs), Drums (channel 10: kick, snare,
    hats, a hat 5 ticks after another, note 20 the kit lacks), More
    (channels 3-9 and 11-12: a note each, more channels than tracks)"""
    d = 480
    bar = 3 * d
    cond = [(0, b'\xff\x03\x06Import'), (0, b'\xff\x51\x03' + (600000).to_bytes(3, 'big')),
            (0, b'\xff\x58\x04\x03\x02\x18\x08')]
    pno = [(0, b'\xff\x03\x05Piano'), (0, b'\xc0\x05'), (0, b'\xb0\x07\x64'), (0, b'\xb0\x0a\x14'),
           (bar, b'\xc0\x07')]
    for i, (t, n) in enumerate([(0, 60), (0, 64), (0, 67), (d + 7, 62), (2 * d, 65), (bar, 60), (bar, 64),
                                (bar + d, 72)]):
        pno += [(t, bytes([0x90, n, 80 + i])), (t + d - 30, bytes([0x80, n, 0]))]
    pno += [(129 * bar, b'\x90\x30\x50'), (129 * bar + d, b'\x80\x30\x00')]
    bass = [(0, b'\xff\x03\x04Bass'), (0, b'\xc1\x21')]
    ev = b''
    for i in range(6):
        bass += [(i * d, bytes([0x91, 36 + i, 100])), (i * d + d // 2, bytes([36 + i, 0]))]   # (running status)
    drums = [(0, b'\xff\x03\x05Drums')]
    for b in range(2):
        for k in range(3):
            t = b * bar + k * d
            drums += [(t, bytes([0x99, 36 if k == 0 else 38 if k == 1 else 36, 110])), (t + 60, bytes([0x89, 36 if k != 1 else 38, 0]))]
        for e in range(6):
            t = b * bar + e * d // 2
            drums += [(t, b'\x99\x2a\x46'), (t + 40, b'\x89\x2a\x00')]
    drums += [(5, b'\x99\x2a\x46'), (45, b'\x89\x2a\x00'), (d, b'\x99\x14\x50'), (d + 50, b'\x89\x14\x00')]
    more = [(0, b'\xff\x03\x04More')]
    for i, c in enumerate([2, 3, 4, 5, 6, 7, 8, 10, 11]):
        more += [(i * 120, bytes([0x90 | c, 70 + i, 90])), (i * 120 + 240, bytes([0x80 | c, 70 + i, 0]))]
    return smf([cond, pno, bass, drums, more], d)


def edit_song():
    """(V664, V665) EDIT.VCS: 120 BPM, 4/4, 2 bars: drums in bar 1 (kick on
    the beats, a repeat on the third; snare on 2 and 4; hats on the
    eighths, a flam on the second), Bass's region over bar 1 (four notes),
    Keys' over bar 2 (two notes), track 4 a PSG one"""
    s = vcs.Song()
    s.title = 'Edit'
    s.bpm, s.beats, s.bars, s.loop = 120, 4, 2, 1
    n = s.tracks[0]['notes']
    for st in (0, 4, 8, 12):
        n.append((st * 24, 24, 36, 120, 0, 1 if st == 8 else 0))
    for st in (4, 12):
        n.append((st * 24, 24, 38, 100, 0, 0))
    for st in range(0, 16, 2):
        n.append((st * 24, 24, 42, 80, 0, 4 if st == 2 else 0))
    n.sort(key=lambda x: (x[0], x[2]))
    for i, p in enumerate((36, 38, 40, 41)):
        s.add(1, i * 96, 96, p, 100)
    s.add(2, 384, 192, 60, 90)
    s.add(2, 576, 192, 64, 90)
    s.psg(3, 0)
    s.regions = [(0, 0, 768, 0, 'Drums'), (1, 0, 384, 0, 'Bass'), (2, 384, 384, 0, 'Keys')]
    return s


def eng2():
    s = vcs.Song()
    s.title = 'Engine two'
    s.bpm, s.beats, s.bars, s.loop = 60, 3, 1, 0
    for i in range(6):
        s.add(1, i * 48, 40, 48 + i, 100)
    s.add(2, 0, 288, 60)
    s.add(0, 0, 24, 36)
    s.add(0, 192, 24, 38)
    return s


def eng3():
    s = vcs.Song()
    s.title = 'Engine three'
    s.bpm, s.beats, s.bars, s.loop = 250, 4, 1, 1
    for i in range(8):
        s.add(1, i * 24, 300, 40 + i)
        s.add(2, i * 48, 200, 60 + i)
        s.add(4, i * 36, 100, 70 + i)
    for i in range(16):
        s.add(0, i * 24, 12, 42 if i & 1 else 36)
    return s


def eng4():
    """(V222, V223) 120 BPM, 4/4, 2 bars looping from bar 2: velocities 8-127
    on a bass (their levels), a kit with a loud kick, a quiet snare and a
    muted hat row, 75 % swing (the off-beat sixteenths 12 ticks late), the
    lead an octave up with a flat velocity, the master 2 down"""
    s = vcs.Song()
    s.title = 'Engine four'
    s.bpm, s.beats, s.bars, s.loop, s.lstart = 120, 4, 3, 1, 384
    s.lend = 768                        # (V226: the cycle bar 2 of 3: bar 3's notes never play)
    s.add(2, 800, 50, 70)
    s.add(2, 1000, 50, 72)
    s.swing, s.master = 75, 2
    s.drows = [(36, 15, 0, 0), (38, 6, 0, 0), (42, 12, 1, 0), (46, 12, 0, 0), (39, 12, 0, 0), (45, 12, 0, 0),
               (50, 12, 0, 0), (49, 12, 0, 0)]
    for i in range(16):
        s.add(1, i * 48 + (24 if i & 1 else 0), 20, 36 + i, 8 + i * 8 - (1 if i == 15 else 0))
    for i in range(8):
        s.add(0, i * 96, 24, 36, 127)
        s.add(0, i * 96 + 48, 24, 38, 64)
        s.add(0, i * 96 + 24, 24, 42, 100)
        s.add(0, i * 96 + 72, 24, 46, 90)
    for i in range(4):
        s.add(3, i * 192 + 24, 96, 60 + i, 20 + 30 * i)
    s.tracks[3]['octave'], s.tracks[3]['flat'] = 1, 1
    s.tracks[1]['vol'] = 10
    return s


def smp_song(kick):
    """(V224) SMP.VCS: a kick sample (the model's import of the kit's
    KICK.WAV) on the kick's row, played on the beats; nothing else sounds"""
    s = vcs.Song()
    s.title = 'Samples'
    s.bpm, s.bars, s.loop = 120, 2, 1
    s.drows[0] = (36, 12, 0, 0, 1)
    s.samples[1] = dict(mode=0, root=60, vol=0, ts=0, te=len(kick), name='Kick', data=bytes(v & 255 for v in kick))
    for b in range(8):
        s.add(0, b * 96, 24, 36, 127)
    return s


def zsms_song(kick, bass):
    """(V233) ZSMS.VCS, for the ZSM export: two samples (the kit's kick on
    the kick's row, its bass sound on the snare's), an FM hat row and an FM
    bass line; 120 BPM, 2 bars looping"""
    s = vcs.Song()
    s.title = 'ZSM samples'
    s.bpm, s.bars, s.loop = 120, 2, 1
    s.drows[0] = (36, 12, 0, 0, 1)
    s.drows[1] = (38, 12, 0, 0, 2)
    s.samples[1] = dict(mode=0, root=60, vol=0, ts=0, te=len(kick), name='Kick', data=bytes(v & 255 for v in kick))
    s.samples[2] = dict(mode=0, root=60, vol=1, ts=0, te=len(bass), name='Bass', data=bytes(v & 255 for v in bass))
    for b in range(8):
        s.add(0, b * 96, 24, 36, 127)
        s.add(0, b * 96 + 48, 24, 38, 90)
        s.add(0, b * 96 + 24, 12, 42, 80)
        s.add(1, b * 96, 72, 40 + (b & 3) * 2, 100)
    return s


def rec_song():
    """(V234) REC.VCS, for the recording session: 120 BPM, 2 bars, no
    cycle (the take ends with the song); the bass (track 2) a note of its
    own inside its one region, over bar 1; the kit a snare at the second
    beat (velocity 50) and no region"""
    s = vcs.Song()
    s.title = 'Recording'
    s.bpm, s.bars, s.loop = 120, 2, 0
    s.add(1, 200, 48, 50, 90)
    s.add(0, 96, 24, 38, 50)
    s.regions = [(1, 0, 384, 0, 'A')]
    return s


def eng5():
    """(V229) the drums' repeats, flams and choke: 120 BPM, 2 bars looping;
    kicks with 2, 3 and 4 repeats, snares with flams, a closed hat cutting
    the open one (one choke group), a row of 3 steps against the bar's 16"""
    s = vcs.Song()
    s.title = 'Engine five'
    s.bpm, s.bars, s.loop = 120, 2, 1
    s.drows = [(36, 12, 0, 0, 0, 0, 0), (38, 12, 0, 0), (42, 12, 0, 0, 0, 0, 1), (46, 12, 0, 0, 0, 0, 1),
               (39, 12, 0, 0, 0, 3, 0)]
    for i in range(8):
        s.tracks[0]['notes'].append((i * 96, 24, 36, 120, 0, i % 4))
        s.tracks[0]['notes'].append((i * 96 + 48, 24, 38, 100, 0, 4 if i & 1 else 0))
        s.tracks[0]['notes'].append((i * 96 + 24, 72, 46, 90, 0, 0))
        s.tracks[0]['notes'].append((i * 96 + 72, 24, 42, 80, 0, 0))
    for t in range(0, 768, 72):
        s.tracks[0]['notes'].append((t, 24, 39, 70, 0, 0))
    s.tracks[0]['notes'].sort(key=lambda n: (n[0], n[2]))
    return s


def reg_song():
    """(V226) REG.VCS: 4 bars; track 2 (Bass) a region "A" over bar 1 with
    four notes, no other region"""
    s = vcs.Song()
    s.title = 'Regions'
    s.bpm, s.bars, s.loop = 120, 4, 1
    for i in range(4):
        s.add(1, i * 96, 48, 60 + i, 100)
    s.regions = [(1, 0, 384, 0, 'A')]
    return s


def long_song(empty):
    """(V330) LONG.VCS: 72 bars at 120 BPM, not looping; each track a
    region a 8 bars from bar 41 to the end, a note a beat in them (the
    drums a kick); LONGE.VCS (empty) the same tracks, no notes or regions"""
    s = vcs.Song()
    s.title = 'Long'
    s.bpm, s.beats, s.bars, s.loop = 120, 4, 72, 0
    s.regions = []
    if empty:
        return s
    for t in range(8):
        for r in range(4):
            a = (40 + 8 * r) * 384
            s.regions.append((t, a, 8 * 384, 0, 'L%d' % r))
            for b in range(32):
                s.add(t, a + b * 96, 48, 36 if t == 0 else 48 + (b * 5 + t) % 24, 100)
    return s


def main():
    d = sys.argv[1]
    b1 = vcs.write(eng1())
    for name, b in (('ENG1.VCS', b1), ('ENG2.VCS', vcs.write(eng2())), ('ENG3.VCS', vcs.write(eng3())),
                    ('ENG4.VCS', vcs.write(eng4())), ('ENG5.VCS', vcs.write(eng5())),
                    ('REG.VCS', vcs.write(reg_song())), ('REC.VCS', vcs.write(rec_song())),
                    ('LONG.VCS', vcs.write(long_song(0))), ('LONGE.VCS', vcs.write(long_song(1))),
                    ('PSG.VCS', vcs.write(psg_song())), ('IMP.MID', imp_mid()), ('EDIT.VCS', vcs.write(edit_song()))):
        open(os.path.join(d, name), 'wb').write(b)
    kit = dict((n, mksamples.wav(f())) for n, f in mksamples.KIT)
    for n in ('KICK.WAV', 'BASS.WAV'):
        open(os.path.join(d, n), 'wb').write(kit[n])
    for n, b in samples_model.test_files():
        open(os.path.join(d, n), 'wb').write(b)
    open(os.path.join(d, 'SMP.VCS'), 'wb').write(vcs.write(smp_song(samples_model.imp(kit['KICK.WAV']))))
    open(os.path.join(d, 'ZSMS.VCS'), 'wb').write(vcs.write(zsms_song(samples_model.imp(kit['KICK.WAV']),
                                                                      samples_model.imp(kit['BASS.WAV']))))
    p = 16
    pos = {}
    while p < len(b1):
        ln = struct.unpack('<I', b1[p + 4:p + 8])[0]
        pos[b1[p:p + 4].decode()] = p
        p += 10 + ln
    q = bytearray(b1)
    q[pos['PATT'] + 8 + 1 + 17 + 8 + 4] ^= 2
    open(os.path.join(d, 'CRC.VCS'), 'wb').write(bytes(q))
    q = bytearray(b1)
    q[4] = 2
    open(os.path.join(d, 'V2.VCS'), 'wb').write(bytes(q))
    e = pos['END_']
    q = b1[:e] + vcs.chunk('META', b'Author: the gate') + b1[e:]
    q = q[:8] + struct.pack('<I', len(q)) + q[12:]
    open(os.path.join(d, 'UNK.VCS'), 'wb').write(q)
    # (V254) damaged with good CRCs: a velocity of 200, a region past the song's end
    s = eng1()
    n = s.tracks[1]['notes'][0]
    s.tracks[1]['notes'][0] = (n[0], n[1], n[2], 200) + tuple(n[4:])
    open(os.path.join(d, 'VEL.VCS'), 'wb').write(vcs.write(s))
    s = eng1()
    s.regions = [(1, 0, s.length() + 96, 0, 'Past')]
    open(os.path.join(d, 'REGB.VCS'), 'wb').write(vcs.write(s))


main()
