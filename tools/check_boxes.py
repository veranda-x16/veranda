#!/usr/bin/env python3
"""The texts the programs give their boxes, measured (DECISIONS V240).

usage: check_boxes.py [--all] [--siblings DIR ...]

Finds the literal texts passed to the boxes of every program here: sysui's
ui_message, ui_confirm, ui_ask (and Veranda Update's up_confirm,
up_message), vr_alert and the programs' wrappers of it, the programs' own
DoDlgBox wrappers (message, yesno, yesnocancel, ask, box3 ...), the
shell's say, warn, shell_say, shell_warn, shell_yes, warnT, the DBTXTSTR
items of the tables, and the kernel's own boxes (the switcher's question,
the alarm's); plus a worst case of the texts made at run time (a file
name of LONG_MAX characters). Each is measured with the kernel's UI font
(build/kgen/uifont.bin; tests/boxes.py's model of the kernel's layout,
kernel/c/dlgfit.s, and of vr_alert's, sdk/lib/vralert.c), as the box
had it before V240 (GEOS's 192 x 96 box: the text from x 16 to the
frame at 191; sysui's copy cut at 55 characters; vr_alert's 38 cards
with two lines of headline and two of explanation) and as it has it now
(the box fits its texts: wider, wrapped, taller; a program's own copy
of the text, msga and the like, cut where it is cut).

Prints a line for each text that the old box cut ("CUT"), the summary of
the worst ten, and FAIL for each text the new box still cuts (a program's
copy, or "..." for want of room); exit status 1 then. --all: every text.

--siblings DIR ...: a report only (no status) of the sibling programs'
sources (their own boxes: DoDlgBox tables at the default position fit
with this kernel; vr_alert's with the SDK when rebuilt; tables at their
own position are listed with the texts they cut).
"""
import os
import re
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
sys.path.insert(0, os.path.join(ROOT, 'tests'))
import boxes  # noqa: E402

F = None
LONG_MAX = 63


def W(s, bold=False):
    m = boxes.SET_BOLD if bold else 0
    return sum(boxes.width(F, c, m) for c in s)


def b(s):
    return s.encode(boxes.L10, 'replace')


# ---------------------------------------------------------------- the models
def old_geos(texts):
    """GEOS's box: each text at its x, one line, cut at the frame (x 191)"""
    over = 0
    for x, y, s in texts:
        over = max(over, x + W(s) - 191)
    return over


def new_kernel(texts, icons=((1, 72), (17, 72))):
    B = boxes.layout(F, texts, icons, 0)
    return B, B.cut or (not B.on and old_geos(texts) > 0)


def alert_lines(s, room, bold, n):
    """vralert.c's lines(): (lines, cut)"""
    k, i = 0, 0
    bb = 1 if bold else 0
    while i < len(s) and k < n:
        k += 1
        e = k == n
        w, j, sp = 0, i, None
        while j < len(s) and j - i < 96:
            w += F.gcw(s[j]) + bb
            if w > room:
                break
            if s[j] == 32:
                sp = j
            j += 1
        if j >= len(s):
            return k, False
        if e:
            return k, True
        i = sp if sp else (j if j > i else i + 1)
        while i < len(s) and s[i] == 32:
            i += 1
    return k, i < len(s)


def old_alert(h, t):
    room = 38 * 8 - 16 - 64
    nh, ch = alert_lines(h, room, True, 2)
    nt, ct = alert_lines(t, room, False, 2)
    return ch or ct


def new_alert(h, t, icon=True):
    bw = 38
    x = 64 if icon else 16
    while True:
        room = bw * 8 - 16 - x
        nh, ch = alert_lines(h, room, True, 3)
        nt, ct = alert_lines(t, room, False, 14)
        if (nh <= 2 and nt <= 3) or bw >= 70:
            break
        bw += 4
    return bw, nh, nt, ch or ct


# ---------------------------------------------------------------- finding the texts
def strip_comments(src):
    return re.sub(r'/\*.*?\*/', lambda m: ' ' * len(m.group(0)) if '\n' not in m.group(0)
                  else '\n' * m.group(0).count('\n'), src, flags=re.S)


LIT = r'"(?:[^"\\]|\\.)*"'


def cstr(tok):
    """a C literal (adjacent ones joined) -> str, or None"""
    parts = re.findall(LIT, tok)
    if not parts or re.sub(LIT, '', tok).strip():
        return None
    out = ''
    for p in parts:
        out += bytes(p[1:-1], 'latin-1').decode('unicode_escape')
    return out


