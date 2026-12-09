#!/usr/bin/env python3
"""gate paint, the ink session: writes tests/ink_script.h, the session the
test build of Paint plays with PAINT_INK (tests/paint_play.c; the helpers
are tests/paint_script.py's).

usage: ink_script.py [out.h]      (default tests/ink_script.h)

Paint fills the drawing area in pattern 7 on colour 5 and a rectangle on
colour 2; the options menu opened over the colours (shot "inkmenu"),
options/about's dialog box over them (shot "inkdlg"); then colour 2
(red) becomes the ink (options/ink colour), the picture is saved as
"Inked", file/new (black ink again), file/open (the dialog: 'i' selects
Inked, Return); (V641, V642, V645) file/save as onto Inked: asked (Replace?), Y; the
save fails (the test build: as if the card were full), Return; a pencil
dot, file/quit: asked (Save the changes?), Esc; file/export
(Inked.bmp, 4 bpp). DECISIONS V33.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paint_script as ps  # noqa: E402

# the two rectangles (tests/check_ink.py has the same)
AREA = (60, 20, 630, 470)
RED = (200, 150, 450, 350)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), 'ink_script.h')
    ps.L.clear()
    ps.shots.clear()
    ps.P(0, 320, 240, 0)
    f = ps.click(30, *ps.colour(5), c='colour 5')
    f = ps.click(f, *ps.pattern(7), c='pattern 7')
    f = ps.click(f, *ps.TOOL['box'], c='tool: filled rectangle')
    f = ps.drag(f, [AREA[:2], (300, 200), AREA[2:]], 'the drawing area in pattern 7 on colour 5')
    f = ps.click(f + 60, *ps.colour(2), c='colour 2 (red)')
    f = ps.drag(f, [RED[:2], (300, 250), RED[2:]], 'a rectangle on colour 2') + 60
    ps.shots.append(('inkmenu', f + 8))
    f = ps.menu(f, 'paint', 0, 'Paint (open: shot inkmenu): about')
    ps.shots.append(('inkdlg', f + 10))
    ps.K(f + 20, '\r', 'Return: OK')
    f = ps.menu(f + 40, 'options', 0, 'options: ink colour (colour 2: red)')
    f = ps.menu(f, 'file', 3, 'file: save as')
    f = ps.typ(f + ps.DLG, 'Inked', 'the name')
    ps.K(f + 2, '\r', 'save')
    f = ps.menu(f + 1200, 'file', 0, 'file: new (black ink again)')
    f = ps.menu(f + 60, 'file', 1, 'file: open: the dialog')
    f = ps.choose(f, 'i', 'Inked (the folder\'s other .cvt file: AUTOSTART)')
    f += 900
    # (V641, V645) save as onto Inked, the file there: the question
    # (Replace?), Y; the test build fails this save (its second) at band 5
    # as if the card were full: the message, Return; Inked.cvt as it was
    f = ps.menu(f, 'file', 3, 'file: save as: Inked, a file there')
    ps.K(f + ps.DLG, '\r', 'save')
    ps.shots.append(('replace', f + ps.DLG + 100))
    ps.K(f + ps.DLG + 110, 'y', 'Y: replace it')
    ps.shots.append(('notsaved', f + ps.DLG + 900))
    ps.K(f + ps.DLG + 910, '\r', 'Return: OK (not saved)')
    f += ps.DLG + 1000
    # (V642) changed (a pencil dot), Quit: the question; Esc is Cancel,
    # Paint stays (no Edit menu here: its area is left on the front screen,
    # which the export, from the back screen, would not have)
    f = ps.click(f, *ps.TOOL['pencil'], c='tool: pencil')
    f = ps.click(f + 10, 500, 400, 'a dot')
    f = ps.menu(f + 60, 'file', 6, 'file: quit: Save the changes?')
    ps.shots.append(('quitask', f + 60))
    ps.K(f + 70, chr(27), 'Esc: Cancel')
    f += 200
    # file/open: asked again (the dot), N: Inked opened again, drawn whole
    # (a menu's place, closed just before a box opens, stays on the front
    # screen until the picture is drawn again); then the export
    f = ps.menu(f, 'file', 1, 'file: open: Save the changes?')
    ps.K(f + 60, 'n', 'N: No')
    f = ps.choose(f + 60, 'i', 'Inked')
    f += 900
    f = ps.menu(f, 'file', 4, 'file: export (the name: Inked, the document\'s)')
    ps.K(f + 2, '\r', 'export: Inked.bmp')
    f += 1500
    ps.L.append('END(%d)' % f)
    with open(out, 'w') as o:
        o.write('/* gate paint: the ink session, written by tests/ink_script.py */\n')
        for name, fr in ps.shots:
            o.write('/* shot %s %d */\n' % (name, fr))
        o.write('\n'.join(ps.L) + '\n')


if __name__ == '__main__':
    main()
