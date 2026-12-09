#!/usr/bin/env python3
"""gate saver (DECISIONS V350-V352): the screen saver's sessions read back.

usage: check_saver.py prg <console.txt> <kind>
       check_saver.py midi <console.txt> <expect.json> <kind>
       check_saver.py shots <saver.gif> <out prefix>

prg: tests/saver.s's session (TEST.PRG, the kernel built with -D
SAVER_PERF): the saver started by itself (ON), the program drew under it
(DRAWN), a key woke it (KEY, OFF) and never reached the program (no "K"
line); the sums of VRAM's parts and the display's registers after the
wake (A) equal those of the same drawing done without the saver (D), and
with the drawing undone (U) those before it (B); the second run (EXTRA:
a preview ended by a key, blankDelay 0, or a layer the program turned
on) leaves them as D (E); the program's interrupt ran every frame (no
gap over GAP_MAX frames) and its main loop went on; the saver's cycles
("SAVER CYC", "S" lines) at most STEP_MAX a frame.

midi: MIDI Player's saverN session (tests/midiplay_play.c, MP_SAVER):
More/DESERT.MID's notes each at its frame (within one) from the song's
start to its stop, the saver showing over most of them; the Space that
woke it did not pause the song (no note missing); the tick's gap.

shots: the emulator's GIF of a session (-gif ...,wait: the frames while
the first run shows, kernel/res/savperf.s): <prefix>-1.png and
<prefix>-2.png (stills a third and two thirds into it), <prefix>.gif
(every 3rd frame, half size).
MIT licence (see LICENSE)."""
import json
import re
import sys

FRAME_CYC = 8000000 / 59.94     # a frame's cycles at 8 MHz
GAP_MAX = 1.06                  # (frames: as gate midiplay's, V293)
STEP_MAX = 5000                 # (cycles: the most a frame of the saver may take)
KINDS = {1: 'pipes', 2: 'stars', 3: 'clock'}


def fail(msg):
    sys.exit('FAIL  ' + msg)


def ok(msg):
    print('ok    ' + msg)


def text(path):
    """the console's lines, but what the emulator's echo shows of control
    codes ("\\X0F")"""
    t = open(path, 'rb').read().decode('latin-1').replace('\r', '\n')
    return [re.sub(r'\\X[0-9A-F]{2}|[^\x20-\x7e]', '', ln) for ln in t.split('\n')]


def cycles(ls):
    """the SAVER CYC lines: [(start, most, sum, frames, stop)], the steps' cycles"""
    runs = [tuple(int(x, 16) for x in m.groups()) for m in
            (re.search(r'SAVER CYC ([0-9A-F]{6}) ([0-9A-F]{6}) ([0-9A-F]{8}) ([0-9A-F]{4}) ([0-9A-F]{6})', ln)
             for ln in ls) if m]
    steps = [int(m.group(2), 16) for m in (re.match(r'S ([0-9A-F]{2}) ([0-9A-F]{6})\s*$', ln) for ln in ls) if m]
    if not runs:
        fail('no "SAVER CYC" line: the saver never ran (or not the SAVER_PERF kernel)')
    for r in runs:
        if max(r[0], r[1]) > STEP_MAX:
            fail('a frame of the saver took %d cycles (at most %d)' % (max(r[0], r[1]), STEP_MAX))
    if steps and max(steps) > STEP_MAX:
        fail('a step of its start or end took %d cycles (at most %d)' % (max(steps), STEP_MAX))
    return runs, steps


def say_cycles(runs, steps):
    r = runs[0]
    return ('the saver %d frames, %d cycles a frame on average (%.2f %% of a frame at 8 MHz), %d at most (%.1f %%); '
            'its start and end in %d steps of at most %d cycles (%.1f %%)'
            % (r[3], r[2] // max(1, r[3]), 100.0 * r[2] / max(1, r[3]) / FRAME_CYC, max(r[0], r[1]),
               100.0 * max(r[0], r[1]) / FRAME_CYC, len(steps), max(steps or [0]),
               100.0 * max(steps or [0]) / FRAME_CYC))