def args(src, i):
    """the arguments of the call whose '(' is at i"""
    depth, cur, out, j, q = 0, '', [], i, False
    while j < len(src):
        c = src[j]
        if q:
            cur += c
            if c == '\\':
                cur += src[j + 1]
                j += 1
            elif c == '"':
                q = False
        elif c == '"':
            q = True
            cur += c
        elif c == '(':
            depth += 1
            if depth > 1:
                cur += c
        elif c == ')':
            depth -= 1
            if depth == 0:
                out.append(cur.strip())
                return out
            cur += c
        elif c == ',' and depth == 1:
            out.append(cur.strip())
            cur = ''
        else:
            cur += c
        j += 1
    return out


# per program: wrapper -> (model, the indices of a and b, a's cut, b's cut)
#   models: k2 (two lines at 32, 48), ask (a prompt at 32), shell (the
#   band's title, the text at 48), yes (16, 32), alert (vr_alert)
SYSUI = {'ui_message': ('k2', 0, 1, 96, 96), 'ui_confirm': ('k2', 0, 1, 96, 96), 'ui_ask': ('ask', 0, None, 96, 0),
         'up_confirm': ('k2', 0, 1, 96, 96), 'up_message': ('k2', 0, 1, 96, 96)}
OWN51 = {'message': ('k2', 0, 1, 51, 51), 'yesno': ('k2', 0, 1, 51, 51), 'ask': ('ask', 0, None, 51, 0)}
PROGRAMS = {
    'apps/about': SYSUI, 'apps/disktools': SYSUI, 'apps/midiplay': SYSUI, 'apps/update': SYSUI,
    'apps/claude': OWN51, 'apps/gemini': dict(OWN51, box3=('k2', 0, None, 999, 0)), 'apps/gopher': OWN51,
    'apps/irc': OWN51, 'apps/ftp': OWN51,
    'apps/term': {'message': ('k2', 0, 1, 47, 47), 'yesno': ('k2', 0, 1, 47, 47), 'ask': ('ask', 0, None, 47, 0)},
    'apps/vbasic/ide': {'message': ('k2', 0, 1, 47, 63), 'yesno': ('k2', 0, 1, 47, 63),
                        'yesnocancel': ('k2', 0, 1, 47, 63), 'ask': ('ask', 0, None, 47, 0)},
    'apps/vbasic/main.c': {'message': ('k2', 0, 1, 999, 999)},
    'apps/cpaint': {'message': ('k2', 0, 1, 999, 999)},
    'apps/paint': {'message': ('k2', 0, 1, 999, 999), 'ask': ('ask', 0, None, 999, 0)},
    'apps/edit': {'alert': ('alert', 1, 2, 999, 999), 'ask': ('ask', 0, None, 999, 0)},
    'apps/daui': {'ui_msg': ('alert', 0, 1, 999, 999), 'ui_ask': ('alert', 0, 1, 999, 999)},
    'apps/fonted': {'message': ('alert', 0, 1, 999, 999)},
    'apps/calendar': {}, 'apps/dex': {},
    'shell': {'say': ('shell', 0, None, 999, 0), 'warn': ('shell', 0, None, 999, 0),
              'shell_say': ('shell', 0, None, 999, 0), 'shell_warn': ('shell', 0, None, 999, 0),
              'warnT': ('shell', 0, None, 999, 0), 'shell_yes': ('yes', 0, 1, 999, 999)},
}
ALERT = {'vr_alert': ('alert', 1, 2, 999, 999)}


def sources(path):
    p = os.path.join(ROOT, path)
    if os.path.isfile(p):
        return [p]
    out = []
    for d, _, fs in os.walk(p):
        if '/vbasic/ide' in d and path == 'apps/vbasic':
            continue
        out += [os.path.join(d, f) for f in sorted(fs) if f.endswith('.c')]
    return out


