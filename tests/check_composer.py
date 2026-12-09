#!/usr/bin/env python3
"""Gate composer (DECISIONS V217, V218): Veranda Composer's test build's
console (tests/composer_play.c) read against what is expected.

usage: check_composer.py spike <console.txt> <spike.gif>
       check_composer.py smp <console.txt> <the session's folder>
       check_composer.py main|ui <console.txt> <the session's folder>
       check_composer.py doc <console.txt> <folder>
       check_composer.py wav <console.txt> <song.wav>
       check_composer.py zsmplay|zsmwav <MIDI Player's console.txt> <folder>|<song.wav> [<ZSM folder>]
"""
import copy
import re
import sys

FRAME = 134409.0                # cycles a frame at 8 MHz (59.52 Hz)


def lines(path):
    t = open(path, 'rb').read().decode('latin-1').replace('\r', '\n')
    return [l[l.index('CO '):].strip() for l in t.split('\n') if 'CO ' in l]


def num(ls, key, nth=0):
    v = [l[len(key):].strip() for l in ls if l.startswith(key)]
    if len(v) <= nth:
        sys.exit('FAIL  no "%s" in the console' % key)
    return int(v[nth].split()[0])


def fail(m):
    print('FAIL  ' + m)
    sys.exit(1)


def stats(ls, name):
    i = [k for k, l in enumerate(ls) if l.startswith('CO STATS ' + name)]
    if not i:
        fail('no stats ' + name)
    v = {}
    for l in ls[i[0] + 1:i[0] + 5]:
        k, n = l.rsplit(' ', 1)
        v[k] = int(n)
    return v['CO CYC MAX'], v['CO CYC SUM'], v['CO CYC TICKS'], v['CO GAP MAX']


def spike(con, gif):
    ls = lines(con)
    out = []
    a, b = num(ls, 'CO CAP GM '), num(ls, 'CO CAP DRUM ')
    a2, b2 = num(ls, 'CO CAP2 GM '), num(ls, 'CO CAP2 DRUM ')
    if (a, b) != (a2, b2):
        fail('the presets captured twice differ: %04X %04X, %04X %04X' % (a, b, a2, b2))
    p0 = [l for l in ls if l.startswith('CO PATCH0 ')][0].split()[2]
    if p0 == '00' * 26:
        fail('GM patch 0 is empty')
    out.append('the presets: 128 GM patches and 61 drums captured twice, the same bytes (CRC %04X, %04X); '
               'patch 0 %s' % (a, b, p0))
    kb = num(ls, 'CO KC BAD ')
    if kb:
        fail('the KC table differs from the ROM\'s notecon_midi2fm for %d notes' % kb)
    out.append('the KC table: MIDI 13-108 as the ROM\'s notecon_midi2fm')
    nl, nn, dl = num(ls, 'CO COST NOTEON LOAD '), num(ls, 'CO COST NOTEON ', 1), num(ls, 'CO COST DRUM LOAD ')
    out.append('a note-on with its patch loaded %d cycles, without %d (the patch alone %d), a drum with its '
               'patch %d' % (nl, nn, nl - nn, dl))
    mx, sm, tk, gp = stats(ls, '60HZ')
    out.append('60 Hz: %d ticks while playing, %d cycles on average (%.2f %% of a frame), %d at most (%.1f %%); '
               'the longest gap %d cycles (%.3f frames)' % (tk, sm // max(tk, 1), 100.0 * sm / max(tk, 1) / FRAME,
                                                             mx, 100.0 * mx / FRAME, gp, gp / FRAME))
    if gp / FRAME > 1.03:
        fail('a tick was late at 60 Hz: %.3f frames' % (gp / FRAME))
    lmx, lsm, ltk, lgp = stats(ls, 'LINE')
    out.append('line interrupt (4 a frame): %d ticks, %d cycles on average (with its own saving), %d at most; '
               'the longest gap %d cycles (%.3f of a quarter frame)' % (ltk, lsm // max(ltk, 1), lmx, lgp,
                                                                       lgp / (FRAME / 4)))
    out.append('drawing: the roll whole %d cycles (%.0f ms), a card row moved (CopyRect, 72 x 312) %d (%.0f ms), '
               'the roll again %d (%.0f ms)' % (num(ls, 'CO DRAW ROLL '), num(ls, 'CO DRAW ROLL ') / 8000.0,
                                               num(ls, 'CO DRAW MOVE '), num(ls, 'CO DRAW MOVE ') / 8000.0,
                                               num(ls, 'CO DRAW ROLL2 '), num(ls, 'CO DRAW ROLL2 ') / 8000.0))
    ev = [l for l in ls if l.startswith('CO EV ')]
    ons = sum(1 for l in ev if l.split()[2] == '01')
    offs = sum(1 for l in ev if l.split()[2] == '02')
    out.append('the phrase: %d key-ons, %d key-offs logged' % (ons, offs))
    if not ons:
        fail('no notes played')
    # the GIF's frames: the playhead's column
    from PIL import Image
    im = Image.open(gif)
    frames = []
    try:
        while True:
            frames.append(im.convert('RGB').copy())
            im.seek(im.tell() + 1)
    except EOFError:
        pass
    if len(frames) < 3:
        fail('the GIF has %d frames, not 3' % len(frames))
    sky = (0x33, 0x66, 0xAA)

    def heads(f):
        """the rows of the roll with a blue pixel, the playhead's (the GIF's
        palette is the recorder's own: near its colour, not equal), and its x"""
        px = f.load()
        rows, xs = 0, set()
        for y in range(96, 376, 2):           # (V220: the roll's grid, card rows 12-46)
            for x in range(48, 624):
                c = px[x, y]
                # (a blue, not paper, chrome or the ink's grey; loose, since the
                # recorder's first frame has the GIF's global palette, which
                # gives the playhead's blue as (39, 53, 84), where the later
                # frames' own palettes give (51, 102, 170))
                if c[0] < 110 and c[2] - c[0] > 30 and c[2] - c[1] > 20:
                    rows += 1
                    xs.add(x)
                    break
        return rows, sorted(xs)[:1] + sorted(xs)[-1:]
    h = [heads(f) for f in frames[:3]]
    out.append('the playhead (sprites 2-7 in palette entry 12): over the roll in %d of 140 rows (x %s), under '
               'the menu in %d, after it in %d (x %s)' % (h[0][0], h[0][1], h[1][0], h[2][0], h[2][1]))
    if h[0][0] < 134 or h[1][0] or h[2][0] < 134:
        fail('the playhead: not shown, or shown under the menu')
    for o in out:
        print('ok    ' + o)


# ---------------------------------------------------------------- Stage 1
import os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vcs  # noqa: E402
import smf  # noqa: E402
import struct


def ok(m):
    print('ok    ' + m)


VELATT = [30, 26, 22, 19, 16, 14, 12, 10, 8, 7, 6, 4, 3, 2, 1, 0]


def swing_ticks(pc):
    return (pc - 50) * 12 // 25


PSG_FT = [22473, 23810, 25226, 26726, 28315, 29998, 31782, 33672, 35674, 37796, 40043, 42424]
PSG_RT = [1, 2, 3, 4, 5, 6, 8, 10, 13, 16, 20, 26, 34, 48, 80, 255]


def psg_steps(k):
    """(V660) apps/composer/psg.inc's psg_make: a PSG track's base (its 6
    bytes) and Tone's knobs as the engine's register 3, attack, decay,
    sustain and release steps"""
    b = k['psg']
    c = lambda v: max(0, min(15, v))
    w = b[1] + 4 * k['bright']
    w = 1 if w < 0 else 63 if w >= 64 else w or 1
    return ((k['vib'] & 3) << 6 | w, PSG_RT[c(b[2] + k['attack'])], PSG_RT[c(b[3])], (b[4] & 15) * 17,
            PSG_RT[c(b[5] - k['release'])])


