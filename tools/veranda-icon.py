#!/usr/bin/env python3
"""Veranda icons from any picture (DECISIONS V770-V779): PNG, JPEG, GIF,
BMP, WebP, anything Pillow opens (SVG too when cairosvg is installed).

usage:
  veranda-icon.py <picture> [options]     the icon files (below)
  veranda-icon.py --apply <app.cvt> <picture> [options]
                                          the icons straight into a program
  veranda-icon.py [--gui] [<picture>]     a small window (no arguments: the
                                          window too)

What it writes (default: the first four, in the current folder, named
as the SDK's template and Pixel Editor name them):
  icon.txt          the colour icon, 32 x 32 (vpack.py "icon3 = icon.txt";
                    VeraBASIC's APP ICON "icon.txt"; Pixel Editor opens it)
  small.txt         the small icon, 16 x 16, made from the picture itself
                    ("icon16 = small.txt"; APP ICON16)
  icon.pbm          the black and white GEOS icon, 24 x 21 ("icon = icon.pbm")
  icon-preview.png  all three 8 times as big and at their real size, in
                    the real colours, to look at on the PC
  icon.bas          (--all, --basic) VeraBASIC ICON DATA lines, both icons
  icon.bin          (--all, --bin) the 24 x 21 icon's 63 bytes (vicon.py's)
  --alert <out.c>   the alerts' icon (vicon.py --alert) in C

options:
  -o, --out <folder>   where the files go (default .)
  --base <name>        the files' name (default icon: icon.txt, small.txt;
                       another name n: n.txt, n-small.txt, n.pbm ...)
  --name <text>        the name in the "icon" line (default: the picture's)
  --icon3 F, --icon16 F, --pbm F, --bin F, --basic F, --preview F
                       one file each, by its own path (only those written)
  --all                every file above but the alert's
  --fit contain|cover|stretch
                       contain (default): the whole picture, see-through
                       round it; cover: fills the square, the sides cut off;
                       stretch: squeezed to fit
  --trim               cut the picture's see-through border off first
  --scale auto|box|smooth|nearest
                       auto (default): pixel art that is already the size or
                       a whole multiple of it, and pictures smaller than the
                       icon, by whole pixels (nearest); others averaged
                       (box); smooth: Lanczos; nearest: always
  --dither             spread the colour error (Floyd-Steinberg; the 24 x 21
                       icon an ordered dither); off by default
  --outline            the silhouette's edge drawn in the ink (as Look 3's
                       icons are)
  --no-ink             do not use the ink (K) for dark pixels: K is the
                       theme's ink, light in dark mode
  --alpha N            see-through below this alpha (0-255, default 128)
  --threshold N        the 24 x 21 icon: ink darker than this (default 128)
  --apply <app.cvt>    put the colour, small and 24 x 21 icons into the
                       program (as vpack.py --icon3 --icon16 does), then
                       check it (vpack.py --check); --apply-to <out.cvt>
                       writes a copy instead; --keep-mono keeps its 24 x 21
  -q, --quiet          only the errors

The colour icons use Veranda Look 3's palette (tools/mkicons3.py PAL): '.'
see-through, 'K' the ink, 'a'-'o' the 15 colours. A picture made only of
those colours (and see-through) at 32 x 32 comes back exactly.

Needs Python 3 and Pillow:  python3 -m pip install pillow
(Windows: py -m pip install pillow). The window needs Tkinter, which
Python for Windows and macOS includes (Linux: the python3-tk package).
MIT licence (see LICENSE).
"""
import argparse
import base64
import io
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mkicons3  # noqa: E402
import vicon  # noqa: E402
import vpack  # noqa: E402

PIL_HELP = """veranda-icon: this tool needs Pillow, Python's picture library.
Install it with:
    python3 -m pip install pillow        (macOS, Linux)
    py -m pip install pillow             (Windows)
then run it again."""

try:
    from PIL import Image, ImageOps
except ImportError:
    Image = None


def need_pil():
    if Image is None:
        sys.exit(PIL_HELP)


def _rs(name):
    r = getattr(Image, 'Resampling', Image)
    return getattr(r, name)


INK = 0x223                     # the settings' ink (sdk/lib/theme.h INK)
PAPER, SAGE = 0xFFF, 0x7A8      # the paper and the desktop (mkicons3.py sheet)
N, NS, MW, MH = 32, 16, 24, 21


