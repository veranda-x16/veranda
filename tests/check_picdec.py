#!/usr/bin/env python3
"""Gate picdec (DECISIONS V300): the SDK's shared picture decoders
(sdk/lib/pic) on the emulated X16 (tests/picdec.c, one PRG a decoder:
PDPNG, PDJPG, PDGIF, PDBMP, PDGZ.PRG on cc65's cx16 runtime) against the
references: tests/png_ref.py, jpeg_ref.py, gif_ref.py, bmp_ref.py and
Python's gzip. Each picture's scaled rows as the sink got them (the RAM
banks from 128, x16emu -dump B) byte for byte the reference's, scaled by
the decoders' rules (a box filter across, the nearest row down); the
refused ones' errors; gzip's bytes, CRC-32 and the trailer's checks.

usage: check_picdec.py <PRG folder> <x16emu> <rom.bin> <work folder> [web-samples folder]
"""
import concurrent.futures
import gzip
import io
import os
import random
import struct
import subprocess
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import png_ref  # noqa: E402
import jpeg_ref  # noqa: E402
import gif_ref  # noqa: E402
import bmp_ref  # noqa: E402

PRG, EMU, ROM, WORK = sys.argv[1:5]
WEB = sys.argv[5] if len(sys.argv) > 5 else ''
GRAY, COLOUR, DIRECT = 0, 1, 2
OUTB = 128 * 8192
EXT = {'PNG': 'png', 'JPG': 'jpg', 'JPGP': 'jpg', 'GIF': 'gif', 'GIFV': 'gif', 'BMP': 'bmp', 'GZ': 'gz'}


def need(c, msg):
    if not c:
        sys.exit('FAIL  picdec: ' + msg)