def calls(files, wrappers):
    """(file, line, wrapper, model, a, b, cuta, cutb) for each call with a literal"""
    for f in files:
        src = strip_comments(open(f, encoding='latin-1').read())
        defs = {}
        for m in re.finditer(r'static const char (\w+)\[\]\s*=\s*(' + LIT + r'(?:\s*' + LIT + r')*)\s*;', src):
            defs[m.group(1)] = cstr(m.group(2))
        for name, (model, ia, ib, ca, cb) in wrappers.items():
            for m in re.finditer(r'(?<![\w.>])' + name + r'\s*\(', src):
                pre = src[max(0, m.start() - 40):m.start()]
                if re.search(r'(void|char|int)\s*(__fastcall__\s*)?\**\s*$', pre):
                    continue                        # (its definition)
                a = args(src, m.end() - 1)
                if len(a) <= ia:
                    continue

                def val(k):
                    if k is None or k >= len(a):
                        return ''
                    t = a[k]
                    s = cstr(t)
                    if s is None and t in defs:
                        s = defs[t]
                    return s
                sa, sb = val(ia), val(ib)
                if sa is None and sb is None:
                    continue
                line = src[:m.start()].count('\n') + 1
                yield (os.path.relpath(f, ROOT), line, name, model, sa, sb, ca, cb)


def tables(files):
    """DBTXTSTR items with a literal: (file, line, x, y, text)"""
    for f in files:
        src = strip_comments(open(f, encoding='latin-1').read())
        for m in re.finditer(r'DBTXTSTR\s*,\s*([\w ]+?(?:\s*\+\s*\d+)?)\s*,\s*([\w ]+?(?:\s*[+-]\s*\d+)?)\s*,\s*(' + LIT + ')', src):
            yield (os.path.relpath(f, ROOT), src[:m.start()].count('\n') + 1, m.group(1), m.group(2), cstr(m.group(3)))


CONST = {'TXT_LN_X': 16, 'TXT_LN_1_Y': 16, 'TXT_LN_2_Y': 32, 'TXT_LN_3_Y': 48, 'TXT_LN_4_Y': 64, 'TXT_LN_5_Y': 80}


def ev(e):
    try:
        return eval(e, {}, CONST)
    except Exception:
        return 16