def rgb12(c):
    return ((c >> 8 & 15) * 17, (c >> 4 & 15) * 17, (c & 15) * 17)


COLOURS = [('K', rgb12(INK))] + [(ch, rgb12(c)) for ch, c in zip(mkicons3.LETTERS, mkicons3.PAL)]
RGB = dict(COLOURS)


class Options:
    fit = 'contain'
    scale = 'auto'
    dither = False
    outline = False
    trim = False
    ink = True
    alpha = 128
    threshold = 128

    def __init__(self, **kw):
        for k, v in kw.items():
            setattr(self, k, v)


# ------------------------------------------------------------------ reading
def load(path):
    """the picture as RGBA (an animation: its first frame; SVG: cairosvg)"""
    need_pil()
    if path.lower().endswith(('.svg', '.svgz')):
        try:
            import cairosvg
        except ImportError:
            raise ValueError('%s: SVG needs cairosvg (python3 -m pip install cairosvg), or save it as PNG' % path)
        png = cairosvg.svg2png(url=path, output_width=512, output_height=512)
        img = Image.open(io.BytesIO(png))
    else:
        img = Image.open(path)
        try:
            img = ImageOps.exif_transpose(img)
        except Exception:
            pass
    img.load()
    if img.mode.startswith('I'):        # 16-bit grey: Pillow would clip it, not scale it
        img = img.convert('I').point(lambda v: v * (1 / 256)).convert('L')
    return img.convert('RGBA')


def trimmed(img, alpha):
    box = img.getchannel('A').point(lambda a: 255 if a >= alpha else 0).getbbox()
    return img.crop(box) if box else img


def pixels(img):
    """its pixels, row by row (Pillow 12 renamed getdata)"""
    f = getattr(img, 'get_flattened_data', None)
    return list(f() if f else img.getdata())


