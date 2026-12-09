#!/usr/bin/env python3
"""gate radio (DECISIONS V430-V439): Veranda Radio's sessions read back.

  check_radio.py sizes <rel> <test>               the builds' room
  check_radio.py main|nofw|nocard <dir> <vchip> <server.log>

<dir>/log.txt the console ("RD ..." lines), <dir>/chip.log the emulator's
-chiplog (every YM2151 and PSG write: "<frame> Y|P <reg> <value>"),
<vchip>/<song>.ref the reference replies (veranda-zimodem's host/vchip
convert, 5952,1,0), its vchipmodel.py to read them (VCHIP_SRC).
A mark: PSG register $34 written with the session's step (tests/radio_play.c).
MIT licence (see LICENSE)."""
import os, re, sys

FRAME = 134409          # cycles in a frame at 8 MHz (59.52 Hz)
fails = []


def bad(m):
    fails.append(m)
    print('FAIL  ' + m)


def good(m):
    print('ok    ' + m)


def sizes(rel, test):
    def seg(d):
        m = open(os.path.join(d, 'radio.map')).read()
        return {g[0]: (int(g[1], 16), int(g[2], 16)) for g in
                re.findall(r'^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+[0-9A-F]{6}', m, re.M)}
    out = []
    for name, d, stack in (('release', rel, 0x600), ('test', test, 0x600)):
        s = seg(d)
        end = max(s[k][1] for k in ('CODE', 'RODATA', 'DATA', 'BSS') if k in s)
        free = 0x8800 - stack - end - 1
        ov = {}
        for n in (1, 2, 3, 4):
            e = [s[k][1] for k in s if k in ('OVERLAY%d' % n, 'OVL%dBSS' % n, 'OVL%dDATA' % n)]
            if e:
                ov[n] = max(e) - 0x9FFF
        out.append('%s: main RAM $0801-$%04X (%d free below the C stack of %d), overlays %s'
                   % (name, end, free, stack, ', '.join('%d: %d' % kv for kv in sorted(ov.items()))))
        if free < 0 or any(v > 8192 for v in ov.values()):
            bad(name + ': out of room')
    cvt = os.path.getsize(os.path.join(rel, 'Radio.cvt'))
    good('the sizes: Radio.cvt %d bytes; %s' % (cvt, '; '.join(out)))


def u8(v):
    """a console line's bytes above $7F: the emulator writes each as its
    Latin-1 character in UTF-8 (\\XNN in some builds)"""
    try:
        return v.encode('latin-1').decode('utf-8')
    except UnicodeError:
        return v


def console(d):
    return [l.strip() for l in open(os.path.join(d, 'log.txt'), encoding='latin-1') if l.startswith('RD')]


def chiplog(d):
    ev = []
    for l in open(os.path.join(d, 'chip.log')):
        p = l.split()
        if len(p) == 4:
            ev.append((int(p[0]), p[1], int(p[2], 16), int(p[3], 16)))
    return ev


def marks(ev):
    m = {}
    for i, e in enumerate(ev):
        if e[1] == 'P' and e[2] == 0x34 and e[3] not in m:
            m[e[3]] = i
    return m


def model():
    sys.path.insert(0, os.path.join(os.environ.get('VCHIP_SRC', os.path.expanduser('~/Projects/veranda-zimodem-vchip')), 'host'))
    import vchipmodel
    return vchipmodel


def window(ev, mk, a, b):
    return ev[mk[a] + 1:mk[b]] if a in mk and b in mk else []


def player(w):
    """the writes the stream made: after eng_reset's (its last: P 00 00),
    without the marks and the system sounds' voices 14 and 15"""
    last = None
    for i, e in enumerate(w):
        if e[1:] == ('P', 0, 0):
            last = i
    if last is not None:
        w = w[last + 1:]
    return [e for e in w if not (e[1] == 'P' and e[2] >= 0x34)]


