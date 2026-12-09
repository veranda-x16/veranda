#!/usr/bin/env python3
"""gate pictures (DECISIONS V310): Veranda Pictures' session against the model.

usage: check_pictures.py <run dir> [<png dir>]

The run dir holds the pictures (tests/pictures_fixture.py), the console
(console.txt) and each step's SHOTnn.RAW (tests/pictures_play.c: the
canvas, the palette as VERA keeps it, the 1 bpp screen). The script's steps
(tests/pictures_script.py) are replayed on tests/pic_model.py: each step's
canvas must be the model's byte for byte, palette entries 16 and 21-255
the model's (17-20 are the pointer's), the 1 bpp screen's bars there or
not; the console's "PICS STEP" lines the sizes and box counts. With a png
dir, each step's screen as VERA shows it, 2x, light (the run's entries
0-15) and dark (the theme's dark entries 0-2, the ones the bars use: dark mode is a palette swap),
named <n>-<picture>-light.png / -dark.png.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_paint  # noqa: E402
import pic_model  # noqa: E402
import pictures_fixture  # noqa: E402
import pictures_script as S  # noqa: E402

CANVAS, PAL, INKB = 76800, 512, 9600
DARK = {0: 0x334, 1: 0xEEF, 2: 0x223}         # (sdk/lib/theme.h: PAPER, INK, CHROME in dark mode)
LIGHT_CHROME = 0xDDE


def fail(m):
    if os.environ.get('PICS_KEEP'):           # (going on: every step's failure)
        print('FAIL  pictures: ' + m)
        return
    sys.exit('FAIL  pictures: ' + m)


def vpal(raw, e):
    return (raw[2 * e + 1] & 15) << 8 | raw[2 * e]


def has(lines, text):
    """a console line holds text (the emulator's echo of a DOS command may come before it)"""
    return any(text in ln for ln in lines)


def what_n(n):
    return S.STEPS[n - 1][1] if n else 'start'


def png(path, cv, pal, ink, dark):
    from PIL import Image
    p = {e: vpal(pal, e) for e in range(256)}
    if dark:
        p.update(DARK)
    rgb = {e: ((v >> 8) * 17, ((v >> 4) & 15) * 17, (v & 15) * 17) for e, v in p.items()}
    im = Image.new('RGB', (320, 240))
    px = im.load()
    for y in range(240):
        for x in range(320):
            if ink[y * 40 + (x >> 3)] & (0x80 >> (x & 7)):
                px[x, y] = rgb[1]
            else:
                px[x, y] = rgb[cv[y * 320 + x]]
    im.resize((640, 480), Image.NEAREST).save(path)


def cpaint(path, cv, pal):
    """(V455, V456) a Colour Paint document (Colour Paint's gate reader,
    tests/check_paint.py's records and PackBits): class PaintColour V1.0,
    record 0 version 1, 320 x 240, its palette's entries 16 and 21-255
    the model's, the 10 bands the canvas without the bars; the records"""
    d = open(path, 'rb').read()
    if b'PaintColour V1.0' not in d[:512]:
        fail('%s: not of class PaintColour V1.0' % path)
    recs = check_paint.records(d)
    r0 = recs[0]
    if len(recs) < 11 or len(r0) != 519 or r0[0] != 1 or r0[1] | r0[2] << 8 != 320 or r0[3] | r0[4] << 8 != 240:
        fail('%s: %d records, record 0 %r' % (path, len(recs), r0[:7]))
    for e in [16] + list(range(21, 256)):
        v = r0[7 + 2 * e] | (r0[8 + 2 * e] & 15) << 8
        if e in pal and v != pal[e]:
            fail('%s: palette entry %d $%03X, the model\'s $%03X' % (path, e, v, pal[e]))
    dec = b''.join(check_paint.unpack(recs[1 + b], 24 * 320) for b in range(10))
    if dec != cv:
        i = next(j for j in range(len(cv)) if dec[j] != cv[j])
        fail('%s: decoded, its byte at (%d, %d) is %d, the model\'s %d' % (path, i % 320, i // 320, dec[i], cv[i]))
    return recs


def main():
    run = sys.argv[1]
    pngs = sys.argv[2] if len(sys.argv) > 2 else None
    shots = sys.argv[3] if len(sys.argv) > 3 else None     # (V458) the stages' screenshots, by what they show
    files = pictures_fixture.FILES
    pics = {}

    def pic(i, view=(0, 0, 0)):
        n = files[i]
        if (n, view) not in pics:
            pics[(n, view)] = pic_model.Picture(n, open(os.path.join(run, n), 'rb').read(), view)
        return pics[(n, view)]

    def zoom_next(p, view):
        """(V451) ui.c's zoom_next: fit, 100 %, 200 % (those not the fit's
        size), keeping the window's middle"""
        zoom, z = view[0], view[0]
        t = p.orient >= 5
        pwt, pht = (p.h, p.w) if t else (p.w, p.h)
        while True:
            z = (z + 1) % 3
            if not (z and p.fw == pwt * z and p.fh == pht * z):
                break
        if not z:
            return (0, 0, 0)
        mx = (p.zx + p.dw // 2) * z // zoom if zoom else pwt * z // 2
        my = (p.zy + p.dh // 2) * z // zoom if zoom else pht * z // 2
        return (z, mx - 160 if mx > 160 else 0, my - 120 if my > 120 else 0)

    def pan(p, view, ax, ay):
        """(V451) ui.c's pan: half a window that way"""
        x, y = p.zx, p.zy
        if ax < 0:
            x = p.zx - p.dw // 2 if p.zx > p.dw // 2 else 0
        elif ax > 0 and p.zx + p.dw < p.vw:
            x = p.zx + p.dw // 2
        if ay < 0:
            y = p.zy - p.dh // 2 if p.zy > p.dh // 2 else 0
        elif ay > 0 and p.zy + p.dh < p.vh:
            y = p.zy + p.dh // 2
        return (view[0], x, y) if (x, y) != (p.zx, p.zy) else view

    con = open(os.path.join(run, 'console.txt'), 'rb').read().decode('latin-1').replace('\r', '')
    con = con.replace('PICS ', '\nPICS ').replace('TIME ', '\nTIME ')   # (a DOS command's echo before a line)
    steps = [ln.split()[2:] for ln in con.split('\n') if ln.startswith('PICS STEP')]
    # (V455) each step's console lines: a quick copy opened, saved, a decode
    lines, cur_l = [], []
    for ln in con.split('\n'):
        if ln.startswith('PICS STEP'):
            lines.append(cur_l)
            cur_l = []
        else:
            cur_l.append(ln)
    lines.append(cur_l)                       # (V697) after the last step (a quick copy is written after its step)
    quick, qsaved = [], {}
    infos, cur_info = [], []                  # (V452) each step's info lines
    for ln in con.split('\n'):
        if ln.startswith('PICS INFO '):
            cur_info.append(ln[10:])
        elif ln.startswith('PICS STEP'):
            infos.append(cur_info)
            cur_info = []
    if len(steps) != len(S.STEPS) + 1:
        fail('%d steps logged, %d in the script' % (len(steps), len(S.STEPS) + 1))
    if 'PICS QUIT' not in con:
        fail('Esc did not quit')
    if con.count('PICS REPLACE?') != 1 or any(os.path.exists(os.path.join(run, f)) for f in ('~PICS.TMP', '~BAK.TMP')):
        fail('(V645) the second save onto Portrait.cvt: asked %d times (PICS REPLACE?, want 1), or a temporary file '
             'left' % con.count('PICS REPLACE?'))
    idx, bars, mode, view = files.index(S.DOC), True, pic_model.DIFFUSE, (0, 0, 0)
    info = False
    frame, anims = -1, {}                     # (V454) the animation's frame shown (-1: the still)
    strip = None                              # (V458) the filmstrip: [first, sel, its canvas]
    vera = {}
    report = []
    for n in range(len(S.STEPS) + 1):
        if n:
            k, what = S.STEPS[n - 1]
            p = pic(idx, view)
            have = p.ok
            if info and what != 'info':
                info = False
            if what != 'frame' and what != 'info':
                frame = -1
            if what == 'stripgo':
                idx, bars, view = strip[1], True, (0, 0, 0)
                strip = None
            elif what == 'strip':
                bars = True
                if strip is None:
                    strip = [max(idx - 3, 0), idx, None, True]
                else:
                    first, sel = strip[0], strip[1]
                    old = sel
                    if k == S.LEFT:               # (V697: round at the ends)
                        sel = sel - 1 if sel else len(files) - 1
                    elif k == S.RIGHT:
                        sel = sel + 1 if sel + 1 < len(files) else 0
                    if sel < first or sel > first + 6:
                        strip[:] = [sel if sel < first else sel - 6, sel, strip[2], True]
                    elif sel != old:
                        pic_model.strip_frame(strip[2], old - first, pic_model.PAPER)
                        pic_model.strip_frame(strip[2], sel - first, pic_model.INK)
                        strip[1] = sel
            if what == 'frame':
                frame, bars = frame + 1, True
            elif what == 'next':
                idx, bars, view = (idx + 1) % len(files), True, (0, 0, 0)
            elif what == 'prev':
                idx, bars, view = (idx - 1) % len(files), True, (0, 0, 0)
            elif what in ('save', 'wall'):
                bars = True
            elif what == 'info':
                info = not info and have
            elif what == 'zoom':
                view, bars = zoom_next(p, view), True
            elif what == 'pan':
                view, bars = pan(p, view, (k == S.RIGHT) - (k == S.LEFT), (k == S.DOWN) - (k == S.UP)), True
            elif what == 'bars':
                bars = not bars
            elif what == 'dither':
                mode, bars = (mode + 1) % 3, True
            elif what == 'idle' and have:
                bars = False
        p = pic(idx, view)
        cv, pal = p.canvas(mode, bars)
        vera.update(pal)
        if strip is not None:                 # (V458) the strip over the picture: its thumbnails
            if strip[3]:
                scv = bytearray(cv)
                pic_model.strip_draw(scv, strip[0], strip[1], len(files))
                made = []
                for kk in range(7):
                    i = strip[0] + kk
                    if i >= len(files):
                        continue
                    if has(lines[n], 'PICS THUMB QUICK %s' % files[i]):
                        q = pic(i)
                        pic_model.thumb_quick(scv, kk, q, q.canvas(pic_model.DIFFUSE, False)[0], p)
                        made.append(files[i] + ' (quick copy)')
                    elif has(lines[n], 'PICS THUMB %s' % files[i]):
                        t = pic_model.Picture(files[i], open(os.path.join(run, files[i]), 'rb').read(), thumb=True)
                        pic_model.thumb_decoded(scv, kk, t, p)
                        made.append(files[i])
                strip[2], strip[3] = scv, False
                report.append('%d strip %d-%d: %s' % (n, strip[0], strip[0] + 6, ', '.join(made)))
            cv = bytes(strip[2])
            if bars:
                cv = bytearray(cv)
                pic_model.bars(cv)
                cv = bytes(cv)
        if frame >= 0:
            if files[idx] not in anims:
                anims[files[idx]] = p.anim(open(os.path.join(run, files[idx]), 'rb').read())
            fr = anims[files[idx]]
            cv = p.frame_canvas(fr[frame % len(fr)], bars)
            if not has(lines[n], 'PICS FRAME'):
                fail('step %d: no PICS FRAME' % n)
            report.append('%d %s frame %d of %d' % (n, files[idx], frame % len(fr) + 1, len(fr)))
        if info:
            cv = p.info_box(cv)
            want = p.info_lines(os.path.getsize(os.path.join(run, files[idx])))
            got_i = infos[n]
            if len(got_i) != len(want) or any(g != w and not (w.endswith('*') and g.startswith(w[:-1]))
                                              for g, w in zip(got_i, want)):
                fail('step %d (%s): the info %r, the model %r' % (n, files[idx], got_i, want))
            report.append('%d info: %s' % (n, ' / '.join(got_i)))
        vera.update(pal)
        raw = open(os.path.join(run, 'SHOT%02d.RAW' % n), 'rb').read()
        if len(raw) != CANVAS + PAL + INKB:
            fail('SHOT%02d.RAW: %d bytes' % (n, len(raw)))
        got, gpal, ink = raw[:CANVAS], raw[CANVAS:CANVAS + PAL], raw[CANVAS + PAL:]
        if got != cv:
            i = next(j for j in range(CANVAS) if got[j] != cv[j])
            fail('step %d (%s): canvas byte at (%d, %d) is %d, the model\'s %d' % (n, files[idx], i % 320, i // 320,
                                                                                  got[i], cv[i]))
        for e in [16] + list(range(21, 256)):
            if e in vera and vpal(gpal, e) != vera[e]:
                fail('step %d (%s): palette entry %d is $%03X, the model\'s $%03X' % (n, files[idx], e, vpal(gpal, e),
                                                                                    vera[e]))
        top, bot = any(ink[:16 * 40]), any(ink[216 * 40:])
        if bars and not (top and bot) or not bars and (top or bot):
            fail('step %d (%s): the 1 bpp bars %s' % (n, files[idx], 'missing' if bars else 'still there'))
        if vpal(gpal, 2) != LIGHT_CHROME:
            fail('step %d: palette entry 2 (the bars\' CHROME) is $%03X, not Look 2\'s $%03X' % (n, vpal(gpal, 2),
                                                                                         LIGHT_CHROME))
        if what_n(n) == 'save':           # (V456) Portrait.cvt: Colour Paint's document
            nb, _ = p.canvas(mode, False)
            nm = files[idx].rsplit('.', 1)[0] + '.cvt'
            if not has(lines[n], 'PICS SAVED %s' % nm):
                fail('step %d: no PICS SAVED %s' % (n, nm))
            recs = cpaint(os.path.join(run, nm), nb, vera)
            report.append('%d saved as %s (%d records, its bands %s bytes)' % (
                n, nm, len(recs), '/'.join(str(len(r)) for r in recs[1:11])))
        if what_n(n) == 'wall':           # (V457) the wallpaper file, the model's
            data, nm = p.wall()
            if not has(lines[n], 'PICS WALLPAPER %s' % nm):
                fail('step %d: no PICS WALLPAPER %s' % (n, nm))
            got_w = open(os.path.join(run, 'VERANDA', 'WALLPAPERS', nm + '.cvt'), 'rb').read()
            if got_w[508:] != data:
                i = next((j for j in range(min(len(data), len(got_w) - 508)) if got_w[508 + j] != data[j]), None)
                fail('step %d: %s.cvt is not the model\'s (%d bytes, the model %d; first difference at %s)' % (
                    n, nm, len(got_w) - 508, len(data), i))
            report.append('%d wallpaper %s.cvt (%d bytes of data, the model\'s)' % (n, nm, len(data)))
        # (V455) a quick copy opened: no decode; one saved: it is the canvas
        if has(lines[n], 'PICS QUICK OPENED %s' % files[idx]):
            if has(lines[n], 'TIME decode'):
                fail('step %d (%s): a quick copy opened, and a decode' % (n, files[idx]))
            quick.append('%d %s' % (n, files[idx]))
        if has(lines[n + 1], 'PICS QUICK SAVED %s' % files[idx]):     # (V697: after the step, when it is shown)
            qsaved[files[idx]] = p.canvas(mode, False)[0]
        if p.ok and not info and any(ink[16 * 40:216 * 40]):
            fail('step %d (%s): ink over the picture (rows 16-215 of the 1 bpp screen)' % (n, files[idx]))
        if p.ok:
            want = [p.w, p.h, p.ow, p.oh, p.boxes, int(p.collide)]
            if [int(v) for v in steps[n][1:]] != want:
                fail('step %d (%s): logged %s, the model %s' % (n, files[idx], steps[n][1:], want))
            m = mode if p.collide else pic_model.NONE
            report.append('%d %s %dx%d->%dx%d%s%s %d colours %s%s' % (n, files[idx], p.w, p.h, p.dw, p.dh,
                                                                    ' (turned: %d)' % p.orient if p.orient > 1 else '',
                                                                    ' at %d%% from (%d, %d)' % (100 * view[0], p.zx, p.zy)
                                                                    if view[0] else ' (progressive)' if getattr(p, 'prog', 0) else '',
                                                                    p.boxes,
                                                                  ('diffusion', 'ordered', 'none')[m],
                                                                  '' if bars else ' (bars hidden)'))
        else:
            report.append('%d %s (panel)' % (n, files[idx]))
        if pngs:
            base = os.path.join(pngs, '%02d-%s' % (n, files[idx].rsplit('.', 1)[0].replace(' ', '_')))
            png(base + '-light.png', got, gpal, ink, False)
            png(base + '-dark.png', got, gpal, ink, True)
        if shots:
            w, stem = what_n(n), files[idx].rsplit('.', 1)[0].replace(' ', '_')
            label = None
            if w in ('zoom', 'pan') and view[0]:
                label = '%s-%d-%s' % (w, 100 * view[0], stem)
            elif w == 'info' and info:
                label = 'info-' + stem
            elif w == 'frame' and frame >= 0:
                label = 'gif-frame-%d' % (frame % len(anims[files[idx]]) + 1)
            elif w == 'strip':
                label = 'filmstrip'
            elif getattr(p, 'prog', False) and not view[0] and w in ('next', 'prev'):
                label = 'progressive-' + stem
            elif w == 'save':
                label = 'saved-' + stem
            if label:
                png(os.path.join(shots, label + '.png'), got, gpal, ink, False)
    for nm, cv in qsaved.items():                 # (V455) the quick copies in .PICS
        cpaint(os.path.join(run, '.PICS', nm + '.cvt'), cv, {})
    if not quick:
        fail('no quick copy was opened')
    print('ok    pictures: %d steps, each canvas and palette the model\'s byte for byte: %s' % (len(report),
                                                                                             '; '.join(report)))
    print('ok    quick copies (.PICS, Colour Paint documents the canvas without its bars): %d saved (%s), '
          'opened with no decode at steps %s' % (len(qsaved), ', '.join(sorted(qsaved)), ', '.join(quick)))


if __name__ == '__main__':
    main()
