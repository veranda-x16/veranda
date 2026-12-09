#!/bin/bash
# Gate iconconv (DECISIONS V778): tools/veranda-icon.py, icons from any
# picture, on the PC only (Python 3 and Pillow; no emulator).
#
#   tools/gate_iconconv.sh
#
# 1. test pictures made here: an RGBA picture with see-through corners
#    (300 x 300), a photo-like gradient (JPEG, 640 x 480), a 32 x 32 pixel
#    art picture in only the icons' palette (and see-through), the same 4
#    times as big, a GIF with a transparent entry, a BMP, a WebP
# 2. each converted (--all and the options): icon.txt 32 rows of 32,
#    small.txt 16 of 16, only '.', 'K', 'a'-'o'; vpack.py packs them (658
#    and 165 bytes); icon.pbm a 24 x 21 P1; icon.bin 63 bytes; icon.bas 24
#    ICON DATA lines; the preview a PNG of the expected size
# 3. see-through maps to '.' (and 0 in the 24 x 21 icon), the opaque middle
#    to colours; --no-ink uses no K; --outline draws the edge in K
# 4. the exact-palette 32 x 32 picture comes back exactly, also from 4x
#    and from its own preview's colours
# 5. --apply into a CVT packed here: vpack.py --check passes, the colour,
#    small and 24 x 21 icons in the file are the ones written; applied
#    twice (replacing) the same size; --apply-to leaves the original alone
# 6. vicon.py's old command line (--default, a 24 x 21 PNG); newapp.py
#    --icon in an SDK-shaped folder; the SDK installs veranda-icon.py
#    (tools/mksdk.sh's list); without Pillow a plain "pip install pillow"
# 7. the window (--gui-selftest) under xvfb-run when Tkinter and xvfb-run
#    are there (else skipped, said so)
set -e
cd "$(dirname "$0")/.."
OUT=build/gate/iconconv
PY="python3 -I -B"
ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY -c 'import PIL' 2>/dev/null || fail "Pillow is not installed (python3 -m pip install pillow)"
VI="$PY $(pwd)/tools/veranda-icon.py"
T=$(pwd)/tools

