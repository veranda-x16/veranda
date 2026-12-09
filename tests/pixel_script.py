#!/usr/bin/env python3
"""gate pixel (DECISIONS V740): Pixel Editor's test session, written as
tests/pixel_script.h (tests/pixel_play.c's P, K, M and END). 320 x 240
coordinates. The drawing steps are also ICON, SPRITE and TILES below,
which tests/check_pixel.py replays on its own pixels.

usage: pixel_script.py <out.h>
"""
import os
import sys

RETURN, ESC, BACKSPACE = 13, 27, 20
PGDN = 0x02                     # (the kernel's key codes: see main.c keys)
RIGHT, F5 = 0x1D, 0x87          # (the X16 ROM's codes: the right arrow, F5)
CTRL = 4
CTRL_Z, CTRL_Y = 0x1A, 0x19

BAR = {'app': 40, 'file': 110, 'edit': 142, 'image': 180, 'frame': 225, 'view': 272}
TOOL = {'pencil': 0, 'eraser': 1, 'line': 2, 'rect': 3, 'box': 4, 'fill': 5, 'pick': 6}
EX, EY, ES = 24, 16, 192
PALX, PALY = 222, 88
PVX, PVY = 226, 18
RGBX, RGBY = 234, 172

# the drawing steps: (tool, colour, (x0, y0), (x1, y1)) in the frame's
# pixels; ('undo',) a stroke taken back with Ctrl+Z
ICON = [
    ('box', 6, (4, 4), (27, 27)),
    ('rect', 16, (4, 4), (27, 27)),
    ('line', 8, (5, 26), (26, 5)),
    ('fill', 12, (8, 8), None),
    ('pencil', 13, (20, 20), (24, 20)),
    ('pencil', 2, (10, 20), (12, 22)),
    ('undo',),
]
# a 16 x 16 sprite, 16 colours, the VERA's palette (row 0): frame 0 drawn,
# duplicated, the copy flipped across, turned right, shifted right a pixel
SPRITE = [
    ('box', 2, (3, 5), (12, 10)),
    ('line', 7, (0, 0), (15, 15)),
    ('rect', 14, (5, 2), (9, 13)),
    ('pencil', 1, (1, 14), (4, 14)),
]
# tiles 8 x 8, 16 colours: tile 0 and tile 1 drawn
TILE0 = [('box', 5, (0, 0), (7, 3)), ('line', 1, (0, 7), (7, 4))]
TILE1 = [('rect', 9, (1, 1), (6, 6)), ('fill', 3, (3, 3), None)]
# the map (DECISIONS V800-V806): land.til opened, tile 2 drawn, the map
# made 128 x 128 and painted in the map view (cells: x, y), saved as
# world.til; ('tile', t) the tile chosen in the preview, ('flip', 4 or 8)
# H or V, ('row', d) the palette row up or down, (tool, (x0, y0), (x1,
# y1)) a drag or a click; ('scroll', 'x' or 'y', 0 or 1) the scroll bar's
# start or end; ('attr', v) attributes painted with value v (None: tiles)
TILE2 = [('box', 10, (0, 0), (7, 7))]
WORLD = (128, 128)
MAP = [
    ('tile', 2), ('fill', (10, 10), None),
    ('tile', 1), ('pencil', (2, 5), (6, 5)),
    ('flip', 4), ('pencil', (2, 6), (6, 6)),
    ('flip', 8), ('pencil', (2, 7), (6, 7)),
    ('row', 1), ('pencil', (2, 8), (6, 8)),
    ('flip', 4), ('flip', 8), ('row', -1),
    ('tile', 0), ('box', (0, 20), (23, 21)),
    ('pick', (4, 8), None), ('pencil', (10, 12), None),
    ('rect', (2, 5), (6, 8)), ('copy',), ('paste',), ('pencil', (12, 5), None),
    ('rect', (2, 5), (3, 6)), ('copy',), ('keep',),
    ('flip', 4), ('flip', 8), ('row', -1), ('tile', 1),
    ('scroll', 'x', 1), ('pencil', (127, 0), None),
    ('scroll', 'y', 1), ('pencil', (127, 127), None),
    ('scroll', 'x', 0), ('scroll', 'y', 0),
]
ATTRS = [
    ('attr', 1), ('box', (0, 20), (23, 21)),
    ('attr', 2), ('box', (8, 14), (8, 19)),
    ('attr', 4), ('box', (16, 15), (20, 19)),
    ('attr', None),
]
# the sprite's animations and hitbox (V810-V815), saved in ship2.ani
HITBOX = ((3, 2), (12, 13))
ANI = ['sprite 16 16 4 1', 'hitbox 3 2 10 12', 'anim walk 0 1 8 ping-pong', 'anim idle 0 0 8 loop']
# the GEOS icon (24 x 21, ink only)
MONO = [('rect', 16, (2, 2), (21, 18)), ('line', 16, (2, 18), (21, 2))]


