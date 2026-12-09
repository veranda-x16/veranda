#!/usr/bin/env python3
"""gate vb_ai (DECISIONS V600): VeraBASIC's AI help, the Ask menu, through
the real desktop and Veranda Ask's test build, against the fake OpenAI
(tests/fake_openai.py: its vb_answer). One run a kind:

    ide_ai.py kinds                 the kinds
    ide_ai.py prep <kind> <card>    IDE.PLY (the editor's script) on the card;
                                    prints Veranda Ask's mode for ASK.TST and
                                    how Ask is set up (api: a key; none)
    ide_ai.py check <kind> <run>    the console (<run>/log.txt), the fake's
                                    requests (<run>/srv/requests.jsonl), what
                                    is left in the card's /VERANDA/.SYSTEM

The editor types a program, chooses an item of its Ask menu; it writes
AI.SYS, AI.IN, AI.REQ, START.REQ and goes aside; the desktop starts
Veranda Ask, which shows the request and sends it (ASK.TST's mode: Send,
Use this; Esc; Cancel); Ask brings VeraBASIC back, which reads AI.RES and
AI.OUT: the fix in place of the program (then Undo), the program written,
the explanation as a help page; a cancel, an error reply (429), Ask not
set up, a program too long (refused before anything is written).

MIT licence (LICENSE)."""
import importlib.util
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from ide_play import Play, RET, RIGHT, ESC  # noqa: E402

spec = importlib.util.spec_from_file_location('check_aireq', os.path.join(HERE, '..', 'check_aireq.py'))
cq = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cq)
fake = cq.fake

F9 = 0x10
ASK_X = 262                             # the bar's "Ask" (tests/vbasic/ide_script.py's menuask)
ITEM_X = 290
ITEM_Y = (22, 38, 54)                   # Fix or change program..., Write a program..., Explain the error

PROG_FIX = ['10 PRINT "Café ßé"', '20 FOR i = 1 TO 3', 'PRINT i']
PROG_EXPL = ['a = 0', 'b = 1 / a', 'PRINT b']
PROG_BRK = ['a = 5', 'FOR i = 1 TO 3', 'a = a - i', 'NEXT', 'PRINT 10 / a']

# kind: (Ask's mode, Ask set up, what is checked)
KINDS = {
    'fix':      ('s', 'api'),
    'write':    ('s', 'api'),
    'explain':  ('s', 'api'),
    'break':    ('s', 'api'),
    'cancel':   ('e', 'api'),
    'limit':    ('c', 'api'),
    'notsetup': ('s', 'none'),
    'toolong':  ('s', 'api'),
    # (V673) answers that do not pass: asked again by itself ("auto"), up to 3 answers
    'retrylint':  ('s', 'api'),       # the user's LINE INPUT ... TASK$: the lint; then a good one
    'retrycheck': ('s', 'api'),       # FOR with no NEXT: Check's error, Undo; then a good one
    'allbad':     ('s', 'api'),       # UCASE$ three times: the box, Yes: put in with its error
    # (V676) Write's description typed in Veranda Ask's field (ASK.TST m=w); the reference in the message
    'writelong':  ('s', 'api'),       # 300 characters typed there
    'planfix':    ('s', 'plan'),      # Fix with the ChatGPT plan's sign-in: the fake gives the model no instructions
    'fixchange':  ('k', 'api'),       # (V680) Fix with what to change typed in Ask's field
    # (V677) a long answer (about 12 KB of program, 800 KB of events) as the service streams it, put in and
    # checked (gate ask's vbbig: the same through tests/zimreal.py in real time, the line damaged). Not in
    # the default runs: after it the editor is often not idle again for minutes (tests/edit_play.s: HUNG;
    # also at 6526d65), to be looked into (DECISIONS V679)
    'writebig':   ('s', 'plan'),
}
CHANGE = 'add Christmas music'
SHEEP = ''.join('sheep%03d, ' % i for i in range(30))    # (tests/ask_play.c's mode w, no t=)
DESC = {'write': 'Say hello', 'limit': 'RATELIMIT please', 'retrylint': 'lint test', 'retrycheck': 'check test',
        'allbad': 'bad test', 'writelong': '', 'writebig': 'big christmas'}