# 1. the pictures
$PY - "$OUT" <<'EOF' || fail "the test pictures"
import sys
sys.path.insert(0, 'tools')
from PIL import Image, ImageDraw
import mkicons3
o = sys.argv[1]
im = Image.new('RGBA', (300, 300), (0, 0, 0, 0))
d = ImageDraw.Draw(im)
d.ellipse((30, 30, 270, 270), fill=(230, 60, 60, 255), outline=(20, 20, 40, 255), width=12)
d.rectangle((120, 60, 180, 240), fill=(255, 230, 80, 255))
im.save(o + '/rgba.png')
g = Image.new('RGB', (640, 480))
g.putdata([(x * 255 // 639, y * 255 // 479, 128) for y in range(480) for x in range(640)])
g.save(o + '/photo.jpg', quality=90)
# pixel art: every colour, the ink and see-through
L = 'K' + mkicons3.LETTERS
rows = []
for y in range(32):
    r = ''
    for x in range(32):
        if (x < 2 or y < 2) or (x + y) % 11 == 0:
            r += '.'
        else:
            r += L[(x // 4 + y // 4 * 3) % 16]
    rows.append(r)
open(o + '/pixel.rows', 'w').write('\n'.join(rows) + '\n')
def rgb(ch):
    c = 0x223 if ch == 'K' else mkicons3.PAL[mkicons3.LETTERS.index(ch)]
    return ((c >> 8 & 15) * 17, (c >> 4 & 15) * 17, (c & 15) * 17, 255)
p = Image.new('RGBA', (32, 32))
p.putdata([(0, 0, 0, 0) if ch == '.' else rgb(ch) for r in rows for ch in r])
p.save(o + '/pixel.png')
p.resize((128, 128), Image.NEAREST).save(o + '/pixel4.png')
q = Image.new('P', (40, 30), 0)
q.putpalette([255, 255, 255, 40, 120, 220, 250, 160, 50] + [0] * (253 * 3))
dq = ImageDraw.Draw(q)
dq.rectangle((5, 5, 34, 24), fill=1)
dq.rectangle((12, 10, 27, 19), fill=2)
q.save(o + '/pal.gif', transparency=0)
Image.new('RGB', (50, 50), (60, 160, 90)).save(o + '/plain.bmp')
try:
    im.save(o + '/rgba.webp')
except Exception:
    pass
EOF
ok "the test pictures: RGBA 300x300 see-through, JPEG gradient 640x480, pixel art 32x32 and 128x128, GIF, BMP$([ -f "$OUT/rgba.webp" ] && echo ", WebP")"

# 2. converted
conv() {        # $1 the picture, $2 the folder, then options
	local p=$1 d=$2
	shift 2
	$VI "$OUT/$p" --all -o "$OUT/$d" --name "Gate $d" -q "$@" || fail "veranda-icon.py $p $*"
}
conv rgba.png rgba
conv rgba.png rgba_o --outline
conv rgba.png rgba_n --no-ink
conv rgba.png rgba_c --fit cover --dither
conv rgba.png rgba_t --trim --fit stretch --scale smooth
conv photo.jpg photo
conv photo.jpg photo_d --dither --fit cover
conv pixel.png pixel
conv pixel4.png pixel4
conv pal.gif gif
conv plain.bmp bmp
[ -f "$OUT/rgba.webp" ] && conv rgba.webp webp
$PY - "$OUT" <<'EOF' || fail "the files written"
import os, sys
sys.path.insert(0, 'tools')
from PIL import Image
import mkicons3, vicon, vpack
o = sys.argv[1]
ok = set('.K' + mkicons3.LETTERS)
def rows(p, n):
    rs = [ln.rstrip('\n') for ln in open(p) if ln.strip() and not ln.startswith(('#', 'icon ', 'for '))]
    assert len(rs) == n and all(len(r) == n for r in rs), '%s: not %d rows of %d' % (p, n, n)
    assert all(set(r) <= ok for r in rs), '%s: a character not ., K or a-o' % p
    return rs
n = 0
for d in sorted(os.listdir(o)):
    if not os.path.isdir(os.path.join(o, d)):
        continue
    f = lambda x: os.path.join(o, d, x)
    rows(f('icon.txt'), 32)
    rows(f('small.txt'), 16)
    assert len(vpack.icon3_bytes(f('icon.txt'))) == 658, d
    assert len(vpack.icon16_bytes(f('small.txt'))) == 165, d
    assert open(f('icon.txt')).readlines()[2].strip() == 'icon Gate ' + d, d
    w, h, px = vicon.read_pbm(open(f('icon.pbm'), 'rb').read())
    assert (w, h) == (24, 21), d
    assert vicon.icon_bytes(f('icon.pbm')) == open(f('icon.bin'), 'rb').read(), d + ': icon.bin is not icon.pbm'
    assert os.path.getsize(f('icon.bin')) == 63, d
    b = [ln for ln in open(f('icon.bas')) if ln.startswith('ICON DATA ')]
    assert len(b) == 24, d + ': %d ICON DATA lines' % len(b)
    assert Image.open(f('icon-preview.png')).size == (640, 352), d
    n += 1
EOF
ok "$(ls -d "$OUT"/*/ | wc -l) conversions (RGBA, outline, no ink, cover + dither, trim + stretch + smooth, JPEG, JPEG dithered, pixel art, 4x, GIF, BMP$([ -f "$OUT/rgba.webp" ] && echo ", WebP")): rows, letters, packed 658 / 165 bytes, P1 24x21, 63 bytes, 24 ICON DATA lines, the preview 640x352"

# 3. see-through, ink
$PY - "$OUT" <<'EOF' || fail "see-through or the ink"
import sys
sys.path.insert(0, 'tools')
import vicon
o = sys.argv[1]
def rows(p):
    return [ln.rstrip('\n') for ln in open(p) if ln.strip() and not ln.startswith(('#', 'icon ', 'for '))]
for d in ('rgba', 'rgba_o', 'rgba_n', 'webp') if __import__('os').path.isdir(o + '/webp') else ('rgba', 'rgba_o', 'rgba_n'):
    b, s = rows('%s/%s/icon.txt' % (o, d)), rows('%s/%s/small.txt' % (o, d))
    for r in (b, s):
        n = len(r)
        assert all(r[y][x] == '.' for y, x in ((0, 0), (0, n - 1), (n - 1, 0), (n - 1, n - 1), (1, 1))), d + ': a corner is not see-through'
        assert r[n // 2][n // 2] not in '.K', d + ': the middle is not a colour'
        assert r[n // 2][n // 2 - n // 4] == 'k', d + ': the red is not red (k): %r' % r[n // 2]
        assert r[n // 2][n // 2] == 'h', d + ': the yellow is not yellow (h)'
    w, h, px = vicon.read_pbm(open('%s/%s/icon.pbm' % (o, d), 'rb').read())
    assert px[0][0] == 0 and px[20][23] == 0, d + ': the 24 x 21 corner is ink'
    assert any(px[10]), d + ': the 24 x 21 icon is empty'
assert not any('K' in r for r in rows(o + '/rgba_n/icon.txt') + rows(o + '/rgba_n/small.txt')), '--no-ink has K'
assert 'K' in ''.join(rows(o + '/rgba/icon.txt')), 'the dark outline is not K'
ob = rows(o + '/rgba_o/icon.txt')
for y in range(32):
    for x in range(32):
        if ob[y][x] != '.' and any(not (0 <= x + dx < 32 and 0 <= y + dy < 32) or ob[y + dy][x + dx] == '.'
                                   for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
            assert ob[y][x] == 'K', '--outline: (%d, %d) at the edge is not K' % (x, y)
g = rows(o + '/gif/icon.txt')
assert g[0] == '.' * 32 and g[16][1] == '.' and g[16][16] != '.', 'the GIF\'s transparent entry'
assert all(set(r) <= set('.m') for r in rows(o + '/bmp/icon.txt')) and 'm' in rows(o + '/bmp/icon.txt')[16], 'the BMP\'s green is not m'
EOF
ok "see-through corners '.' (32, 16) and 0 (24 x 21), the red 'k', the yellow 'h'; --no-ink no K; --outline every edge pixel K; the GIF's transparent entry; the BMP's green 'm'"

# 4. lossless
$PY - "$OUT" <<'EOF' || fail "the exact-palette picture does not come back exactly"
import sys
sys.path.insert(0, 'tools')
from PIL import Image
o = sys.argv[1]
want = open(o + '/pixel.rows').read().split()
def rows(p):
    return [ln.rstrip('\n') for ln in open(p) if ln.strip() and not ln.startswith(('#', 'icon ', 'for '))]
assert rows(o + '/pixel/icon.txt') == want, '32 x 32'
assert rows(o + '/pixel4/icon.txt') == want, '128 x 128 (4x)'
# the preview's 8x picture (its see-through a checkerboard) read back
pv = Image.open(o + '/pixel/icon-preview.png').convert('RGB')
import importlib.util
spec = importlib.util.spec_from_file_location('vi', 'tools/veranda-icon.py')
vi = importlib.util.module_from_spec(spec)
spec.loader.exec_module(vi)
back = {v: k for k, v in vi.RGB.items()}
got = [''.join(back.get(pv.getpixel((16 + x * 8 + 2, 16 + y * 8 + 2)), '.') for x in range(32)) for y in range(32)]
assert got == want, 'the preview'
EOF
ok "the 32 x 32 exact-palette picture (16 colours with the ink, see-through) comes back exactly, from 128 x 128 too, and the preview shows it"

# 5. --apply
A=$OUT/app
mkdir -p "$A"
printf 'name = Gate Icon\nclass = GateIcon\nauthor = Gate\ndescription = gate iconconv\napi = 1\n' > "$A/app.hdr"
printf '\001\010\140' > "$A/main.prg"
$PY tools/vpack.py -o "$A/app.cvt" "$A/app.hdr" "$A/main.prg" || fail "vpack.py packs the test program"
cp "$A/app.cvt" "$A/orig.cvt"
$VI --apply "$A/app.cvt" "$OUT/rgba.png" --outline > "$A/apply.txt" || { cat "$A/apply.txt"; fail "--apply"; }
$PY tools/vpack.py --check "$A/app.cvt" > "$A/check.txt" || { cat "$A/check.txt"; fail "vpack.py --check after --apply"; }
grep -q 'good: no errors, no warnings' "$A/check.txt" || { cat "$A/check.txt"; fail "vpack.py --check: warnings after --apply"; }
S1=$(stat -c %s "$A/app.cvt")
$VI --apply "$A/app.cvt" "$OUT/rgba.png" --outline -q || fail "--apply again"
[ "$(stat -c %s "$A/app.cvt")" = "$S1" ] || fail "--apply twice changes the size"
$VI --apply "$A/orig.cvt" "$OUT/pixel.png" --apply-to "$A/copy.cvt" -q || fail "--apply-to"
$PY tools/vpack.py --list "$A/orig.cvt" | grep -q '^icon3' && fail "--apply-to changed the original"
$PY tools/vpack.py --list "$A/copy.cvt" | grep -q '^icon3' || fail "--apply-to: no colour icon in the copy"
$VI "$OUT/rgba.png" --outline -o "$A/files" -q --all
$VI "$OUT/pixel.png" -o "$A/pfiles" -q --all
$PY - "$A" <<'EOF' || fail "the icons in the CVT are not the ones written"
import sys
sys.path.insert(0, 'tools')
import vpack
a = sys.argv[1]
for cvt, fs in (('app.cvt', 'files'), ('copy.cvt', 'pfiles')):
    d = open('%s/%s' % (a, cvt), 'rb').read()
    off = int.from_bytes(d[225 + 2:225 + 5], 'little')
    assert d[off:] == vpack.icon3_bytes('%s/%s/icon.txt' % (a, fs)), cvt + ': colour icon'
    assert d[off - 165:off] == vpack.icon16_bytes('%s/%s/small.txt' % (a, fs)), cvt + ': small icon'
    assert d[257:320] == open('%s/%s/icon.bin' % (a, fs), 'rb').read(), cvt + ': 24 x 21 icon'
    assert vpack.check(d) and not [t for lv, t in vpack.check(d) if lv == 'error'], cvt
EOF
ok "--apply: vpack.py --check good (no errors, no warnings), the colour, small and 24 x 21 icons are the files'; twice the same size ($S1 bytes); --apply-to a copy"

# 6. vicon.py, newapp.py --icon, the SDK, no Pillow
$PY tools/vicon.py --default "$OUT/def.bin" && [ "$(stat -c %s "$OUT/def.bin")" = 63 ] || fail "vicon.py --default"
$PY -c "from PIL import Image; Image.new('L', (24, 21), 255).save('$OUT/w.png')"
$PY tools/vicon.py "$OUT/w.png" "$OUT/w.bin" && [ "$(stat -c %s "$OUT/w.bin")" = 63 ] || fail "vicon.py with a 24 x 21 PNG"
F=$OUT/fakesdk
mkdir -p "$F/include" "$F/tools" "$F/template"
: > "$F/include/veranda.h"
cp -r sdk/template/c "$F/template/c"
cp tools/newapp.py tools/veranda-icon.py tools/vpack.py tools/mkicons3.py tools/vicon.py "$F/tools/"
(cd "$OUT" && $PY "$(pwd)/fakesdk/tools/newapp.py" "Gate Pic" newpic --icon "$(pwd)/rgba.png" --no-build > newapp.txt 2>&1) \
	|| { cat "$OUT/newapp.txt"; fail "newapp.py --icon"; }
cmp -s "$OUT/newpic/icon.txt" sdk/template/c/icon.txt && fail "newapp.py --icon kept the template's icon"
grep -q '^icon Gate Pic$' "$OUT/newpic/icon.txt" && grep -q '^icon Gate Pic$' "$OUT/newpic/small.txt" || fail "newapp.py --icon: the icon's name"
$PY -c "import sys; sys.path.insert(0, 'tools'); import vpack; vpack.icon3_bytes('$OUT/newpic/icon.txt'); vpack.icon16_bytes('$OUT/newpic/small.txt')" \
	|| fail "newapp.py --icon: the icons do not pack"
grep -q 'tools/veranda-icon.py "\$DEST/tools/"' tools/mksdk.sh || fail "tools/mksdk.sh does not install veranda-icon.py"
if python3 -I -S -B tools/veranda-icon.py "$OUT/rgba.png" -o "$OUT/nopil" > "$OUT/nopil.txt" 2>&1; then
	python3 -I -S -c 'import PIL' 2>/dev/null || fail "without Pillow it did not stop"
	ok "(Pillow is importable without site-packages here: the no-Pillow message not tried)"
else
	grep -q 'pip install pillow' "$OUT/nopil.txt" || { cat "$OUT/nopil.txt"; fail "without Pillow: no plain message"; }
fi
ok "vicon.py --default and a 24 x 21 PNG; newapp.py --icon (in an SDK-shaped folder) writes icon.txt and small.txt from the picture; mksdk.sh installs veranda-icon.py; without Pillow: \"$(grep -m1 'pip install' "$OUT/nopil.txt" | sed 's/^ *//')\""

# 7. the window
if python3 -c 'import tkinter' 2>/dev/null && command -v xvfb-run >/dev/null; then
	timeout 60 xvfb-run -a $VI --gui-selftest "$OUT/rgba.png" > "$OUT/gui.txt" 2>&1 || { cat "$OUT/gui.txt"; fail "the window (--gui-selftest)"; }
	ok "the window opens with a picture and closes (xvfb-run)"
else
	ok "the window: skipped (no Tkinter or no xvfb-run here)"
fi
echo "GATE iconconv: PASS"