def scaled(rows, idx, w, h, ow, oh, mode, near=False):
    """the sink's bytes: each output row's pixels, r g b (PM_GRAY: red three
    times; PM_DIRECT: and the index); near (V323, an interlaced PNG's): the
    pixel itself across, not the mean"""
    out, n_out, accy = bytearray(), 0, 0
    for y in range(h):
        accy += oh
        n = 0
        while accy >= h:
            accy -= h
            n += 1
        if not n:
            continue
        row, acc, s, cnt, cur, ci = bytearray(), 0, [0, 0, 0], 0, (0, 0, 0), 0
        for x in range(w):
            p = rows[y][x]
            if mode != DIRECT:
                if near:
                    s, cnt = [0, 0, 0], 0
                for k in range(3):
                    s[k] += p[k]
                cnt += 1
            acc += ow
            while acc >= w:
                acc -= w
                if mode == DIRECT:
                    cur, ci = p, idx[y][x]
                elif cnt:
                    cur = tuple((s[k] + (cnt >> 1)) // cnt for k in range(3))
                    s, cnt = [0, 0, 0], 0
                if mode == GRAY:
                    row += bytes((cur[0],) * 3)
                elif mode == DIRECT:
                    row += bytes(cur) + bytes((ci,))
                else:
                    row += bytes(cur)
        out += bytes(row) * n
        n_out += n
    return bytes(out), n_out


CASES = []


def case(name, dec, data, ow=0, oh=0, flags=0, err=None):
    CASES.append(dict(name=name, dec=dec, data=data, ow=ow, oh=oh, flags=flags, err=err))


THEATRE = (0x22, 0x22, 0x33)            # (V323: flags bit 2, alpha over Veranda Pictures' theatre)


def expect(c):
    """(pw, ph, ow, oh, mode, rows, bytes) or the error"""
    d, ow, oh, f = c['data'], c['ow'], c['oh'], c['flags']
    near = False
    if c['err']:
        return c['err']
    if c['dec'] == 'PNG':
        w, h, rows = png_ref.decode(d, THEATRE if f & 4 else (255, 255, 255))
        mode = COLOUR if f & 1 else png_ref.mode_of(d)
        idx = png_ref.indices(d) if mode == DIRECT else None
        near = png_ref.interlaced(d)
    elif c['dec'] in ('JPG', 'JPGP'):
        p = c['dec'] == 'JPGP'                          # (V453: JPG_PROG, a progressive one's first scan)
        j = jpeg_ref.parse(d, p)
        rw, rh = ow or j['w'], oh or j['h']
        k = 8 if j['prog'] else jpeg_ref.scale_to(j['w'], j['h'], rw, rh)   # (V321: 1/2 and 1/4 too)
        mode, w, h, rows = jpeg_ref.decode(d, k, None, p)
        if j['prog'] and not ow:
            rw, rh = w, h
        idx = None
    elif c['dec'] in ('GIF', 'GIFV'):
        w, h, rows, idx = gif_ref.decode(d)
        mode = COLOUR
    else:
        w, h, rows, idx = bmp_ref.decode(d)
        mode = COLOUR
    ow, oh = ow or w, oh or h
    if c['dec'] == 'JPGP' and not c['ow']:
        ow, oh = rw, rh
    out, n = scaled(rows, idx, w, h, ow, oh, mode, near)
    return w, h, ow, oh, mode, n, out


def run(c):
    d = os.path.join(WORK, '%s-%s' % (c['dec'].lower(), c['name']))
    os.makedirs(d, exist_ok=True)
    for f in os.listdir(d):
        os.remove(os.path.join(d, f))
    fn = 'pic.' + EXT[c['dec']]
    open(os.path.join(d, fn), 'wb').write(c['data'])
    open(os.path.join(d, 'pd.cfg'), 'w').write('%d %d %d %s %d\n' % (c['ow'], c['oh'], c['flags'], fn, len(c['data'])))
    env = dict(os.environ, SDL_VIDEODRIVER='dummy')
    p = subprocess.run([EMU, '-rom', ROM, '-prg', os.path.join(os.path.abspath(PRG), 'PD%s.PRG' % c['dec']), '-run',
                        '-warp', '-sound', 'none', '-ram', '2048', '-dump', 'B'],
                       cwd=d, env=env, capture_output=True, timeout=900)
    out = p.stdout.decode('latin-1').replace('\r', '\n')
    line = next((ln for ln in out.split('\n') if ln.startswith('PD ')), None)
    if not line:
        return c, None, None, out[-300:]
    banks = open(os.path.join(d, 'dump.bin'), 'rb').read()
    return c, line.split(), banks, ''


# ---------------------------------------------------------------- the corpus
def every_png(interlace=0, w=23, h=11):
    """a PNG of every colour type and bit depth (and tRNS for a palette);
    (V323) interlace 7: Adam7"""
    r = random.Random('every' + ('%d%d%d' % (interlace, w, h) if interlace else ''))
    out = []
    for ctype, depths in ((0, (1, 2, 4, 8, 16)), (2, (8, 16)), (3, (1, 2, 4, 8)), (4, (8, 16)), (6, (8, 16))):
        for depth in depths:
            ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
            top = (1 << depth) - 1
            rows, plte, trns = [], None, None
            if ctype == 3:
                n = min(1 << depth, 40)
                plte = [(r.randrange(256), r.randrange(256), r.randrange(256)) for _ in range(n)]
                trns = [r.randrange(256) for _ in range(min(n, 5))]
                top = n - 1
            for y in range(h):
                s = [r.randrange(top + 1) for _ in range(w * ch)]
                rows.append(png_ref.pack(s, depth))
            out.append(('t%dd%d' % (ctype, depth),
                        png_ref.png(w, h, depth, ctype, rows, plte=plte, trns=trns, choose=lambda y: y % 5,
                                    interlace=interlace)))
    return out


for k in ['gray1', 'pal1', 'pal4', 'pal8', 'gray8', 'rgb', 'rgba', 'gray16', 'small', 'comic', 'big', 'flag',
          'castle', 'map']:
    case(k, 'PNG', png_ref.make(k))
for k in ['pal1', 'pal4', 'gray8', 'flag', 'rgba']:
    case(k + '-col', 'PNG', png_ref.make(k), flags=1)
for k in ['comic', 'pal8', 'rgb', 'small', 'gray1', 'pal4']:
    d = png_ref.make(k)
    case(k + '-plan', 'PNG', d, *png_ref.plan(*png_ref.info(d)[:2])[:2])
for name, d in every_png():
    case(name, 'PNG', d)
    case(name + '-half', 'PNG', d, 12, 6)
# (V323) Adam7: every colour type and a depth or two, at their size, made
# smaller (the pixel across, not the mean) and twice as large; alpha over
# the theatre (flags bit 2)
for name, d in every_png(interlace=7):
    if name.split('d')[0] in ('t0', 't2', 't6') or name in ('t3d4', 't4d16', 't0d1', 't2d16'):
        case('a7-' + name, 'PNG', d, flags=1 if name.startswith('t3') else 0)
for name, d in every_png(interlace=7, w=61, h=37):
    if name in ('t2d8', 't6d8', 't0d2'):
        case('a7-%s-odd' % name, 'PNG', d, 23, 17)
        case('a7-%s-2x' % name, 'PNG', d, 122, 74)
case('interlaced', 'PNG', png_ref.make('interlaced'))
for k in ['rgba', 'gray16', 'pal4', 'pal8']:
    case(k + '-theatre', 'PNG', png_ref.make(k), flags=5)
for name, d in every_png():
    if name in ('t4d8', 't6d16', 't3d2'):
        case(name + '-theatre', 'PNG', d, flags=5)
case('corrupt', 'PNG', png_ref.make('corrupt'), err=3)

for k in ['photo', 'p444', 'p422', 'gray', 'restart', 'odd']:
    case(k, 'JPG', jpeg_ref.make(k))
for k in ['photo', 'odd', 'big', 'gray']:
    d = jpeg_ref.make(k)
    j = jpeg_ref.parse(d)
    case(k + '-plan', 'JPG', d, *png_ref.plan(j['w'], j['h'])[:2])
case('p422-nofx', 'JPG', jpeg_ref.make('p422'), flags=2)
# (V321) the reduced transforms: 1/2 and 1/4 (and 1/8) of each kind, with
# VERA FX's multiplier and without
for k, s2 in [('photo', 2), ('photo', 4), ('p444', 2), ('p444', 4), ('p422', 2), ('p422', 4), ('gray', 2),
              ('gray', 4), ('restart', 2), ('restart', 4), ('odd', 2), ('odd', 4), ('photo', 8)]:
    d = jpeg_ref.make(k)
    j = jpeg_ref.parse(d)
    rw, rh = (j['w'] + s2 - 1) // s2, (j['h'] + s2 - 1) // s2
    case('%s-1/%d' % (k, s2), 'JPG', d, rw, rh)
    if s2 == 2:
        case('%s-1/2-odd' % k, 'JPG', d, rw * 3 // 4, rh * 2 // 3)
for k in ['photo', 'p422']:
    d = jpeg_ref.make(k)
    j = jpeg_ref.parse(d)
    case(k + '-1/2-nofx', 'JPG', d, (j['w'] + 1) // 2, (j['h'] + 1) // 2, flags=2)
    case(k + '-1/4-nofx', 'JPG', d, (j['w'] + 3) // 4, (j['h'] + 3) // 4, flags=2)
d = jpeg_ref.make('photo1024')
case('photo1024-plan', 'JPG', d, 320, 240)
# (V322) EXIF's orientation (jorient: the program turns the picture)
for o in (1, 3, 6, 8):
    for order in ('II', 'MM'):
        case('exif%d-%s' % (o, order), 'JPG', jpeg_ref.make('exif%d%s' % (o, order)), 30, 20)
case('progressive', 'JPG', jpeg_ref.make('progressive'), err=6)
# (V453) JPG_PROG (Veranda Pictures): a progressive picture's first scan
# (all its DC, Al 1 as Pillow writes it) at 1/8, at that size and made
# larger; a phone photograph's size (2560 x 1920) to 320 x 240 from its DC
# alone; a scan of one component (refused: PE_BIG); the baseline ones as
# before through the same build
for k in ['photo', 'p422', 'gray', 'restart']:
    case(k + '-prog', 'JPGP', jpeg_ref.make(k))
case('progressive-dc', 'JPGP', jpeg_ref.make('progressive'))
case('progressive-dc-x8', 'JPGP', jpeg_ref.make('progressive'), 200, 120)
case('progbig-dc', 'JPGP', jpeg_ref.make('progbig'), 320, 240)
case('proggray-dc', 'JPGP', jpeg_ref.make('proggray'), 40, 30)
case('corrupt', 'JPG', jpeg_ref.make('corrupt'), err=3)

for k in gif_ref.KINDS:
    case(k, 'GIF', gif_ref.make(k), err=3 if k == 'corrupt' else None)
case('inter-half', 'GIF', gif_ref.make('inter'), 50, 38)
case('tiny-2x', 'GIF', gif_ref.make('tiny'), 66, 34)
# (V310) the rows to their places: wide reductions (n0 and n0 + 1 input
# pixels a column, picscale.s's tables), the interlaced passes at odd
# scales, the logical screen's white margins scaled
case('full-tenth', 'GIF', gif_ref.make('full'), 16, 12)
case('full-odd', 'GIF', gif_ref.make('full'), 23, 17)
case('inter-odd', 'GIF', gif_ref.make('inter'), 37, 29)
case('inter-2x', 'GIF', gif_ref.make('inter'), 200, 154)
case('local-odd', 'GIF', gif_ref.make('local'), 41, 23)

for k in bmp_ref.KINDS:
    case(k, 'BMP', bmp_ref.make(k), err=3 if k in ('os2', 'jpeg') else None)
case('b24-half', 'BMP', bmp_ref.make('b24'), 30, 16)
case('rle8-half', 'BMP', bmp_ref.make('rle8'), 32, 15)
# (V310) bottom-up rows to their places, scaled down unevenly and up
case('b8-odd', 'BMP', bmp_ref.make('b8'), 9, 7)
case('b24-2x', 'BMP', bmp_ref.make('b24'), 122, 66)
case('b16-odd', 'BMP', bmp_ref.make('b16'), 17, 9)
case('top-odd', 'BMP', bmp_ref.make('top'), 11, 13)
case('rledelta-2x', 'BMP', bmp_ref.make('rledelta'), 40, 12)
case('rle4-odd', 'BMP', bmp_ref.make('rle4'), 19, 9)

webs = []
if WEB and os.path.isdir(WEB):
    for f, dec in (('frogfind-logo.gif', 'GIF'), ('frogfind-thumb.jpg', 'JPG')):
        p = os.path.join(WEB, f)
        if os.path.exists(p):
            d = open(p, 'rb').read()
            case('web-' + f.split('.')[0], dec, d)
            webs.append(f)
    d = open(os.path.join(WEB, 'frogfind-logo.gif'), 'rb').read() if 'frogfind-logo.gif' in webs else None
    if d:
        case('web-logo-plan', 'GIF', d, 87, 40)


# (V393) every GIF case again with giflzw.s's tables in VRAM (Veranda Web's)
for c in [c for c in CASES if c['dec'] == 'GIF']:
    case(c['name'], 'GIFV', c['data'], c['ow'], c['oh'], c['flags'], c['err'])


def gz_member(raw, name=None, extra=None, comment=None, hcrc=False, level=6, mtime=0):
    flg = (4 if extra else 0) | (8 if name else 0) | (16 if comment else 0) | (2 if hcrc else 0)
    h = bytes((0x1F, 0x8B, 8, flg)) + struct.pack('<I', mtime) + b'\0\3'
    if extra:
        h += struct.pack('<H', len(extra)) + extra
    if name:
        h += name + b'\0'
    if comment:
        h += comment + b'\0'
    if hcrc:
        h += struct.pack('<H', zlib.crc32(h) & 0xFFFF)
    co = zlib.compressobj(level, zlib.DEFLATED, -15)
    body = co.compress(raw) + co.flush()
    return h + body + struct.pack('<II', zlib.crc32(raw) & 0xFFFFFFFF, len(raw) & 0xFFFFFFFF)


GZ = []
rnd = random.Random('gz')
text = b''.join(b'Veranda %d: the quick brown fox jumps over the lazy dog.\n' % i for i in range(900))
GZ.append(('text', gzip.compress(text, mtime=0)))
GZ.append(('fields', gz_member(text[:5000], name=b'notes.txt', extra=b'XY\4\0abcd', comment=b'a comment',
                               hcrc=True)))
GZ.append(('stored', gz_member(bytes(rnd.randrange(256) for _ in range(9000)), level=0)))
GZ.append(('noise', gz_member(bytes(rnd.randrange(256) for _ in range(20000)), level=9)))
GZ.append(('runs', gz_member(b'a' * 30000 + b'ab' * 9000 + bytes(range(256)) * 40, level=9)))
GZ.append(('empty', gz_member(b'')))
for f in ('npr-home.html', 'cnn-home.html'):
    if WEB and os.path.exists(os.path.join(WEB, f)):
        GZ.append(('web-' + f.split('.')[0], gzip.compress(open(os.path.join(WEB, f), 'rb').read(), mtime=0)))
        webs.append(f)
for name, d in GZ:
    case(name, 'GZ', d)
case('notgzip', 'GZ', b'PK\3\4' + bytes(40), err=2)
bad = bytearray(GZ[0][1])
bad[-8] ^= 1
case('badcrc', 'GZ', bytes(bad), err=4)

# ---------------------------------------------------------------- the runs
done = {k: [] for k in EXT}
times = {}
workers = max(2, min(8, (os.cpu_count() or 4) // 2))
with concurrent.futures.ThreadPoolExecutor(workers) as ex:
    for c, r, banks, tail in ex.map(run, CASES):
        what = '%s %s' % (c['dec'], c['name'])
        need(r, '%s: no result (%s)' % (what, tail))
        if c['err']:
            need(r[1] == 'ERR' and int(r[2]) == c['err'], '%s: %s, not error %d' % (what, ' '.join(r), c['err']))
            done[c['dec']].append('%s refused (%d)' % (c['name'], c['err']))
            continue
        need(r[1] == 'OK', '%s: %s' % (what, ' '.join(r)))
        if c['dec'] == 'GZ':
            raw = gzip.decompress(c['data'])
            n, crc, cyc = map(int, r[2:5])
            need(n == len(raw) and crc == zlib.crc32(raw), '%s: %d bytes, CRC %08X; Python %d, %08X' % (
                what, n, crc, len(raw), zlib.crc32(raw)))
            got = banks[OUTB:OUTB + n]
            if got != raw:
                i = next(i for i in range(n) if got[i] != raw[i])
                sys.exit('FAIL  picdec: %s: byte %d is %d, Python\'s %d' % (what, i, got[i], raw[i]))
            done['GZ'].append('%s %d' % (c['name'], n))
            times.setdefault('GZ', []).append((c['name'], n, cyc))
            continue
        pw, ph, ow, oh, mode, nrows, nbytes, cyc = map(int, r[2:10])
        w, h, eow, eoh, emode, enrows, out = expect(c)
        if c['dec'] == 'JPG':
            o, eo = int(r[10]), jpeg_ref.parse(c['data']).get('orient', 1)
            need(o == eo, '%s: EXIF orientation %d, the reference %d' % (what, o, eo))
        need((pw, ph, ow, oh, mode, nrows, nbytes) == (w, h, eow, eoh, emode, enrows, len(out)),
             '%s: %s, the reference %s' % (what, (pw, ph, ow, oh, mode, nrows, nbytes),
                                           (w, h, eow, eoh, emode, enrows, len(out))))
        got = banks[OUTB:OUTB + nbytes]
        if got != out:
            i = next(i for i in range(nbytes) if got[i] != out[i])
            bpp = 4 if mode == DIRECT else 3
            sys.exit('FAIL  picdec: %s: output row %d pixel %d byte %d is %d, the reference %d' % (
                what, i // bpp // eow, i // bpp % eow, i % bpp, got[i], out[i]))
        done[c['dec']].append('%s %dx%d -> %dx%d%s' % (c['name'], pw, ph, ow, oh, ' (%s)' % 'grey colour direct'.split()[mode]))
        times.setdefault(c['dec'], []).append((c['name'], pw * ph, cyc))

names = {'PNG': 'png (png_ref.py)', 'JPG': 'jpeg (jpeg_ref.py)',
         'JPGP': 'jpeg with progressive pictures\' first scan (JPG_PROG, V453; jpeg_ref.py)', 'GIF': 'gif (gif_ref.py)',
         'GIFV': 'gif with its tables in VRAM (GIF_VRAM, V393; gif_ref.py)', 'BMP': 'bmp (bmp_ref.py)',
         'GZ': 'gzip (Python\'s gzip)'}
for k in EXT:
    print('ok    picdec %s, byte for byte: %d: %s' % (names[k], len(done[k]), '; '.join(done[k])))
# Pillow, a second opinion on the references (not on the X16's decoders): reported, not a failure (another
# Pillow may widen 5-bit channels another way; the references were checked against Pillow 13)
import PIL  # noqa: E402
gk = [k for k in gif_ref.KINDS if k != 'corrupt']
bk = [k for k in bmp_ref.KINDS if k not in ('os2', 'jpeg')]
gp = [gif_ref.pillow_same(gif_ref.make(k)) for k in gk]
bp = [bmp_ref.pillow_same(bmp_ref.make(k)) for k in bk]
print('ok    picdec: Pillow %s decodes as gif_ref.py does %d of its %d GIFs (the others: transparency, an image '
      'smaller than the screen), as bmp_ref.py does %d of its %d BMPs (the others: Pillow refuses them)%s' % (
          PIL.__version__, gp.count(True), len(gp), bp.count(True), len(bp),
          '; NOTE: Pillow differs on ' + ', '.join([k for k, v in zip(gk, gp) if v is False] +
                                                   [k for k, v in zip(bk, bp) if v is False])
          if False in gp + bp else ''))
print('ok    picdec: the web samples (%s): %s' % (WEB or 'none', ', '.join(webs) if webs else 'not there: skipped'))
print('ok    picdec: the times at 8 MHz (the sink, a C function a pixel, included): ' + '; '.join(
    '%s %.2f s' % (k + ' ' + n, cy / 8e6) for k in ('PNG', 'JPG', 'GIF', 'BMP', 'GZ') for n, _, cy in
    sorted(times.get(k, []), key=lambda t: -t[1])[:2]))