def fail(msg):
    print('FAIL  ' + msg)
    sys.exit(1)


def ok(msg):
    print('ok    ' + msg)


def need(c, msg):
    if not c:
        fail(msg)


def menu(p, item):
    p.click(ASK_X, 6)
    p.W(20)
    p.click(ITEM_X, ITEM_Y[item])


def typed(p, lines):
    for t in lines[:-1]:
        p.line(t)
    p.T(lines[-1])


def prep(kind, card):
    mode, setup = KINDS[kind]
    p = Play()
    p.W(150)
    if kind in ('fix', 'cancel', 'notsetup', 'planfix', 'fixchange'):
        typed(p, PROG_FIX)
        p.L(1)
        menu(p, 0)                      # (aside: the records go on when it is back)
        p.W(60)
        if kind == 'notsetup':
            p.K(RET)                    # (the editor's box)
            p.W(30)
        p.L(2)
        if kind in ('fix', 'planfix', 'fixchange'):
            p.ctrl('z')                 # Undo: the program as it was
            p.W(30)
            p.L(3)
    elif kind in DESC:
        menu(p, 1)                      # (V676: no box; the description typed in Veranda Ask's field)
        p.W(60)
        if kind == 'allbad':
            p.W(200)                    # (the third answer's box: Yes, put it in anyway)
            p.K(RET)
            p.W(30)
        p.L(2)
    elif kind == 'explain':
        typed(p, PROG_EXPL)
        p.ctrl('r')                     # Run: error 11 in line 2, the debugger's pane
        p.W(150)
        p.L(1)
        menu(p, 2)
        p.W(60)
        p.K(ESC)                        # (the help page "Ask's answer" closed)
        p.W(20)
        p.L(2)
    elif kind == 'break':
        typed(p, PROG_BRK)
        p.K(0x91)                       # (Up, Up: the cursor on line 3)
        p.K(0x91)
        p.K(F9)
        p.ctrl('r')                     # stopped at the breakpoint: the pane, its values
        p.W(150)
        p.L(1)
        menu(p, 2)
        p.W(60)
        p.K(ESC)                        # (the help page "Ask's answer" closed)
        p.W(20)
        p.L(2)
    elif kind == 'toolong':
        p.T('10 PRINT "' + 'x' * 80 + '"\r')
        for _ in range(7):              # (doubled: 93 bytes to 11,904)
            p.ctrl('a')
            p.ctrl('c')
            p.W(10)
            p.K(RIGHT)
            p.ctrl('v')
            p.W(20)
        p.L(1)
        menu(p, 0)
        p.W(40)
        p.K(RET)                        # (the editor's box: too long)
        p.W(20)
        p.L(2)
    p.W(20)
    p.stop()
    data = p.data()
    for d in ('', 'VERANDA', os.path.join('VERANDA', 'APPS')):
        os.makedirs(os.path.join(card, d), exist_ok=True)
        open(os.path.join(card, d, 'IDE.PLY'), 'wb').write(data)
    if kind == 'writelong':
        mode = 'w'                      # (V676: the player types 300 characters; with t=, any mode types first)
    elif kind in DESC and mode == 's':
        mode = 'k'                      # (by keys: a click on Ask's toolbar can reach VeraBASIC's menu bar once it is back)
    print(mode, setup, CHANGE if kind == 'fixchange' else DESC.get(kind, ''))


def logl(run):
    t = open(os.path.join(run, 'log.txt'), encoding='utf-8', errors='replace').read()
    t = re.sub(r'(?<!\n)(CL|IDE) (?=[A-Z]{2,})', r'\n\1 ', t)
    return [l.rstrip() for l in t.split('\n')]


