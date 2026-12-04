#!/usr/bin/env python3
"""Gate shutdown's autoboot part (DECISIONS V385-V387): Veranda's
AUTOBOOT.X16 for the card's top folder, and Preferences' scripts.

usage: autoboot_gate.py stub <out>       Veranda's AUTOBOOT.X16 (as the
                                         desktop writes it)
       autoboot_gate.py other <out>      another program's AUTOBOOT.X16
       autoboot_gate.py check <file>     exit 0 if <file> is Veranda's
       autoboot_gate.py prefs <dir>      Preferences' test session
                                         (<dir>/da_script.h; the frame of
                                         its screenshot on stdout)
       autoboot_gate.py shell <folder> <part> <run> [<extra name>...]
                                         the shell's script: <part> empty
                                         parts, then <run>

Veranda's AUTOBOOT.X16 for the card's top folder is the BASIC line
    10 DOS"CD:/VERANDA":BOOT
tokenized as the X16's ROM does it (tools/x16basic.py): the X16 runs it
when it is switched on; it goes to /VERANDA and BOOTs the AUTOBOOT.X16
there (a copy of VERANDA.PRG, which the package and Veranda Update keep
up to date). shell/boot.s holds the same bytes (Stub); this file checks
them against the tokenizer.

Preferences' session (tests/da_play.c, as tests/da_script.py's): a click
on row 6's At power on button (Veranda and BASIC, or Another program and
Veranda), Save, the close glyph. The shell's runs (SHELL.TST: the shell
plays part n at its n-th start):
  prefs   Options > Preferences... (the session plays), then the end
  ask     the same; the desktop's question about another program's
          AUTOBOOT.X16 shown: the end (a screenshot)
  no      the same, No
  yes     the same, Yes (Return)
  hint    Options > Preferences...; the box that says how to start
          Veranda from BASIC: the end with it shown
  ok      the same, its OK, the end
  end     nothing: the end
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import x16basic  # noqa: E402

LINE = b'10 DOS"CD:/VERANDA":BOOT\n'


def stub():
    return bytes(x16basic.tokenize(LINE))


def shell_stub():
    """the bytes shell/boot.s writes (Stub)"""
    import re
    src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'shell', 'boot.s')).read()
    m = re.search(r'^Stub:(.*?)^StubEnd:', src, re.M | re.S)
    return bytes(int(x.strip().replace('$', ''), 16) for x in re.findall(r'\$[0-9A-Fa-f]{2}', m.group(1)))


def session(d):
    """Preferences' test session (da_script.h in d); its shot's frame"""
    import da_script as ds
    f = 40
    f = ds.click(f, ds.PX + 184 + 168 + 60, ds.prow(6), c='At power on', wait=30)
    shot = f
    f = ds.click(f, *ds.PSAVE, c='Save', wait=400)
    f = ds.click(f + 20, ds.PX + 480 - 11, ds.PY + 8, c='the close glyph: RstrAppl', wait=60)
    ds.L.append('END(%d)' % (f + 20000))
    os.makedirs(d, exist_ok=True)
    ds.write(os.path.join(d, 'da_script.h'), "gate shutdown: Preferences' At power on")
    return shot


def shell(folder, part, run, extra):
    import shell_script as ss
    files = [n for n in os.listdir(folder) if not os.path.isdir(os.path.join(folder, n))]
    parts = []
    for _ in range(part):                   # (the starts before: nothing)
        p = ss.Part()
        p.end(ss.END_STOP)
        parts.append(p)
    p = ss.Part()
    p.wait(30)
    if run != 'end':
        p.menu('options', 'prefs')
        p.wait(90)                          # (the session plays while the frames stand still)
        if run in ('no', 'yes', 'ok'):
            p.key(13) if run != 'no' else p.click(*ss.no_at(
                'Another program starts when the X16 is switched on.',
                'Start Veranda instead? Its AUTOBOOT.X16 is kept as AUTOBOOT.OLD.'))
            p.wait(60)
    p.end(ss.END_DONE)
    parts.append(p)
    ss.write(os.path.join(folder, 'SHELL.TST'), parts)


def main():
    a = sys.argv[1:]
    if len(a) < 2:
        sys.exit(__doc__)
    if a[0] == 'stub':
        s = stub()
        assert shell_stub() == s, 'shell/boot.s\'s Stub is not the tokenizer\'s %s' % s.hex()
        open(a[1], 'wb').write(s)
    elif a[0] == 'other':
        open(a[1], 'wb').write(bytes(x16basic.tokenize(b'10 PRINT"ANOTHER AUTOBOOT"\n')))
    elif a[0] == 'prefs':
        print(session(a[1]))
    elif a[0] == 'shell':
        shell(a[1], int(a[2]), a[3], a[4:])
    elif a[0] == 'check':
        sys.exit(0 if open(a[1], 'rb').read() == stub() else 1)
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