def prg(console, kind):
    ls = [ln.strip() for ln in text(console)]
    for k in ('SAVER START', 'KEY', 'SAVER DONE'):
        if k not in ls:
            fail('no "%s"' % k)
    at = {}
    for ln in ls:
        m = re.match(r'(ON|DRAWN|OFF|EXTRA ON|EXTRA OFF) ([0-9A-F]{4})$', ln)
        if m:
            at[m.group(1)] = int(m.group(2), 16)
    for k in ('ON', 'DRAWN', 'OFF', 'EXTRA ON', 'EXTRA OFF'):
        if k not in at:
            fail('no "%s" frame' % k)
    keys = [ln for ln in ls if re.match(r'K [0-9A-F]{2}$', ln)]
    if keys:
        fail('the key that woke the saver reached the program: %s' % keys)
    sums = {}
    for ln in ls:
        m = re.match(r'SUMS ([A-Z]) (.*)$', ln)
        if m:
            sums[m.group(1)] = m.group(2).split()
    for k in 'BAUDE':
        if k not in sums or len(sums[k]) != 10:
            fail('no "SUMS %s" (%s)' % (k, sums.get(k)))
    parts = ['the screen', 'the back screen', 'the save-under', 'the sprites\' pictures', 'the colour map',
             '$1F000-$1F9FF (the character set, the saver\'s pictures\' room, the PSG)', 'the palette',
             'the sprites\' attributes', 'the display\'s registers', 'the layers\' registers']

    def same(x, y, what):
        d = [parts[i] for i in range(10) if sums[x][i] != sums[y][i]]
        if d:
            fail('%s: %s differ (%s / %s)' % (what, ', '.join(d), ' '.join(sums[x]), ' '.join(sums[y])))
    same('A', 'D', 'after the wake against the same drawing without the saver')
    same('B', 'U', 'the drawing undone against before the saver')
    same('E', 'D', 'after the second run')
    if sums['A'][0] == sums['B'][0] or sums['A'][4] == sums['B'][4]:
        fail('the drawing under the saver did not reach the screen or the colour map')
    if sums['B'][8][:6] != '718080':
        fail('the display before: DC_VIDEO, HSCALE, VSCALE %s (want 71 80 80)' % sums['B'][8][:6])
    m = next((re.match(r'TICKS ([0-9A-F]{4}) ([0-9A-F]{6}) ([0-9A-F]{6})$', ln) for ln in ls if ln.startswith('TICKS')), None)
    if not m:
        fail('no "TICKS"')
    frames, gap, passes = (int(g, 16) for g in m.groups())
    if gap > GAP_MAX * FRAME_CYC:
        fail('the program\'s interrupt: a gap of %d cycles (%.3f frames)' % (gap, gap / FRAME_CYC))
    if passes < frames // 2:
        fail('the program\'s main loop: %d passes in %d frames' % (passes, frames))
    runs, steps = cycles(ls)
    if len(runs) != 2:
        fail('%d runs of the saver (want 2)' % len(runs))
    if runs[0][3] < at['OFF'] - at['ON'] - 12:
        fail('the saver ran %d frames, shown from %d to %d' % (runs[0][3], at['ON'], at['OFF']))
    extra = {1: 'a preview (PREFS_PREVIEW, blankDelay 0) ended by a key',
             2: 'blankDelay set to 0 while it shows: it ended by itself',
             3: 'a layer the program turned on while it shows: it ended by itself, the layers as the program has them'}
    ok('%s: started by itself (frame %d), the program drew under it (a rectangle, coloured cards), a key woke it '
       '(the program never got it; off %d frames later): the screen, the back screen, the save-under, the sprites\' '
       'pictures, the colour map, $1F000-$1F9FF, the palette, the sprites\' attributes and the display\'s and the '
       'layers\' registers as the same drawing gives without the saver; undone, as before it'
       % (KINDS[kind], at['ON'], at['OFF'] - at['DRAWN']))
    ok('%s: %s; everything as before it' % (KINDS[kind], extra[kind]))
    ok('%s: the program ran on: its interrupt every frame (%d frames, the longest gap %d cycles, %.3f frames), its main '
       'loop %d passes; %s' % (KINDS[kind], frames, gap, gap / FRAME_CYC, passes, say_cycles(runs, steps)))


