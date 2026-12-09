#!/usr/bin/env python3
"""gates hooks (part 3) and composer (DECISIONS V667): the pointer after a
program quits.

usage: check_ptrexit.py <dump.bin> <reference dump.bin> <run.gif | -> <out.png | ->

The dumps: x16emu's -dump V at the end of the desktop the program quit to
(gate hooks: PtrB after tests/ptrexit_app.s's PtrA spoilt the pointer;
gate composer: the test desktop after Composer's wav session). Against the
reference (the clean run's, PtrA -D CLEAN; Composer's main session's):
sprite 0's mode, size and palette offset (bytes 1, 7) the same, its
address one of the pointer's 11 shapes, its z-depth on; sprites 1-7 off
(z-depth 0); the pointer's pictures (sprite 0's slot from PTR_SLOT_OFFSET,
11 shapes of 128 bytes) and palette entries 17-20 the same. The GIF (gate
hooks): recorded from PtrA's last frame to PtrB's end, its first two
frames left out (the one the recorder starts in, PtrA's, and the one the
quit falls in, drawn line by line while the kernel puts the pointer back),
the screen white but for the pointer: no frame with more than 128 dark
pixels (grey level under 50; the arrow has about 40, the busy hourglass
about 70, a 16 x 16 blob 256). out.png: the darkest frame's pointer,
enlarged. MIT licence (LICENSE)."""
import sys

SPRITES, SLOT_OFF, SHAPES = 0x16C00, 512, 11
PAL, ATTR = 0x1FA00, 0x1FC00


def vram(path):
    d = open(path, 'rb').read()
    d = d[len(d) - 132878:]                  # x16emu's VRAM section (tools/vram2png.py)
    return d[:131072], d[131072 + 256:131072 + 256 + 512]


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    (v, pal), (rv, rpal) = vram(sys.argv[1]), vram(sys.argv[2])
    bad = []
    a, ra = v[ATTR:ATTR + 8], rv[ATTR:ATTR + 8]
    # (byte 0: one of the 11 shapes, the arrow or the busy hourglass's
    # frame of the moment: PtrB has no main loop)
    shapes = [((SPRITES + SLOT_OFF + 128 * i) >> 5) & 255 for i in range(SHAPES)]
    if a[0] not in shapes or (a[1], a[7]) != (ra[1], ra[7]):
        bad.append('sprite 0 bytes 0, 1, 7 %02X %02X %02X, not a shape, %02X %02X'
                   % (a[0], a[1], a[7], ra[1], ra[7]))
    if a[6] & 0x0C == 0:
        bad.append('sprite 0 off')
    on = [n for n in range(1, 8) if v[ATTR + 8 * n + 6] & 0x0C]
    if on:
        bad.append('sprites %s on' % on)
    p0 = SPRITES + SLOT_OFF
    pics = v[p0:p0 + 128 * SHAPES]
    if pics != rv[p0:p0 + 128 * SHAPES]:
        diff = [i // 128 for i in range(len(pics)) if pics[i] != rv[p0 + i]]
        bad.append('the pointer\'s pictures differ (shapes %s)' % sorted(set(diff)))
    if pal[34:42] != rpal[34:42]:
        bad.append('palette entries 17-20 %s, not %s' % (pal[34:42].hex(), rpal[34:42].hex()))
    frames = ''
    if sys.argv[3] != '-':
        worst, wn, n = frames_check(sys.argv[3], sys.argv[4], bad)
        frames = '; %d frames after the quit, the darkest %d dark pixels (frame %d)' % (n - 2, worst, wn)
    if bad:
        print('FAIL  the pointer after the quit: ' + '; '.join(bad))
        sys.exit(1)
    print('ok    the pointer after the quit: sprite 0 a pointer shape (%02X %02X .. %02X), its 11 pictures '
          'and palette entries 17-20 as the reference\'s, sprites 1-7 off%s' % (a[0], a[1], a[7], frames))


def frames_check(gif, out, bad):
    from PIL import Image
    im = Image.open(gif)
    worst, wn, wf, n = -1, None, None, 0
    try:
        while True:
            im.seek(n)
            if n >= 2:
                f = im.convert('RGB')
                k = sum(f.convert('L').histogram()[:50])
                if k > worst:
                    worst, wn, wf = k, n, f
            n += 1
    except EOFError:
        pass
    if n < 30:
        bad.append('only %d frames recorded' % n)
    elif worst > 128:
        bad.append('frame %d of %d: %d dark pixels (a blob)' % (wn, n, worst))
    if wf is not None:
        x, y = 0, 0
        bb = wf.convert('L').point(lambda c: 255 if c < 50 else 0).getbbox()
        if bb:
            x, y = max(0, bb[0] - 16), max(0, bb[1] - 16)
        wf.crop((x, y, x + 96, y + 96)).resize((384, 384), Image.NEAREST).save(out)
    return worst, wn, n

if __name__ == '__main__':
    main()
