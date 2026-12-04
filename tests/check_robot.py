#!/usr/bin/env python3
"""Gate robot (tools/gate_robot.sh, DECISIONS V530-V533): checks tests/sound.s's
console (tests/sound_script.py robot) against tools/mksounds.py's Robot
scheme and its model of the player.

usage: check_robot.py <console.txt>

The watch logs PSG voices 15 and 14 whenever they change (intFirstVector,
before the kernel's sound player in the same interrupt). The model
(mksounds.Player, with its robot and owner settings) replays the run's
events at their frames (P a request, S the sentinel, R the settings, O
sndOwner, A AFLOW's interrupt on or off) and must give the same registers
at every frame. Then, from the same run: with the standard sounds (the
default) SND_QUIT, SND_ASIDE, SND_DONE and SND_ALERT write nothing; with the
Robot scheme every sound plays its table to its end, loud enough, as real
VERA needs it; the menu tick only with the ticks on; the volume attenuates
it; a program holding the chips (sndOwner, or AFLOW on) gets no Robot sound
(nothing written: the sentinel stays) but the alarm; the sounds off: only
the alarm; PREFS_ROBOT without PREFS_VOLSET: the standard sounds.
"""
import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import mksounds as ms  # noqa: E402

IDS = ms.api_ids()
NAME = {v: k for k, v in IDS.items()}
SENT = (0x1234, 0, 0x3F)
fails = 0


def check(ok, what):
    global fails
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok:
        fails += 1


def parse(path):
    obs, ev, end = {}, [], None
    for ln in open(path, errors='replace').read().replace('\r', '').split('\n'):
        m = re.search(r'([FPRSEOA]) ([0-9A-F]{4})((?: [0-9A-F]{2,4})*) ?$', ln)
        if not m:
            continue
        f = [m.group(1), m.group(2)] + m.group(3).split()
        fr = int(f[1], 16)
        if f[0] == 'F' and len(f) == 8:
            v = [int(x, 16) for x in f[2:]]
            obs[fr] = {15: tuple(v[0:3]), 14: tuple(v[3:6])}
        elif f[0] in 'PO' and len(f) == 3:
            ev.append((fr, f[0], int(f[2], 16)))
        elif f[0] == 'A' and len(f) == 3:
            ev.append((fr, 'A', int(f[2], 16)))
        elif f[0] == 'S':
            ev.append((fr, 'S', None))
        elif f[0] == 'R' and len(f) == 4:
            ev.append((fr, 'R', (int(f[2], 16), int(f[3], 16))))
        elif f[0] == 'E':
            end = fr
    return obs, ev, end


def fmt(r):
    return ' / '.join('%04X %02X %02X' % r[v] for v in (15, 14))