def desert(exp_secs):
    """More/DESERT.MID's notes (tests/midiplay_files.py desert())"""
    us = 504202
    out = []
    for b in range(377):
        n = (48, 60, 64, 67, 72)[b % 5] + (b // 20) % 5
        out.append(('note', n, b * us / 16667.0))
    return out


def midi(console, expect, kind):
    ls = []
    for ln in text(console):
        for m in re.finditer(r'(MP [^\x00-\x1f\x80-\xff]*|SAVER CYC [0-9A-F ]*|S [0-9A-F]{2} [0-9A-F]{6})', ln):
            ls.append(m.group(1).rstrip())
    exp = json.load(open(expect))
    if 'MP SESSION saver%d' % kind not in ls:
        fail('the session did not start')

    def num(key):
        for ln in ls:
            if ln.startswith(key):
                return int(ln[len(key):].split()[0])
        fail('no "%s"' % key)
    on, key, off, end = num('MP SAVER ON '), num('MP SAVER KEY '), num('MP SAVER OFF '), num('MP SAVER END ')
    if not on < key <= off < end or off - key > 3:
        fail('the saver: on at %d, the key at %d, off at %d, the end at %d' % (on, key, off, end))
    evs = []
    cur = False
    for ln in ls:
        if ln.startswith('MP PLAY MIDI DESERT.MID'):
            cur = True
            continue
        m = re.match(r'MP EV ([0-9A-F]{2}) ([0-9A-F]{2}) ([0-9A-F]{2}) ([0-9A-F]{4})', ln)
        if m and cur:
            evs.append(tuple(int(g, 16) for g in m.groups()))
    got = [('note', n, f) for k, c, n, f in evs if k == 1]
    if not got:
        fail('DESERT.MID: no notes logged')
    f0 = min(f for k, n, f in got)
    last = end - 10                     # (the notes up to the stop; the last beat may fall on it)
    want = [(k, n, f) for k, n, f in desert(exp.get('DESERT_SECS')) if f <= last - f0]
    got = [(k, n, f) for k, n, f in got if f - f0 <= last - f0]
    left = [(k, n, f - f0) for k, n, f in got]
    worst = 0
    for k, n, f in want:
        best = None
        for i, (gk, gn, gf) in enumerate(left):
            if gn == n and abs(gf - f) <= 1 and (best is None or abs(gf - f) < abs(left[best][2] - f)):
                best = i
        if best is None:
            fail('DESERT.MID: note %d at frame %.1f not played (the saver from %d to %d)' % (n, f, on, off))
        worst = max(worst, abs(left[best][2] - f))
        del left[best]
    if left:
        fail('DESERT.MID: more notes than the file has: %s' % left[:6])
    under = len([1 for k, n, f in want if on <= f <= off])
    if under < 10:
        fail('only %d notes while the saver showed' % under)
    gap = num('MP GAP MAX ')
    if gap > GAP_MAX * FRAME_CYC:
        fail('a tick came %d cycles (%.3f frames) after the one before' % (gap, gap / FRAME_CYC))
    runs, steps = cycles(ls)
    ok('MIDI Player playing More/DESERT.MID, the %s saver started by itself over it at the song\'s frame %d, a Space '
       'woke it at %d (off at %d; the song not paused: the program never got it): all %d notes to frame %d each at its '
       'frame (the worst %.1f frames off), %d of them while the saver showed; the tick\'s longest gap %d cycles '
       '(%.3f frames: none late, none missed); %s'
       % (KINDS[kind], on, key, off, len(want), last, worst, under, gap, gap / FRAME_CYC, say_cycles(runs, steps)))


def shots(gif, prefix):
    from PIL import Image
    im = Image.open(gif)
    n = im.n_frames
    first = n
    for i, f in ((1, first // 3), (2, 2 * first // 3)):
        im.seek(f)
        im.convert('RGB').save('%s-%d.png' % (prefix, i))
    frames = []
    for f in range(0, first, 3):
        im.seek(f)
        frames.append(im.convert('RGB').resize((320, 240)).convert('P', palette=Image.ADAPTIVE, colors=64))
    frames[0].save('%s.gif' % prefix, save_all=True, append_images=frames[1:], duration=50, loop=0, optimize=True)
    ok('%s: %d frames recorded; %s-1.png, %s-2.png, %s.gif (%d frames)' % (gif, n, prefix, prefix, prefix, len(frames)))


def main():
    a = sys.argv[1:]
    if a[:1] == ['prg'] and len(a) == 3:
        prg(a[1], int(a[2]))
    elif a[:1] == ['midi'] and len(a) == 4:
        midi(a[1], a[2], int(a[3]))
    elif a[:1] == ['shots'] and len(a) == 3:
        shots(a[1], a[2])
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
