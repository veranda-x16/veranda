#!/usr/bin/env python3
"""gate pixel (DECISIONS V740-V749): Pixel Editor's session checked.

The steps of tests/pixel_script.py drawn again here (the editor's
line, rectangle, fill and pencil), and the files the session left
compared with them byte for byte:

  icon.txt     the 32 x 32 icon in tools/mkicons3.py's format (read by
               mkicons3.read: the same grid)
  small.txt    mkicons3.reduce of it (Edit > Small icon from large)
  icon.pbm     the GEOS icon, 24 x 21
  Target.cvt   what vpack.add_icon3 makes of the program as it was, with
               those two icons (and the GEOS icon in its info block)
  back.*       the icons read back from Target.cvt, saved again: the same
  ship.spr     two frames of 16 x 16 at 4 bpp, the second flipped across,
               turned right and shifted right a pixel
  ship.pal     the VERA's palette, entry 14's red at 15 (512 bytes)
  ship.c       the C export: the frames' bytes, the palette's row (V832:
               the name offered from ship.spr's, not data.c)
  ship.bas     the BASIC export: DATA lines of the same bytes
  land.til     four 8 x 8 tiles at 4 bpp; land.map the map (32 x 32
               entries, land.mhd its size), land.att its attributes
  ship2.*      ship.spr opened again and saved: the same bytes; ship2.ani
               its animations and hitbox (V810-V815)
  world.*      land.til opened, a tile drawn, the map made 128 x 128 and
               painted (fill, flips, palette rows, a block, the eyedropper,
               copy and paste, cells at the far ends), its attributes,
               a metatile (V800-V806): .til .map .att .mhd .mtl, and the
               exports world.c and world.bas with the map and attributes
  hero.*       ship2.spr opened again, saved as hero.spr: hero.ani the
               same lines (the animations read back); hero.c their export

  old2.*       old.til and old.map (1.0.7's preview: 8 x 8 entries, no
               .mhd; check_pixel.py --old writes them) opened, saved again

usage: check_pixel.py <run dir> <the program's CVT before>
       check_pixel.py --old <dir>
"""
import os
import re
import sys