def main():
    obs, ev, end = parse(sys.argv[1])
    if not obs or end is None:
        check(False, 'the session: %d watch lines, end %s' % (len(obs), end))
        return
    f0 = min(obs)
    p = ms.Player({15: list(obs[f0][15]), 14: list(obs[f0][14])})
    cur, bad, last = dict(obs[f0]), None, None
    own = pcm = 0
    b15 = 0
    plays = []                  # (frame, id, flags, b15, owner)
    for f in range(f0, end + 1):
        if f in obs:
            cur = obs[f]
        want = {v: tuple(p.regs[v]) for v in (15, 14)}
        if want != cur and bad is None:
            bad = (f, want, cur)
        last = want
        for fr, k, d in ev:
            if fr != f:
                continue
            if k == 'P':
                p.request(d)
                plays.append((f, d, p.flags, b15, p.owner))
            elif k == 'S':
                for v in (15, 14):
                    p.regs[v][:] = list(SENT)
            elif k == 'O':
                own = d
            elif k == 'A':
                pcm = d
            else:
                p.flags, b15 = d
                p.att, p.robot = ms.att(b15), ms.robot(b15)
            p.owner = bool(own or pcm)
        p.frame()
    n = len([x for x in ev if x[1] == 'P'])
    if bad:
        f, w, c = bad
        near = [x for x in ev if x[1] == 'P' and x[0] <= f][-1:]
        check(False, 'frame %d (after %s): voices 15/14 %s, the model says %s' % (
            f, ' '.join('%s at %d' % (NAME.get(x[2], x[2]), x[0]) for x in near), fmt(c), fmt(w)))
    else:
        check(True, 'PSG voices 15 and 14 at every frame of the session (%d frames, %d requests, %d changes) '
              'as the tables and the player\'s model (both schemes, the owner) give them' % (end - f0 + 1, n, len(obs)))

    def changes(a, b):
        return [(fr, obs[fr]) for fr in sorted(obs) if a < fr <= b]

    def span(i):
        a = plays[i][0]
        b = plays[i + 1][0] if i + 1 < len(plays) else end
        return changes(a, b)
    std = [i for i, x in enumerate(plays) if x[3] == 0 and x[1] > len(ms.SOUNDS) and not x[2]]
    check(len(std) == 4 and not any(span(i) for i in std),
          'the standard sounds (the default): SND_QUIT, SND_ASIDE, SND_DONE, SND_ALERT write nothing (%d requests)'
          % len(std))
    seen = set()
    rob = ms.table(True)
    for i, (f, sid, flags, b, owner) in enumerate(plays):
        if not ms.robot(b) or flags or ms.att(b) or owner or sid in seen:
            continue
        seen.add(sid)
        c = span(i)
        if sid == IDS['MENU']:
            check(not c, 'Robot SND_MENU with the menu ticks off: nothing written')
            continue
        dur = (c[-1][0] - f) if c else 0
        peak = max([v[15][1] & 63 for _, v in c] or [0])
        check(bool(c) and dur == ms.frames(sid, True) and peak >= 60,
              'Robot SND_%-8s %3d changes over %2d frames, ending silent, peak %d: %s'
              % (NAME[sid], len(c), dur, peak, rob[sid - 1][1]))
    check(len(seen) == len(ms.ROBOT), 'every Robot sound requested at full volume (%d of %d)'
          % (len(seen), len(ms.ROBOT)))
    tick = [i for i, x in enumerate(plays) if x[1] == IDS['MENU'] and x[2] & 0x40 and ms.robot(x[3])]
    check(bool(tick) and len(span(tick[0])) == 3, 'Robot SND_MENU with the menu ticks on: a 2-frame click')
    loud = [(f, v, r) for f in sorted(obs) for v in (15, 14) for r in [obs[f][v]] if r[1] & 63 and r != SENT]
    badw = [(f, v, r) for f, v, r in loud if r[1] & 0xC0 != 0xC0 or ms.audible(r[2], r[1] & 63)]
    check(loud and not badw, 'every sounding PSG write (%d) has L and R on, a volume above 0, a pulse %d-63 wide, '
          'a triangle\'s or saw\'s XOR at 63%s' % (len(loud), ms.MIN_PW, ''.join(
              ': frame %d voice %d %s' % (f, v, '%04X %02X %02X' % r) for f, v, r in badw[:3])))
    for i, (f, sid, flags, b, owner) in enumerate(plays):
        if ms.robot(b) and ms.att(b) == 32 and sid in (IDS['STARTUP'], IDS['ALARM']):
            m = max(v[15][1] & 63 for _, v in span(i))
            want = 63 if sid == IDS['ALARM'] else 63 - 32
            check(m == want, 'Robot, volume 31: SND_%s\'s loudest at %d (want %d)' % (NAME[sid], m, want))
    for kind, what in (('O', 'sndOwner set'), ('A', 'AFLOW\'s interrupt on (a PCM player)')):
        on = [fr for fr, k, d in ev if k == kind and d]
        offs = [fr for fr, k, d in ev if k == kind and not d]
        if not on:
            check(False, '%s: not in the run' % what)
            continue
        a, b = on[0], min([x for x in offs if x > on[0]] or [end])
        held = [i for i, x in enumerate(plays) if a <= x[0] < b]
        al = [i for i in held if plays[i][1] == IDS['ALARM']]
        rest = [i for i in held if plays[i][1] != IDS['ALARM']]
        stop = plays[al[0]][0] if al else b
        first = plays[rest[0]][0] if rest else b
        check(len(rest) >= 3 and not changes(first, stop) and obs[max(fr for fr in obs if fr <= stop)][15] == SENT,
              '%s: %d Robot requests, nothing written (the sentinel stays in voices 14 and 15)' % (what, len(rest)))
        if al:
            check(len(span(al[0])) > 10, '%s: the alarm still sounds (%d changes)' % (what, len(span(al[0]))))
        after = [i for i, x in enumerate(plays) if x[0] > b and ms.robot(x[3]) and not x[2] and not x[4]][:1]
        check(bool(after) and bool(span(after[0])), '%s off again: SND_%s sounds' % (
            what, NAME[plays[after[0]][1]] if after else '?'))
    off = [i for i, x in enumerate(plays) if x[2] & 0x80 and ms.robot(x[3])]
    if off:
        al = [i for i in off if plays[i][1] == IDS['ALARM']]
        quiet = changes(plays[off[0]][0], plays[al[0]][0]) if al else ['?']
        check(not quiet and len(off) > 10, 'Robot with the sounds off: %d requests, nothing written but the alarm'
              % (len(off) - len(al)))
        check(bool(al) and len(span(al[0])) > 10, 'Robot with the sounds off: the alarm sounds')
    nv = [i for i, x in enumerate(plays) if x[3] == 0x40]
    if nv:
        c = span(nv[0])
        check(bool(c) and c[-1][0] - plays[nv[0]][0] == ms.frames(IDS['STARTUP'])
              and plays[nv[0]][1] == IDS['STARTUP'] and len(nv) == 2 and not span(nv[1]),
              'PREFS_ROBOT without PREFS_VOLSET (a block saved before V72): the standard chime, SND_DONE silent')
    print('the model of the player agrees with the kernel at every frame' if not bad else '')


if __name__ == '__main__':
    main()
    sys.exit(1 if fails else 0)
