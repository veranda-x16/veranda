#!/usr/bin/env python3
"""A BLAST GRID song into a Veranda Composer song (.VCS 1.1; DECISIONS
V225). MIT licence (see LICENSE); stdlib only. BLAST GRID's music is its
author's: this tool only reads it (its sources and its own parser,
tools/mk_music.py, are read where they are).

usage: bg2vcs.py <BlastGrid folder> <song.txt> <out.vcs>   one song
       bg2vcs.py <BlastGrid folder> --all <folder>         every song of the
                                                          manifest, NAME.VCS
       (each prints what the song loses)

What maps to what:
  sections and order   the order's sections one after another, each one a
                       named section (SECT) and, on each track that plays
                       in it, a region (REGN: the same section at the same
                       transpose a linked copy); "|" the
                       loop's start (no "|": played once); +N/-N transposes
                       the melodic channels
  ch NAME N inst=..    a melodic track: its name, its patch (INST: a patch
                       of its own, the inst's operators; vol= added to the
                       carriers' TL as mk_music.py does), its pan
  drums kit=..         the drum track: each kit letter a GM drum note (k 36,
                       t 45, s 38, h 42, o 46, c 49; others 39 up), its FM
                       drum (the kit's patch, its first note's KC) in the
                       kit; a noise drum (nfrq) keeps the ROM's GM drum
  tempo T1 [T2 ..]     ticks a row (a row a sixteenth): the tempo nearest
                       59.52 x 60 / (4 x the mean); two values, the first's
                       share as Composer's swing (7 6: 54 %)
  notes                C4 (a note), - (held), . (a rest); ^E5 (legato) a new
                       note; C4:047 (an arpeggio) the chord's notes at once;
                       gate=G the note G ticks shorter
Lost (reported): @inst changes (the channel keeps its first patch), kf=
detune, the LFO's own settings (Composer's LFO plays the patches' vibrato),
the arpeggios' movement (a chord instead), the drums' pitch sweeps (their
first note) and noise, a groove of more than two values (its mean), what
does not fit a track's 1,000 notes or the 8 tracks, the song past 170 bars.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import vcs  # noqa: E402

TICK_HZ = 8e6 / (800 * 525 * 8 / 25)
DRUM_GM = {'k': 36, 't': 45, 's': 38, 'h': 42, 'o': 46, 'c': 49}
COLS = [10, 13, 8, 9, 6, 7, 11, 15]
CREDIT = 'Music from BLAST GRID by Marcin Spoczynski'


def mk(bg):
    sys.path.insert(0, os.path.join(bg, 'tools'))
    import mk_music
    return mk_music


def patch_bytes(m, p, vol=0):
    """mk_music.Patch -> Composer's 26 registers ($20 $38 $40.. $F8)"""
    car = m.CARRIERS[p.con]
    b = [(3 << 6) | (p.fb << 3) | p.con, (p.pms << 4) | p.ams]
    ops = [p.ops[o] for o in m.OPS]
    b += [(o[8] << 4) | o[7] for o in ops]
    b += [min(127, o[5] + (vol if car >> i & 1 else 0)) for i, o in enumerate(ops)]
    b += [(o[6] << 6) | o[0] for o in ops]
    b += [(o[10] << 7) | o[1] for o in ops]
    b += [(o[9] << 6) | o[2] for o in ops]
    b += [(o[4] << 4) | o[3] for o in ops]
    return bytes(b)


