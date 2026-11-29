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


def main():
    d = sys.argv[1]
    b1 = vcs.write(eng1())
    for name, b in (('ENG1.VCS', b1), ('ENG2.VCS', vcs.write(eng2())), ('ENG3.VCS', vcs.write(eng3())),
                    ('ENG4.VCS', vcs.write(eng4())), ('ENG5.VCS', vcs.write(eng5())),
                    ('REG.VCS', vcs.write(reg_song())), ('REC.VCS', vcs.write(rec_song()))):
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