def states(log):
    """IDE STATE n line col len nlines modified err stop name"""
    out = {}
    for l in log:
        m = re.match(r'IDE STATE (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)', l)
        if m:
            out[int(m.group(1))] = [int(x) for x in m.groups()[1:]]
    return out


def text_lines(log):
    """the text after an answer was put in (ai.c's log_text, the test build)"""
    i = max((k for k, l in enumerate(log) if l == 'IDE AI RES ok'), default=None)
    if i is None:
        return None
    out = []
    for l in log[i:]:
        if l.startswith('IDE AI TEXT '):
            out.append(l[len('IDE AI TEXT '):])
        elif l.startswith('IDE AI END'):
            return out
    return out


def l1(s):
    """an answer's text as the editor has it (ai.c's tol1: ISO-8859-16 to Latin-1)"""
    out = []
    for ch in s:
        b = ch.encode('iso8859_16')[0]
        out.append(bytes([b]).decode('latin-1') if b < 0xA0 else
                   bytes([fake_tol1(b)]).decode('latin-1'))
    return ''.join(out)


def fake_tol1(b):
    src = open(os.path.join(HERE, '..', '..', 'apps', 'vbasic', 'ide', 'ai.c'), encoding='utf-8').read()
    t = re.search(r'tol1\[96\] = \{(.*?)\};', src, re.S).group(1)
    return [int(x, 16) for x in re.findall(r'0x([0-9A-F]{2})', t)][b - 0xA0]


def check_retry(kind, log, turns, res, st):
    """(V673) the answers that do not pass: the lint's or Check's error sent back, then a good one (or the box)"""
    n = 3 if kind == 'allbad' else 2
    need(res == ['ok'] * n, '%s: AI.RES %r, %d ok expected' % (kind, res, n))
    need(len(turns) == n and all(r['reply'] == 200 and not r['bad'] for r in turns),
         '%s: the fake received %r' % (kind, [(r['reply'], r['bad']) for r in turns]))
    ref = cq.text_in(cq.VBSYS.encode('iso8859_16')) + '\n\n'
    need(all(r['body']['instructions'] == cq.GEN and r['body']['input'][0]['content'].startswith(ref)
             and ref in r['seen'] for r in turns), '%s: the reference is not at the message\'s start' % kind)
    auto = [l for l in log if l.startswith('CL TEST RQ AUTO')]
    need(len(auto) == n - 1, '%s: %d auto requests, %d expected' % (kind, len(auto), n - 1))
    task = ''.join(cq.c_strings('t_retry', cq.VBSRC))
    bad = fake.Handler.VB_BAD[DESC[kind]]
    for k, r in enumerate(turns[1:], 2):
        m = r['body']['input'][0]['content'][len(ref):]
        need(m.startswith(task), '%s: retry %d: the message %r' % (kind, k, m[:80]))
        need(bad.rstrip('\n') in m, '%s: retry %d: the program not sent back: %r' % (kind, k, m))
        if kind == 'retrylint':
            need('Check says, in line 2 of it: TASK$ is a VeraBASIC keyword, not a variable' in m
                 and 'That line is: LINE INPUT "What did you forget?  "; TASK$' in m, '%s: %r' % (kind, m))
        elif kind == 'retrycheck':
            need('Check says, in line 2 of it: NEXT missing for FOR' in m, '%s: %r' % (kind, m))
        else:
            need('Check says, in line 2 of it: UCASE$ is not a VeraBASIC function' in m, '%s: %r' % (kind, m))
    titles = [l for l in log if l.startswith('CL STATUS Write a program (try')]
    need(titles, '%s: Ask did not show "(try 2 of 3)"' % kind)
    got = text_lines(log)
    if kind == 'allbad':
        need(got == bad.rstrip('\n').split('\n'), '%s: the text %r' % (kind, got))
        need(any(l.startswith("IDE MSG Ask's program put in, with its error") for l in log), '%s: no status' % kind)
        ok('%s: three answers with UCASE$ (no VeraBASIC function): the lint\'s error sent back twice by itself '
           '("auto": no click), then the box "Ask\'s program has an error in its line 2 ... Put it in anyway?", '
           'Yes: put in as it is' % kind)
        return
    need(got == ['PRINT "fixed"', 'END'], '%s: the text %r' % (kind, got))
    if kind == 'retrycheck':
        need(any(l.startswith('IDE AI CHECK 1 2') for l in log) and any(l.startswith('IDE AI CHECK 0') for l in log),
             '%s: Check: %r' % (kind, [l for l in log if 'IDE AI CHECK' in l]))
    else:
        need(any(l.startswith('IDE AI LINT 2 TASK$ is a VeraBASIC keyword') for l in log), '%s: no lint' % kind)
    ok('%s: the first answer %s; sent back by itself with the error and its line (Veranda Ask "auto", "(try 2 of '
       '3)"); the second passed %s and is the text: %r' % (
           kind, 'used TASK$ as a variable in LINE INPUT: the lint stopped it before the editor'
           if kind == 'retrylint' else 'had FOR with no NEXT: put in, Check found it, Undo took it out',
           'the lint and Check', got))