def judge(model, sa, sb, ca, cb):
    """-> (old over: text, new: text, new cut?)"""
    sa = sa or ''
    sb = sb or ''
    if model == 'alert':
        oc = old_alert(b(sa), b(sb))
        bw, nh, nt, nc = new_alert(b(sa), b(sb))
        return ('vr_alert 38 cards: cut' if oc else ''), '%d cards, %d+%d lines' % (bw, nh, nt), nc
    old_a, old_b = sa[:55] if model != 'shell' else sa, sb[:55]
    cut_new = len(sa) > ca or len(sb) > cb
    na, nb = sa[:ca], sb[:cb]
    if model == 'k2':
        texts_o = [(16, 32, b(old_a)), (16, 48, b(old_b))]
        texts_n = [(16, 32, b(na)), (16, 48, b(nb))]
    elif model == 'ask':
        texts_o, texts_n = [(16, 32, b(old_a))], [(16, 32, b(na))]
    elif model == 'shell':
        texts_o = [(16, 16, b'Veranda shell'), (16, 48, b(sa))]
        texts_n = texts_o
    else:   # yes
        texts_o = [(16, 16, b(sa)), (16, 32, b(sb))]
        texts_n = texts_o
    over = old_geos(texts_o)
    if len(sa) > 55 and model in ('k2', 'ask') or len(sb) > 55 and model == 'k2':
        over = max(over, 1)
    B, nc = new_kernel(texts_n)
    return ('%d px past the frame' % over if over > 0 else ''), '%d x %d cards' % (B.w // 8, (B.bot - B.top + 1) // 8), nc or cut_new


def main():
    global F
    a = sys.argv[1:]
    F = boxes.Font()
    if '--siblings' in a:
        return siblings(a[a.index('--siblings') + 1:])
    every = '--all' in a
    rows, fails = [], []
    for path, wr in PROGRAMS.items():
        w = dict(wr)
        w.update(ALERT)
        for f, line, name, model, sa, sb, ca, cb in calls(sources(path), w):
            old, new, nc = judge(model, sa, sb, ca, cb)
            rows.append((f, line, name, sa, sb, old, new, nc))
    for f, line, x, y, s in tables(sources('apps') + sources('shell') + sources('sdk')):
        if 'composer' in f:
            continue
        texts = [(ev(x), ev(y), b(s))]
        over = old_geos(texts)
        B, nc = new_kernel(texts)
        rows.append((f, line, 'DBTXTSTR', s, '', '%d px past the frame' % over if over > 0 else '',
                     '%d x %d cards' % (B.w // 8, (B.bot - B.top + 1) // 8), nc))
    # the kernel's own: the alarm (V240: its table copied below $A000, so it fits: "Alarm hh:mm" in
    # bold, a text of up to 24 characters; kernel/u/alarm.s)
    for txt in ('W' * 24, 'Call the dentist about it'[:24]):
        texts = [(16, 32, b('\x18Alarm  23:59\x1b')), (16, 60, b(txt))]
        over = old_geos(texts)
        B, nc = new_kernel(texts, ((17, 72),))
        rows.append(('kernel/u/alarm.s', 0, 'the alarm', txt, '', '%d px past the frame' % over if over > 0 else '',
                     '%d x %d cards' % (B.w // 8, (B.bot - B.top + 1) // 8), nc))
    # run time: a file name of LONG_MAX characters in the shell's questions and sysui's
    nm = 'Annual report 2026, final version (corrected again) - copy 2.cvt'[:LONG_MAX]
    for model, name, sa, sb in (('yes', 'shell_yes (a long name)', 'Delete "%s"?' % nm, 'It goes to the trash.'),
                                ('shell', 'shell say (a long name)', 'Cannot open "%s".' % nm, ''),
                                ('k2', 'ui_confirm (a long name)', 'Replace "%s"?' % nm, 'A file of that name is there.')):
        old, new, nc = judge(model, sa, sb, 999, 999)
        rows.append(('(run time)', 0, name, sa, sb, old, new, nc))
    n_old = 0
    for f, line, name, sa, sb, old, new, nc in rows:
        if old:
            n_old += 1
        if old or every or nc:
            print('%-5s %s:%d %s %r %r: before: %s; now: %s%s' % ('CUT' if old else 'ok', f, line, name, sa, sb,
                                                                 old or 'fits', new, ' (STILL CUT)' if nc else ''))
        if nc:
            fails.append((f, line, name, sa, sb))
    worst = sorted([r for r in rows if r[5] and 'px' in r[5]], key=lambda r: -int(r[5].split()[0]))[:10]
    print('SUMMARY %d texts measured, %d cut by the box before V240, %d cut now' % (len(rows), n_old, len(fails)))
    for f, line, name, sa, sb, old, new, nc in worst:
        print('WORST %s:%d %s: %s; now %s' % (f, line, name, old, new))
    for f, line, name, sa, sb in fails:
        print('FAIL  %s:%d %s: %r %r still cut' % (f, line, name, sa, sb))
    if not fails:
        print('ok    every box text measured fits its box (none cut, none ending in "...")')
    return 1 if fails else 0


# ---------------------------------------------------------------- the siblings (a report)
def siblings(dirs):
    names = r'(?:vr_alert|ui_message|ui_confirm|ui_msg|message|msg|alert|say|warn|yesno|confirm|show_error|error_box)'
    for d in dirs:
        own, deft, al = 0, 0, 0
        hits = []
        for dd, _, fs in os.walk(d):
            for f in fs:
                if not f.endswith(('.c', '.h', '.s', '.p8', '.inc')):
                    continue
                p = os.path.join(dd, f)
                src = open(p, encoding='latin-1').read()
                own += len(re.findall(r'SET_DB_POS', src))
                deft += len(re.findall(r'DEF_DB_POS', src))
                al += len(re.findall(r'\bvr_alert\s*\(', src))
                if not f.endswith('.c'):
                    continue
                src = strip_comments(src)
                for m in re.finditer(r'(?<![\w.>])' + names + r'\s*\(', src):
                    ar = args(src, m.end() - 1)
                    lits = [cstr(x) for x in ar]
                    lits = [x for x in lits if x]
                    if not lits:
                        continue
                    line = src[:m.start()].count('\n') + 1
                    over = max(16 + W(b(s)) - 191 for s in lits)
                    if over > 0:
                        hits.append('%s:%d %r (%d px past GEOS\'s box)' % (os.path.relpath(p, d), line, lits, over))
        print('== %s: DoDlgBox at the default position %d, at its own %d, vr_alert %d' % (os.path.basename(d), deft, own, al))
        for h in hits[:12]:
            print('   ' + h)
        if len(hits) > 12:
            print('   ... %d more' % (len(hits) - 12))
    return 0


if __name__ == '__main__':
    sys.exit(main())
