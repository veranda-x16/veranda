#!/usr/bin/env python3
"""Gate progs (tools/gate_progs.sh, DECISIONS V510-V512): the shell's
scripts (SHELL.TST, tests/shell_script.py's records) of each run.

usage: progs_gate.py <run> <folder> [<the search's text>]

The folder is the card's top: /VERANDA/APPS with its eight category
folders (Internet: Chat Test, Web Test; Office: Note Test, a desk
accessory), /DOCUMENTS/Letter.txt (Web Test opens .txt files). The shell
starts in /DOCUMENTS.

Runs:
  programs  Veranda > Programs > Internet open, Esc, Internet again (its
            folder not read again), the end (a dump)
  start     Programs > Internet > Web Test (it runs and returns); then
            Letter.txt double-clicked (Web Test with it); then Programs >
            Office > Note Test (the desk accessory); then Veranda > Recent
            documents open, the end (a dump)
  reopen    (after start, the same card) Recent documents > Letter.txt;
            then Recent programs > its first (Note Test); then Recent
            programs open, the end
  gone      (RECENT.LST names programs and a document not there) Recent
            programs > its first: "It is gone", OK; Recent documents >
            its first: the same; Recent programs open, the end
  search    the sidebar's Apps; the search field: "test", Return; the
            window's entries (the end there with search-shot: a dump);
            then Internet/Web Test double-clicked (it runs), the end
  empty     Programs > Games (no programs), the end
  recentshot  Veranda > Recent documents open, the end
  old       (RECENT.LST of another version) Recent programs open, the end
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import shell_script as ss  # noqa: E402


def mwidth(t):
    """shell/mouse.c's mwidth: the UI font, a key 24 pixels, a group's mark none"""
    return sum(24 if c == '\t' else 0 if c == '\x1f' else ss.textw(c) for c in t)


def lst(left, top, texts):
    """a list's place (kernel/u/menu.s's List): left and top on cards,
    (left + its table's width (the widest text + 8) + 15) & ~7 its right +
    1, 16 lines an item: (left, top, right)"""
    left &= ~7
    top = (top + 7) & ~7
    w = max(mwidth(t) for t in texts) + 8
    return left, top, ((left + w + 15) & ~7) - 1


GEOS = ['About the shell', '\x1fPrograms\t>', 'Recent programs\t>', 'Recent documents\t>', 'Desk accessory',
        '\x1fHelp\tF1', '\x1fShut down...\tAlt F4']
PROGS = ['Office\t>', 'Graphics\t>', 'Music and Video\t>', 'Internet\t>', 'Programming\t>', 'Tools\t>',
         'Games\t>', 'AI\t>', '\x1fPreferences', 'Veranda Update']
G = lst(ss.MENU_LIM['geos'][0], 16, GEOS)


def item(L, i):
    """the middle of item i of list L (its left part)"""
    return L[0] + 24, L[1] + 16 * i + 8


def sub(L, i, texts):
    """list texts opened beside item i of list L"""
    return lst(L[2] + 1 + 8, L[1] + 16 * i, texts)


def veranda(p):
    """the Veranda menu open (pressed and let go on the bar)"""
    x = ss.MENU_X['geos']
    p.at(x, 7, 0, 4)
    p.at(x, 7, 1, 3)
    p.at(x, 7, 0, 20)


def choose(p, path, texts=None, pick=True):
    """Veranda > path (indexes of the lists' items); texts: the last
    list's texts (its place for pick)"""
    veranda(p)
    L = G
    lists = [GEOS, PROGS]
    for n, i in enumerate(path):
        p.click(*item(L, i))
        p.wait(20)
        if n + 1 < len(path):
            L = sub(L, i, lists[n + 1])
    return L


def main():
    run, folder = sys.argv[1], sys.argv[2]
    parts = []
    p = ss.Part()
    p.wait(30)

    def stop():
        nonlocal p
        p.end(ss.END_STOP)
        parts.append(p)
        p = ss.Part()
        p.wait(40)

    if run in ('programs', 'programssd'):
        L = choose(p, [1, 3])                   # (Internet read)
        p.wait(30)
        p.key(0x1B)                             # (its list closed: Programs again)
        p.wait(20)
        p.click(*item(sub(G, 1, PROGS), 3))     # (Internet again: from the list kept)
        p.wait(30)
    elif run == 'empty':
        choose(p, [1, 6])
        p.wait(30)
    elif run == 'start':
        L = sub(sub(G, 1, PROGS), 3, ['Chat Test', 'Web Test'])
        choose(p, [1, 3])
        p.click(*item(L, 1))                    # Web Test
        stop()
        docs = ['..'] + ss.listing([], ['Letter.txt'])
        p.dbl(*ss.cell(docs.index('Letter.txt')))
        stop()
        L = sub(sub(G, 1, PROGS), 0, ['Note Test'])
        choose(p, [1, 0])
        p.click(*item(L, 0))                    # Note Test (a desk accessory: over the shell)
        p.wait(60)
        choose(p, [3])
        p.wait(30)
    elif run == 'reopen':
        L = sub(G, 3, ['Letter.txt'])
        choose(p, [3])
        p.click(*item(L, 0))                    # Letter.txt: Web Test with it
        stop()
        L = sub(G, 2, ['Web Test', 'Note Test'])
        choose(p, [2])
        p.click(*item(L, 0))                    # the first: Web Test
        stop()
        choose(p, [2])
        p.wait(30)
    elif run == 'gone':
        L = sub(G, 2, ['Gone App', 'Web Test'])
        choose(p, [2])
        p.click(*item(L, 0))                    # Gone App: not there
        p.wait(30)
        p.key(13)                               # (the box's OK)
        p.wait(30)
        L = sub(G, 3, ['Missing.txt', 'Letter.txt'])
        choose(p, [3])
        p.click(*item(L, 0))
        p.wait(30)
        p.key(13)
        p.wait(30)
        choose(p, [2])
        p.wait(30)
    elif run == 'old':
        choose(p, [2])
        p.wait(30)
    elif run == 'recentshot':
        choose(p, [3])
        p.wait(30)
    elif run in ('search', 'searchshot'):
        p.click(*ss.place(1))                   # Apps
        p.wait(60)
        p.click(*ss.toolbar()['search'])
        p.wait(30)
        for c in (sys.argv[3] if len(sys.argv) > 3 else 'test').encode():
            p.key(c)
        p.key(13)
        p.wait(90)
        if run != 'searchshot':
            ent = ['..'] + sorted(['Internet/Chat Test.cvt', 'Internet/Web Test.cvt', 'Office/Note Test.cvt'],
                                  key=str.lower)
            p.dbl(*ss.cell(ent.index('Internet/Web Test.cvt')))
            stop()
    p.end(ss.END_DONE)
    parts.append(p)
    ss.write(os.path.join(folder, 'SHELL.TST'), parts)


if __name__ == '__main__':
    main()