def compare(name, w, ref, minev):
    """the X16's writes against the reference's, each at its tick (frames
    from the first write)"""
    mine = player(w)
    if not mine:
        bad('%s: no writes' % name)
        return
    f0, t0 = mine[0][0], ref[0][0]
    span = mine[-1][0] - f0
    want = [e for e in ref if e[0] - t0 <= span - 1]
    n = 0
    late = 0
    ds = [(x[0] - f0) - (r[0] - t0) for x, r in zip(mine, want)]
    base = max(set(ds), key=ds.count) if ds else 0       # (the first write may be logged a frame off)
    for x, r in zip(mine, want):
        d = (x[0] - f0) - (r[0] - t0) - base
        late += d != 0
        if (x[1], x[2], x[3]) != (r[1], r[2], r[3]) or d not in (-1, 0, 1):
            bad('%s: write %d: %s %02X %02X at frame +%d, the reference %s %02X %02X at tick +%d'
                % (name, n, x[1], x[2], x[3], x[0] - f0, r[1], r[2], r[3], r[0] - t0))
            return
        n += 1
    if n < len(want) or n < minev:
        bad('%s: %d writes matched of %d' % (name, n, len(want)))
        return
    good('%s: %d writes (%d YM2151, %d PSG) over %d frames, in the reference\'s order, each at its tick '
         'within a frame (%d logged in the next or previous frame: a tick across the log\'s frame boundary)'
         % (name, n, sum(1 for e in want if e[1] == 'Y'), sum(1 for e in want if e[1] == 'P'), span, late))


def keyons(w):
    return [e for e in w if e[1] == 'Y' and e[2] == 8 and e[3] & 0x78]


def val(log, key):
    v = [l[len(key):].strip() for l in log if l.startswith(key)]
    return v


