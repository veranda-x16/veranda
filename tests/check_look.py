#!/usr/bin/env python3
"""Gate web (DECISIONS V365): Veranda Web's screens checked pixel for pixel
against tests/web_look.py (veranda-dist/web-design/mock.py's renderer made
exact), and its scrolling's times.

  check_look.py <run folder> <out folder> [<mock-up folder> [<samples>]]

Each NAME.RAW the test build snapped (tests/web_play.c) with its NAME.ST
(the state: the address, the texts, the card row shown, the focused and
visited links, dark mode, the page's dump Mnn.RAW) is drawn by the model
and compared: the ink of card rows 2-59 (the menu bar, rows 0-1, is the
kernel's), every card's paper, the palette; (V395) a picture's cards pixel for pixel (tests/web_picmodel.py
decodes the picture's file: the stand-in's, tests/web_pages.py's picture(),
from the saved samples or the gate's own). A screen that differs is
written beside the model's as <out>/diff-name.png. Each screen is written
as <out>/name.png; with the mock-ups' folder, <out>/side-*.png put the
approved mock-up and the screen side by side. The log's "WT TIME SCROLL"
and "WT TIME FULL" lines (cycles at 8 MHz) are summed up.

MIT licence (see LICENSE)."""
import importlib.util
import os
import re
import sys

_here = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location('web_look', os.path.join(_here, 'web_look.py'))
L = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(L)

_spec = importlib.util.spec_from_file_location('web_pages', os.path.join(_here, 'web_pages.py'))
WP = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(WP)
sys.path.insert(0, _here)

# the screens beside the approved mock-ups
SIDES = {'HOME': 'web-home', 'NEWS': 'web-news', 'ARTICLE': 'web-article', 'PICART': 'web-picture'}


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    run, out = sys.argv[1], sys.argv[2]
    mock = sys.argv[3] if len(sys.argv) > 3 and sys.argv[3] else None
    samples = sys.argv[4] if len(sys.argv) > 4 else (os.path.join(os.path.dirname(os.path.dirname(mock)), 'web-samples')
                                                     if mock else '')
    L.PICSRC = lambda path: WP.picture(path, samples)
    names = sorted(f[:-3] for f in os.listdir(run) if f.endswith('.ST'))
    bad = 0
    done = []
    for n in names:
        st = L.read_state(os.path.join(run, n + '.ST'))
        dump = os.path.join(run, 'M%02d.RAW' % int(st['dump']))
        raw = os.path.join(run, n + '.RAW')
        L.shot(raw).save(os.path.join(out, n.lower() + '.png'))
        if not os.path.exists(dump):
            print('FAIL  %s: no page dump %s' % (n, os.path.basename(dump)))
            bad += 1
            continue
        try:
            diffs, total = L.check(raw, dump, os.path.join(run, n + '.ST'), os.path.join(out, 'diff-' + n.lower() + '.png'))
        except Exception as e:      # (the model failed: reported as a difference)
            import traceback
            traceback.print_exc()
            diffs, total = [('model', repr(e))], 0
        if diffs:
            print('FAIL  %s: %d differences from the model (first: %s); %s' % (
                n, len(diffs), diffs[0], os.path.join(out, 'diff-' + n.lower() + '.png')))
            bad += 1
        else:
            done.append('%s (%d rows%s)' % (n.lower(), total, ', line %d' % (int(st['top']) // 2 + 1) if int(st['top']) else ''))
        base = n[:-1] if n.endswith('D') and n[:-1] in SIDES else n
        if mock and base in SIDES:
            m = os.path.join(mock, '%s-%s.png' % (SIDES[base], 'dark' if n.endswith('D') and base != n else 'light'))
            if os.path.exists(m):
                L.side(m, raw, os.path.join(out, 'side-%s.png' % n.lower()))
    if bad:
        sys.exit('FAIL  %d of %d screens differ from tests/web_look.py\'s' % (bad, len(names)))
    print('ok    %d screens pixel for pixel tests/web_look.py\'s (the ink of card rows 2-59, every card\'s paper, '
          'the palette): %s' % (len(names), ', '.join(done)))
    # the times
    log = open(os.path.join(run, 'log.txt'), encoding='latin-1').read()
    t = {}
    for k, v in re.findall(r'^WT TIME (\w+) (\d+)$', log, re.M):
        t.setdefault(k, []).append(int(v) / 8000)
    if os.environ.get('LOOK_NOSCROLL') and 'SCROLL' not in t:
        return                          # (V414: the pictures' session scrolls nothing it times)
    if 'SCROLL' not in t or 'FULL' not in t:
        sys.exit('FAIL  no scroll times in the log')
    parts = []
    for k, what in (('SCROLL', 'a line or a few'), ('PAGE', 'a page'), ('FULL', 'the whole page drawn')):
        if k in t:
            v = t[k]
            parts.append('%s %.0f ms (%d: %s)' % (what, sum(v) / len(v), len(v), ' '.join('%.0f' % x for x in v)))
    print('ok    scrolling (8 MHz, the emulator\'s cycle counter): ' + '; '.join(parts))


if __name__ == '__main__':
    main()
