#!/usr/bin/env python3
"""gate pictures (DECISIONS V310): Veranda Pictures' scripted session, written
as tests/pictures_script.h for tests/pictures_play.c. STEPS is also what
tests/check_pictures.py replays on its model.

The folder is tests/pictures_fixture.py's (FILES, in name order); the
session starts as the desktop starts it with DOC (ST_LD_DATA), then each
step's key is typed (the ROM's keyboard queue) once the step before is done
(20 frames after it), and each step's screen is written to SHOTnn.RAW.
WAIT: 200 frames and no key (the bars hide after 180). The last key, Esc,
quits (the test build then ends the emulator with a dump).

usage: pictures_script.py <out.h>
"""
import sys

SPACE, RIGHT, LEFT, BACKSPACE, TAB, ESC = 0x20, 0x1D, 0x9D, 0x14, 0x09, 0x1B
UP, DOWN = 0x91, 0x11
Z = ord('z')
WAIT = 0xF0
DOC = 'Bay at dusk.bmp'

# (the key, what the step's screen is: the picture's index in the folder,
# the bars on, the dithering chosen; 'same' for a key that only measures)
STEPS = [
    (SPACE, 'next'), (RIGHT, 'next'), (SPACE, 'next'), (TAB, 'bars'), (TAB, 'bars'),
    (ord('d'), 'dither'), (ord('d'), 'dither'), (ord('d'), 'dither'),
    (SPACE, 'next'), (SPACE, 'next'), (SPACE, 'next'), (ord('r'), 'same'), (WAIT, 'idle'),
    (SPACE, 'next'), (SPACE, 'next'), (SPACE, 'next'), (SPACE, 'next'), (SPACE, 'next'), (SPACE, 'next'),
    (BACKSPACE, 'prev'), (LEFT, 'prev'),
    # (V451) zoom and pan: Tower.bmp (RLE8) at 100 %, down, 200 %, the fit
    (Z, 'zoom'), (DOWN, 'pan'), (Z, 'zoom'), (Z, 'zoom'),
    # Zebra wide.gif at 100 % (a window of its 1200 x 320), right
    (SPACE, 'next'), (Z, 'zoom'), (RIGHT, 'pan'),
    # round to Harbour.jpg: 100 % (decoded at its size, the IDCT of the
    # window's blocks alone), right, 200 %, the fit
    (SPACE, 'next'), (SPACE, 'next'), (SPACE, 'next'), (SPACE, 'next'), (SPACE, 'next'), (SPACE, 'next'),
    (Z, 'zoom'), (RIGHT, 'pan'), (Z, 'zoom'), (Z, 'zoom'),
    # Kite.png (Adam7) at 100 % (smaller than its fit), Map.png (alpha) at 200 %
    (SPACE, 'next'), (Z, 'zoom'), (SPACE, 'next'), (SPACE, 'next'), (Z, 'zoom'),
    # (V453) Old film.jpg, progressive: its first scan; Portrait.jpg (turned) at 100 %, down
    (SPACE, 'next'), (SPACE, 'next'), (Z, 'zoom'), (DOWN, 'pan'),
    # (V452) its info (EXIF's camera and date) over the picture, closed
    (ord('i'), 'info'), (ord('i'), 'info'),
    # (V456) saved as a Veranda picture (the Save dialog: Return), Portrait.cvt;
    # (V645) and again: the file is there, asked (Replace the file?), Y
    (ord('s'), 'save'), (ord('s'), 'save'),
    # (V454) Zoetrope.gif played a frame at a time (.): its 5 frames, the first again
    (SPACE, 'next'), (SPACE, 'next'), (SPACE, 'next'),
    (ord('.'), 'frame'), (ord('.'), 'frame'), (ord('.'), 'frame'), (ord('.'), 'frame'), (ord('.'), 'frame'),
    (ord('.'), 'frame'),
    # (V457) its wallpaper (decoded again: the store), the file the model's
    (ord('w'), 'wall'),
    # (V458) the filmstrip: its slots (quick copies' thumbnails, decoded ones),
    # the frame left three times, a fourth scrolls it; Return opens Old film.jpg
    (ord('f'), 'strip'), (LEFT, 'strip'), (LEFT, 'strip'), (LEFT, 'strip'), (LEFT, 'strip'), (0x0D, 'stripgo'),
]


if __import__('os').environ.get('PICS_SCRIPT') == 'tail':     # (a short session: the animation, the strip)
    DOC = 'Zoetrope.gif'
    STEPS = [(ord('.'), 'frame')] * 6 + [(ord('w'), 'wall'), (ord('f'), 'strip')] + [(LEFT, 'strip')] * 4 + \
        [(0x0D, 'stripgo')]


def main():
    out = ['/* gate pictures: the session, written by tests/pictures_script.py */',
           '#define PT_DOC "%s"' % DOC, '#define PT_WAIT 0x%02X' % WAIT,
           'static const unsigned char script[] = {']
    out += ['    0x%02X,' % k for k, _ in STEPS]
    out += ['    0x%02X' % ESC, '};', '']
    open(sys.argv[1], 'w').write('\n'.join(out))


if __name__ == '__main__':
    main()