def blocky(img, k):
    """is img made of k x k blocks of one colour each (pixel art k times)?"""
    w, h = img.size
    small = img.resize((w // k, h // k), _rs('NEAREST'))
    return small.resize((w, h), _rs('NEAREST')).tobytes() == img.tobytes()


def fit(img, w, h, o):
    """img (RGBA) fitted into w x h (RGBA, see-through round it)"""
    if o.trim:
        img = trimmed(img, o.alpha)
    w0, h0 = img.size
    if (w0, h0) == (w, h):
        return img.copy()
    if o.fit == 'stretch':
        nw, nh = w, h
    else:
        s = (min if o.fit == 'contain' else max)(w / w0, h / h0)
        if s >= 1 and o.scale in ('auto', 'nearest'):
            # (whole pixels: pixel art stays sharp)
            k = max(1, int(s) if o.fit == 'contain' else math.ceil(s))
            nw, nh = w0 * k, h0 * k
        else:
            nw, nh = max(1, round(w0 * s)), max(1, round(h0 * s))
            if o.fit == 'contain':
                nw, nh = min(nw, w), min(nh, h)
            else:
                nw, nh = max(nw, w), max(nh, h)
    if o.scale == 'nearest' or (nw >= w0 and nh >= h0 and o.scale == 'auto'):
        filt = _rs('NEAREST')
    elif o.scale == 'smooth':
        filt = _rs('LANCZOS')
    elif o.scale == 'auto' and w0 % nw == 0 and h0 % nh == 0 and w0 // nw == h0 // nh and blocky(img, w0 // nw):
        filt = _rs('NEAREST')
    else:
        filt = _rs('BOX')
    r = img.resize((nw, nh), filt)
    if nw > w or nh > h:
        x, y = max(0, (nw - w) // 2), max(0, (nh - h) // 2)
        r = r.crop((x, y, x + min(w, nw), y + min(h, nh)))
        nw, nh = r.size
    out = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    out.paste(r, ((w - nw) // 2, (h - nh) // 2))
    return out


# ------------------------------------------------------------------ colours
def dist(a, b):
    """'redmean': a cheap perceptual distance"""
    rm = (a[0] + b[0]) / 2
    dr, dg, db = a[0] - b[0], a[1] - b[1], a[2] - b[2]
    return (2 + rm / 256) * dr * dr + 4 * dg * dg + (2 + (255 - rm) / 256) * db * db


def nearest(c, cands, cache):
    k = (round(c[0]), round(c[1]), round(c[2]))
    v = cache.get(k)
    if v is None:
        v = cache[k] = min(cands, key=lambda e: dist(k, e[1]))
    return v


def edge_to_ink(rows):
    """the silhouette's edge (a pixel beside none or the border) the ink"""
    n, m = len(rows), len(rows[0])
    out = [list(r) for r in rows]
    for y in range(n):
        for x in range(m):
            if rows[y][x] == '.':
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                u, v = x + dx, y + dy
                if not (0 <= u < m and 0 <= v < n) or rows[v][u] == '.':
                    out[y][x] = 'K'
                    break
    return [''.join(r) for r in out]


def quantise(img, o):
    """an RGBA picture of the icon's size -> its rows ('.', 'K', 'a'-'o')"""
    w, h = img.size
    px = [list(p) for p in pixels(img)]
    cands = COLOURS if o.ink else COLOURS[1:]
    cache = {}
    rows = []
    for y in range(h):
        r = ''
        for x in range(w):
            p = px[y * w + x]
            if p[3] < o.alpha:
                r += '.'
                continue
            c = (min(255, max(0, p[0])), min(255, max(0, p[1])), min(255, max(0, p[2])))
            ch, q = nearest(c, cands, cache)
            r += ch
            if o.dither:
                e = (c[0] - q[0], c[1] - q[1], c[2] - q[2])
                for dx, dy, f in ((1, 0, 7), (-1, 1, 3), (0, 1, 5), (1, 1, 1)):
                    u, v = x + dx, y + dy
                    if 0 <= u < w and v < h and px[v * w + u][3] >= o.alpha:
                        t = px[v * w + u]
                        for i in range(3):
                            t[i] += e[i] * f / 16
        rows.append(r)
    return edge_to_ink(rows) if o.outline else rows


def mono(img, o):
    """an RGBA picture of 24 x 21 -> rows of 0/1 (1 the ink)"""
    w, h = img.size
    px = pixels(img)
    clear = any(p[3] < o.alpha for p in px)
    bits = []
    for y in range(h):
        r = []
        for x in range(w):
            p = px[y * w + x]
            if p[3] < o.alpha:
                r.append(0)
                continue
            lum = .299 * p[0] + .587 * p[1] + .114 * p[2]
            t = (vicon.BAYER[y & 3][x & 3] + .5) / 16 * 255 if o.dither else o.threshold
            r.append(1 if lum < t else 0)
        bits.append(r)
    if clear:       # a see-through picture: its silhouette's edge too, so a light one shows
        rows = edge_to_ink([''.join('.' if px[y * w + x][3] < o.alpha else 'a' for x in range(w)) for y in range(h)])
        for y in range(h):
            for x in range(w):
                if rows[y][x] == 'K':
                    bits[y][x] = 1
    return bits


class Icons:
    """the three icons of a picture"""

    def __init__(self, img, o=None, name='Icon'):
        o = o or Options()
        self.name = name
        self.big = quantise(fit(img, N, N, o), o)
        self.small = quantise(fit(img, NS, NS, o), o)
        self.mono = mono(fit(img, MW, MH, o), o)

    def icon3(self):
        return mkicons3.pack(mkicons3.from_rows(self.big))[0]

    def icon16(self):
        return mkicons3.pack(mkicons3.from_rows(self.small))[0]

    def mono_bytes(self):
        b = self.mono
        return bytes(sum(b[y][8 * k + i] << (7 - i) for i in range(8)) for y in range(MH) for k in range(3))


# ------------------------------------------------------------------ files
def icon_text(rows, name, small=False):
    what = 'small icon (16 x 16)' if small else 'colour icon (32 x 32)'
    return ('# %s: its %s, made by veranda-icon.py\n'
            "# '.' none, 'K' the ink, 'a'-'o' the icons' colours 1-15\n"
            'icon %s\n' % (name, what, name)) + '\n'.join(rows) + '\n'


def pbm_text(bits, name):
    return 'P1\n# 24x21: %s\n24 21\n' % name + '\n'.join(''.join(str(b) for b in r) for r in bits) + '\n'


def basic_text(ic):
    s = "' %s: the icons as ICON DATA (32 rows of 32, then 16 of 16), made by veranda-icon.py\n" % ic.name
    for rows in (ic.big, ic.small):
        for i in range(0, len(rows), 2):
            s += 'ICON DATA "%s", "%s"\n' % (rows[i], rows[i + 1])
    return s


def rows_image(rows, scale, bg=None):
    """an icon's rows as a picture: bg None see-through (a checkerboard
    when scale > 1), else that 12-bit colour"""
    n, m = len(rows), len(rows[0])
    img = Image.new('RGB', (m * scale, n * scale))
    pxs = img.load()
    for y in range(n * scale):
        for x in range(m * scale):
            ch = rows[y // scale][x // scale]
            if ch != '.':
                c = RGB[ch]
            elif bg is not None:
                c = rgb12(bg)
            else:
                c = (196, 196, 196) if ((x // 4) + (y // 4)) & 1 else (236, 236, 236)   # (no palette colour)
            pxs[x, y] = c
    return img


def mono_rows(bits):
    return [''.join('K' if b else 'a' for b in r) for r in bits]


def preview(ic, scale=8):
    """the three 8 times as big (see-through as a checkerboard), then each
    at its real size on the paper and on the desktop's sage"""
    pad = 16
    big = rows_image(ic.big, scale)
    sm = rows_image(ic.small, scale)
    mo = rows_image(mono_rows(ic.mono), scale)
    w = pad * 4 + big.width + sm.width + mo.width
    h = pad * 4 + big.height + N
    out = Image.new('RGB', (w, h), (238, 238, 238))
    x = pad
    for im in (big, sm, mo):
        out.paste(im, (x, pad))
        x += im.width + pad
    y = pad * 2 + big.height
    x = pad
    for bg in (PAPER, SAGE):
        out.paste(Image.new('RGB', (N * 4 + pad, N + pad), rgb12(bg)), (x, y))
        out.paste(rows_image(ic.big, 1, bg), (x + pad // 2, y + pad // 2))
        out.paste(rows_image(ic.small, 1, bg), (x + pad // 2 + N + 8, y + pad // 2))
        out.paste(rows_image(mono_rows(ic.mono), 1), (x + pad // 2 + N + NS + 16, y + pad // 2))
        x += N * 4 + pad * 2
    return out


def names(base):
    small = 'small' if base == 'icon' else base + '-small'
    return {'icon3': base + '.txt', 'icon16': small + '.txt', 'pbm': base + '.pbm',
            'preview': base + '-preview.png', 'basic': base + '.bas', 'bin': base + '.bin'}


def write(ic, paths):
    """paths: {'icon3' | 'icon16' | 'pbm' | 'preview' | 'basic' | 'bin' | 'alert': path}"""
    done = []
    for k, p in paths.items():
        d = os.path.dirname(p)
        if d:
            os.makedirs(d, exist_ok=True)
        if k == 'icon3':
            open(p, 'w', newline='\n').write(icon_text(ic.big, ic.name))
        elif k == 'icon16':
            open(p, 'w', newline='\n').write(icon_text(ic.small, ic.name, True))
        elif k == 'pbm':
            open(p, 'w', newline='\n').write(pbm_text(ic.mono, ic.name))
        elif k == 'basic':
            open(p, 'w', newline='\n').write(basic_text(ic))
        elif k == 'bin':
            open(p, 'wb').write(ic.mono_bytes())
        elif k == 'preview':
            preview(ic).save(p)
        elif k == 'alert':
            tmp = p + '.icon.txt'
            open(tmp, 'w', newline='\n').write(icon_text(ic.big, ic.name))
            try:
                vicon.alert_c(tmp, p)
            finally:
                os.remove(tmp)
        done.append(p)
    return done


def apply(ic, cvt, out=None, keep_mono=False):
    """the icons into a .cvt (vpack.add_icon3; the 24 x 21 one into the
    info block unless keep_mono); -> (vpack.check's list, the path)"""
    data = open(cvt, 'rb').read()
    new = vpack.add_icon3(data, ic.icon3(), ic.icon16())
    if not keep_mono:
        if new[254:257] != bytes([3, 21, 0xBF]):
            raise vpack.PackError('%s: its info block has no 24 x 21 icon where Veranda reads it' % cvt)
        new = new[:257] + ic.mono_bytes() + new[320:]
    out = out or cvt
    open(out, 'wb').write(new)
    return vpack.check(new), out


# ------------------------------------------------------------------ the CLI
def parse_args(argv):
    p = argparse.ArgumentParser(prog='veranda-icon.py', add_help=False, usage=argparse.SUPPRESS)
    p.add_argument('picture', nargs='?')
    p.add_argument('-h', '--help', action='store_true')
    p.add_argument('--gui', action='store_true')
    p.add_argument('-o', '--out', default='.')
    p.add_argument('--base', default='icon')
    p.add_argument('--name')
    for k in ('icon3', 'icon16', 'pbm', 'bin', 'basic', 'preview', 'alert'):
        p.add_argument('--' + k)
    p.add_argument('--all', action='store_true')
    p.add_argument('--fit', choices=['contain', 'cover', 'stretch'], default='contain')
    p.add_argument('--scale', choices=['auto', 'box', 'smooth', 'nearest'], default='auto')
    p.add_argument('--trim', action='store_true')
    p.add_argument('--dither', action='store_true')
    p.add_argument('--outline', action='store_true')
    p.add_argument('--no-ink', action='store_true')
    p.add_argument('--alpha', type=int, default=128)
    p.add_argument('--threshold', type=int, default=128)
    p.add_argument('--apply')
    p.add_argument('--apply-to')
    p.add_argument('--keep-mono', action='store_true')
    p.add_argument('-q', '--quiet', action='store_true')
    p.add_argument('--gui-selftest', action='store_true', help=argparse.SUPPRESS)
    a = p.parse_args(argv)
    return a


def options_of(a):
    return Options(fit=a.fit, scale=a.scale, dither=a.dither, outline=a.outline, trim=a.trim, ink=not a.no_ink,
                   alpha=a.alpha, threshold=a.threshold)


def default_name(path):
    n = os.path.splitext(os.path.basename(path))[0].replace('_', ' ').strip() or 'Icon'
    return n[:1].upper() + n[1:]


def print_check(res, path):
    ne = sum(1 for lv, _ in res if lv == 'error')
    nw = sum(1 for lv, _ in res if lv == 'warning')
    print('%s:' % path)
    for lv, t in res:
        print('  %-8s %s' % (lv, t))
    print('  %s' % ('%d error%s, %d warning%s' % (ne, 's' * (ne != 1), nw, 's' * (nw != 1)) if ne or nw
                    else 'good: no errors, no warnings'))
    return ne


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    a = parse_args(argv)
    if a.help:
        print(__doc__)
        return 0
    if a.gui or a.gui_selftest or not argv:
        return gui(a.picture, selftest=a.gui_selftest)
    if not a.picture:
        sys.exit(__doc__)
    need_pil()
    try:
        ic = Icons(load(a.picture), options_of(a), (a.name or default_name(a.picture))[:40])
        nm = names(a.base)
        chosen = {k: getattr(a, k) for k in ('icon3', 'icon16', 'pbm', 'bin', 'basic', 'preview', 'alert')
                  if getattr(a, k)}
        if a.all:
            for k in ('icon3', 'icon16', 'pbm', 'preview', 'basic', 'bin'):
                chosen.setdefault(k, os.path.join(a.out, nm[k]))
        elif not chosen and not a.apply:
            chosen = {k: os.path.join(a.out, nm[k]) for k in ('icon3', 'icon16', 'pbm', 'preview')}
        for p in write(ic, chosen):
            if not a.quiet:
                print('veranda-icon: wrote %s' % p)
        if a.apply:
            res, out = apply(ic, a.apply, a.apply_to, a.keep_mono)
            if not a.quiet:
                print('veranda-icon: the icons are in %s; vpack.py --check:' % out)
                ne = print_check(res, out)
            else:
                ne = sum(1 for lv, _ in res if lv == 'error')
            if ne:
                return 1
    except (OSError, ValueError, vpack.PackError) as e:
        sys.exit('veranda-icon: %s' % e)
    return 0


# ------------------------------------------------------------------ the window
def gui(picture=None, selftest=False):
    try:
        import tkinter as tk
        from tkinter import filedialog, messagebox
    except ImportError:
        sys.exit('veranda-icon: the window needs Tkinter (Linux: install python3-tk); '
                 'or use the command line:\n' + __doc__)
    if Image is None:
        try:
            r = tk.Tk()
            r.withdraw()
            messagebox.showerror('Veranda Icon', PIL_HELP.replace('veranda-icon: ', ''))
            r.destroy()
        except tk.TclError:
            pass
        sys.exit(PIL_HELP)
    try:
        root = tk.Tk()
    except tk.TclError as e:
        sys.exit('veranda-icon: no window can be opened (%s); use the command line:\n%s' % (e, __doc__))
    App(root, tk, filedialog, messagebox, picture)
    if selftest:
        root.update()
        root.after(300, root.destroy)
    root.mainloop()
    return 0


class App:
    SCALE = 6

    def __init__(self, root, tk, fd, mb, picture):
        self.tk, self.fd, self.mb, self.root = tk, fd, mb, root
        self.img = None
        self.path = None
        self.ic = None
        self.photos = []
        root.title('Veranda Icon: icons from a picture')
        top = tk.Frame(root, padx=10, pady=8)
        top.pack(fill='x')
        tk.Button(top, text='Open picture...', command=self.open).pack(side='left')
        self.lbl = tk.Label(top, text='Open a picture (PNG, JPEG, GIF, BMP, WebP ...)' +
                            (' or drop one here' if self.dnd() else ''), anchor='w')
        self.lbl.pack(side='left', padx=10)

        self.cv = tk.Canvas(root, width=540, height=300, bg='#eeeeee', highlightthickness=0)
        self.cv.pack(padx=10)

        opts = tk.Frame(root, padx=10, pady=6)
        opts.pack(fill='x')
        self.v_dither = tk.BooleanVar(value=False)
        self.v_outline = tk.BooleanVar(value=False)
        self.v_trim = tk.BooleanVar(value=False)
        self.v_ink = tk.BooleanVar(value=True)
        self.v_fit = tk.StringVar(value='contain')
        self.v_scale = tk.StringVar(value='auto')
        self.v_bg = tk.StringVar(value='check')
        for t, v in (('Dither', self.v_dither), ('Outline', self.v_outline), ('Trim border', self.v_trim),
                     ('Ink for dark', self.v_ink)):
            tk.Checkbutton(opts, text=t, variable=v, command=self.update).pack(side='left')
        tk.Label(opts, text='   Fit:').pack(side='left')
        for t in ('contain', 'cover', 'stretch'):
            tk.Radiobutton(opts, text=t, value=t, variable=self.v_fit, command=self.update).pack(side='left')
        opts2 = tk.Frame(root, padx=10)
        opts2.pack(fill='x')
        tk.Label(opts2, text='Scaling:').pack(side='left')
        for t in ('auto', 'box', 'smooth', 'nearest'):
            tk.Radiobutton(opts2, text=t, value=t, variable=self.v_scale, command=self.update).pack(side='left')
        tk.Label(opts2, text='   Behind:').pack(side='left')
        for t, v in (('squares', 'check'), ('paper', 'paper'), ('desktop', 'sage')):
            tk.Radiobutton(opts2, text=t, value=v, variable=self.v_bg, command=self.draw).pack(side='left')

        bot = tk.Frame(root, padx=10, pady=8)
        bot.pack(fill='x')
        tk.Button(bot, text='Save icon files...', command=self.save).pack(side='left')
        tk.Button(bot, text='Put into a .cvt...', command=self.put).pack(side='left', padx=8)
        self.msg = tk.Label(bot, text='', anchor='w', justify='left')
        self.msg.pack(side='left', padx=6)
        self.draw()
        if picture:
            self.load(picture)

    def dnd(self):
        """drag and drop, when tkinterdnd2 is installed (pip install tkinterdnd2)"""
        try:
            from tkinterdnd2 import TkinterDnD
            TkinterDnD._require(self.root)
            self.root.drop_target_register('DND_Files')
            self.root.dnd_bind('<<Drop>>', lambda e: self.load(self.root.tk.splitlist(e.data)[0]))
            return True
        except Exception:
            return False

    def options(self):
        return Options(dither=self.v_dither.get(), outline=self.v_outline.get(), trim=self.v_trim.get(),
                       ink=self.v_ink.get(), fit=self.v_fit.get(), scale=self.v_scale.get())

    def open(self):
        p = self.fd.askopenfilename(title='A picture', filetypes=[
            ('Pictures', '*.png *.jpg *.jpeg *.gif *.bmp *.webp *.tif *.tiff *.ico *.svg'), ('All files', '*')])
        if p:
            self.load(p)

    def load(self, p):
        try:
            self.img = load(p)
        except Exception as e:
            self.mb.showerror('Veranda Icon', 'Cannot open %s:\n%s' % (p, e))
            return
        self.path = p
        self.lbl.config(text='%s (%d x %d)' % (os.path.basename(p), self.img.width, self.img.height))
        self.update()

    def update(self):
        if self.img is not None:
            self.ic = Icons(self.img, self.options(), default_name(self.path)[:40])
        self.draw()

    def photo(self, rows, scale):
        bg = {'check': None, 'paper': PAPER, 'sage': SAGE}[self.v_bg.get()]
        b = io.BytesIO()
        rows_image(rows, scale, bg).save(b, 'PNG')
        ph = self.tk.PhotoImage(data=base64.b64encode(b.getvalue()).decode('ascii'))
        self.photos.append(ph)
        return ph

    def draw(self):
        cv, s = self.cv, self.SCALE
        cv.delete('all')
        self.photos = []
        x = 16
        for title, w, h in (('32 x 32 colour', N, N), ('16 x 16 small', NS, NS), ('24 x 21 GEOS', MW, MH)):
            cv.create_text(x, 12, text=title, anchor='w')
            if self.ic:
                rows = {N: self.ic.big, NS: self.ic.small, MW: mono_rows(self.ic.mono)}[w]
                cv.create_image(x, 26, image=self.photo(rows, s), anchor='nw')
                cv.create_image(x, 26 + h * s + 12, image=self.photo(rows, 1), anchor='nw')
                cv.create_image(x + w + 12, 26 + h * s + 12, image=self.photo(rows, 2), anchor='nw')
            else:
                cv.create_rectangle(x, 26, x + w * s, 26 + h * s, outline='#999999', dash=(3, 3))
            x += w * s + 24

    def need(self):
        if not self.ic:
            self.mb.showinfo('Veranda Icon', 'Open a picture first.')
            return False
        return True

    def save(self):
        if not self.need():
            return
        d = self.fd.askdirectory(title='The folder for icon.txt, small.txt, icon.pbm ...')
        if not d:
            return
        nm = names('icon')
        paths = {k: os.path.join(d, nm[k]) for k in ('icon3', 'icon16', 'pbm', 'preview', 'basic')}
        if any(os.path.exists(p) for p in paths.values()) and not self.mb.askyesno(
                'Veranda Icon', 'Replace the icon files in %s?' % d):
            return
        try:
            done = write(self.ic, paths)
        except OSError as e:
            self.mb.showerror('Veranda Icon', str(e))
            return
        self.msg.config(text='Saved: ' + ', '.join(os.path.basename(p) for p in done))

    def put(self):
        if not self.need():
            return
        p = self.fd.askopenfilename(title='The program (.cvt) to give these icons',
                                    filetypes=[('Veranda programs', '*.cvt *.CVT'), ('All files', '*')])
        if not p:
            return
        if not self.mb.askyesno('Veranda Icon', 'Put the three icons into %s?\n(Its old icons are replaced; '
                                'the program itself is not changed.)' % os.path.basename(p)):
            return
        try:
            res, out = apply(self.ic, p)
        except (OSError, vpack.PackError) as e:
            self.mb.showerror('Veranda Icon', str(e))
            return
        errs = [t for lv, t in res if lv == 'error']
        warns = [t for lv, t in res if lv == 'warning']
        text = ('The icons are in %s.\n\nvpack.py --check: ' % os.path.basename(out) +
                ('%d error(s):\n' % len(errs) + '\n'.join(errs) if errs else 'no errors') +
                ('\n\nWarnings:\n' + '\n'.join(warns) if warns else ''))
        (self.mb.showerror if errs else self.mb.showinfo)('Veranda Icon', text)
        self.msg.config(text='Put into %s' % os.path.basename(out))


if __name__ == '__main__':
    sys.exit(main())