def convert(bg, path):
    """(vcs.Song, [what it loses])"""
    m = mk(bg)
    patches, kits = m.parse_instruments(os.path.join(bg, 'data', 'music', 'instruments.txt'))
    sg = m.parse_song(path, kits)
    lost = []
    s = vcs.Song()
    s.title = sg.name.title().replace('_', ' ')
    s.tracks = []
    g = sg.groove
    mean = sum(g) / len(g)
    bpm = TICK_HZ * 60 / (4 * mean)
    s.bpm = max(40, min(250, int(round(bpm))))
    if bpm < 39.5 or bpm > 250.5:
        lost.append('its tempo (%.1f BPM) out of Composer\'s 40-250: played at %d' % (bpm, s.bpm))
    s.swing = 50
    if len(g) == 2:
        s.swing = max(50, min(75, int(round(100.0 * g[0] / (g[0] + g[1])))))
    elif len(g) > 2:
        lost.append('a groove of %d values played at its mean' % len(g))
    if sg.lfo:
        lost.append('its LFO settings (Composer\'s own LFO plays the vibrato)')
    tpr = mean                                  # BG ticks a row
    ct = 24.0 / tpr                             # Composer ticks a BG tick
    melodic = sorted(sg.chans.values(), key=lambda c: c.ch)
    if len(melodic) > 7:
        lost.append('channels past the 7th (%s)' % ', '.join(c.name for c in melodic[7:]))
        melodic = melodic[:7]
    kit = kits.get(sg.kit) if sg.kit else None
    # the tracks: the drums first (when the song has them), then the channels
    if kit:
        s.tracks.append(dict(name='Drums', kind=1, prog=0, vol=12, pan=1, mute=0, solo=0, colour=COLS[0], patch=bytes(26),
                             notes=[]))
    for c in melodic:
        p = patches[c.inst]
        s.tracks.append(dict(name=c.name[:12].title(), kind=0, prog=0, vol=12, pan={1: 0, 2: 2, 3: 1}[c.pan], mute=0,
                             solo=0, colour=COLS[len(s.tracks) % 8], patch=patch_bytes(m, p, c.vol), notes=[]))
        if c.kf:
            lost.append('%s\'s detune (kf=%d)' % (c.name, c.kf))
    while len(s.tracks) < 8:
        s.tracks.append(dict(name='Track %d' % (len(s.tracks) + 1), kind=0, prog=0, vol=12, pan=1, mute=0, solo=0,
                             colour=COLS[len(s.tracks)], patch=patch_bytes(m, patches['sine']), notes=[]))
    for k in s.tracks:
        k.update(bright=0, attack=0, release=0, vib=0, octave=0, flat=0, custom=2 if not k['kind'] else 0,
                 pname='')
    like = {'bass': 38, 'growl': 39, 'square': 80, 'brass': 61, 'flute': 73, 'pad': 89, 'pluck': 46, 'bell': 14,
            'organ': 16, 'clav': 7, 'sine': 80}
    for i, c in enumerate(melodic):
        s.tracks[i + (1 if kit else 0)]['pname'] = c.inst
        s.tracks[i + (1 if kit else 0)]['prog'] = like.get(c.inst, 80)
    # the kit: each letter a GM note, its FM drum in the kit (noise: the ROM's)
    kitb = bytearray(61 * 28)
    dmap = {}
    if kit:
        nxt = 39
        for key, d in sorted(kit.items()):
            n = DRUM_GM.get(key)
            if n is None:
                while nxt in DRUM_GM.values() or nxt in dmap.values():
                    nxt += 1
                n = nxt
            dmap[key] = n
            if d.nfrq is not None:
                lost.append('drum %s: its noise (the ROM\'s GM drum %d plays it)' % (key, n))
                continue
            kc = m.midi_kc(d.notes[0])
            kitb[(n - 27) * 28:(n - 26) * 28] = patch_bytes(m, patches[d.inst]) + bytes([kc, 0])
            if len(d.notes) > 1:
                lost.append('drum %s: its pitch sweep (its first note)' % key)
        s.drows = [(dmap[k], 12, 0, 0) for k in sorted(dmap, key=lambda k: dmap[k])][:16]
    s.kit = bytes(kitb)
    # the order: rows one after another
    row = 0
    s.sects = []
    s.lstart = 0
    s.loop = 1 if sg.loop is not None else 0
    cur = {}                                    # a channel's sounding notes: [(start row, pitch)]
    insts = 0
    arps = 0
    legato = 0

    def end(t, r, gate):
        for (r0, p) in cur.get(t, []):
            dur = max(1, int(round((r - r0) * 24 - gate * ct)))
            s.tracks[t]['notes'].append((r0 * 24, dur, p, 100, 0, 0))
        cur[t] = []

    for oi, (name, tr) in enumerate(sg.order):
        if oi == sg.loop:
            s.lstart = row * 24
        rows, content = sg.sections[name]
        if len(s.sects) < 32:
            s.sects.append((row * 24, name[:9]))
        for i, c in enumerate(melodic):
            t = i + (1 if kit else 0)
            toks = content.get(c.name)
            if toks is None and c.echo and c.echo[0] in content:
                toks = m.echo_tokens(content[c.echo[0]], c.echo[1], rows)
            if toks is None:
                end(t, row, c.gate)
                continue
            toks = [x for x in toks if not x.startswith('@') or not (insts := insts + 1)]
            for r, tok in enumerate(toks[:rows]):
                if tok == '-':
                    continue
                end(t, row + r, c.gate)
                if tok == '.':
                    continue
                if tok.startswith('^'):
                    legato += 1
                    tok = tok[1:]
                arp = ''
                if ':' in tok:
                    tok, arp = tok.split(':', 1)
                    arps += 1
                p = m.note_midi(tok) + tr
                ps = [p] + [p + int(a, 36) for a in arp if int(a, 36)]
                cur[t] = [(row + r, q) for q in ps if 0 <= q <= 127]
        if kit and 'drums' in content:
            for r, tok in enumerate(content['drums'][:rows]):
                for key in tok:
                    if key in dmap:
                        d = kit[key]
                        s.tracks[0]['notes'].append(((row + r) * 24, max(6, int(round(d.gate * ct))), dmap[key], 110,
                                                     0, 0))
        row += rows
    for t in list(cur):
        end(t, row, 0)
    # (V226) the regions: a track's a section where it has notes; the same
    # section at the same transpose a linked copy
    regs, links = [], {}
    starts = []
    r0 = 0
    for name, tr in sg.order:
        starts.append((r0, sg.sections[name][0], name, tr))
        r0 += sg.sections[name][0]
    for t, k in enumerate(s.tracks):
        for st, rows, name, tr in starts:
            a, b = st * 24, (st + rows) * 24
            if not any(a <= n[0] < b for n in k['notes']):
                continue
            key = (t, name, tr)
            n_same = sum(1 for x in starts if (x[2], x[3]) == (name, tr))
            lk = 0
            if n_same > 1:
                lk = links.setdefault(key, len(links) + 1)
            regs.append((t, a, b - a, lk, name[:9]))
    if len(regs) > 64:
        lost.append('%d regions past the 64 (their notes play, not shown)' % (len(regs) - 64))
        regs = regs[:64]
    s.regions = regs
    if insts:
        lost.append('%d instrument changes (@inst): each channel keeps its first patch' % insts)
    if arps:
        lost.append('%d arpeggios played as chords' % arps)
    if legato:
        lost.append('%d legato notes played as new notes' % legato)
    bars = (row + 15) // 16
    if bars * 384 > 0xFFFF:
        lost.append('the song past bar 170')
        bars = 170
    if row % 16:
        lost.append('%d rows of silence to finish its last bar' % (16 - row % 16))
    s.bars = bars
    ln = s.length()
    for k in s.tracks:
        ns = sorted({(n[0], n[2]): n for n in k['notes'] if n[0] < ln}.values(), key=lambda n: (n[0], n[2]))
        ns = [(n[0], min(n[1], ln - n[0]), n[2], n[3], n[4], n[5]) for n in ns]
        if len(ns) > vcs.NOTE_MAX:
            lost.append('%s: %d notes past the 1,000' % (k['name'], len(ns) - vcs.NOTE_MAX))
            ns = ns[:vcs.NOTE_MAX]
        k['notes'] = ns
    s.title = (s.title + ' - BLAST GRID')[:40]
    return s, lost


def main():
    a = sys.argv[1:]
    if len(a) != 3:
        sys.exit(__doc__)
    bg = a[0]
    if a[1] == '--all':
        man = os.path.join(bg, 'data', 'music', 'manifest.txt')
        os.makedirs(a[2], exist_ok=True)
        for line in open(man):
            w = line.split()
            if len(w) != 3 or line.startswith('#'):
                continue
            s, lost = convert(bg, os.path.join(bg, 'data', 'music', w[2]))
            out = os.path.join(a[2], w[1] + '.VCS')
            open(out, 'wb').write(vcs.write(s))
            print('%-12s %3d bars, %3d BPM, swing %d %%, %d notes; loses: %s' % (
                w[1], s.bars, s.bpm, s.swing, sum(len(k['notes']) for k in s.tracks), '; '.join(lost) or 'nothing'))
        return
    s, lost = convert(bg, a[1])
    open(a[2], 'wb').write(vcs.write(s))
    print('loses: ' + ('; '.join(lost) or 'nothing'))


if __name__ == '__main__':
    main()