def session(kind, d, vdir, slog):
    log = console(d)
    ev = chiplog(d)
    mk = marks(ev)
    srv = open(slog).read().splitlines() if slog and os.path.exists(slog) else []
    if kind == 'main':
        vm = model()
        fwv = val(log, 'RD T FW ')
        if not fwv or not fwv[0].startswith('VCHIP 1.0'):
            bad('the firmware not found: %s' % fwv)
        else:
            good('the firmware found: "%s"' % fwv[0])
        und = val(log, 'RD T UNDER ')
        gap = val(log, 'RD T GAP ')
        if not und or und[0] != '0':
            bad('underruns in the first song: %s' % und[:1])
        g = int(gap[0]) if gap else 0
        if g > 1.03 * FRAME:
            bad('a tick %.3f frames after the one before' % (g / FRAME))
        good('ym4m.vgz 65 s with the window drawn again every 40 frames: underruns %s, the longest gap '
             'between ticks %.3f frames' % (und[:1], g / FRAME))
        for song, a, b in (('ym4m.vgz', 1, 2), ('sn.vgm', 2, 3)):
            ref = vm.parse(open(os.path.join(vdir, song + '.ref'), 'rb').read())
            compare(song, window(ev, mk, a, b), ref['events'], 50)
        tr = val(log, 'RD T TRACK ')
        trs = val(log, 'RD T TRACKS ')
        if tr[2:5] != ['1', '2', '3'] or trs[2:5] != ['3', '3', '3']:
            bad('the pack\'s tracks: %s of %s' % (tr, trs))
        else:
            good('the pack: tracks 1, 2, 3 of 3 by Next')
        zr = [l for l in srv if 'pack.zip' in l]
        if not zr or len(zr) > 9 or any('range=-' in l for l in zr):
            bad('the pack\'s requests: %s' % zr)
        else:
            good('the pack fetched by parts, %d requests for 3 tracks, each with a Range' % len(zr))
        ua = set(re.findall(r'ua=(.*?) ->', '\n'.join(srv)))
        if not any('chip music by the modem' in u for u in ua) or not any(u.startswith('VerandaRadio/1.0 (Commander X16)') for u in ua):
            bad('the User-Agents: %s' % ua)
        mid = [l for l in srv if 'tune.mid' in l]
        if len(mid) != 1:
            bad('tune.mid fetched %d times' % len(mid))
        p = window(ev, mk, 7, 8)
        loud = keyons(p) + [e for e in p if e[1] == 'P' and e[2] < 0x34 and e[2] % 4 == 2 and e[3] & 0x3F]
        if loud:
            bad('sound while paused: %s' % loud[:6])
        r = window(ev, mk, 8, 9)
        if not any(e[1] == 'P' and e[2] % 4 == 2 and e[3] & 0x3F for e in r) and not keyons(r):
            bad('nothing after resuming')
        s = window(ev, mk, 9, 10)
        if keyons(s) or any(e[1] == 'P' and e[2] < 0x34 and e[2] % 4 == 2 and e[3] & 0x3F for e in s):
            bad('sound after Stop')
        good('pause (no key-on, the PSG silent), resume, stop (silent)')
        for nm, a, b in (('MIDI from the web', 10, 11), ('the card\'s ZSM', 11, 12), ('the card\'s MIDI', 12, 13)):
            w = window(ev, mk, a, b)
            if not (keyons(w) or any(e[1] == 'P' and e[2] % 4 == 2 and e[3] & 0x3F for e in w)):
                bad(nm + ': silent')
            else:
                good('%s: %d key-ons' % (nm, len(keyons(w))))
        t = val(log, 'RD T TITLE ')
        good('tags: %s; composers %s' % (t[:2], val(log, 'RD T COMPOSER ')[:1]))
        # (V503) Gate Sans from /VERANDA/FONTS, and the tune's composer
        # ("\u0141ucja Pi\u00f3ro" in its GD3 tags) as Veranda's set's bytes
        want = '\u0141ucja Pi\u00f3ro'.encode('iso8859_16').decode('latin-1')
        if 'RD FONT GATE SANS' not in open(os.path.join(d, 'log.txt'), encoding='latin-1').read():   # (the ROM's bytes before it)
            bad('Gate Sans not loaded (RD FONT GATE SANS)')
        elif not any(want in u8(re.sub(r'\\X([0-9A-F]{2})', lambda m: chr(int(m.group(1), 16)), v))
                     for v in val(log, 'RD T COMPOSER ')):
            bad('the composer tag with Polish letters: %s' % [ascii(v) for v in val(log, 'RD T COMPOSER ')[:2]])
        else:
            good('(V503) the tags in Gate Sans 12; the composer %s as the set\'s bytes' % ascii(want))
    elif kind == 'nofw':
        if not any(l.startswith('RD BOX FIRMWARE') for l in log):
            bad('no box without the firmware')
        elif not os.path.exists(os.path.join(d, 'box.gif')) or not any(l.startswith('RD BOX CLOSED') for l in log):
            bad('the box: no picture, or not closed by Return')
        else:
            good('stock Zimodem: the box "Veranda Radio needs the optional Veranda Zimodem firmware"; %s'
                 % val(log, 'RD T MSG ')[:1])
        for nm, a, b in (('MIDI with stock Zimodem', 2, 3), ('a ZSM fetched by the X16', 3, 4)):
            w = window(ev, mk, a, b)
            if not (keyons(w) or any(e[1] == 'P' and e[2] % 4 == 2 and e[3] & 0x3F for e in w)):
                bad(nm + ': silent')
            else:
                good('%s: %d key-ons' % (nm, len(keyons(w))))
        if any('VCHIP' in l and 'CONNECT' in l for l in open(os.path.join(d, 'modem.log'), errors='replace')):
            bad('stock Zimodem connected an AT+VCHIP')
    else:
        w = window(ev, mk, 1, 2)
        if not keyons(w):
            bad('the card\'s songs: silent')
        m = val(log, 'RD T MSG ')
        if not m or 'No Wi-Fi card' not in m[0]:
            bad('the web without a card: %s' % m)
        else:
            good('no card: the card\'s ZSM plays (%d key-ons); the web: "%s"' % (len(keyons(w)), m[0]))
    return not fails


if __name__ == '__main__':
    if sys.argv[1] == 'sizes':
        sizes(sys.argv[2], sys.argv[3])
    else:
        session(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4] if len(sys.argv) > 4 else '')
    sys.exit(1 if fails else 0)