def swatch(mode, v):
    """the palette's swatch for value v: icon 9 a row of 10 x 12, else 8 of 12 x 12"""
    if mode == 'icon':
        return PALX + (v % 9) * 10 + 5, PALY + (v // 9) * 12 + 6
    return PALX + (v % 8) * 12 + 6, PALY + (v // 8) * 12 + 6


def main():
    out = []
    f = [200]                   # the frame: the app up and drawn
    z = [32, 32]                # the part's size (the zoom fits it)

    def p(x, y, b, dt=3):
        out.append('P(%d, %d, %d, %d),' % (f[0], x, y, b))
        f[0] += dt

    def click(x, y, dt=10):
        p(x, y, 0)
        p(x, y, 1)
        p(x, y, 0, dt)

    def key(c, dt=10):
        out.append('K(%d, %d),' % (f[0], c))
        f[0] += dt

    def mods(m):
        out.append('M(%d, %d),' % (f[0], m))
        f[0] += 2

    def ctrl(c, dt=20):
        mods(CTRL)
        key(c, 4)
        mods(0)
        f[0] += dt

    def typ(s):
        for ch in s:
            key(ord(ch), 4)

    def wait(n):
        f[0] += n

    def shot(name):
        out.append('/* shot %s %d */' % (name, f[0]))
        if os.environ.get('PXCUT') == name:     # (debugging: the session ends here)
            raise Cut

    def menu(bar, i, dt=150):
        click(BAR[bar], 6, 40)
        click(BAR[bar] + 10, 22 + 16 * i, dt)

    def cell(x, y):
        w, h = z
        k = min(24, ES // max(w, h))
        return EX + (ES - w * k) // 2 + x * k + k // 2, EY + (ES - h * k) // 2 + y * k + k // 2

    def steps(mode, st):
        for s in st:
            if s[0] == 'undo':
                ctrl(CTRL_Z, 60)
                continue
            t, c, a, b = s
            click(*swatch(mode, c), dt=40)
            click(10, 16 + TOOL[t] * 19 + 9, dt=40)
            if b is None:
                click(*cell(*a), dt=80)
                continue
            p(*cell(*a), 0)
            p(*cell(*a), 1, 6)
            p(*cell(*b), 1, 6)
            p(*cell(*b), 0, 80)

    def save_as(name, default_len):
        menu('file', 5, 150)
        for _ in range(default_len):
            key(BACKSPACE, 3)
        typ(name)
        key(RETURN, 120)

    mo = [0, 0]                 # the map view's first cell shown
    attr = [False]              # attributes painted

    def mcell(x, y):
        return EX + (x - mo[0]) * 8 + 4, EY + (y - mo[1]) * 8 + 4

    def mdrag(a, b, t):
        p(*mcell(*a), 0)
        p(*mcell(*a), 1, 6)
        if b is not None:
            p(*mcell(*b), 1, 6)
        p(*mcell(*(b or a)), 0, 500 if t == 'fill' else 200)

    def msteps(st):
        for s in st:
            if s[0] == 'tile':
                click(PVX + s[1] % 8 * 8 + 4, PVY + s[1] // 8 * 8 + 4, dt=150)
            elif s[0] == 'flip':
                key(ord('h' if s[1] == 4 else 'v'), 80)
            elif s[0] == 'row':
                menu('view', 4 if s[1] > 0 else 5, 400)
            elif s[0] == 'copy':
                ctrl(ord('C') & 0x1F, 60)
            elif s[0] == 'paste':
                ctrl(ord('V') & 0x1F, 60)
            elif s[0] == 'keep':
                key(ord('k'), 60)
            elif s[0] == 'attr':
                if (s[1] is None) == attr[0]:   # (A: attributes painted, or tiles)
                    key(ord('a'), 400)
                    attr[0] = not attr[0]
                if s[1] is not None:
                    click(*swatch('tile', s[1]), dt=80)
            elif s[0] == 'scroll':
                n = 128 - 24 if s[2] else 0
                if s[1] == 'x':
                    click(EX + (ES - 1 if s[2] else 0), 211, dt=400)
                    mo[0] = n
                else:
                    click(217, EY + (ES - 1 if s[2] else 0), dt=400)
                    mo[1] = n
            else:
                click(10, 16 + TOOL[s[0]] * 19 + 9, dt=80)
                mdrag(s[1], s[2], s[0])

    try:
        session(shot, steps, menu, key, typ, ctrl, mods, wait, click, save_as, z, msteps, p)
    except Cut:
        f[0] += 60
    out.append('END(%d)' % f[0])
    open(sys.argv[1], 'w').write('\n'.join(out) + '\n')


class Cut(Exception):
    pass


def session(shot, steps, menu, key, typ, ctrl, mods, wait, click, save_as, z, msteps, p):
    # ---------------------------------------------------------- icons
    shot('start')
    steps('icon', ICON)
    menu('edit', 12, 200)               # Small icon from large (to the small part)
    key(ord('.'), 120)                  # next: the GEOS icon
    z[:] = [24, 21]
    steps('icon', MONO)
    shot('icon')
    save_as('', 0)                      # icon.txt (offered), small.txt, icon.pbm
    menu('file', 9, 150)                # Icons to a program: Target.cvt
    key(ord('T'), 6)
    key(RETURN, 250)
    key(RETURN, 60)                     # (the message)
    menu('file', 10, 150)               # Icons from a program: Target.cvt again
    key(ord('T'), 6)
    key(RETURN, 250)
    save_as('back.txt', 8)              # back.txt, back-small.txt, back.pbm
    # ---------------------------------------------------------- a sprite
    menu('file', 1, 200)                # New sprite: 16 x 16, 16 colours
    z[:] = [16, 16]
    steps('sprite', SPRITE)
    click(*swatch('sprite', 14), dt=40)
    click(RGBX + 15 * 5 + 2, RGBY + 2, dt=60)   # its red: 15
    menu('frame', 3, 200)               # Duplicate
    key(ord('h'), 120)                  # flipped across
    key(ord('t'), 120)                  # turned right
    menu('edit', 9, 150)                # Shift right (round)
    shot('sprite')
    save_as('ship.spr', 10)             # ship.spr, ship.pal
    menu('file', 7, 150)                # Export as C: ship.c (V832: the document's name offered)
    key(RETURN, 200)
    menu('file', 8, 150)                # Export as BASIC: ship.bas
    key(RETURN, 200)
    key(ord(' '), 200)                  # the animation played
    shot('playing')
    key(ord(' '), 60)
    # ---------------------------------------------------------- tiles
    menu('file', 2, 200)                # New tiles: 4 of 8 x 8, 16 colours
    z[:] = [8, 8]
    steps('tile', TILE0)
    key(ord('.'), 120)
    steps('tile', TILE1)
    click(PVX + 4, PVY + 4, dt=80)      # the map's first cell: tile 1
    click(PVX + 8 * 3 + 4, PVY + 8 + 4, dt=80)   # (3, 1): tile 1
    shot('tiles')
    save_as('land.til', 9)              # land.til, land.pal, land.map
    # ---------------------------------------------------------- opened again
    mods(CTRL)
    key(ord('O') & 0x1F, 4)
    mods(0)
    wait(150)
    key(ord('s'), 20)                   # (a letter: the next name with it: ship.pal, ship.spr)
    key(ord('s'), 20)
    key(RETURN, 250)
    shot('opened')
    save_as('ship2.spr', 8)
    # ---------------------------------------------------------- animations
    z[:] = [16, 16]
    key(ord('.'), 120)                  # frame 1, the onion skin: frame 0 under it
    key(ord('o'), 120)
    menu('image', 12, 150)              # Draw the hitbox (a message first)
    key(RETURN, 120)
    steps('sprite', [('rect', 0) + HITBOX])
    shot('onion')
    key(ord(','), 120)
    menu('frame', 10, 150)              # New animation: walk (offered), frames 0-1
    key(RETURN, 120)
    key(ord('.'), 120)
    menu('frame', 12, 150)              # Animation ends here
    key(ord(','), 120)
    menu('frame', 10, 150)              # idle: frame 0
    key(RETURN, 120)
    key(ord('n'), 60)                   # walk again: played ping-pong
    menu('frame', 13, 150)
    key(ord('o'), 60)                   # (the onion skin: both, then off)
    key(ord('o'), 120)
    menu('view', 4, 400)                # Palette row up: row 1 (V830: land.til opens on row 0)
    ctrl(ord('S') & 0x1F, 250)          # ship2.spr, ship2.pal, ship2.ani
    # ---------------------------------------------------------- the map
    mods(CTRL)
    key(ord('O') & 0x1F, 4)
    mods(0)
    wait(150)
    for _ in range(3):                  # land.map, land.pal, land.til
        key(ord('l'), 20)
    key(RETURN, 300)
    shot('tilesopen')                   # (V830) on row 0, not ship2's row 1
    z[:] = [8, 8]
    key(ord('.'), 80)
    key(ord('.'), 80)
    steps('tile', TILE2)
    key(ord('m'), 400)                  # the map view
    for i in (8, 8, 9, 9):              # Map width, height: 64, 128
        menu('view', i, 400)
    msteps(MAP)
    shot('map')
    msteps(ATTRS)                       # (shown over the map: View > Show attributes on)
    shot('attrs')
    save_as('world.til', 8)             # world.til, .pal, .map, .att, .mhd, .mtl
    wait(600)
    menu('file', 7, 150)                # Export as C: world.c (V832: offered)
    key(RETURN, 2000)
    menu('file', 8, 150)                # Export as BASIC: world.bas (offered)
    key(RETURN, 3000)
    # ---------------------------------------------------------- Try it
    shot('pretry')
    key(F5, 400)                        # with ship2.spr (saved last)
    key(RIGHT, 20)
    key(RIGHT, 40)
    shot('tryit')
    key(ord('g'), 400)                  # gravity: down to the solid floor
    key(ESC, 300)
    shot('posttry')
    # ---------------------------------------------------------- the animations opened again
    mods(CTRL)
    key(ord('O') & 0x1F, 4)
    mods(0)
    wait(150)
    for _ in range(4):                  # ship.pal, ship.spr, ship2.pal, ship2.spr
        key(ord('s'), 20)
    key(RETURN, 250)
    save_as('hero.spr', 9)              # hero.ani: ship2.ani's lines
    menu('file', 7, 150)                # Export as C: hero.c (offered), the hitbox and animations too
    key(RETURN, 200)
    # ---------------------------------------------------------- an old map
    mods(CTRL)                          # (V804: old.til, old.map of 1.0.7's preview, no .mhd;
    key(ord('O') & 0x1F, 4)             # the gate writes them)
    mods(0)
    wait(150)
    key(ord('o'), 20)                   # old.map, old.til
    key(ord('o'), 20)
    key(RETURN, 300)
    save_as('old2.til', 7)              # old2.map: 32 x 32, old.map's entries at the top left
    # ---------------------------------------------------------- not saved
    wait(200)
    z[:] = [8, 8]                       # (old2.til shown)
    steps('tile', [('pencil', 3, (0, 7), (3, 7))])
    ctrl(ord('Q') & 0x1F, 150)          # Quit: the changes asked about
    shot('asksave')
    key(ESC, 80)                        # (Cancel: it goes on)


if __name__ == '__main__':
    main()