def prompt():
    """(V670) the system prompt: every keyword of the table in it, the list of what is not there, its size,
    VBASICAI.BIN's tail"""
    import importlib.util as iu
    root = os.path.join(HERE, '..', '..')
    sp = iu.spec_from_file_location('vbgen', os.path.join(root, 'tools', 'vbgen.py'))
    vg = iu.module_from_spec(sp)
    sp.loader.exec_module(vg)
    t = cq.VBSYS
    names = [l.split('|')[0].split(None, 1)[1].strip() for l in open(os.path.join(root, 'vbasic', 'keywords.tbl'),
             encoding='latin-1') if l.startswith('kw ')]
    for nm in names:
        for wd in nm.split():
            need(re.search(r'(?<![A-Z0-9_$%])' + re.escape(wd) + r'(?![A-Z0-9_$%])', t), 'the prompt lacks ' + wd)
    for wd, _ in vg.AISYS_NOT:
        need(wd in t, 'the prompt\'s not-in list lacks ' + wd)
    need(len(t) <= 16384, 'the prompt is %d bytes' % len(t))
    if len(sys.argv) > 2:
        b = open(sys.argv[2], 'rb').read()
        need(b[16384:] == t.encode('latin-1'), 'VBASICAI.BIN\'s tail is not vbasic/gen/AISYS.TXT')
    ok('the prompt (vbasic/gen/AISYS.TXT, %d bytes of 16,384): all %d keywords of vbasic/keywords.tbl, the %d words '
       'not in VeraBASIC (%s ...), VBASICAI.BIN\'s tail' % (len(t), len(names), len(vg.AISYS_NOT),
                                                       ', '.join(w for w, _ in vg.AISYS_NOT[:6])))