TOP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
sys.path.insert(0, os.path.join(TOP, 'tools'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkicons3                 # noqa: E402
import vpack                    # noqa: E402
import pixel_script as S        # noqa: E402

K = 16                          # an icon's ink (the editor's value)
VERA = [0x000, 0xFFF, 0x800, 0xAFE, 0xC4C, 0x0C5, 0x00A, 0xEE7, 0xD85, 0x640, 0xF77, 0x333, 0x777, 0xAF6, 0x08F, 0xBBB]

fails = []


def ok(what):
    print('ok    ' + what)


def bad(what):
    print('FAIL  ' + what)
    fails.append(what)


# ------------------------------------------------------------ the drawing
class Frame:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.p = [[0] * w for _ in range(h)]

    def pset(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.p[y][x] = c

    def line(self, x0, y0, x1, y1, c):          # main.c line_to
        dx, dy = abs(x1 - x0), -abs(y1 - y0)
        sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
        e = dx + dy
        while True:
            self.pset(x0, y0, c)
            if x0 == x1 and y0 == y1:
                break
            e2 = 2 * e
            if e2 >= dy:
                e += dy
                x0 += sx
            if e2 <= dx:
                e += dx
                y0 += sy

    def rect(self, a, b, c, filled):
        l, r = sorted((a[0], b[0]))
        t, bo = sorted((a[1], b[1]))
        for y in range(t, bo + 1):
            for x in range(l, r + 1):
                if filled or y in (t, bo) or x in (l, r):
                    self.pset(x, y, c)

    def fill(self, x, y, c):                    # 4-connected
        old = self.p[y][x]
        if old == c:
            return
        todo = [(x, y)]
        while todo:
            u, v = todo.pop()
            if 0 <= u < self.w and 0 <= v < self.h and self.p[v][u] == old:
                self.p[v][u] = c
                todo += [(u + 1, v), (u - 1, v), (u, v + 1), (u, v - 1)]

    def copy(self):
        f = Frame(self.w, self.h)
        f.p = [r[:] for r in self.p]
        return f


def draw(f, steps):
    hist = []
    for s in steps:
        if s[0] == 'undo':
            f.p = hist.pop()
            continue
        hist.append([r[:] for r in f.p])
        t, c, a, b = s
        if t == 'fill':
            f.fill(a[0], a[1], c)
        elif t in ('line', 'pencil'):
            f.line(a[0], a[1], b[0], b[1], c)
        elif t in ('rect', 'box'):
            f.rect(a, b, c, t == 'box')
    return f


def flip(f):
    g = f.copy()
    g.p = [r[::-1] for r in f.p]
    return g


def turn(f):                                    # right (clockwise)
    g = f.copy()
    g.p = [[f.p[f.w - 1 - x][y] for x in range(f.w)] for y in range(f.h)]
    return g


def shift_right(f):                             # round
    g = f.copy()
    g.p = [r[-1:] + r[:-1] for r in f.p]
    return g


def packed(frames, bpp):
    out = bytearray()
    for f in frames:
        for row in f.p:
            for x in range(0, f.w, 8 // bpp):
                b = 0
                for i in range(8 // bpp):
                    b = b << bpp | row[x + i]
                out.append(b)
    return bytes(out)


def grid_of(f):
    """the editor's values as mkicons3's grid (0, 'K', 1-15)"""
    return [['K' if v == K else v for v in r] for r in f.p]


def mono_bytes(f):
    out = bytearray()
    for r in f.p:
        for x in range(0, 24, 8):
            b = 0
            for i in range(8):
                b = b << 1 | (1 if r[x + i] else 0)
            out.append(b)
    return bytes(out)


def read_pbm(path):
    t = [ln for ln in open(path).read().split('\n') if ln and not ln.startswith('#')]
    if t[0] != 'P1' or t[1].split() != ['24', '21']:
        return None
    bits = ''.join(t[2:]).replace(' ', '')
    return [[1 if bits[y * 24 + x] == '1' else 0 for x in range(24)] for y in range(21)]


def world():
    """the map S.MAP and S.ATTRS paint: (cells [y][x] = (byte 0, byte 1), attributes [y][x], metatiles)"""
    w, h = S.WORLD
    m = [[(0, 0)] * w for _ in range(h)]
    a = [[0] * w for _ in range(h)]
    m[0][0] = m[1][3] = (1, 0)
    tile, flip, row, block, clip, meta, sel = 0, 0, 0, None, None, [], None
    attr = None
    for s in S.MAP + S.ATTRS:
        k = s[0]
        if k == 'tile':
            tile, block = s[1], None
        elif k == 'flip':
            flip ^= s[1]
        elif k == 'row':
            row = (row + s[1]) & 15
        elif k == 'attr':
            attr = s[1]
        elif k == 'copy':
            x0, y0, x1, y1 = sel
            clip = [[m[y][x] for x in range(x0, x1 + 1)] for y in range(y0, y1 + 1)]
        elif k == 'paste':
            block = clip
        elif k == 'keep':
            meta += [b for r in clip for e in r for b in e]
        elif k == 'pick':
            x, y = s[1]
            tile, flip, row, block = m[y][x][0], m[y][x][1] & 12, m[y][x][1] >> 4, None
        elif k == 'fill':
            x, y = s[1]
            old, new = m[y][x], (tile, row << 4 | flip)
            todo = [(x, y)]
            while todo:
                u, v = todo.pop()
                if 0 <= u < w and 0 <= v < h and m[v][u] == old:
                    m[v][u] = new
                    todo += [(u + 1, v), (u - 1, v), (u, v + 1), (u, v - 1)]
        elif k == 'rect':
            (x0, y0), (x1, y1) = s[1], s[2]
            sel = (min(x0, x1), min(y0, y1), max(x0, x1), max(y0, y1))
        elif k in ('pencil', 'box'):
            (x0, y0), (x1, y1) = s[1], s[2] or s[1]
            if block is not None and attr is None:
                for j, r in enumerate(block):
                    for i, e in enumerate(r):
                        m[y0 + j][x0 + i] = e
                continue
            for y in range(min(y0, y1), max(y0, y1) + 1):
                for x in range(min(x0, x1), max(x0, x1) + 1):
                    if k == 'box' or y0 == y1 or x0 == x1:
                        if attr is None:
                            m[y][x] = (tile, row << 4 | flip)
                        else:
                            a[y][x] = attr
    return m, a, bytes(meta)


def old_til():
    """(V804) the gate's old.til: 4 tiles of 8 x 8 at 4 bpp, tile i all colour i + 1"""
    return bytes(sum(([(i + 1) * 0x11] * 32 for i in range(4)), []))


def old_map():
    """the gate's old.map: Pixel Editor 1.0.7's 64 x 64 pixel preview, 8 x 8 entries"""
    return bytes(sum(([k % 4, (k % 3) << 4] for k in range(64)), []))


def c_arrays(c):
    """a C export's arrays: {name: bytes}, and their sizes as declared"""
    arrs = re.findall(rb'const unsigned char (\w+)\[(\d+)\] = \{([^}]*)\}', c)
    return ({n.decode(): bytes(int(v, 16) for v in re.findall(rb'0x([0-9A-Fa-f]{2})', a)) for n, _, a in arrs},
            {n.decode(): int(k) for n, k, _ in arrs})


def bas_data(b):
    """a BASIC export's DATA bytes; its lines in order and short"""
    lines = b.decode('latin-1').split('\n')
    nums = [int(ln.split()[0]) for ln in lines if ln.strip()]
    dl = [ln for ln in lines if re.match(r'\d+ DATA ', ln)]
    data = bytes(int(v) for ln in dl for v in ln.split(' DATA ', 1)[1].split(','))
    return data, nums == sorted(nums) and len(set(nums)) == len(nums) and all(len(ln) <= 80 for ln in lines), len(dl)


def get(run, name):
    p = os.path.join(run, name)
    if not os.path.exists(p):
        bad('%s: not written' % name)
        return None
    return open(p, 'rb').read()


def main():
    if sys.argv[1] == '--old':
        open(os.path.join(sys.argv[2], 'old.til'), 'wb').write(old_til())
        open(os.path.join(sys.argv[2], 'old.map'), 'wb').write(old_map())
        return
    run, orig = sys.argv[1], sys.argv[2]

    # icons
    large = draw(Frame(32, 32), S.ICON)
    small_ref = mkicons3.reduce(grid_of(large))
    mono = draw(Frame(24, 21), S.MONO)
    try:
        ics = mkicons3.read(os.path.join(run, 'icon.txt'))
        if len(ics) == 1 and ics[0][2] == grid_of(large):
            ok('icon.txt: the 32 x 32 icon drawn (box, frame, line, fill, two strokes, one undone), mkicons3.read gives it back')
        else:
            bad('icon.txt: not the icon drawn')
        sm = mkicons3.read(os.path.join(run, 'small.txt'))
        if len(sm) == 1 and sm[0][2] == small_ref:
            ok('small.txt: Small icon from large = mkicons3.reduce of the large one (16 x 16)')
        else:
            bad('small.txt: not mkicons3.reduce of the icon')
    except (OSError, ValueError) as e:
        bad('the icon sources: %s' % e)
    pbm = read_pbm(os.path.join(run, 'icon.pbm')) if os.path.exists(os.path.join(run, 'icon.pbm')) else None
    if pbm == [[1 if v else 0 for v in r] for r in mono.p]:
        ok('icon.pbm: the GEOS icon drawn (24 x 21, P1)')
    else:
        bad('icon.pbm: not the GEOS icon drawn')

    # the program's icons: vpack's bytes
    want = bytearray(open(orig, 'rb').read())
    want[254:257] = bytes([3, 21, 0xBF])
    want[257:320] = mono_bytes(mono)
    i3 = mkicons3.pack(grid_of(large))[0]
    i16 = mkicons3.pack(small_ref)[0]
    want = vpack.add_icon3(bytes(want), i3, i16)
    got = get(run, 'Target.cvt')
    if got is not None:
        if got == want:
            p = vpack.parse(got)
            ok('Target.cvt: the bytes of vpack.add_icon3 (icon3 %d bytes, icon16 %d, flags $%02X, I3 at %d) and the GEOS icon in its info block'
               % (len(i3), len(i16), got[254 + 141], int.from_bytes(got[227:230], 'little')))
            del p
        else:
            n = next((i for i in range(min(len(got), len(want))) if got[i] != want[i]), min(len(got), len(want)))
            bad('Target.cvt: not vpack.add_icon3\'s bytes (%d and %d bytes, first difference at %d)' % (len(got), len(want), n))
    for a, b in (('icon.txt', 'back.txt'), ('small.txt', 'back-small.txt')):
        x, y = get(run, a), get(run, b)
        if x is not None and y is not None:
            if re.sub(rb'\nicon [^\n]*\n', b'\n', x) == re.sub(rb'\nicon [^\n]*\n', b'\n', y):
                ok('%s: the icon read back from Target.cvt, as %s (its name line apart)' % (b, a))
            else:
                bad('%s: not %s' % (b, a))
    if get(run, 'icon.pbm') is not None and get(run, 'back.pbm') == get(run, 'icon.pbm'):
        ok('back.pbm: the GEOS icon read back from Target.cvt\'s info block')
    else:
        bad('back.pbm: not icon.pbm')

    # the sprite
    f0 = draw(Frame(16, 16), S.SPRITE)
    spr = packed([f0, shift_right(turn(flip(f0)))], 4)
    pal = VERA[:]
    pal[14] = (pal[14] & 0x0FF) | 0xF00
    got = get(run, 'ship.spr')
    if got == spr:
        ok('ship.spr: 2 frames of 16 x 16 at 4 bpp (the second duplicated, flipped across, turned right, shifted right): %d bytes' % len(spr))
    elif got is not None:
        bad('ship.spr: not the frames drawn (%d bytes)' % len(got))
    p = get(run, 'ship.pal')
    if p is not None and len(p) == 512 and [p[2 * i] | p[2 * i + 1] << 8 for i in range(16)] == pal:
        ok('ship.pal: 256 VERA entries (512 bytes), row 0 the VERA\'s colours with entry 14\'s red set to 15')
    else:
        bad('ship.pal: not the palette')
    c = get(run, 'ship.c')
    if c is not None:
        arrs = re.findall(rb'const unsigned char (\w+)\[(\d+)\] = \{([^}]*)\}', c)
        vals = [bytes(int(v, 16) for v in re.findall(rb'0x([0-9A-Fa-f]{2})', a[2])) for a in arrs]
        if len(arrs) == 2 and arrs[0][0] == b'ship' and vals[0] == spr and int(arrs[0][1]) == len(spr) and vals[1] == p[:32]:
            ok('ship.c (the name offered): %s[%d] the frames\' bytes, %s[%d] the palette\'s row (cc65)'
               % (arrs[0][0].decode(), len(spr), arrs[1][0].decode(), len(vals[1])))
        else:
            bad('ship.c: not ship[] with the frames and the palette')
    b = get(run, 'ship.bas')
    if b is not None:
        lines = b.decode('latin-1').split('\n')
        nums = [int(ln.split()[0]) for ln in lines if ln.strip()]
        dl = [ln for ln in lines if re.match(r'\d+ DATA ', ln)]
        data = [int(v) for ln in dl for v in ln.split(' DATA ', 1)[1].split(',')]
        if bytes(data) == spr + p[:32] and nums == sorted(nums) and all(len(ln) <= 80 for ln in lines):
            ok('ship.bas (the name offered): %d DATA lines (from line 1000) of the frames\' bytes and the palette\'s row' % len(dl))
        else:
            bad('ship.bas: not the bytes in DATA lines')

    # tiles
    t0 = draw(Frame(8, 8), S.TILE0)
    t1 = draw(Frame(8, 8), S.TILE1)
    til = packed([t0, t1, Frame(8, 8), Frame(8, 8)], 4)
    if get(run, 'land.til') == til:
        ok('land.til: 4 tiles of 8 x 8 at 4 bpp (two drawn): %d bytes' % len(til))
    else:
        bad('land.til: not the tiles drawn')
    m = bytearray(32 * 32 * 2)
    m[0] = m[(1 * 32 + 3) * 2] = 1
    mhd = get(run, 'land.mhd')
    if get(run, 'land.map') == bytes(m) and get(run, 'land.att') == bytes(32 * 32) \
            and mhd is not None and b'\nmap 32 32\ntiles 8 8 4\n' in mhd:
        ok('land.map: 32 x 32 entries of VERA\'s 2 bytes, two cells set to tile 1 (land.mhd: map 32 32, tiles 8 8 4; land.att 1024 bytes of 0)')
    else:
        bad('land.map, .att, .mhd: not the map')
    if get(run, 'land.pal') == p:
        ok('land.pal: the palette as it was')
    else:
        bad('land.pal: not the palette')

    # opened again
    if get(run, 'ship2.spr') == spr and get(run, 'ship2.pal') == p and not os.path.exists(os.path.join(run, 'ship2.map')):
        ok('ship.spr opened again (with ship.pal) and saved as ship2.spr: the same bytes')
    else:
        bad('ship2.spr or ship2.pal: not ship.spr\'s bytes again')

    # the animations (V810-V815)
    ani = get(run, 'ship2.ani')
    lines = [ln for ln in (ani or b'').decode('latin-1').split('\n') if ln and not ln.startswith('#')]
    if lines == S.ANI:
        ok('ship2.ani: %s' % '; '.join(lines))
    else:
        bad('ship2.ani: %r, not %r' % (lines, S.ANI))
    if ani is not None and get(run, 'hero.ani') == ani and get(run, 'hero.spr') == spr:
        ok('hero.ani: ship2.spr opened again (its .ani read) and saved as hero.spr: the same lines')
    else:
        bad('hero.ani or hero.spr: not ship2\'s again')
    c = get(run, 'hero.c')
    if c is not None:
        v, n = c_arrays(c)
        if v.get('hero') == spr and v.get('hero_hitbox') == bytes([3, 2, 10, 12]) \
                and v.get('hero_anim') == bytes([0, 1, 8, 1, 0, 0, 8, 0]) and n.get('hero_anim') == 8:
            ok('hero.c: hero_hitbox[4] (3, 2, 10, 12) and hero_anim[8] (walk 0-1 8 fps ping-pong, idle 0 8 fps loop) after the frames')
        else:
            bad('hero.c: not the hitbox and animations (%s)' % sorted(v))

    # the map (V800-V806)
    wm, wa, meta = world()
    w, h = S.WORLD
    want = bytes(b for r in wm for e in r for b in e)
    att = bytes(b for r in wa for b in r)
    got = get(run, 'world.map')
    if got == want:
        flips = sorted({e[1] for r in wm for e in r})
        ok('world.map: %d x %d cells (%d bytes): the fill, flips and palette rows (byte 1: %s), the block, the far corners'
           % (w, h, len(got), ' '.join('$%02X' % f for f in flips)))
    elif got is not None:
        n = next((i for i in range(min(len(got), len(want))) if got[i] != want[i]), -1)
        bad('world.map: not the map painted (%d bytes, first difference at cell %d, %d)' % (len(got), n // 2 % w, n // 2 // w))
    got = get(run, 'world.att')
    if got == att:
        ok('world.att: %d bytes, the solid floor, the ladder, the water' % len(att))
    elif got is not None:
        bad('world.att: not the attributes painted')
    mhd = get(run, 'world.mhd')
    if mhd is not None and b'\nmap 128 128\ntiles 8 8 4\nattribute 0 empty\nattribute 1 solid\nattribute 2 ladder\n' in mhd:
        ok('world.mhd: map 128 128, tiles 8 8 4, the attributes\' names')
    else:
        bad('world.mhd: not the map\'s size and names')
    if get(run, 'world.mtl') == meta:
        ok('world.mtl: a metatile, 2 x 2 cells (%s)' % meta.hex(' '))
    else:
        bad('world.mtl: not the metatile kept')
    t2 = draw(Frame(8, 8), S.TILE2)
    wt = packed([t0, t1, t2, Frame(8, 8)], 4)
    if get(run, 'world.til') == wt:
        ok('world.til: land.til\'s tiles with tile 2 drawn')
    else:
        bad('world.til: not the tiles')
    c = get(run, 'world.c')
    if c is not None:
        v, n = c_arrays(c)
        if v.get('world') == wt and v.get('world_map') == want and v.get('world_att') == att \
                and v.get('world_meta') == meta and b'world_map_w = 128, world_map_h = 128' in c:
            ok('world.c: world[%d], world_pal, world_map[%d], world_att[%d], world_meta[%d]' % (len(wt), len(want), len(att), len(meta)))
        else:
            bad('world.c: not the tiles, map, attributes and metatile (%s)' % sorted(v))
    b = get(run, 'world.bas')
    if b is not None:
        data, fine, nl = bas_data(b)
        if data == wt + p[:32] + want + att + meta and fine and b'REM THEN THE MAP: 128 X 128' in b:
            ok('world.bas: %d DATA lines: the tiles, the palette\'s row, the map, the attributes, the metatile' % nl)
        else:
            bad('world.bas: not the bytes in DATA lines (%d bytes)' % len(data))

    # an old map (V804): 1.0.7's preview of 8 x 8 entries, no .mhd
    om, ot = old_map(), old_til()
    want = bytearray(32 * 32 * 2)
    for y in range(8):
        want[y * 64:y * 64 + 16] = om[y * 16:y * 16 + 16]
    mhd = get(run, 'old2.mhd')
    if get(run, 'old2.til') == ot and get(run, 'old2.map') == bytes(want) and mhd is not None and b'\nmap 32 32\n' in mhd:
        ok('old.map (64 x 64 pixels: 8 x 8 entries, no .mhd) opened and saved as old2: a 32 x 32 map with its entries at the top left')
    else:
        bad('old2.map: not old.map\'s entries in a 32 x 32 map')

    if fails:
        sys.exit(1)


if __name__ == '__main__':
    main()
