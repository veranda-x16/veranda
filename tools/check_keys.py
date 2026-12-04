#!/usr/bin/env python3
"""Gate keys, part 2 (DECISIONS V520): the common commands' keys in the
programs' menus, read from their C sources (apps/*, shell/).

A menu item's text is a C string (adjacent literals joined) given to a
menu table ({ "...", MENU_ACTION, ... }) or a char array whose name a
table uses; its key is what follows its TAB (Look 3 draws it at the
list's right). Each common command shows its key:
    Quit -> Ctrl Q, Open... / Open -> Ctrl O, Save -> Ctrl S,
    New -> Ctrl N, Undo... -> Ctrl Z, Find / Find... -> Ctrl F
and those keys are shown for nothing else (Ctrl S also for a command
that writes the document out: Download, Export...; Ctrl N for New ...;
Ctrl O for Open ...). The exceptions, each with its reason, are listed
in EXCEPT. A key with Shift is written "Ctrl Shift X". Prints ok / FAIL lines and a SUMMARY; exits 1 on a FAIL."""
import glob
import os
import re
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

COMMON = {          # a command's text (its start, without "\x1f") -> its key
    'Quit': 'Ctrl Q', 'Open...': 'Ctrl O', 'Open': 'Ctrl O', 'Save': 'Ctrl S',
    'New': 'Ctrl N', 'Undo': 'Ctrl Z', 'Find': 'Ctrl F', 'Find...': 'Ctrl F',
}
OWNER = {           # a key -> the texts that may show it (their start)
    'Ctrl Q': ('Quit',), 'Ctrl O': ('Open',), 'Ctrl S': ('Save', 'Download', 'Export'),
    'Ctrl N': ('New',), 'Ctrl Z': ('Undo',), 'Ctrl F': ('Find',),
}
EXCEPT = {          # (program, text) -> why
    ('irc', 'Next'): 'Veranda Chat: Ctrl N is the next window (it has no New)',
    ('term', 'Quit'): 'Term: every Ctrl key goes to the far end; Quit is Alt Q (LOOK_OWNKEYS)',
    ('console', 'New'): 'Console: New is BASIC\'s NEW (the program in memory gone), kept off a key',
    ('update', 'Undo last update'): 'Veranda Update: puts the system before an update back, not an edit\'s undo',
    ('vbasic', 'Quit'): 'VeraBASIC Run: a running program\'s Ctrl keys are its own MENU\'s',
}

STR = r'"(?:[^"\\]|\\.)*"'


def unescape(s):
    s = re.sub(r'\\x([0-9a-fA-F]{2})', lambda m: chr(int(m.group(1), 16)), s)
    return s.replace('\\t', '\t').replace('\\"', '"').replace('\\\\', '\\')


def joined(lits):
    return unescape(''.join(x[1:-1] for x in re.findall(STR, lits)))


def items(src):
    """the menu items' texts of a C source"""
    arrays = {}
    for m in re.finditer(r'(\w+)\[\]\s*=\s*((?:%s\s*)+)' % STR, src):
        arrays[m.group(1)] = joined(m.group(2))
    out = []
    for m in re.finditer(r'\{\s*((?:%s\s*)+|\w+(?:\s*\+\s*\d+)?)\s*,\s*(?:MENU_ACTION|SUB_MENU|DYN_SUB_MENU)' % STR, src):
        t = m.group(1).strip()
        if t.startswith('"'):
            out.append(joined(t))
        elif t in arrays:
            out.append(arrays[t])
    return out


def main():
    files = sorted(glob.glob(os.path.join(ROOT, 'apps', '**', '*.c'), recursive=True) + glob.glob(os.path.join(ROOT, 'shell', '*.c')))
    bad = n = 0
    for f in files:
        prog = os.path.relpath(f, os.path.join(ROOT, 'apps')).split(os.sep)[0] if '/apps/' in f else 'shell'
        for t in items(open(f, encoding='latin-1').read()):
            t = t.lstrip('\x1f')
            text, _, key = t.partition('\t')
            if key == '>':
                continue
            n += 1
            want = COMMON.get(text) or (COMMON['Undo'] if text.startswith('Undo') else None)
            where = '%s: "%s"' % (os.path.relpath(f, ROOT), t.replace('\t', '\\t'))
            if (prog, text) in EXCEPT:
                print('ok    %s (%s)' % (where, EXCEPT[(prog, text)]))
                continue
            if 'Shift Ctrl' in key:
                print('FAIL  %s: Ctrl before Shift ("Ctrl Shift S", as Write and VeraBASIC show it)' % where)
                bad += 1
            elif want and key != want:
                print('FAIL  %s: %s wants %s' % (where, text, want))
                bad += 1
            elif key in OWNER and not text.startswith(OWNER[key]):
                print('FAIL  %s: %s is %s\'s key' % (where, key, '/'.join(OWNER[key])))
                bad += 1
            elif want:
                print('ok    %s' % where)
    print('SUMMARY %d menu items in %d sources, %d wrong' % (n, len(files), bad))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