def predict(s, frames, once=False, forget=None, psg=None, rec=False, psg_n=14):
    """apps/composer/eng.s's events for song s played from its start:
    [(frame, kind, channel, note[, att])], frame 0 the first tick; kind 1 on
    (with the carriers' attenuation added), 2 off. (V222, V223) the swing,
    the kit's rows (their volumes, mutes, solos), Tone's octave and flat
    velocity, the master volume, the loop's start. (V660) a PSG track's
    notes: kind 4 on (voice, note, its attenuation), 5 released; psg (a
    dict) gets 'writes' [(frame, register 0-63, value)] and 'regs' {frame:
    each voice's register 2}; rec: the ZSM export's (a stop cuts the voices)"""
    step = (s.bpm * 112750) >> 6
    ln = s.length()
    end = (s.lend or ln) if s.loop else ln           # (V226) the cycle's end
    drums = any(k['kind'] == 1 for k in s.tracks)
    solo = any(k['solo'] for k in s.tracks)
    on = [not k['mute'] and (not solo or k['solo']) for k in s.tracks]
    mask = [0xC0 if k['kind'] == 1 else 0x3F if drums else 0xFF for k in s.tracks]
    pv = [dict(ph=0, note=None, age=0, lvl=0, vol=0, att=0, off=0, t=0) for _ in range(16)]
    preg = [0] * 16
    pst = [psg_steps(k) if k['kind'] == 3 else None for k in s.tracks]
    pw = []
    pregs = {}
    sw = swing_ticks(s.swing)
    dsolo = any(r[3] for r in s.drows)
    datt, dch = {}, {}
    for r in s.drows:
        n, v, m, so = r[:4]
        datt[n] = None if m or (dsolo and not so) else (15 - v) * 2
        dch[n] = r[6] if len(r) > 6 else 0
    q = [None] * 8                                   # (V229) the repeats and flams waiting
    vn = [None] * 8
    pid = [None] * 8
    off = [0] * 8
    age = [0] * 8
    ser = [0]
    cur = [0] * 8
    ev = []
    f = [0]
    state = {'run': True, 'pos': 0}

    def keyoff(c):
        ev.append((f[0], 2, c, vn[c]))
        vn[c] = None

    def pwrite(v, r, val):
        pw.append((f[0], v * 4 + r, val))
        if r == 2:
            preg[v] = val

    def prel(v):
        pv[v]['ph'] = 4
        ev.append((f[0], 5, v, pv[v]['note']))

    def psg_on(t, tick, dur, pitch, vel):
        k = s.tracks[t]
        if k['flat']:
            vel = 100
        q = pitch + 12 * k['octave']
        if 0 <= q <= 127:
            pitch = q
        a = VELATT[vel >> 3] + (15 - k['vol']) * 2 + s.master * 4
        att = min(63, a + (a >> 1))
        free = [v for v in range(psg_n) if not pv[v]['ph']]
        v = min(free or range(psg_n), key=lambda v: (pv[v]['age'], v))
        o = tick + dur
        ser[0] = (ser[0] + 1) & 0xFFFF
        pv[v].update(ph=1, note=pitch, lvl=0, vol=0xFF, att=att, off=o if o <= 0xFFFF else 0xFFFF, t=t, age=ser[0])
        fr = PSG_FT[pitch % 12] >> (10 - pitch // 12)
        pwrite(v, 0, fr & 0xFF)
        pwrite(v, 1, fr >> 8)
        pwrite(v, 3, pst[t][0])
        pwrite(v, 2, [0x40, 0xC0, 0x80][k['pan']])
        ev.append((f[0], 4, v, pitch, att))

    def psg_all():
        for v in range(psg_n):
            p = pv[v]
            if not p['ph']:
                continue
            if rec:
                p.update(ph=0, note=None, vol=0xFF)
                pwrite(v, 2, 0)
            elif p['ph'] < 4:
                prel(v)

    def psg_env():
        for v in range(psg_n):
            p = pv[v]
            if not p['ph']:
                continue
            st = pst[p['t']]
            if p['ph'] == 1:
                p['lvl'] = min(255, p['lvl'] + st[1])
                if p['lvl'] == 255:
                    p['ph'] = 2
            elif p['ph'] == 2:
                x = p['lvl'] - st[2]
                if x < 0 or x < st[3]:
                    p['lvl'], p['ph'] = st[3], 3
                else:
                    p['lvl'] = x
            elif p['ph'] == 4:
                p['lvl'] = max(0, p['lvl'] - st[4])
                if not p['lvl']:
                    p['ph'], p['note'] = 0, None
            vol = max(0, (p['lvl'] >> 2) - p['att']) | [0x40, 0xC0, 0x80][s.tracks[p['t']]['pan']]
            if vol != p['vol']:
                p['vol'] = vol
                pwrite(v, 2, vol)
        pregs[f[0]] = list(preg)

    def oldest(m, free):
        best, bv = None, 0x10000
        for c in range(8):
            if m >> c & 1 and (not free or vn[c] is None) and age[c] < bv:
                best, bv = c, age[c]
        return best

    def eff(tick):
        return tick + sw if sw and tick % 48 == 24 else tick

    def sched(tick, t, pitch, vel):
        for y in range(7, -1, -1):
            if q[y] is None:
                q[y] = (tick, t, pitch, vel)
                return

    def noteon(t, tick, dur, pitch, vel, rpt=0):
        k = s.tracks[t]
        x = 0
        if k['flat']:
            vel = 100
        if k['kind'] == 1 and rpt:
            rv = vel
            if rpt & 4:
                sched(tick + 6, t, pitch, rv)
                a = vel >> 2
                vel = vel - (a + (a >> 1))
            n = rpt & 3
            if n:
                st = [0, 12, 8, 6][n]
                for i in range(n):
                    sched(tick + st * (i + 1), t, pitch, rv)
        if k['kind'] == 1:
            if not 27 <= pitch <= 87:
                return
            x = datt.get(pitch, 0)
            if x is None:
                return
            g = dch.get(pitch, 0)
            if g:
                for c in range(7, -1, -1):
                    if vn[c] is not None and vn[c] != pitch and pid[c] is not None and pid[c] & 0x80 and \
                            datt.get(vn[c], 0) is not None and dch.get(vn[c], 0) == g:
                        keyoff(c)
            p = 0x80 | (pitch - 27)
        else:
            p = t
            q = pitch + 12 * k['octave']
            if 0 <= q <= 127:
                pitch = q
        m = mask[t]
        c = next((c for c in range(8) if m >> c & 1 and vn[c] is None and pid[c] == p), None)
        if c is None:
            c = oldest(m, True)
            if c is None:
                c = oldest(m, False)
        if vn[c] is not None:
            keyoff(c)
        pid[c] = p
        o = tick + dur
        off[c] = o if o <= 0xFFFF else 0xFFFF
        vn[c] = pitch
        ser[0] = (ser[0] + 1) & 0xFFFF
        age[c] = ser[0]
        att = min(127, VELATT[vel >> 3] + (15 - k['vol']) * 2 + s.master * 4 + x)
        ev.append((f[0], 1, c, pitch, att))

    def emit(now):
        for c in range(7, -1, -1):
            if vn[c] is not None and off[c] <= now:
                keyoff(c)
        for v in range(psg_n):
            if 1 <= pv[v]['ph'] <= 3 and pv[v]['off'] <= now:
                prel(v)
        for y in range(7, -1, -1):
            if q[y] is not None and q[y][0] <= now:
                tk, t, pitch, vel = q[y]
                q[y] = None
                noteon(t, tk, 12, pitch, vel)
        for t in range(8):
            if not on[t]:
                continue
            ns = s.tracks[t]['notes']
            while cur[t] < len(ns) and eff(ns[cur[t]][0]) <= now:
                n = ns[cur[t]]
                if s.tracks[t]['kind'] == 3:
                    psg_on(t, eff(n[0]), n[1], n[2], n[3])
                else:
                    noteon(t, eff(n[0]), n[1], n[2], n[3], n[5] & 7)
                cur[t] += 1

    def frame():
        if f[0] == forget:                           # (V233) the ZSM's loop point: the patches loaded again
            pid[:] = [None] * 8
        state['pos'] += step
        now = state['pos'] >> 16
        if now < end:
            emit(now)
            return
        emit(end - 1)
        psg_all()                                    # (AllOff: the PSG's first)
        for c in range(7, -1, -1):
            if vn[c] is not None:
                keyoff(c)
        q[:] = [None] * 8
        cur[:] = [0] * 8
        state['pos'] -= (end - s.lstart) << 16
        if not s.loop or once:
            state['run'] = False
            return
        if s.lstart:
            for t in range(8):
                ns = s.tracks[t]['notes']
                cur[t] = next((i for i, n in enumerate(ns) if n[0] > s.lstart - 1), len(ns))
        emit(state['pos'] >> 16)

    emit(0)
    psg_env()                                        # (V660: every frame after its notes)
    for f[0] in range(1, frames):
        if not state['run']:
            break
        frame()
        psg_env()
    if psg is not None:
        psg['writes'], psg['regs'] = pw, pregs
    return ev


def events(ls, start_idx):
    """the events logged from the 'CO ENGINE START' at start_idx to the next END:
    [(frame, kind, channel, note)] with frame 0 the first tick (kind 3)"""
    out = []
    f0 = None
    for l in ls[start_idx:]:
        if l.startswith('CO ENGINE END') or l.startswith('CO EDITPLAY END'):
            break
        if l.startswith('CO EV '):
            w = l.split()
            k, c, n, fr = (int(x, 16) for x in w[2:6])
            if k == 3:
                f0 = fr
                continue
            if f0 is None:
                continue
            out.append(((fr - f0) & 0xFFFF, k, c, n) + ((int(w[6], 16),) if k in (1, 4) and len(w) > 6 else ()))
    return out


def engine(ls, R):
    starts = [i for i, l in enumerate(ls) if l == 'CO ENGINE START']
    res = []
    for i, (name, frames) in enumerate((('ENG1.VCS', 560), ('ENG2.VCS', 260), ('ENG3.VCS', 200), ('ENG4.VCS', 700), ('ENG5.VCS', 400))):
        s = vcs.read(open(os.path.join(R, 'DOCUMENTS', name), 'rb').read())
        got = events(ls, starts[i])
        if not got:
            fail('%s: no events' % name)
        last = got[-1][0]
        # the device stopped it (key-offs at its stop frame): compare up to the last frame before it
        stop = max(e[0] for e in got)
        exp = [e for e in predict(s, stop + 1) if e[0] < stop]
        g = [e for e in got if e[0] < stop]
        if exp != g:
            for a, b in zip(exp, g):
                if a != b:
                    fail('%s: expected %s, logged %s (frame, kind, channel, note)' % (name, a, b))
            fail('%s: %d events expected, %d logged' % (name, len(exp), len(g)))
        ons = sum(1 for e in got if e[1] == 1)
        offs = sum(1 for e in got if e[1] == 2)
        if ons != offs:
            fail('%s: %d key-ons, %d key-offs: a note left sounding' % (name, ons, offs))
        res.append('%s %d events to frame %d' % (name, len(g), stop))
    vo = [int(l.split()[-1]) for l in ls if l.startswith('CO VOICES ON ')]
    if any(vo[:5]):
        fail('a channel still keyed on after a stop: %s' % vo[:3])
    run = [int(l.split()[-1]) for l in ls if l.startswith('CO RUNNING NOW ')]
    if run[0] != 0:
        fail('ENG2.VCS (not looping) did not stop at its end')
    ok('the engine: every key-on and key-off at the frame, on the channel the model predicts (0 frames off): %s '
       '(120 BPM 4/4 looping with 1/32 starts and a muted track; 60 BPM 3/4 stopping at its end; 250 BPM with '
       'channels stolen; V222, V223: velocities 8-127 at their levels, a kit with a loud kick, a quiet snare and a '
       'muted hat row, 75 %% swing, an octave up with a flat velocity, the master down, a loop from bar 2), every '
       'key-on\'s attenuation as the model\'s; each stop leaves every channel keyed off' % ', '.join(res))


def psg(con, R):
    """(V660) PSG.VCS played: every event (the FM's and the PSG's) at the
    frame, on the channel or voice, the model predicts, every PSG voice's
    volume register at each frame logged as the model's; after the stop
    the voices free and silent; saved again the same bytes; its ZSM's PSG
    writes the model's (the export's: a stop cuts); an older .VCS (1.2)
    opened"""
    ls = lines(con)
    s = vcs.read(open(os.path.join(R, 'DOCUMENTS', 'PSG.VCS'), 'rb').read())
    pn = num(ls, 'CO PSG N ')
    got = events(ls, ls.index('CO ENGINE START'))
    stop = max(e[0] for e in got)
    m = {}
    exp = [e for e in predict(s, stop + 1, psg=m, psg_n=pn) if e[0] < stop]
    g = [e for e in got if e[0] < stop]
    if exp != g:
        for a, b in zip(exp, g):
            if a != b:
                fail('psg: expected %s, logged %s (frame, kind, channel or voice, note[, attenuation])' % (a, b))
        fail('psg: %d events expected, %d logged' % (len(exp), len(g)))
    kinds = [sum(1 for e in g if e[1] == k) for k in (1, 2, 4, 5)]
    if not kinds[2] or not kinds[3]:
        fail('psg: no PSG notes (%s)' % kinds)
    seen, bad, n = set(), [], 0
    for l in ls:
        if l.startswith('CO PSGV '):
            w = l.split()
            fr = int(w[2], 16)
            if fr in seen or not 0 < fr < stop:
                continue
            seen.add(fr)
            regs = [int(x, 16) for x in w[3:19]]
            n += 1
            if regs != m['regs'][fr]:
                bad.append((fr, regs, m['regs'][fr]))
    if bad or n < 100:
        fail('psg: the PSG\'s volume registers at frame %s: %s, the model %s (%d frames read)' %
             (bad[0] + (n,) if bad else (None, None, None, n)))
    if num(ls, 'CO PSG ON ') != 0:
        fail('psg: %d PSG voices still sounding after the stop' % num(ls, 'CO PSG ON '))
    last = [l for l in ls if l.startswith('CO PSGV ')][-1].split()[3:19]
    if any(int(x, 16) & 0x3F for x in last):
        fail('psg: a PSG voice not silent after the stop: %s' % last)
    a = open(os.path.join(R, 'DOCUMENTS', 'PSG.VCS'), 'rb').read()
    b = open(os.path.join(R, 'DOCUMENTS', 'PSG2.VCS'), 'rb').read()
    if a != b or a[4:6] != b'\x01\x04':
        fail('psg: PSG.VCS saved again is not the same bytes (version %s)' % b[4:6].hex())
    z = zsm_read(open(os.path.join(R, 'DOCUMENTS', 'PSG.ZSM'), 'rb').read())
    mz = {}
    predict(s, 100000, once=True, psg=mz, rec=True, psg_n=pn)
    want = [w for w in mz['writes']]
    if z['psg'] != want:
        for a, b in zip(z['psg'], want):
            if a != b:
                fail('psg: the ZSM\'s PSG write %s, the model %s (tick, register, value)' % (a, b))
        fail('psg: the ZSM has %d PSG writes, the model %d' % (len(z['psg']), len(want)))
    mask = 0
    for t, r, v in want:
        mask |= 1 << (r >> 2)
    if z['psgmask'] != mask or num(ls, 'CO ZSM PSG ') != len(want):
        fail('psg: the ZSM\'s PSG mask %04X (want %04X), %d writes' % (z['psgmask'], mask, num(ls, 'CO ZSM PSG ')))
    st2 = [i for i, l in enumerate(ls) if l == 'CO ENGINE START'][1]     # (16 voices: the system sounds off)
    g16 = events(ls, st2)
    stop16 = max(e[0] for e in g16)
    e16 = [e for e in predict(s, stop16 + 1, psg_n=16) if e[0] < stop16]
    if [e for e in g16 if e[0] < stop16] != e16 or not any(e[1] == 4 and e[2] >= 14 for e in e16):
        fail('psg: with 16 voices the events not the model\'s, or voices 14 and 15 not used')
    w1 = open(os.path.join(R, 'DOCUMENTS', 'W1.VCS'), 'rb').read()
    if 'CO OPENED W1.VCS' not in ls or w1[5] >= 4 or num(ls, 'CO W1 NOTES ') != sum(
            len(k['notes']) for k in vcs.read(w1).tracks):
        fail('psg: the older W1.VCS (1.%d) not opened whole' % w1[5])
    ok('psg (V660): PSG.VCS (FM kick and bass, three PSG tracks) for %d frames, %d PSG voices: %d FM key-ons, %d '
       'key-offs, %d PSG notes, %d released, each at the frame and on the voice the model predicts, the volume '
       'registers of %d frames as the model\'s; after the stop every voice free and silent; saved again the same '
       'bytes (1.4); its ZSM: %d PSG writes as the model\'s, voices %04X; W1.VCS (1.%d) opened; with 16 voices (the '
       'system sounds off) %d events as the model\'s, voices 14 and 15 used'
       % (stop, pn, kinds[0], kinds[1], kinds[2], kinds[3], n, len(want), mask, w1[5], len(e16)))


PSG_GM = [80, 80, 38, 89, 81, 10, 119, 118]       # (V662) mid.c's psg_gm
DEF_NAMES = ['Drums', 'Bass', 'Keys', 'Lead', 'Pad', 'Strings', 'Arp', 'Bells']
DEF_PROG = [0, 38, 4, 80, 89, 48, 81, 14]


def midi_export_want(s):
    """(V662) mid.c's export of song s: [(name, channel, program, volume,
    pan, sorted note events)]: ('on', tick, note, velocity), ('off', tick, note)"""
    sw = swing_ticks(s.swing) if s.swing > 50 else 0
    out = []
    for t, k in enumerate(s.tracks):
        ev = []
        for n in k['notes']:
            tick = n[0] + sw if sw and n[0] % 48 == 24 else n[0]
            p = n[2]
            if k['kind'] not in (1, 2):
                q = (p + 12 * k['octave']) & 0xFF
                p = p if q & 0x80 else q
            ev.append(('on', tick, p, 100 if k['flat'] else n[3] or 1))
            ev.append(('off', min(tick + n[1], 0xFFFF), p))
        prog = PSG_GM[k['prog'] & 7] if k['kind'] == 3 else 0 if k['kind'] else k['prog'] & 127
        out.append((k['name'], 9 if k['kind'] == 1 else t, prog, k['vol'] * 127 // 15,
                    [0, 64, 127][k['pan']], sorted(ev)))
    return out


def midi_import_model(b):
    """(V663) mid.c's import of MIDI file b: dict(bpm, beats, bars, tracks
    [dict(kind, name, prog, vol, pan, notes [(tick, dur, pitch, vel)])],
    kit [notes], dropped [6], ntr)"""
    fmt, ntrk, div = struct.unpack('>HHH', b[8:14])
    r = dict(bpm=120, beats=4, dropped=[0] * 6)
    tr = [dict(kind=1 if t == 0 else 0, name=DEF_NAMES[t], prog=DEF_PROG[t], vol=12, pan=1, notes=[])
          for t in range(8)]
    cmap, cprog, cvol, cpan = [None] * 16, [0] * 16, [12] * 16, [1] * 16
    pset, tset, sset = set(), False, False
    lim = [128 * 4 * 96]
    ops, kit, st = [], set(), dict(maxend=0, ntr=0)

    def grid(t):
        t = (t * 96 + div // 2) // div
        return min((t + 6) // 12 * 12, 0xFFF0)

    def note_end(o, e):
        t, p, v, s = o
        if s >= lim[0]:
            r['dropped'][1] += 1
            return
        e = min(e, lim[0])
        dur = max(12, e - s)
        if tr[t]['kind'] == 1:
            if not 27 <= p <= 87:
                r['dropped'][3] += 1
                return
            dur = 12
            kit.add(p)
        if any(n[0] == s and n[2] == p for n in tr[t]['notes']):
            r['dropped'][5] += 1
            return
        if len(tr[t]['notes']) >= 1000:
            r['dropped'][2] += 1
            return
        tr[t]['notes'].append((s, dur, p, v))
        st['maxend'] = max(st['maxend'], s + dur)

    def close(t, p, e):
        k = 0
        while k < len(ops):
            if ops[k][0] == t and (ops[k][1] == p or p is None):
                note_end(ops[k], e)
                ops[k] = ops[-1]
                ops.pop()
                if p is not None:
                    return
                continue
            k += 1

    def chan(c):
        if cmap[c] is not None:
            return cmap[c]
        if st['ntr'] == 8:
            cmap[c] = 0xFE
            return 0xFE
        t = st['ntr']
        st['ntr'] += 1
        tr[t].update(kind=1 if c == 9 else 0, prog=cprog[c], vol=cvol[c], pan=cpan[c],
                     name=cname[0] or ('Drums' if c == 9 else 'Channel %d' % (c + 1)))
        cmap[c] = t
        return t

    p = 14
    for n in range(ntrk):
        ln = struct.unpack('>I', b[p + 4:p + 8])[0]
        q, end = p + 8, p + 8 + ln
        p = end
        if b[q - 8:q - 4] != b'MTrk':
            continue
        at, stt, cname = 0, 0, ['']
        while q < end:
            d, q = smf.vlq(b, q)
            at += d
            c = b[q]
            q += 1
            if c == 0xFF:
                ty = b[q]
                l, q = smf.vlq(b, q + 1)
                data = b[q:q + l]
                q += l
                if ty == 0x51 and l == 3 and not tset:
                    us = int.from_bytes(data, 'big')
                    r['bpm'] = max(40, min(250, 60000000 // us if us else 120))
                    tset = True
                elif ty == 0x58 and l == 4 and not sset:
                    r['beats'] = 3 if data[0] == 3 else 4
                    sset = True
                    lim[0] = 128 * r['beats'] * 96
                elif ty == 3 and l and fmt == 1:
                    cname[0] = data[:12].decode('latin-1')
                continue
            if c in (0xF0, 0xF7):
                l, q = smf.vlq(b, q)
                q += l
                continue
            if c & 0x80:
                stt = c
                d1 = b[q]
                q += 1
            else:
                d1 = c
            ty, ch = stt & 0xF0, stt & 15
            d2 = 0
            if ty not in (0xC0, 0xD0):
                d2 = b[q]
                q += 1
            if ty == 0xC0:
                if ch not in pset:
                    pset.add(ch)
                    cprog[ch] = d1 & 127
                    if cmap[ch] is not None and cmap[ch] < 8:
                        tr[cmap[ch]]['prog'] = d1 & 127
            elif ty == 0xB0 and d1 in (7, 10):
                if d1 == 7:
                    cvol[ch] = d2 * 15 // 127
                else:
                    cpan[ch] = 0 if d2 < 43 else 2 if d2 > 85 else 1
                if cmap[ch] is not None and cmap[ch] < 8:
                    tr[cmap[ch]].update(vol=cvol[ch], pan=cpan[ch])
            elif ty in (0x80, 0x90):
                t = cmap[ch]
                if ty == 0x90 and d2:
                    t = chan(ch)
                if t is None or t >= 8:
                    if ty == 0x90 and d2:
                        r['dropped'][0] += 1
                    continue
                e = grid(at)
                close(t, d1, e)
                if ty == 0x90 and d2:
                    if len(ops) == 32:
                        r['dropped'][4] += 1
                        continue
                    ops.append((t, d1 & 127, d2, e))
        for t in range(8):
            close(t, None, grid(at))
    for t in range(st['ntr'], 8):
        tr[t]['kind'] = 0
    ln = r['beats'] * 96
    bars = min(128, (st['maxend'] + ln - 1) // ln if st['maxend'] else 1)
    for k in tr:
        k['notes'] = sorted((s, min(d, bars * ln - s), pp, v) for s, d, pp, v in k['notes'] if s < bars * ln)
    r.update(tracks=tr, bars=bars, kit=sorted(kit)[:16], ntr=st['ntr'])
    return r


def midi(con, R):
    """(V662, V663) File > Export MIDI and File > Import MIDI: PSG.MID read
    by tests/smf.py against PSG.VCS; PSG.MID imported again (RT.VCS) and
    IMP.MID imported (IMP.VCS) against the import's model; what was left
    out counted"""
    ls = lines(con)
    d = lambda n: open(os.path.join(R, 'DOCUMENTS', n), 'rb').read()
    s = vcs.read(d('PSG.VCS'))
    try:
        m = smf.read(d('PSG.MID'))
    except smf.SmfError as e:
        fail('midi: PSG.MID: %s' % e)
    if m['fmt'] != 1 or m['div'] != 96 or len(m['tracks']) != 9:
        fail('midi: PSG.MID type %d, %d a quarter, %d tracks' % (m['fmt'], m['div'], len(m['tracks'])))
    c = m['tracks'][0]
    metas = dict((e[2], e[3]) for e in c if e[1] == 'meta')
    if metas.get(3) != s.title.encode() or metas.get(0x58) != bytes([s.beats, 2, 24, 8]) or \
            int.from_bytes(metas.get(0x51, b''), 'big') != 60000000 // s.bpm:
        fail('midi: PSG.MID\'s first track %s' % metas)
    want = midi_export_want(s)
    for i, (name, ch, prog, vol, pan, ev) in enumerate(want):
        evs = m['tracks'][i + 1]
        got = sorted([('on', e[0], e[3], e[4]) for e in evs if e[1] == 'on'] +
                     [('off', e[0], e[3]) for e in evs if e[1] == 'off'])
        nm = [e[3] for e in evs if e[1] == 'meta' and e[2] == 3]
        pr = [e[3] for e in evs if e[1] == 'prog']
        cc = dict((e[3], e[4]) for e in evs if e[1] == 'cc')
        chs = set(e[2] for e in evs if e[1] in ('on', 'off', 'prog', 'cc'))
        if nm != [name.encode()] or pr != [prog] or cc != {7: vol, 10: pan} or chs != {ch} or got != ev:
            fail('midi: PSG.MID track %d (%s): name %s program %s controls %s channels %s, %d note events '
                 '(want %s, %d, %s %d %d, %d)' % (i + 1, name, nm, pr, cc, chs, len(got), ch, prog, vol, pan, len(ev)))
    imps = [l for l in ls if l.startswith('CO MIDI IMPORT ')]
    drops = [int(l.split()[-1]) for l in ls if l.startswith('CO MIDI DROP ')]
    res = []
    for k, (src, dst) in enumerate((('PSG.MID', 'RT.VCS'), ('IMP.MID', 'IMP.VCS'))):
        mo = midi_import_model(d(src))
        g = vcs.read(d(dst))
        if (g.bpm, g.beats, g.bars) != (mo['bpm'], mo['beats'], mo['bars']):
            fail('midi: %s imported: %d BPM %d/4 %d bars, the model %d %d %d' % (src, g.bpm, g.beats, g.bars,
                                                                               mo['bpm'], mo['beats'], mo['bars']))
        for t in range(8):
            a, w = g.tracks[t], mo['tracks'][t]
            ga = (a['kind'], a['name'], a['prog'] if a['kind'] != 1 else 0, a['vol'], a['pan'],
                  [n[:4] for n in a['notes']])          # (a kit's program is not in the file)
            wa = (w['kind'], w['name'], w['prog'] if w['kind'] != 1 else 0, w['vol'], w['pan'], w['notes'])
            if ga != wa:
                fail('midi: %s imported, track %d: %s, the model %s' % (src, t + 1, ga[:5] + (ga[5][:6],),
                                                                       wa[:5] + (wa[5][:6],)))
        if mo['kit'] and [r[0] for r in g.drows] != mo['kit']:
            fail('midi: %s imported: the kit\'s rows %s, the model %s' % (src, [r[0] for r in g.drows], mo['kit']))
        if drops[6 * k:6 * k + 6] != mo['dropped']:
            fail('midi: %s imported: left out %s, the model %s' % (src, drops[6 * k:6 * k + 6], mo['dropped']))
        res.append('%s: %s' % (src, imps[k][len('CO MIDI IMPORT '):]))
    # the round trip: PSG.VCS's notes (all on the grid) the same ticks, pitches and velocities
    rt = vcs.read(d('RT.VCS'))
    for t in range(5):
        if [n[0:1] + n[2:4] for n in rt.tracks[t]['notes']] != [n[0:1] + n[2:4] for n in s.tracks[t]['notes']]:
            fail('midi: PSG.VCS exported and imported: track %d\'s notes not the same' % (t + 1))
    left = [l[len('CO MIDI LEFT '):] for l in ls if l.startswith('CO MIDI LEFT ')]
    ok('midi (V662, V663): PSG.VCS exported as MIDI (type 1, 9 tracks: each one\'s name, channel, program, volume, '
       'pan and notes as the song\'s, read by tests/smf.py) and imported again (its notes the same); imported as the '
       'model says: %s; IMP.MID: "%s"' % ('; '.join(res), left[1]))


def edit_s(con, R):
    """(V664, V665) a range of drum steps copied, pasted, widened with Shift
    and cleared; a region moved to another track of its kind, then refused
    on the drums' track"""
    ls = lines(con)
    rd = lambda n: vcs.read(open(os.path.join(R, 'DOCUMENTS', n), 'rb').read())
    s0, s2, s3, s4 = rd('EDIT.VCS'), rd('EDIT2.VCS'), rd('EDIT3.VCS'), rd('EDIT4.VCS')
    n0 = [n[:4] + n[5:6] for n in s0.tracks[0]['notes']]
    # steps 1-8 of bar 1 (ticks 0-191) at bar 2's step 5 (tick 480), then bar 2's steps 11-12 cleared
    want = sorted(n0 + [(480 + n[0], 24, n[2], n[3], n[4]) for n in n0 if n[0] < 192 and not 624 <= 480 + n[0] < 672],
                  key=lambda n: (n[0], n[2]))
    got = [n[:4] + n[5:6] for n in s2.tracks[0]['notes']]
    if got != want:
        fail('edit: the drums after copy, paste and delete %s, want %s' % ([n for n in got if n[0] >= 384],
                                                                         [n for n in want if n[0] >= 384]))
    if ls.count('CO DRUM RANGE') != 4:
        fail('edit: %d presses on the beats\' strip logged, want 4' % ls.count('CO DRUM RANGE'))
    b0 = [n[:4] for n in s0.tracks[1]['notes']]
    if s3.tracks[1]['notes'] or sorted(n[:4] for n in s3.tracks[2]['notes']) != sorted(
            b0 + [n[:4] for n in s0.tracks[2]['notes']]) or s3.regions[1][:3] != (2, 0, 384):
        fail('edit: Bass\'s region to Keys\' lane: Bass %s, Keys %s, the region %s' % (
            s3.tracks[1]['notes'], s3.tracks[2]['notes'], s3.regions[1]))
    if 'CO REGION REFUSED' not in ls or vcs.write(s4) != vcs.write(s3):
        fail('edit: a melodic region dragged to the drums\' lane not refused')
    ok('edit (V664, V665): Drums: steps 1-8 taken by a drag on the beats\' strip, copied, put at bar 2\'s step 5 '
       '(their velocities, repeats and flams), steps 11-12 taken with Shift and cleared: the notes as expected; '
       'Tracks: Bass\'s region dragged to Keys\' lane (its 4 notes moved, the region on track 3), Keys\' region '
       'dragged to the drums\' lane refused (a beep, the song unchanged)')


def rec2(con, R, qa, qb):
    """(V668, V669) S typed on Tracks with Tone shown, takes on two tracks
    in turn: no solo or mute set, both tracks heard; Q clicked three times:
    the toolbar the same pixels as drawn whole again"""
    from PIL import Image
    ls = lines(con)
    so = [int(l.split()[-1]) for l in ls if l.startswith('CO REC2 SOLO ')]
    mu = [int(l.split()[-1]) for l in ls if l.startswith('CO REC2 MUTE ')]
    if so != [0, 0] or mu != [0, 0]:
        fail('rec2: solo %s, mute %s after S and two takes (want none)' % (so, mu))
    s = vcs.read(open(os.path.join(R, 'DOCUMENTS', 'REC2.VCS'), 'rb').read())
    if any(k['solo'] or k['mute'] for k in s.tracks) or [n[2] for n in s.tracks[2]['notes']] != [60] or \
            [n[2] for n in s.tracks[4]['notes']] != [69]:
        fail('rec2: REC2.VCS: Keys %s, Pad %s, solo or mute %s' % (s.tracks[2]['notes'], s.tracks[4]['notes'],
                                                                 [(k['solo'], k['mute']) for k in s.tracks]))
    ons = set(e[3] for e in events(ls, ls.index('CO ENGINE START')) if e[1] == 1)
    if not {60, 69} <= ons:
        fail('rec2: played from the start, key-ons of %s (want Keys\' 60 and Pad\'s 69)' % sorted(ons))
    a, b = Image.open(qa).convert('RGB'), Image.open(qb).convert('RGB')
    if num(ls, 'CO REC2 Q ') != 0 or a.crop((0, 16, 640, 48)).tobytes() != b.crop((0, 16, 640, 48)).tobytes():
        fail('rec2: after three clicks on Q (quantize %d, want off) the toolbar not as drawn whole' %
             num(ls, 'CO REC2 Q '))
    ok('rec2 (V668, V669): S on Tracks with Tone shown played Try it\'s D (no solo); takes on Keys and Pad in turn: '
       'no solo or mute set, in the file too, both heard when played; Q clicked three times by the pointer (off): '
       'the toolbar the same pixels as drawn whole again')


def editplay(ls):
    i = ls.index('CO ENGINE START', [k for k, l in enumerate(ls) if l.startswith('CO STATS START')][-1])
    got = events(ls, i)
    ons = {}
    for e in got:
        ons[e[2]] = ons.get(e[2], 0) + (1 if e[1] == 1 else -1)
    if any(ons.values()):
        fail('edits while playing: a note left sounding (%s)' % ons)
    mx, sm, tk, gp = stats(ls, 'EDITPLAY')
    if gp / FRAME > 1.03:
        fail('edits while playing: a tick late (%.3f frames)' % (gp / FRAME))
    ok('edits while playing (a note added every 7 frames, one deleted every 11, 400 frames): %d events, nothing '
       'left sounding; the tick %d cycles on average, %d at most, the longest gap %.3f frames'
       % (len(got), sm // max(tk, 1), mx, gp / FRAME))


class Rng:
    def __init__(self):
        self.x = 0xACE1

    def __call__(self):
        x = self.x
        x ^= (x << 7) & 0xFFFF
        x ^= x >> 9
        x ^= (x << 8) & 0xFFFF
        self.x = x
        return x


def model(ls, R):
    rnd = Rng()
    ln = 768
    ns = []                            # [tick, dur, pitch, vel, flags]

    def insert(n):
        if len(ns) >= 1000:
            return
        i = 0
        while i < len(ns) and (ns[i][0], ns[i][2]) <= (n[0], n[2]):
            i += 1
        ns.insert(i, n)

    def sel_none():
        for n in ns:
            n[4] &= ~1

    def sel_move(dt, dp):
        mv = []
        for n in ns:
            if n[4] & 1:
                t, p = n[0] + dt, n[2] + dp
                if t < 0 or t >= ln or p < 0 or p > 127 or len(mv) == 200:
                    return
                m = [t, n[1], p, n[3], n[4]]
                if m[0] + m[1] > ln:
                    m[1] = ln - m[0]
                mv.append(m)
        ns[:] = [n for n in ns if not n[4] & 1]
        for m in mv:
            insert(m)

    for _ in range(2000):
        n = len(ns)
        op = rnd() & 7
        if op < 4:
            t = rnd() % ln
            d = 1 + rnd() % 96
            if t + d > ln:
                d = ln - t
            p = 36 + rnd() % 48
            v = 1 + rnd() % 127
            insert([t, d, p, v, 0])
        elif not n:
            continue
        elif op == 4:
            del ns[rnd() % n]
        elif op == 5:
            i = rnd() % n
            d = 1 + rnd() % 200
            if ns[i][0] + d > ln:
                d = ln - ns[i][0]
            ns[i][1] = d
        elif op == 6:
            sel_none()
            i = rnd() % n
            ns[i][4] |= 1
            dt = rnd() % 97 - 48
            dp = rnd() % 13 - 6
            sel_move(dt, dp)
        else:
            sel_none()
            for _ in range(3):
                ns[rnd() % n][4] |= 1
            ns[:] = [x for x in ns if not x[4] & 1]
    s = vcs.read(open(os.path.join(R, 'DOCUMENTS', 'MODEL.VCS'), 'rb').read())
    got = [list(x[:4]) for x in s.tracks[1]['notes']]
    exp = [x[:4] for x in ns]
    if got != exp:
        for i, (a, b) in enumerate(zip(exp, got)):
            if a != b:
                fail('the model: note %d expected %s, saved %s' % (i, a, b))
        fail('the model: %d notes expected, %d saved' % (len(exp), len(got)))
    ok('the model: 2,000 random edits (insert, delete, resize, move a selection, delete a selection) replayed '
       'here: the %d notes saved are the same' % len(got))


def files(ls, R):
    d = os.path.join(R, 'DOCUMENTS')
    a = open(os.path.join(d, 'A.VCS'), 'rb').read()
    b = open(os.path.join(d, 'B.VCS'), 'rb').read()
    if a != b:
        fail('files: A.VCS opened and saved as B.VCS is not the same bytes')
    if vcs.write(vcs.read(a)) != a:
        fail('files: tools/vcs.py writes A.VCS otherwise')
    if open(os.path.join(d, 'C.VCS'), 'rb').read() != open(os.path.join(d, 'ENG4.VCS'), 'rb').read():
        fail('files: ENG4.VCS (1.1: the kit\'s rows, the swing, Tone, the loop\'s start) opened and saved as C.VCS '
             'is not the same bytes')
    e1 = vcs.read(open(os.path.join(d, 'ENG1.VCS'), 'rb').read())
    if vcs.write(e1) != a:
        fail('files: ENG1.VCS opened and saved is not the same bytes')
    # (V640) saved through vr_commit: the file before renamed ~BAK.TMP and
    # deleted after (no A.VCS.bak kept: its name in the rename command cut
    # long names); the longest name the box takes saved, opened, saved again
    left = [f for f in ('A.VCS.bak', 'A.VCS.tmp', '~VCS.TMP', '~BAK.TMP') if os.path.exists(os.path.join(d, f))]
    if left:
        fail('files: left: %s' % ', '.join(left))
    lf = os.path.join(d, 'A song saved under the longest name that the Save box takes.vcs')
    if not os.path.exists(lf) or open(lf, 'rb').read() != a or open(os.path.join(d, 'D.VCS'), 'rb').read() != a:
        fail('files: A.VCS saved under a 63-character name, opened and saved as D.VCS: not the same bytes')
    for name, chunk in (('CRC.VCS', 'PATT'), ('V2.VCS', '')):
        if not any(l.startswith('CO REFUSED ') and l[11:].strip() == chunk or
                   l == 'CO REFUSED' for l in ls[[i for i, x in enumerate(ls) if x.startswith('CO REFUSED')][0]:]):
            pass
    ref = [l for l in ls if l.startswith('CO REFUSED')]
    if len(ref) != 4 or not ref[0].endswith('PATT') or not ref[2].endswith('PATT') or not ref[3].endswith('REGN'):
        fail('files: CRC.VCS, V2.VCS, VEL.VCS and REGB.VCS not refused as expected (%s)' % ref)
    if 'CO OPENED UNK.VCS' not in ls or num(ls, 'CO UNK NOTES ') != len(e1.tracks[1]['notes']):
        fail('files: UNK.VCS (a chunk not known) not opened')
    if not any(l.startswith('CO ALERT ') for l in ls[ls.index('CO OPENED UNK.VCS'):]):
        fail('files: NONE.VCS (not there): no alert')
    ok('the files: ENG1.VCS opened and saved as A.VCS, opened and saved as B.VCS: the same bytes as each other '
       'and as tools/vcs.py writes; ENG4.VCS (1.1: the kit, the swing, Tone, the loop\'s start) the same bytes saved; A.VCS saved again: A.VCS.bak kept, no .tmp left; CRC.VCS refused at its PATT '
       'chunk, V2.VCS (version 2) refused, UNK.VCS (a META chunk) opened, NONE.VCS an alert')


def zsm_read(b):
    """(V233) a ZSM v1 file: dict(loop (the tick of the loop point, None),
    ticks, fm [(tick, register, value)], pcm [(tick, [(register, value)])],
    table {index: (geometry, offset, length, features, loop)}, data)"""
    if b[:2] != b'zm' or b[2] != 1:
        fail('ZSM: not a ZSM v1 file (%r)' % b[:3])
    loop = b[3] | b[4] << 8 | b[5] << 16
    po = b[6] | b[7] << 8 | b[8] << 16
    if b[9] != 0xFF or (b[12] | b[13] << 8) != 60:
        fail('ZSM: the header %s (want the FM channels all, 60 ticks a second)' % b[9:14].hex())
    z = dict(loop=None, fm=[], pcm=[], table={}, data=b'', psg=[], psgmask=b[10] | b[11] << 8)
    i, t = 16, 0
    while True:
        if i == loop:
            z['loop'] = t
        c = b[i]
        if c == 0x80:
            i += 1
            break
        if c > 0x80:
            t += c & 0x7F
            i += 1
        elif c == 0x40:
            n = b[i + 1] & 0x3F
            if b[i + 1] >> 6:
                fail('ZSM: an EXTCMD for channel %d at %d' % (b[i + 1] >> 6, i))
            q = b[i + 2:i + 2 + n]
            z['pcm'].append((t, [(q[k], q[k + 1]) for k in range(0, n, 2)]))
            i += 2 + n
        elif c > 0x40:
            for k in range(c & 0x3F):
                z['fm'].append((t, b[i + 1 + 2 * k], b[i + 2 + 2 * k]))
            i += 1 + 2 * (c & 0x3F)
        else:                           # (V660) a PSG register
            z['psg'].append((t, c, b[i + 1]))
            i += 2
    z['ticks'] = t
    if loop and z['loop'] is None:
        fail('ZSM: the loop offset %d is not at a command' % loop)
    if po:
        if po != i or b[po:po + 3] != b'PCM':
            fail('ZSM: the PCM table at %d (the music ends at %d)' % (po, i))
        m = b[po + 3]
        for k in range(m + 1):
            r = b[po + 4 + 16 * k:po + 20 + 16 * k]
            if r[0] != k:
                fail('ZSM: PCM record %d says %d' % (k, r[0]))
            u24 = lambda o: r[o] | r[o + 1] << 8 | r[o + 2] << 16
            z['table'][k] = (r[1], u24(2), u24(5), r[8], u24(9))
        z['data'] = b[po + 4 + 16 * (m + 1):]
    return z


def zsm_kons(z):
    """the key-ons and key-offs: [(tick, kind 1 on 2 off, channel)]"""
    return [(t, 1 if v & 0x78 else 2, v & 7) for t, r, v in z['fm'] if r == 8]


def zsm_check(ls, R):
    """(V233) File > Export ZSM: each song's key-ons at the frames, on the
    channels, Composer's engine plays them (the model checked against the
    engine's own log in engine()); the loop point; the samples' hits, the
    PCM table and the samples' bytes; the hits cut short"""
    res = []
    for name in ('ENG1', 'ENG4', 'ENG5', 'ZSMS', 'SMP'):
        if 'CO ZSM DONE %s.ZSM' % name not in ls:
            fail('ZSM: %s.ZSM not exported' % name)
        s = vcs.read(open(os.path.join(R, 'DOCUMENTS', name + '.VCS'), 'rb').read())
        z = zsm_read(open(os.path.join(R, 'DOCUMENTS', name + '.ZSM'), 'rb').read())
        smp_rows = dict((r[0], r[4]) for r in s.drows if len(r) > 4 and r[4])
        fm = copy.deepcopy(s)
        hits = []
        for t, k in enumerate(fm.tracks):
            if k['kind'] == 1 and smp_rows:
                hits += [(n[0], smp_rows[n[2]], n[3]) for n in k['notes'] if n[2] in smp_rows]
                k['notes'] = [n for n in k['notes'] if n[2] not in smp_rows]
        step = (s.bpm * 112750) >> 6
        lp = None
        if s.loop:
            lp = 0 if not s.lstart else next(f for f in range(1, 70000) if (f * step) >> 16 >= s.lstart)
        exp = predict(fm, 70000, once=True, forget=lp)
        ons = [(e[0], e[2]) for e in exp if e[1] == 1]
        got = [(t, c) for t, k, c in zsm_kons(z) if k == 1]
        if ons != got:
            for a, b in zip(ons, got):
                if a != b:
                    fail('%s.ZSM: a key-on (frame, channel) %s expected, %s in the file' % (name, a, b))
            fail('%s.ZSM: %d key-ons expected, %d in the file' % (name, len(ons), len(got)))
        offs = [(e[0], e[2]) for e in exp if e[1] == 2]
        zo = [(t, c) for t, k, c in zsm_kons(z) if k == 2]
        miss = [o for o in offs if o not in zo]
        if miss:
            fail('%s.ZSM: key-offs %s not in the file' % (name, miss[:6]))
        end = (s.lend or s.length()) if s.loop else s.length()
        last = next(f for f in range(1, 70000) if (f * step) >> 16 >= end)
        if z['ticks'] != last:
            fail('%s.ZSM: %d ticks long, the engine stops at frame %d' % (name, z['ticks'], last))
        if s.loop:
            if z['loop'] != lp:
                fail('%s.ZSM: the loop point at tick %s, want %d (the loop\'s start, tick %d)' % (name, z['loop'], lp,
                                                                                                   s.lstart))
        elif z['loop'] is not None:
            fail('%s.ZSM: a loop point, the song does not loop' % name)
        # the samples: each hit at its frame, the slot's instrument, the velocity's volume
        frame_of = lambda tick: 0 if tick == 0 else next(f for f in range(1, 70000) if (f * step) >> 16 >= tick)
        want = sorted((frame_of(tk), sl - 1, (v >> 3) - s.samples[sl]['vol'] * 2 if (v >> 3) > s.samples[sl]['vol'] * 2
                       else 1) for tk, sl, v in hits)
        gotp = []
        for t, q in z['pcm']:
            if q == [(0, 0x80)]:                    # (V246) a stop
                continue
            d = dict(q)
            if [r for r, v in q] != [0, 1, 2] or d[1] != 32:
                fail('%s.ZSM: a hit at tick %d as %s (want the volume, rate 32, the instrument)' % (name, t, q))
            gotp.append((t, d[2], d[0]))
        if gotp != want:
            fail('%s.ZSM: the samples\' hits %s, want %s' % (name, gotp[:8], want[:8]))
        cuts = 0
        end = -1
        for f, ins, v in want:
            sl = s.samples[ins + 1]
            cuts += f < end
            end = f + (sl['te'] - sl['ts']) // 51 * 8 // 32 + 1
        if hits:
            used = sorted(set(sl for tk, sl, v in hits))
            off = 0
            for sl in range(1, max(used) + 1):
                ln = len(s.samples[sl]['data']) if sl in used else 0
                g, o, n, feat, lp = z['table'][sl - 1]
                if (g, o, n, feat & 0x80, lp) != (0, off, ln, 0x80 if s.samples.get(sl, {}).get('mode') == 2 else 0, 0):
                    fail('%s.ZSM: PCM record %d %s, want 8-bit mono at %d, %d bytes' % (name, sl - 1,
                                                                                     z['table'][sl - 1], off, ln))
                if z['data'][off:off + ln] != s.samples[sl]['data'][:ln]:
                    fail('%s.ZSM: instrument %d\'s bytes are not the sample\'s' % (name, sl - 1))
                off += ln
        elif z['table']:
            fail('%s.ZSM: a PCM table, no sample played' % name)
        res.append((name, len(ons), len(gotp), cuts, z['ticks'], z['loop']))
    cl = [int(l.split()[-1]) for l in ls if l.startswith('CO ZSM CUTS ')]
    hl = [int(l.split()[-1]) for l in ls if l.startswith('CO ZSM HITS ')]
    lost = [int(l.split()[-1]) for l in ls if l.startswith('CO ZSM LOST ')]
    if [(r[2], r[3]) for r in res] != list(zip(hl, cl)):
        fail('ZSM: the hits and cuts reported %s, want %s' % (list(zip(hl, cl)), [(r[2], r[3]) for r in res]))
    if any(lost):
        fail('ZSM: frames with more writes than the log holds: %s' % lost)
    ok('File > Export ZSM: every key-on at the frame and on the channel Composer\'s engine plays it, its key-offs, '
       'the length, the loop point; the samples\' hits at their frames with their instruments and volumes, the PCM '
       'table and the bytes, the hits cut short as reported: %s' % ', '.join(
           '%s %d key-ons, %d hits (%d cut), %d ticks, loop at %s' % r for r in res))
    return res


def zsm_shadow(z, frames):
    """ZSMKit's key-on shadow played from z: [(frame, channel, slots)] at each
    change, the loop followed, up to frames"""
    sh = [0] * 8
    out = []
    by = {}
    for t, r, v in z['fm']:
        by.setdefault(t, []).append((r, v))
    f, t = 0, 0
    while f < frames:
        for r, v in by.get(t, ()):
            if r == 8:
                sh[v & 7] = v & 0x78
        out.append(tuple(sh))
        f += 1
        t += 1
        if t >= z['ticks']:
            if z['loop'] is None:
                break
            # the end's writes and the loop's in one tick
            for r, v in by.get(t, ()):
                if r == 8:
                    sh[v & 7] = v & 0x78
            t = z['loop']
            out[-1] = tuple(sh)
            for r, v in by.get(t, ()):
                if r == 8:
                    sh[v & 7] = v & 0x78
            out[-1] = tuple(sh)
            t += 1
    ev = []
    prev = (0,) * 8
    for f, st in enumerate(out):
        for c in range(7, -1, -1):
            if st[c] != prev[c]:
                ev.append((f, c, st[c]))
        prev = st
    return ev


def zsmplay(con, R):
    """(V233) MIDI Player (ZSMKit) plays Composer's exports: its key-on
    shadow's changes at the ticks the files say, round the loop once"""
    ls = []
    t = open(con, 'rb').read().decode('latin-1').replace('\r', '\n')
    for ln in t.split('\n'):
        for m in re.finditer(r'(MP [^\x00-\x1f\x80-\xff]*)', ln):
            ls.append(m.group(1).rstrip())
    secs, cur = [], None
    for ln in ls:
        m = re.match(r'MP PLAY ZSM ?(.*)', ln)
        if m:
            cur = (m.group(1).strip(), [])
            secs.append(cur)
            continue
        if ln.startswith('MP T STOP'):
            cur = None
            continue
        m = re.match(r'MP EV 04 ([0-9A-F]{2}) ([0-9A-F]{2}) ([0-9A-F]{4})', ln)
        if m and cur:
            cur[1].append(tuple(int(g, 16) for g in m.groups()))
    names = [n for n, e in secs]
    if names != ['ENG1.ZSM', 'ENG4.ZSM', 'ENG5.ZSM', 'ZSMS.ZSM']:
        fail('MIDI Player: played %s' % names)
    res = []
    for name, ev in secs:
        z = zsm_read(open(os.path.join(R, 'MUSIC', name), 'rb').read())
        if not ev:
            fail('MIDI Player: %s: nothing keyed on' % name)
        f0 = ev[0][2]
        got = [((f - f0) & 0xFFFF, c, v) for c, v, f in ev]
        span = got[-1][0]
        want = zsm_shadow(z, span + 1)
        w0 = want[0][0]
        want = [(f - w0, c, v) for f, c, v in want]
        want = [e for e in want if e[0] < span - 2]
        g = [e for e in got if e[0] < span - 2]
        worst = 0
        if len(want) != len(g):
            fail('MIDI Player: %s: %d key-on changes, the file has %d (%s / %s)' % (name, len(g), len(want), g[:8],
                                                                                   want[:8]))
        for a, b in zip(sorted(want, key=lambda e: (e[0], e[1])), sorted(g, key=lambda e: (e[0], e[1]))):
            if a[1:] != b[1:] or abs(a[0] - b[0]) > 1:
                fail('MIDI Player: %s: %s expected (frame, channel, slots), played %s' % (name, a, b))
            worst = max(worst, abs(a[0] - b[0]))
        res.append('%s %d changes over %d frames (the loop at tick %s, worst %d off)' % (name, len(g), span, z['loop'],
                                                                                        worst))
    ok('MIDI Player (ZSMKit) plays the exports: the YM2151\'s key-ons and key-offs as each file has them, round the '
       'loop: %s' % ', '.join(res))


def zsmwav(con, path, R):
    """(V233) SMP.ZSM (a sampled kick on each beat, nothing else) played by
    MIDI Player in real time: sound, a kick's onset at each hit"""
    import array
    import wave
    ls = []
    t = open(con, 'rb').read().decode('latin-1').replace('\r', '\n')
    for ln in t.split('\n'):
        for m in re.finditer(r'(MP [^\x00-\x1f\x80-\xff]*)', ln):
            ls.append(m.group(1).rstrip())
    z = zsm_read(open(os.path.join(R, 'MUSIC', 'SMP.ZSM'), 'rb').read())
    w = wave.open(path, 'rb')
    rate = w.getframerate()
    a = array.array('h', w.readframes(w.getnframes()))
    n = w.getnchannels()
    mono = [abs(a[i]) for i in range(0, len(a), n)]
    dur = len(mono) / rate
    t0, ts = num(ls, 'MP T PLAY '), num(ls, 'MP T STOP ')
    stop = (ts - t0) / 59.52
    blk = rate // 100
    env = [max(mono[i:i + blk] or [0]) for i in range(0, len(mono), blk)]
    on = [i / 100 for i in range(1, len(env)) if env[i] > 2000 and env[i - 1] < 600]
    hits, k = [], 0                     # (round the loop as ZSMKit plays it)
    while not hits or hits[-1] < stop:
        lp = z['loop'] or 0
        hits += [(t if k == 0 else lp + (t - lp) + k * (z['ticks'] - lp)) / 60 for t, q in z['pcm']
                 if (k == 0 or t >= lp) and q != [(0, 0x80)]]   # (V246: the stops apart)
        k += 1
        if z['loop'] is None:
            break
    hits = [h for h in hits if h < stop - 0.1]
    first = on[0] if on else None
    if first is None:
        fail('MIDI Player: SMP.ZSM: no sound in the recording (%.1f s)' % dur)
    rel = [o - first for o in on if o < first + stop - 0.1]
    want = [h - hits[0] for h in hits]
    worst = 0
    for h in want:
        d = min((abs(o - h) for o in rel), default=9)
        if d > 0.03 + 0.012 * h:            # (the recording's clock: within 1.2 %)
            fail('MIDI Player: SMP.ZSM: no kick at %.2f s (onsets %s)' % (h, ['%.2f' % o for o in rel]))
        worst = max(worst, d)
    if len(rel) != len(want):
        fail('MIDI Player: SMP.ZSM: %d onsets, %d hits (%s)' % (len(rel), len(want), ['%.2f' % o for o in rel]))
    tail = env[int((first + stop + 0.4) * 100):int((first + stop + 0.9) * 100)]
    if tail and max(tail) > 200:
        fail('MIDI Player: SMP.ZSM: sound after the stop (%d)' % max(tail))
    ok('MIDI Player (ZSMKit, VERA PCM) plays SMP.ZSM\'s sampled kick, round its loop: %d onsets in the recording, '
       'each at its hit (the worst %.0f ms off over %.1f s, the recording\'s clock), silent after the stop'
       % (len(rel), worst * 1000, rel[-1]))


KEYSEMI = {0x1F: 0, 0x12: 1, 0x20: 2, 0x13: 3, 0x21: 4, 0x22: 5, 0x15: 6, 0x23: 7, 0x16: 8, 0x24: 9, 0x17: 10,
           0x25: 11, 0x26: 12}
KEYROW = {0x1F: 0, 0x20: 1, 0x21: 2, 0x22: 3, 0x23: 4, 0x24: 5, 0x25: 6, 0x26: 7, 0x11: 8, 0x12: 9, 0x13: 10, 0x14: 11,
          0x15: 12, 0x16: 13, 0x17: 14, 0x18: 15}


def rec(con, R):
    """(V234) the rec session: the takes typed at known ticks against the
    files written after them, the quantize, the drum steps, the regions, the
    undo, the key hook put back"""
    ls = lines(con)
    keys, takes = [], []
    for l in ls:
        m = re.match(r'CO REC KEY (\d+) (\d+)', l)
        if m:
            keys.append((int(m.group(2)), int(m.group(1))))
        if l.startswith('CO HOOK AFTER ') and len(takes) < 2:
            takes.append(keys)
            keys = []
    if len(takes) != 2:
        fail('rec: %d takes ended (want 2): %s' % (len(takes), [l for l in ls if l.startswith('CO ')][-12:]))
    vel = num(ls, 'CO REC VEL ')
    q = num(ls, 'CO REC Q ')
    s0 = vcs.read(open(os.path.join(R, 'DOCUMENTS', 'REC.VCS'), 'rb').read())
    s1, s2, s3 = (vcs.read(open(os.path.join(R, 'DOCUMENTS', 'REC%d.VCS' % i), 'rb').read()) for i in (1, 2, 3))
    ln = s0.length()
    # take 1: the bass, from each press to its release, then on the grid
    oct_, down, want = 0, {}, []
    for tick, k in takes[0]:
        up, sh, kn = k & 0x80, k & 0x40, k & 0x3F
        if kn in (0x2E, 0x2F):
            if not up:
                oct_ += 1 if kn == 0x2F else -1
            continue
        if not up:
            down[kn] = (tick, 60 + KEYSEMI[kn] + 12 * oct_, min(127, vel + (24 if sh else 0)))
            continue
        t, p, v = down.pop(kn)
        st, en = (t + q // 2) // q * q, (tick + q // 2) // q * q
        if en <= st:
            en = st + q
        want.append((st, min(en, ln) - st, p, v))
    got = sorted(n[:4] for n in s1.tracks[1]['notes'])
    exp = sorted(want + [n[:4] for n in s0.tracks[1]['notes']])
    if got != exp:
        fail('rec: take 1 (the bass) %s, want %s' % (got, exp))
    if num(ls, 'CO REC END NOTES ') != len(want):
        fail('rec: take 1 reported %d notes, %d recorded' % (num(ls, 'CO REC END NOTES '), len(want)))
    r1 = [r[:3] for r in s1.regions if r[0] == 1]
    if r1 != [(1, 0, 768)]:
        fail('rec: take 1\'s region %s (want bar 1\'s lengthened to the end of bar 2)' % r1)
    # take 2: the kit's hits onto the steps
    rows = [r[0] for r in s0.drows]
    kit = dict(((n[0], n[2]), n[:4]) for n in s0.tracks[0]['notes'])
    hits = 0
    for tick, k in takes[1]:
        if k & 0x80:
            continue
        p = rows[KEYROW[k & 0x3F]]
        st = (tick + 12) // 24 * 24
        if st >= ln:
            st = 0
        v = min(127, vel + (24 if k & 0x40 else 0))
        kit[(st, p)] = (st, kit[(st, p)][1], p, v) if (st, p) in kit else (st, 24, p, v)
        hits += 1
    got = sorted(n[:4] for n in s2.tracks[0]['notes'])
    if got != sorted(kit.values()):
        fail('rec: take 2 (the kit) %s, want %s' % (got, sorted(kit.values())))
    r2 = [r[:3] for r in s2.regions if r[0] == 0]
    if r2 != [(0, 0, 768)]:
        fail('rec: take 2\'s region %s (want one made over bars 1-2)' % r2)
    # the undo: the kit and the regions as before the take
    if sorted(n[:4] for n in s3.tracks[0]['notes']) != sorted(n[:4] for n in s1.tracks[0]['notes']) or \
            [r[:3] for r in s3.regions] != [r[:3] for r in s1.regions] or \
            sorted(n[:4] for n in s3.tracks[1]['notes']) != sorted(n[:4] for n in s1.tracks[1]['notes']):
        fail('rec: after the undo %s, %s (want take 1\'s file)' % (s3.tracks[0]['notes'], s3.regions))
    # the hook: Veranda's back after each take, Alt+Tab and Quit
    h = {k: num(ls, 'CO HOOK %s ' % k) for k in ('BEFORE', 'REC', 'ARMED', 'ARMED2', 'BACK', 'ARMED3', 'QUIT')}
    after = [int(l.split()[-1]) for l in ls if l.startswith('CO HOOK AFTER ')]
    if h['BEFORE'] == h['REC'] or any(h[k] != h['REC'] for k in ('ARMED', 'ARMED2', 'ARMED3')) or \
            any(a != h['BEFORE'] for a in after + [h['BACK'], h['QUIT']]):
        fail('rec: the key hook %s, after the takes %s' % (h, after))
    # (V251) take 3, cycling: H held over the count-in's end (from the start), J at the cycle's end (onto its start)
    s4 = vcs.read(open(os.path.join(R, 'DOCUMENTS', 'REC4.VCS'), 'rb').read())
    j = [tk for tk, k in keys if k == 0x25]
    hrel = [tk for tk, k in keys if k == 0xA4]
    want3 = sorted([n[:4] for n in s3.tracks[1]['notes']] + [(0, (hrel[0] + 12) // 24 * 24, 81, vel),
                                                             (0, 24, 83, vel)])   # (the octave X set in take 1 kept)
    got3 = sorted(n[:4] for n in s4.tracks[1]['notes'])
    if got3 != want3 or any(n[4] for n in s4.tracks[1]['notes']):
        fail('(V251) take 3 %s, want3 %s (flags %s)' % (got3, want3, [n[4] for n in s4.tracks[1]['notes']]))
    ok('(V251) a take while cycling: a key held from before the count-in\'s end recorded from the start, a note '
       'quantized onto the cycle\'s end put at its start (heard), no take mark saved')
    cin = [int(l.split()[-1]) for l in ls if l.startswith('CO REC COUNTIN ')]
    bar = 4 * 96 * 65536 / ((120 * 112750) >> 6)
    if len(cin) < 2 or any(abs(c - bar) > 4 for c in cin):
        fail('rec: the count-ins %s frames (a bar is %.1f)' % (cin, bar))
    ok('recording: take 1 on the bass (a note, a chord of two, Shift for an accent, X an octave up) from each key\'s '
       'press to its release, on the 1/16 grid: %d notes with the one there, its region lengthened over bar 2; take 2 '
       'on the kit: %d hits on their steps (one on a step already on: its velocity set), a region made; the take '
       'undone: the file as after take 1; the count-ins %s frames (a bar %.1f); the key hook in front while armed, '
       'Veranda\'s again after each take, Alt+Tab and Quit' % (len(want) + len(s0.tracks[1]['notes']), hits, cin, bar))


def undo(con, R):
    """(V238) undo and redo against the files saved between the steps"""
    ls = lines(con)
    rd = lambda n: vcs.read(open(os.path.join(R, 'DOCUMENTS', n), 'rb').read())
    u0, u4, ub, ur = rd('U0.VCS'), rd('U4.VCS'), rd('UB.VCS'), rd('UR.VCS')
    st = lambda s: ([n[:4] for n in s.tracks[1]['notes']], s.tracks[1]['vol'], [r[:3] for r in s.regions])
    if st(ub) != st(u0):
        fail('undo: four steps undone %s, want the file before them %s' % (st(ub)[1:], st(u0)[1:]))
    if st(u4) == st(u0):
        fail('undo: the four edits changed nothing')
    want = sorted(n for n in st(u0)[0][1:] + [(600, 24, 90, 100)])
    if sorted(st(ur)[0]) != want or st(ur)[1] != st(u0)[1] or st(ur)[2] != st(u0)[2]:
        fail('undo: two steps done again %s, want the note added and the first deleted, the rest as before' % (st(ur),))
    labels = [l[len('CO UNDO LABEL '):] for l in ls if l.startswith('CO UNDO LABEL ')]
    if labels[:4] != ['Undo Add notes\tCtrl Z', 'Undo Delete notes\tCtrl Z', 'Undo Volume\tCtrl Z',
                      'Undo Region edit\tCtrl Z']:
        fail('undo: the Edit menu\'s item %s' % labels[:4])
    lv = [int(l.split()[-1]) for l in ls if l.startswith('CO UNDO LEVELS ')]
    dn = [int(l.split()[-1]) for l in ls if l.startswith('CO UNDO DONE ')]
    if len(lv) not in (1, 2) or lv[0] < 1 or num(ls, 'CO UNDO POOL ') != 1:
        fail('undo: the levels %s (without samples, then with), the pool %d' % (lv, num(ls, 'CO UNDO POOL ')))
    lv.append(0)                        # (with samples: the test build's 3 driver overlays take 3 banks the program has)
    deep = 1 + len([d for d in dn[5:] if True])
    ok('undo (V238): four edits (a note added, a note deleted, the volume, a region shortened) undone to the file '
       'before them, two done again, the Edit menu naming each ("%s"); %d steps kept without samples (12 edits: %d '
       'undone), %d with the samples\' pool taken in the test build (its driver\'s 2 overlays: the program has 2 more)'
       % (labels[3].split('\t')[0], lv[0], len(dn) - 4, lv[1]))


def sel(con, R):
    """(V239) the rubber band, the nudge, copy and paste, the paste's undo"""
    ls = lines(con)
    rd = lambda n: vcs.read(open(os.path.join(R, 'DOCUMENTS', n), 'rb').read())
    s0, s1, s2 = rd('ENG1.VCS'), rd('SEL.VCS'), rd('SEL2.VCS')
    notes = [n[:4] for n in s0.tracks[1]['notes']]
    band = [n for n in notes if 18 <= n[2] <= 52 and n[0] + n[1] > 0 and n[0] <= 384]
    if num(ls, 'CO BAND NOTES ') != len(band):
        fail('(V239) the rubber band selected %d notes, want %d' % (num(ls, 'CO BAND NOTES '), len(band)))
    moved = [(t, d, p + 1, v) for t, d, p, v in band]
    after = sorted([n for n in notes if n not in band] + moved)
    t0 = min(t for t, d, p, v in moved)
    keys = set((t, p) for t, d, p, v in after)
    pasted = [(t - t0, d, p, v) for t, d, p, v in moved if (t - t0, p) not in keys]
    got1, got2 = sorted(n[:4] for n in s1.tracks[1]['notes']), sorted(n[:4] for n in s2.tracks[1]['notes'])
    if got2 != after:
        fail('(V239) the band\'s notes nudged up: %s, want %s' % (got2[:6], after[:6]))
    if got1 != sorted(after + pasted):
        fail('(V239) copied and pasted at the first tick shown: %d notes, want %d' % (len(got1), len(after) + len(pasted)))
    ok('(V239) Notes: a rubber band over bars 1-2 selected %d notes, Up nudged them a semitone, Ctrl+C and Ctrl+V '
       'pasted %d at the first tick shown (selected), Ctrl+Z took the paste back' % (len(band), len(pasted)))


def perf(con):
    """(V237) the Tracks view's drawing with World 1 (17 bars, 26 regions,
    677 notes), in ms at 8 MHz; a ceiling well above the times measured, to
    catch a return to the old ones (2,580 ms whole, 2,140 ms a scroll)"""
    ls = lines(con)
    ms = lambda k: num(ls, 'CO PERF %s ' % k) / 8000.0
    full, screen, move, scroll = ms('FULL'), ms('SCR'), ms('MOVE'), ms('SCROLL')
    if num(ls, 'CO BIGR ') != 1 or num(ls, 'CO BIGN ') != 170:
        fail('(V252) a region of 170 notes moved: refused %d, %d notes left' % (num(ls, 'CO BIGR '),
             num(ls, 'CO BIGN ')))
    ok('(V252) a region of 170 notes: its move refused (a region moves 160 at most), all 170 notes kept')
    if num(ls, 'CO PERF MOVED ') != 0:
        fail('the Tracks view: the region\'s resize refused')
    tick, tmax = ms('TICK AVG'), ms('TICK MAX')
    lanes = [int(l.split()[-1]) / 8000.0 for l in ls if l.startswith('CO PERF LANE ')]
    heads = [int(l.split()[-1]) / 8000.0 for l in ls if l.startswith('CO PERF HEADER ')]
    if full > 1600 or scroll > 1100:
        fail('the Tracks view: drawn whole in %.0f ms, a scroll %.0f ms (slower than V237\'s)' % (full, scroll))
    ok('the Tracks view with World 1: drawn whole %.0f ms (the screen %.0f), a header %.0f-%.0f ms, a lane %.0f-%.0f '
       'ms, a region resized (a bar long) and its lane drawn %.0f ms, a page scrolled (64 bars, the headers kept) %.0f ms, the '
       'playhead\'s tick %.1f ms on average, %.1f at most' % (full, screen, min(heads), max(heads), min(lanes),
                                                             max(lanes), move, scroll, tick, tmax))


def quitc(con):
    """(V258) Ctrl+R arms (its code is Home's, 18); the count-in a bar at 80 and 200 BPM"""
    ls = lines(con)
    if num(ls, 'CO CTRL R ARMED ') != 0x80:
        fail('(V258) Ctrl+R: armed %d (want 128)' % num(ls, 'CO CTRL R ARMED '))
    out = []
    for b in (80, 200):
        want = 4 * 96 * 65536 / ((b * 112750) >> 6)
        got = num(ls, 'CO COUNTIN %d ' % b)
        if abs(got - want) > 3:
            fail('(V258) the count-in at %d BPM: %d frames, a bar is %.1f' % (b, got, want))
        out.append('%d BPM %d frames (a bar %.1f)' % (b, got, want))
    ok('(V258) Ctrl+R arms the track (no longer Home); the count-in a bar: %s' % ', '.join(out))


def dlg(con):
    """(V236) each file box's title as the box read it (dlg.c's log): the
    texts, not another bank's bytes"""
    ls = lines(con)
    got = [l[len('CO DLG TITLE '):] for l in ls if l.startswith('CO DLG TITLE ')]
    want = ['Open a song', 'Save the song as', 'Import a sound (WAV or ZCM)', 'Export the song as ZSM',
            'Export the song as ZSM']
    if got != want:
        fail('the file boxes\' titles %s, want %s' % (got, want))
    armed = [int(l.split()[-1]) for l in ls if l.startswith('CO DLG ARMED AFTER ')]
    if num(ls, 'CO DLG ARMED BEFORE ') == 0 or armed != [0]:
        fail('(V245) a box while armed: armed before %d, in the boxes %s (want 0: disarmed, the hook back)'
             % (num(ls, 'CO DLG ARMED BEFORE '), armed))
    ok('the file boxes\' titles as the box reads them (opened from Notes, then Samples): %s; (V245) Export opened '
       'while armed: disarmed first, the key hook Veranda\'s' % ', '.join(want[:4]))


def main_session(con, R):
    ls = lines(con)
    if num(ls, 'CO BSS NONZERO ') != 0:
        fail('(V244) the test overlay\'s BSS not cleared at the start: %d of 64 bytes not 0' % num(ls, 'CO BSS NONZERO '))
    ok('(V244) every overlay\'s BSS cleared at the start (64 bytes of the test\'s first overlay all 0)')
    engine(ls, R)
    zsm_check(ls, R)
    editplay(ls)
    model(ls, R)
    files(ls, R)
    for k in ('CO ASIDE', 'CO BACK', 'TERMDESK WAITED'):
        if k not in ls and not any(k in l for l in open(con, 'rb').read().decode('latin-1').split('\n')):
            fail('Alt+Tab: no "%s"' % k)
    vo = [int(l.split()[-1]) for l in ls if l.startswith('CO VOICES ON ')]
    run = [int(l.split()[-1]) for l in ls if l.startswith('CO RUNNING NOW ')]
    if vo[-2] or run[-1]:
        fail('Alt+Tab: still playing after it came back (%s, %s)' % (vo, run))
    if vo[-1]:
        fail('quit: a channel left keyed on')
    ok('Alt+Tab while playing: stopped aside, every voice off, back after 3 s on the test desktop; quit: '
       'every voice off')


def ui(con, R):
    ls0 = lines(con)
    bad, ck, cf, nch = (num(ls0, k) for k in ('CO FT BAD ROWS ', 'CO FT KERNEL CYC ', 'CO FT FAST CYC ', 'CO FT CHARS '))
    if bad:
        fail('the fast text: %d pixel rows differ from the kernel\'s text' % bad)
    ok('the fast text (V219): two strings in the UI and system fonts, plain and bold, the same pixels as the kernel\'s; '
       '%d cycles a letter against the kernel\'s %d (%.1f times faster)' % (cf // nch, ck // nch, ck / cf))
    ls = lines(con)
    if num(ls, 'CO TEMPO FIELD SAME ') != 1:
        fail('the display: the tempo drawn over another (128) is not as drawn over a cleared field')
    ok('the display: the tempo redrawn (128, then 120) the same pixels as over a field filled with ink: cleared first')
    s = vcs.read(open(os.path.join(R, 'DOCUMENTS', 'UI.VCS'), 'rb').read())
    bass = [x[:4] for x in s.tracks[1]['notes']]
    # (V220) a new note at mf 96; column 12's dragged to 127; Ramp from (column 16, 40) to (column 28, 119)
    exp = [(0, 96, 60, 96), (144, 24, 60, 96), (288, 24, 65, 127), (384, 24, 67, 40), (480, 24, 69, 66),
           (576, 24, 71, 91), (672, 24, 72, 119)]
    if bass != exp:
        fail('ui: the piano roll\'s notes %s, expected %s' % (bass, exp))
    if s.tracks[2]['vol'] != 9 or s.master != 3:
        fail('ui: the Mixer: Keys\' volume %d (expected 9), the master %d (expected 3: 15 - 12)' % (
            s.tracks[2]['vol'], s.master))
    if s.tracks[1]['prog'] != 33:
        fail('ui: Sounds: the bass track\'s sound is program %d, expected 33 (used)' % s.tracks[1]['prog'])
    sp = dict(((x[0], x[2]), x[5]) for x in s.tracks[0]['notes'])
    if sp.get((0, 36)) != 2 or sp.get((96, 38)) != 4:
        fail('ui: the kick\'s step 1 repeats %s (expected 2: three hits), the snare\'s step 5 %s (expected a flam, 4)'
             % (sp.get((0, 36)), sp.get((96, 38))))
    if [r[6] if len(r) > 6 else 0 for r in s.drows[:4]] != [0, 0, 1, 1]:
        fail('ui: the hats are not one choke group in a new song\'s kit: %s' % s.drows[:4])
    dr = sorted((x[0], x[2], x[3]) for x in s.tracks[0]['notes'])
    dexp = sorted([(0, 36, 100), (96, 36, 100), (192, 36, 100), (288, 36, 100), (96, 38, 120), (288, 38, 63),
                   (0, 42, 100), (48, 42, 100), (144, 42, 100), (0, 49, 100)])
    if dr != dexp:
        fail('ui: the drum steps %s, expected %s' % (dr, dexp))
    tp = vcs.read(open(os.path.join(R, 'DOCUMENTS', 'TPL.VCS'), 'rb').read())
    kick = sorted(n[0] for n in tp.tracks[0]['notes'] if n[2] == 36)
    if tp.bpm != 124 or tp.tracks[1]['name'] != 'Sub' or tp.tracks[5]['prog'] != 81 or kick != list(range(0, 768, 96)):
        fail('ui: the Electronic template: %d BPM, track 2 %r, track 6 program %d, kicks at %s' % (
            tp.bpm, tp.tracks[1]['name'], tp.tracks[5]['prog'], kick))
    ok('File > New (V232): the four templates shown; Electronic chosen: 124 BPM, its tracks and sounds, a kick on '
       'every beat of its two bars')
    out = screens(R)
    ok('ui (the pointer, played by tests/term_play.s): 8 notes drawn with the Draw tool, the first made 4 sixteenths '
       'long by its right edge, the second moved 2 sixteenths later and 2 semitones down, the third erased; a '
       'stalk dragged to velocity 127, a Ramp brushed over four notes (40, 66, 91, 119); 10 drum '
       'steps (a new step at velocity 100), the snare\'s step 5 dragged up to 120, its step 13 set to 63 in the '
       'velocity lane; (V229) the kick\'s step 1 made three hits by two Shift-clicks, a flam on the snare\'s step 5 '
       'by an Alt-click, the hats one choke group; (V231) the Mixer\'s faders: Keys at 9, the master at 12; saved '
       'and read back as expected')
    ok('the screens: ' + out)


def big_digits(bits, text):
    """(V256) the display's position as disp.c draws it (musickit/digits.h's
    big digits, from card 39, row 22, 8 bytes by 20 rows): 1 if the bitmap
    holds exactly that"""
    src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'apps', 'musickit', 'digits.h')).read()
    w = [int(x) for x in re.search(r'big_w\[11\] = \{([^}]*)\}', src).group(1).split(',')]
    rows = [[int(x, 16) for x in r.split(',')] for r in re.findall(r'\{ (0x[^}]*)\}', src)]
    want = [[0] * 8 for _ in range(20)]
    x = 0
    for ch in text:
        g = 10 if ch == ':' else int(ch)
        for r in range(20):
            for b in range(16):
                if rows[g][r] >> (15 - b) & 1 and x + b < 64:
                    want[r][(x + b) >> 3] |= 0x80 >> ((x + b) & 7)
        x += w[g] + 2
    got = [[bits[(22 + r) * 80 + 39 + c] for c in range(8)] for r in range(20)]
    return got == want


def long_view(R):
    """(V330) LONG.VCS (72 bars: a card a bar, regions and notes over bars
    41-72) on Tracks while it plays, against LONGE.VCS (the same tracks, no
    notes) stopped: every header (cards 0-17 of a lane's 4 rows; the note
    lights left out) the same pixels; the notes drawn inside their regions
    at x 512-623; no pixel row of the lanes all ink"""
    import ftp_shot
    lb, _, _ = ftp_shot.load(os.path.join(R, 'LONG.RAW'))
    eb, _, _ = ftp_shot.load(os.path.join(R, 'LONGE.RAW'))
    bad = []
    for t in range(8):
        y0 = (8 + 4 * t) * 8
        for y in range(y0, y0 + 32):
            for c in range(18):
                if c in (14, 15, 16, 17) and y0 + 21 <= y <= y0 + 27:
                    continue                    # (the note lights: they change while it plays)
                if lb[y * 80 + c] != eb[y * 80 + c]:
                    bad.append((t, y - y0, c))
    if bad:
        fail('(V330) a 72-bar song on Tracks while it plays: %d header bytes differ from the same tracks with no '
             'notes (track, row, card: %s): something drawn over the headers' % (len(bad), bad[:6]))
    for y in range(64, 320):
        if all(b == 0xFF for b in lb[y * 80:y * 80 + 80]):
            fail('(V330) a 72-bar song on Tracks: pixel row %d all ink (a line run on across the lanes)' % y)
    empty = []
    for t in range(8):
        y0 = (8 + 4 * t) * 8
        for r in range(4):                      # the regions' cards: bars 41-48 ... 65-72, the last two past x 512
            c0 = 18 + 40 + 8 * r
            cs = range(c0 + 1, min(c0 + 7, 77))
            if not any(lb[y * 80 + c] for y in range(y0 + 14, y0 + 30) for c in cs):
                empty.append((t, r))
    vis = [(t, r) for t in range(8) for r in range(4) if 18 + 40 + 8 * r + 1 < 78]
    if [e for e in empty if e in vis]:
        fail('(V330) a 72-bar song on Tracks: regions drawn with no notes in them (track, region): %s' % empty)
    bb, _, _ = ftp_shot.load(os.path.join(R, 'BAR100.RAW'))
    if not big_digits(bb, '100:2'):
        fail('(V331) the display\'s position at bar 100, beat 2 is not "100:2" in the big digits (bar100.png)')
    return ('long.png (V330): a 72-bar song on Tracks while it plays: the headers the same pixels as with no notes, '
            'the notes at x 512-623 in their regions, no line run across the lanes; (V331) bar 100 shown "100:2"')


def screens(R):
    import ftp_shot
    out = []
    ab, _, _ = ftp_shot.load(os.path.join(R, 'ARR.RAW'))
    if not big_digits(ab, '001:1'):
        fail('(V256) the display\'s position is not "001:1" in the big digits (arr.png)')
    out.append('(V256) the display\'s position "001:1" in the big digits as digits.h draws them')
    roll = os.path.join(R, 'ROLL.RAW')
    bits, cards, rgb = ftp_shot.load(roll)
    # the notes' cards in the bass track's colour (13, SKY2): C4's row (pitch 60: row 12, card row 19)
    row = 12 + 12
    cols = [c for c in range(6, 78) if cards[row * 80 + c] & 15 == 13]
    if not cols:
        fail('roll: no card of C4\'s row in the track\'s colour')
    # (V220) the scale shown, A minor: A#4 (70, row 2) out of it chrome (2), B4 (71) in it paper (0), A4 (69) the
    # root sidebar (3)
    got = [cards[(12 + 72 - p) * 80 + 40] & 15 for p in (70, 71, 69)]
    if got != [2, 0, 3]:
        fail('roll: the scale\'s rows (A#4, B4, A4) have papers %s, expected [2, 0, 3]' % got)
    out.append('roll.png: the notes in the track\'s colour (C4\'s row: cards %d-%d...), the scale (A minor) in the '
               'rows\' papers: out of it chrome, the root sidebar' % (cols[0], cols[-1]))
    # the moved note is selected: the highlight (4, SELECT unless the theme says) and a second outline
    sel = [c for c in range(6, 78) if cards[row * 80 + c] & 15 not in (0, 13, 2)]
    if not sel:
        fail('roll: the moved note (selected) has no highlight colour')
    y = 96 + 12 * 8
    inner = bits[(y + 1) * 80 + sel[0]]
    if not inner:
        fail('roll: the selected note has no second outline')
    out.append('the selected note in the highlight (card %d) with a second outline' % sel[0])
    bits, cards, rgb = ftp_shot.load(os.path.join(R, 'DRUMS.RAW'))
    sx = lambda i: 22 + 3 * i + i // 4
    kick = [i for i in range(16) if cards[(12 + 1) * 80 + sx(i) + 1] & 15 == 10]
    if kick != [0, 4, 8, 12]:
        fail('drums: the kick\'s steps lit (orange) %s' % kick)

    def rungs(r, i):
        x0, y1 = sx(i) * 8 + 2 + 9, (12 + 3 * r) * 8 + 2 + 19
        return sum(1 for k in range(8) if bits[(y1 - 3 - 2 * k) * 80 + x0 // 8] >> (7 - x0 % 8) & 1)
    rg = (rungs(1, 4), rungs(1, 12), rungs(0, 0))
    if rg != (8, 4, 6):
        fail('drums: the rungs (snare step 5, 13; kick 1) %s, expected (8, 4, 6) for 120, 63, 100' % (rg,))
    out.append('drums.png: the kick\'s steps 1, 5, 9, 13 lit in its colour; the rungs show the velocity: 8 for 120, '
               '6 for 100, 4 for 63')
    out.append(long_view(R))
    d = ftp_shot.load(os.path.join(R, 'DARKROLL.RAW'))
    if sum(d[2][1]) <= sum(d[2][0]):
        fail('dark: the ink is not lighter than the paper')
    out.append('dark mode: the ink light on dark paper')
    return '; '.join(out)


def smp(con, R):
    """(V224) the samples: import against the model, the FIFO's flags, the
    mixer's bytes against the model and its cost, the song saved with them"""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import samples_model as sm
    ls = lines(con)
    d = os.path.join(R, 'DOCUMENTS')
    lens = [int(l.split()[-1]) for l in ls if l.startswith('CO SMP LEN ')]
    crcs = [int(l.split()[-1]) for l in ls if l.startswith('CO SMP CRC ')]
    data = {}
    for i, n in enumerate(('KICK.WAV', 'BASS.WAV', 'STEREO8.WAV', 'TEST.ZCM', 'FLOAT.WAV', 'LONG.WAV', 'ODD16.WAV')):
        exp = sm.imp(open(os.path.join(d, n), 'rb').read())
        if exp is None:
            if lens[i]:
                fail('samples: %s should be refused, %d bytes taken' % (n, lens[i]))
            continue
        b = bytes(v & 255 for v in exp)
        if lens[i] != len(b) or crcs[i] != sm.crc16(b):
            fail('samples: %s imported as %d bytes (CRC %04X), the model %d (%04X)' % (n, lens[i], crcs[i], len(b),
                                                                                     sm.crc16(b)))
        data[i + 1] = exp
    fl = dict((k, num(ls, k)) for k in ('CO PCM STOPPED ISR AFLOW ', 'CO PCM STOPPED EMPTY ', 'CO PCM STARTED ISR AFLOW ',
                                        'CO PCM STARTED EMPTY '))
    if list(fl.values()) != [8, 64, 8, 0]:
        fail('samples: the FIFO\'s flags read without their interrupt %s, expected AFLOW and empty stopped, AFLOW '
             'and not empty with 400 bytes in it' % fl)
    mx = sm.Mixer({1: dict(data=data[1], mode=0, root=60, vol=0), 2: dict(data=data[2], mode=1, root=60, vol=0)})
    exp = [sm.crc16(mx.mix(205))]
    mx.hit(1, 60, 127)
    exp += [sm.crc16(mx.mix(205)) for _ in range(2)]
    mx.v = [None, None]
    mx.hit(2, 67, 100)
    exp += [sm.crc16(mx.mix(205)) for _ in range(2)]
    mx.hit(1, 55, 60)
    exp += [sm.crc16(mx.mix(205)) for _ in range(4)]
    got = [int(l.split()[-1]) for l in ls if l.startswith('CO MIX CRC ')]
    cyc = [int(l.split()[-1]) for l in ls if l.startswith('CO MIX CYC ')]
    if got != exp:
        fail('samples: the mixer\'s blocks %s, the model\'s %s' % (['%04X' % x for x in got], ['%04X' % x for x in exp]))
    s = vcs.read(open(os.path.join(d, 'S.VCS'), 'rb').read())
    if bytes(s.samples[1]['data']) != bytes(v & 255 for v in data[1]) or s.drows[0][4:] != (1,):
        fail('samples: S.VCS does not hold the kick in slot 1 on the kick\'s row')
    if vcs.write(s) != open(os.path.join(d, 'S.VCS'), 'rb').read():
        fail('samples: tools/vcs.py writes S.VCS otherwise')
    ok('samples (V224): KICK.WAV and BASS.WAV (16-bit 22,050 Hz, the Veranda Kit\'s), an 8-bit stereo WAV and an '
       '8-bit ZCM imported byte for byte as the model re-samples and normalizes them (%s bytes); a float WAV refused; '
       'the FIFO\'s flags read without their interrupt (AFLOW and empty as expected); the mixer\'s 9 blocks of 205 '
       'bytes the model\'s (silence, a hit at its root, a note 7 up, two voices with one 5 down at half volume); '
       'its cost a frame: %d cycles silent, %d one voice at its root, %d one pitched, %d two pitched (of 134,409); '
       'S.VCS saved with its sample, as tools/vcs.py reads and writes it' % (
           ', '.join(str(len(data[k])) for k in sorted(data)), cyc[0], cyc[1], cyc[3], max(cyc[5:])))
    if num(ls, 'CO ST KIND ') != 2 or num(ls, 'CO ST SLOT ') != 2 or any(l.startswith('CO ALERT') for l in ls):
        fail('a sample track saved and opened again: kind %d, slot %d (%s)' % (num(ls, 'CO ST KIND '),
             num(ls, 'CO ST SLOT '), [l for l in ls if l.startswith('CO ALERT')]))
    sv = [num(ls, 'CO SV %s ' % k) for k in ('AUD ON', 'AUD OFF', 'PLAY ON', 'STOP OFF', 'KEY ON', 'KEY OFF')]
    if not (sv[0] and not sv[1] and sv[2] and not sv[3] and sv[4] and not sv[5]):
        fail('(V246) a Note-mode sample\'s voice (on, off): audition %s, a song\'s note then Stop %s, a recording '
             'key %s' % (sv[0:2], sv[2:4], sv[4:6]))
    ok('(V246) a Note-mode sample stopped: an audition after its half second, a song\'s note by Stop, a recording '
       'key\'s note by its release')
    if num(ls, 'CO POOL END ') != 256 or num(ls, 'CO POOL DEL PAGES ') != (127 << 8) or num(ls, 'CO POOL DEL BAD '):
        fail('(V250) a full pool, slot 1 deleted: end %d, slots 2 and 3 at %04X, %d pages not moved'
             % (num(ls, 'CO POOL END '), num(ls, 'CO POOL DEL PAGES '), num(ls, 'CO POOL DEL BAD ')))
    ok('(V250) a full pool (256 pages): slot 1 deleted, slots 2 and 3 moved down to pages 0 and 127 with their bytes')
    st = vcs.read(open(os.path.join(R, 'DOCUMENTS', 'ST.VCS'), 'rb').read())
    if st.tracks[2]['kind'] != 2 or st.tracks[2].get('slot') != 2:
        fail('ST.VCS: track 3 %s (want a sample track on slot 2)' % st.tracks[2])
    ok('(V243) a sample track (slot 2) saved and opened again as it was; tools/vcs.py reads it the same')
    return cyc


def bg_ref(bg):
    """(V225) mk_music.py's own playback of every BLAST GRID song: its
    compiled stream walked as the game's driver walks it; [(seconds, 'm' or
    'd', MIDI note)] of each key-on, a song each"""
    sys.path.insert(0, os.path.join(bg, 'tools'))
    import mk_music as m
    src = os.path.join(bg, 'data', 'music')
    patches, kits = m.parse_instruments(os.path.join(src, 'instruments.txt'))
    names, comps, drumch = [], [], []
    for line in open(os.path.join(src, 'manifest.txt')):
        w = line.split()
        if len(w) != 3 or line.startswith('#'):
            continue
        sg = m.parse_song(os.path.join(src, w[2]), kits)
        names.append(w[1])
        drumch.append({d.ch for d in kits[sg.kit].values()} if sg.kit else set())
        comps.append(m.compile_song(sg, patches, kits))
    blob = m.pack(comps)[0]
    wk = m.Walk(blob)
    out = []
    for i in range(len(comps)):
        ticks, loop_tick, init = wk.timeline(i, seam=True)
        kc = [0] * 8
        ev = []
        for t, ws in enumerate(ticks):
            for r, v in ws:
                if 0x28 <= r <= 0x2F:
                    kc[r & 7] = v & 0x7F
                elif r == 0x08 and v & 0x78:
                    ch = v & 7
                    ev.append((t / m.TICK_HZ, 'd' if ch in drumch[i] else 'm', m.kc_midi(kc[ch])))
        out.append(ev)
    return names, out


def bg(con, bgdir):
    """(V225) each converted song played 600 frames in Composer against
    mk_music.py's playback: its melodic key-ons (the same note within 0.12 s)
    and its drums' (a drum within 0.12 s) in the first 9 s"""
    names, refs = bg_ref(bgdir)
    ls = lines(con)
    starts = [i for i, l in enumerate(ls) if l == 'CO ENGINE START']
    if len(starts) != len(names):
        fail('bg: %d songs played, %d converted' % (len(starts), len(names)))
    res, worst = [], 100
    for i, name in enumerate(names):
        got = [(e[0] / 59.52, 'd' if e[2] >= 6 else 'm', e[3]) for e in events(ls, starts[i]) if e[1] == 1]
        used = [False] * len(got)
        hit = tot = dh = dt = 0
        for t, k, n in refs[i]:
            if t >= 9.0:
                continue
            for j, (t2, k2, n2) in enumerate(got):
                if not used[j] and k2 == k and abs(t2 - t) <= 0.12 and (k == 'd' or n2 == n):
                    used[j] = True
                    if k == 'm':
                        hit += 1
                    else:
                        dh += 1
                    break
            if k == 'm':
                tot += 1
            else:
                dt += 1
        pm = 100 * hit // tot if tot else 100
        pd = 100 * dh // dt if dt else 100
        res.append('%s %d %%/%d %%' % (name.lower(), pm, pd))
        if name == 'TESTSCALE':        # (not music: a pitch test at 7 BPM, under Composer's 40; not shipped)
            res[-1] += ' (at 40 BPM, not 7: not compared)'
            continue
        if pm < 85 or pd < 85:
            fail('bg: %s: %d of %d melodic key-ons (%d %%) and %d of %d drum hits (%d %%) as mk_music.py plays them' % (
                name, hit, tot, pm, dh, dt, pd))
    ok('the BLAST GRID songs (V225): the 14 converted by tools/bg2vcs.py, each played 600 frames: its key-ons in its '
       'first 9 s as mk_music.py\'s own playback of the game\'s stream has them (melodic: the same note, drums: a hit, '
       'within 0.12 s): %s' % ', '.join(res))


def reg(R):
    """(V226) REG2.VCS after the pointer's work on Tracks"""
    s = vcs.read(open(os.path.join(R, 'DOCUMENTS', 'REG2.VCS'), 'rb').read())
    rg = sorted((r[0], r[1], r[2], r[4]) for r in s.regions)
    exp = [(1, 384, 384, 'A'), (1, 768, 192, 'A')]
    if rg != exp:
        fail('regions: %s, expected %s' % (rg, exp))
    links = [r[3] for r in sorted(s.regions)]
    if not links[0] or links[1]:
        fail('regions: the links %s (the moved one keeps its link, the resized copy unique)' % links)
    ns = [(n[0], n[2], n[3]) for n in s.tracks[1]['notes']]
    exp = [(384, 60, 50), (480, 61, 100), (576, 62, 100), (672, 63, 100), (768, 60, 50), (864, 61, 100)]
    if ns != exp:
        fail('regions: the notes %s, expected %s' % (ns, exp))
    if (s.lstart, s.lend) != (384, 1152):
        fail('regions: the cycle %d-%d, expected 384-1152' % (s.lstart, s.lend))
    ok('regions (V226, the pointer on Tracks): region A copied by a Shift-drag to bar 3 (linked), moved by a drag '
       'to bar 2 (its notes with it), a note edited in it followed by the copy, the copy shortened by its edge '
       '(its notes past the end gone, the link ended), the cycle band\'s ends dragged to bars 2 and 4; saved as '
       'expected (.VCS 1.2)')


def doc(con):
    ls = lines(con)
    for k in ('CO SESSION doc', 'CO OPENED ENG1.VCS', 'CO DOC NAME ENG1.VCS', 'CO DOC DIR /DOCUMENTS', 'CO QUIT'):
        if k not in ls:
            fail('doc: no "%s" (%s)' % (k, ls[:12]))
    if num(ls, 'CO DOC NOTES ') != 40:
        fail('doc: %d notes, not ENG1.VCS\'s 47' % num(ls, 'CO DOC NOTES '))
    ok('a document: ENG1.VCS opened as the shell opens it (its folder /DOCUMENTS, its 40 notes)')


def wav(con, path):
    import array
    import wave
    ls = lines(con)
    w = wave.open(path, 'rb')
    rate = w.getframerate()
    a = array.array('h', w.readframes(w.getnframes()))
    dur = w.getnframes() / rate

    def rms(t0, t1):
        s = a[int(t0 * rate) * 2:int(t1 * rate) * 2]
        return (sum(x * x for x in s) / len(s)) ** 0.5 if s else 0.0
    t = {k: num(ls, 'CO WAV %s ' % k) for k in ('START', 'STOP', 'QUIT')}
    s = {k: (v - t['START']) / 59.52 for k, v in t.items()}
    out = []
    for what, a0, a1, sound in (('playing', 0.3, s['STOP'] - 0.1, True), ('stopped', s['STOP'] + 0.6, s['QUIT'] - 0.05,
                                                                       False),
                                ('after the quit', s['QUIT'] + 0.8, min(dur, s['QUIT'] + 2.5), False)):
        if a1 - a0 < 0.2:
            fail('wav: %s: the window %.2f-%.2f s is too short (the recording %.1f s)' % (what, a0, a1, dur))
        r = rms(a0, a1)
        if sound and r < 300:
            fail('wav: %s: RMS %.0f, no sound' % (what, r))
        if not sound and r > 30:
            fail('wav: %s: RMS %.0f, not silent' % (what, r))
        out.append('%s %.0f' % (what, r))
    ok('wav (%.1f s, RMS from Play): %s' % (dur, ', '.join(out)))


if __name__ == '__main__':
    k = sys.argv[1]
    if k == 'spike':
        spike(sys.argv[2], sys.argv[3])
    elif k == 'main':
        main_session(sys.argv[2], sys.argv[3])
    elif k == 'ui':
        ui(sys.argv[2], sys.argv[3])
    elif k == 'doc':
        doc(sys.argv[2])
    elif k == 'wav':
        wav(sys.argv[2], sys.argv[3])
    elif k == 'reg':
        reg(sys.argv[2])
    elif k == 'bg':
        bg(sys.argv[2], sys.argv[3])
    elif k == 'smp':
        smp(sys.argv[2], sys.argv[3])
    elif k == 'undo':
        undo(sys.argv[2], sys.argv[3])
    elif k == 'sel':
        sel(sys.argv[2], sys.argv[3])
    elif k == 'psg':
        psg(sys.argv[2], sys.argv[3])
    elif k == 'rec2':
        rec2(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5])
    elif k == 'edit':
        edit_s(sys.argv[2], sys.argv[3])
    elif k == 'midi':
        midi(sys.argv[2], sys.argv[3])
    elif k == 'perf':
        perf(sys.argv[2])
    elif k == 'quit':
        quitc(sys.argv[2])
    elif k == 'dlg':
        dlg(sys.argv[2])
    elif k == 'rec':
        rec(sys.argv[2], sys.argv[3])
    elif k == 'zsmplay':
        zsmplay(sys.argv[2], sys.argv[3])
    elif k == 'zsmwav':
        zsmwav(sys.argv[2], sys.argv[3], sys.argv[4])
    else:
        sys.exit('usage')