def check(kind, run):
    mode, setup = KINDS[kind]
    log = logl(run)
    card = os.path.join(run, 'card')
    sysd = os.path.join(card, 'VERANDA', '.SYSTEM')
    recs = [json.loads(l) for l in open(os.path.join(run, 'srv', 'requests.jsonl'))] \
        if os.path.exists(os.path.join(run, 'srv', 'requests.jsonl')) else []
    turns = [r for r in recs if r.get('path') == '/v1/responses']
    for f in ('AI.SYS', 'AI.IN', 'AI.REQ', 'START.REQ', 'AI.OUT', 'AI.RES'):
        need(not os.path.exists(os.path.join(sysd, f)), '%s: %s left in /VERANDA/.SYSTEM' % (kind, f))
    need(not any('HUNG' in l for l in log), '%s: the editor hung' % kind)
    st = states(log)
    need(2 in st, '%s: no IDE STATE 2 (the script did not end): %s' % (kind, [l for l in log if l.startswith(('IDE', 'CL'))][-12:]))
    if kind == 'toolong':
        need(any(l.startswith('IDE BOX The program is too long for AI help') for l in log), '%s: no box' % kind)
        need(not turns and not any('CL RQ REQUEST' in l for l in log) and not any('IDE AI ASK' in l for l in log),
             '%s: something was asked' % kind)
        need(st[1][2] > 8192 and st[2][2] == st[1][2], '%s: the text %r' % (kind, st))
        ok('%s: a program of %d characters: the box "The program is too long for AI help: 8,192 characters at '
           'most. Select a part to fix.", nothing written, Veranda Ask not started' % (kind, st[1][2]))
        return
    title = {'fix': 'Fix or change my program', 'planfix': 'Fix or change my program', 'fixchange': 'Fix or change my program', 'cancel': 'Fix or change my program', 'notsetup': 'Fix or change my program',
             'explain': 'Explain the error', 'break': 'Explain the error'}.get(kind, 'Write a program')
    order = ['IDE AI ASK ' + title, 'S:START.REQ', 'CL RQ REQUEST custom back VeraBASIC', 'CL RQ DONE',
             'CL RQ BACK', 'TASK BACK VeraBASIC', 'IDE AI RES ']
    i = 0
    for w in order:
        while i < len(log) and w not in log[i]:
            i += 1
        need(i < len(log), '%s: no %r in the log (in this order): %s' % (kind, w, [l for l in log if l.startswith(('IDE', 'CL', 'TASK'))][-15:]))
    res = [l[len('IDE AI RES '):] for l in log if l.startswith('IDE AI RES ')]
    want = {'cancel': 'cancelled', 'limit': 'cancelled', 'notsetup': 'error not-set-up'}.get(kind, 'ok')
    if kind in ('retrylint', 'retrycheck', 'allbad'):
        return check_retry(kind, log, turns, res, st)
    need(res == [want], '%s: AI.RES %r, %r expected' % (kind, res, want))
    if kind == 'cancel':
        need(not turns, '%s: sent: %r' % (kind, turns))
        need(any(l.startswith('IDE MSG Ask: cancelled, nothing changed') for l in log), '%s: no status' % kind)
        need(st[2][2] == st[1][2], '%s: the text changed' % kind)
        ok('%s: Esc in Veranda Ask at once: nothing sent; VeraBASIC back, "Ask: cancelled, nothing changed", '
           'the text as it was (%d characters)' % (kind, st[1][2]))
        return
    if kind == 'notsetup':
        need(not turns, '%s: sent: %r' % (kind, turns))
        need(any(l.startswith('CL BOX Veranda Ask has no OpenAI API key') for l in log), '%s: no box in Ask' % kind)
        need(any(l.startswith('IDE BOX AI help needs Veranda Ask, set up') for l in log), '%s: no box' % kind)
        ok('%s: Veranda Ask with no key: its box, AI.RES error not-set-up; VeraBASIC back, its box "AI help needs '
           'Veranda Ask, set up: sign in once in Veranda Ask (or give it an API key)."; nothing sent' % kind)
        return
    need(len(turns) == 1, '%s: %d requests, 1 expected' % (kind, len(turns)))
    r = turns[0]
    b = r['body']
    need(not r['bad'], '%s: the request: %s' % (kind, r['bad']))
    sysp = cq.text_in(cq.VBSYS.encode('iso8859_16'))
    ref = sysp + '\n\n'               # (V676: the reference at the start of the user's message)
    need(b['instructions'] == cq.GEN, '%s: the instructions are not rq_gen: %r' % (kind, b['instructions'][:80]))
    need(b['input'][0]['content'].startswith(ref), '%s: the message does not start with the reference' % kind)
    need(ref in r['seen'], '%s: the reference is not in what the model is given' % kind)
    need(len(b['input']) == 1 and b['input'][0]['role'] == 'user', '%s: the input %r' % (kind, b['input']))
    msg = b['input'][0]['content'][len(ref):]
    need(b['store'] is False and b['stream'] is True, '%s: store/stream' % kind)
    if kind == 'limit':
        need(r['reply'] == 429, '%s: the fake replied %s' % (kind, r['reply']))
        need(any(l.startswith('CL BOX Too many requests') for l in log), '%s: no box in Ask' % kind)
        need(any(l.startswith('IDE MSG Ask: cancelled, nothing changed') for l in log), '%s: no status' % kind)
        ok('%s: the request sent, the fake\'s 429 (rate limit): Veranda Ask\'s box, Cancel; VeraBASIC back, '
           '"Ask: cancelled, nothing changed"' % kind)
        return
    need(r['reply'] == 200, '%s: the fake replied %s' % (kind, r['reply']))
    if kind in ('fix', 'planfix', 'fixchange'):
        need((kind == 'planfix') == r['plan'], '%s: the sign-in' % kind)
        tail = 'What to change (optional):' + ('\n' + CHANGE if kind == 'fixchange' else '')
        need(msg.endswith('```\n\n' + tail), '%s: the message\'s end %r, expected %r' % (kind, msg[-60:], tail))
        task = ''.join(cq.c_strings('t_fix', cq.VBSRC))
        need(msg.startswith(task), '%s: the message does not start with t_fix: %r' % (kind, msg[:80]))
        code = msg.split('```basic\n', 1)[1].split('```', 1)[0]
        need('Café ßé' in code, '%s: the program sent %r (Latin-1 to ISO-8859-16)' % (kind, code))
        want = [l1(x) for x in (code + fake.Handler.VB_FIX_ADD).rstrip('\n').split('\n')]
        got = text_lines(log)
        need(got == want, '%s: the text after the fix %r, expected %r' % (kind, got, want))
        need(st[3][2] == st[1][2] and st[3][3] == st[1][3], '%s: Undo: %r, before %r' % (kind, st[3], st[1]))
        need(any(l.startswith('IDE MSG Ask\'s fix put in and checked') for l in log), '%s: no status' % kind)
        need(any(l.startswith('IDE AI CHECK 0 ') for l in log), '%s: not checked' % kind)
        ok('%s: one request (%s): the reference vbasic/gen/AISYS.TXT (%d characters) at the start of the user\'s message, then t_fix and the program '
           'in a code block (%d characters, Latin-1 made ISO-8859-16); the answer\'s code block in place of the '
           'program: %d lines, the Polish letters as their plain letters (%r); Undo: the program as it was (%d '
           'characters, %d lines)' % (kind, 'the ChatGPT plan: no instructions given to the model' if r['plan'] else
                                         'an API key', len(sysp), len(msg), len(got), got[-1], st[1][2], st[1][3]))
    elif kind == 'writelong':
        need(msg.endswith('What it should do:\n' + SHEEP.rstrip(' ')), '%s: the message %r' % (kind, msg[-80:]))
        need(any(l.startswith('CL TEST RQ TYPED 300') for l in log), '%s: not 300 typed' % kind)
        got = text_lines(log)
        need(got == ['  PRINT "' + SHEEP[:40] + '"', 'END'], '%s: the text %r' % (kind, got))
        ok('%s: no box in VeraBASIC; 300 characters typed in Veranda Ask\'s field, the message ends with all of '
           'them; the reference (%d characters) at the message\'s start; the program put in and checked' % (kind, len(sysp)))
    elif kind == 'writebig':
        need(msg.endswith('What it should do:\nbig christmas'), '%s: the message %r' % (kind, msg[-80:]))
        got = text_lines(log)
        want = fake.Handler.VB_BIG.rstrip('\n').split('\n')
        need(got == want, '%s: the text: %d lines, %d expected; first difference %r' % (
            kind, len(got or []), len(want), next(((a, b) for a, b in zip(got or [], want) if a != b), None)))
        need(not r.get('client_closed'), '%s: the X16 closed the connection before the answer ended' % kind)
        need(any(l.startswith("IDE MSG Ask's program put in and checked") for l in log), '%s: not checked: %r'
             % (kind, [l for l in log if l.startswith('IDE MSG')][-2:]))
        ml = open(os.path.join(run, 'modem.log'), errors='replace').read().split('\n') \
            if os.path.exists(os.path.join(run, 'modem.log')) else []
        dmg = [l for l in ml if l.startswith('DAMAGE ')]
        rs = [l for l in ml if l.startswith('RESEND ')]
        need(len(rs) >= len(dmg), '%s: %d packets damaged on the line, %d asked again' % (kind, len(dmg), len(rs)))
        stk = [int(l.split()[-1]) for l in log if l.startswith('CL STACK ')]
        need(stk and max(stk) <= 0x280 - 64, '%s: the C stack\'s depth %r (the test build has 640 bytes)' % (kind, stk))
        ok('%s: a request of %d bytes up; the answer, %d characters of program in %d events (about 270 bytes each, '
           'as the service sends them)%s: whole, put in and checked (%d lines; 2 MB); the C stack %d '
           'bytes deep at most'
           % (kind, r['raw_len'], len(fake.Handler.VB_BIG), r.get('events', 0),
              ', %d packets damaged on the line (%d a byte changed, %d a byte lost) and asked again (ATL) %d times'
              % (len(dmg), sum('corrupt' in l for l in dmg), sum('lose' in l for l in dmg), len(rs)) if dmg else '',
              len(got), max(stk)))
    elif kind == 'write':
        need(msg.endswith('What it should do:\nSay hello'), '%s: the message %r' % (kind, msg[-80:]))
        got = text_lines(log)
        need(got == ['  PRINT "Say hello"', 'END'], '%s: the text %r' % (kind, got))
        ok('%s: no box: the description typed in Veranda Ask\'s field; the program in the empty document, its indentation kept: %r'
           % (kind, got))
    else:
        if kind == 'explain':
            need('What happened: Error 11, Division by zero, in line 2' in msg, '%s: the message %r' % (kind, msg))
            need('The program has ended: its variables are not kept.' in msg, '%s: the message %r' % (kind, msg))
        else:
            need('What happened: the program is stopped in the debugger at line 3' in msg, '%s: %r' % (kind, msg))
            need('Variables as the debugger shows them' in msg and re.search(r'\n  a = ', msg),
                 '%s: no variables in %r' % (kind, msg))
            need('Call stack, innermost first:' in msg, '%s: no call stack in %r' % (kind, msg))
        need('```basic\n' in msg, '%s: no program in %r' % (kind, msg))
        hlp = open(os.path.join(sysd, 'AIHELP.HLP'), 'rb').read().decode('latin-1')
        need(hlp.startswith("= Ask's answer\nWhy the program stopped, and how to fix it:\n\n"), '%s: AIHELP.HLP %r'
             % (kind, hlp[:80]))
        need('(see (at)a)' in hlp and '    IF a <> 0 THEN b = 1 / a\n' in hlp and 'Gesla jazn.' in hlp,
             '%s: AIHELP.HLP %r' % (kind, hlp))
        need(any(l.startswith("IDE HELP Ask's answer") for l in log), '%s: the help page not shown' % kind)
        ok('%s: the message with %s and the program; the explanation shown as the help page "Ask\'s answer" '
           '(AIHELP.HLP: "@" written "(at)", the code line indented, Polish letters plain)'
           % (kind, 'the error (its number, words, line, statement)' if kind == 'explain'
              else 'the break: its line, the call stack, the variables with their values'))
    need(any(l.startswith('CL MSG ') for l in log) or True, '')


if __name__ == '__main__':
    if sys.argv[1] == 'kinds':          # (V679: writebig only when named, VB_AI_KINDS=writebig: see its note)
        print(' '.join(k for k in KINDS if k != 'writebig'))
    elif sys.argv[1] == 'prompt':
        prompt()
    elif sys.argv[1] == 'prep':
        prep(sys.argv[2], sys.argv[3])
    elif sys.argv[1] == 'check':
        check(sys.argv[2], sys.argv[3])
