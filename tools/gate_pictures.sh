#!/bin/bash
# Gate pictures (DECISIONS V310): Veranda Pictures (apps/pictures), stage P1
# of veranda-dist/VERANDA_WEB_PLAN.md: GIF and BMP through the SDK's shared
# decoders, 236 colours of each picture's own, canvas mode.
#
#   tools/gate_pictures.sh        (OUT=... where the results go, default build/gate/pictures)
#
# 1. the kernel, the SDK installed; apps/pictures' bars (mkbars.py --check)
#    and tests/pictures_script.h (what pictures_script.py writes); the
#    program built against the SDK (its CVT: class VPictures, 320x240,
#    documents JPG PNG GIF BMP, a colour icon; main RAM below its C stack)
#    and its test build (PICS_TEST: tests/pictures_play.c)
# 2. a folder of pictures (tests/pictures_fixture.py: BMPs of 24 and 8 bits
#    and RLE8, GIFs plain, interlaced and with a local palette, transparency
#    and a smaller image, a JPEG and a PNG, 640 x 480 to 1024 x 768 and 1200
#    wide); the session on the host folder: started as the desktop starts
#    it with Bay at dusk.bmp, then scripted keys (next, previous, Tab, D
#    three times, the read speed, 200 frames idle, round the folder, Esc):
#    tests/check_pictures.py compares every step's canvas and palette with
#    tests/pic_model.py byte for byte; the screenshots, light and dark
# 3. the same session on an SD card image: the same steps logged, steps 1, 2,
#    9-11, 14 and 16 (GIFs, JPEGs, PNGs, a BMP: rows that cross the card's
#    reads) the same bytes; the card's read speed (the emulator's)
# 4. the shell's double click on Cat.gif starts Veranda Pictures with it
#    (PICS DOC Cat.gif), its screen the session's; (V325) the same for
#    Photo.jpeg (.jpeg opens as JPG)
# 5. (V457) Use as wallpaper through the desktop: the shell's double click
#    on "Wall Harbour.jpg" (the test build: W, then back to the desktop);
#    the wallpaper file the model's byte for byte (tests/pictures_wall.py),
#    mkwall.py --check's version 3 under 150 tiles, WALLPAPER.CFG naming it;
#    the shell shows it (tests/check_tile.py desk: the tiles, the palette
#    rows, every card's map entry outside window 0)
#
# (V450-V458, stages P3 and P4) the session also zooms and pans (Tower.bmp
# RLE8, Zebra wide.gif, Harbour.jpg at 100 % and 200 %: the JPEG decoded at
# its size with the IDCT of the window's blocks alone, Kite.png Adam7,
# Map.png, Portrait.jpg turned), shows the info (EXIF's camera and date:
# PICS INFO lines the model's), saves Portrait.cvt (Colour Paint's
# document: tests/check_paint.py's reader), opens pictures again from their
# quick copies in .PICS (no decode; each quick copy decoded is the canvas),
# shows Old film.jpg (progressive) from its first scan, plays
# Zoetrope.gif's five frames and the first again (from the frames kept),
# makes its wallpaper, and the filmstrip (thumbnails from quick copies and
# decoded); every step's canvas and palette the model's
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/pictures}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
$PY -c "import PIL" 2>/dev/null || fail "Python's Pillow is needed (the fixtures' JPEG and PNG, the screenshots)"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$OUT/sdk
$PY apps/pictures/mkbars.py --check || fail "apps/pictures/bars.h is not what mkbars.py writes"
$PY tests/pictures_script.py "$OUT/pictures_script.h" && cmp -s "$OUT/pictures_script.h" tests/pictures_script.h \
	|| fail "tests/pictures_script.h is not what tests/pictures_script.py writes"

# ---------------------------------------------------------------- 1. the builds
mkdir -p "$OUT/app" "$OUT/test"
make -s -C apps/pictures SDK="$SDK" OUT="$OUT/app" >"$OUT/app/build.log" 2>&1 \
	|| { cat "$OUT/app/build.log"; fail "Veranda Pictures does not build"; }
make -s -C apps/pictures test SDK="$SDK" OUT="$OUT/test" >"$OUT/test/build.log" 2>&1 \
	|| { cat "$OUT/test/build.log"; fail "Veranda Pictures' test build"; }
A=$OUT/app/Pictures.cvt
field() { $PY "$SDK/tools/vpack.py" --list "$1" | sed -n "s/^$2 *//p"; }
[ "$(field "$A" 'geos type')" = 6 ] && [ "$(field "$A" class)" = 'VPictures   V1.0' ] && [ "$(field "$A" mode)" = 320x240 ] \
	&& [ "$(field "$A" documents)" = 'JPG PNG GIF BMP' ] || fail "Pictures.cvt: type, class, mode, documents"
case "$(field "$A" icon3)" in "16 tiles,"* | [0-9]" tiles,"* | 1[0-5]" tiles,"*) ;; *) fail "Pictures.cvt: no colour icon" ;; esac
seg() { sed -n "s/^$2 *[0-9A-F]* *\([0-9A-F]*\) *\([0-9A-F]*\).*/\1 \2/p" "$1" | head -1; }
for b in app test; do
	read -r end _ <<<"$(seg "$OUT/$b/pictures.map" BSS)"
	[ $((16#$end)) -lt $((16#8500)) ] || fail "Pictures ($b): main RAM to \$$end, past its C stack (\$8500-\$87FF)"
	eval "end_$b=\$end"
done
# (V450) each overlay's end (its last segment), under $C000
ovl() { sed -n '/^Segment list/,/^Exports/p' "$OUT/$2/pictures.map" | awk -v n="$1" '
	$1 ~ "^(OVERLAY|OVL)" n "(RO|DATA|BSS)?$" { e = strtonum("0x" $3); if (e > m) m = e } END { printf "%X", m }'; }
ends=""
for b in app test; do
	for n in 1 2 3 4 5 6 7 8 9 10 11 12; do
		e=$(ovl $n $b)
		[ $((16#$e)) -lt $((16#C000)) ] || fail "Pictures ($b): overlay $n to \$$e"
		[ $b = app ] && ends="$ends $n \$$e,"
	done
done
ok "Veranda Pictures builds: main RAM \$0801-\$${end_app#00} (test build \$${end_test#00}; the C stack \$8500-\$87FF); the overlays' ends:${ends%,}; its CVT $(stat -c %s "$A") bytes"

# ---------------------------------------------------------------- 2. the session
F=$OUT/folder
$PY tests/pictures_fixture.py "$F" || fail "tests/pictures_fixture.py"
R=$OUT/host
mkdir -p "$R" "$OUT/png"
cp "$F"/* "$R/"
cp "$OUT/test/Pictures.cvt" "$R/AUTOSTART.cvt"
cp build/VERANDA.PRG build/VERANDA.SYS "$R/"
(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT 900 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run -warp -sound none -echo \
	-dump V > console.txt 2>&1) || true
[ -f "$R/dump.bin" ] || { tr -d '\r' < "$R/console.txt" | grep -a "PICS\|PANIC" | tail; fail "the session did not end"; }
echo "== the session (host folder)"
mkdir -p "$OUT/pictures"
$PY tests/check_pictures.py "$R" "$OUT/png" "$OUT/pictures" || fail "the session against the model"
$PY tools/vram2png.py --color --scale 2 "$R/dump.bin" "$OUT/png/end.png" 320 240 || fail "vram2png"
# (V459) the console's lines, each PICS and TIME one on a line of its own (a
# DOS command's echo may come before it)
lines() { tr -d '\r' < "$1" | sed 's/PICS /\nPICS /g; s/TIME /\nTIME /g'; }
times() {
	lines "$1/console.txt" | awk '
		/^PICS DOC/ { sub(/^PICS DOC /, ""); name = $0 }
		/^PICS STEP/ { if (d != "") printf "%s%s %s: decode %s, histogram %s, median cut %s, dither %s", sep, $3 + 0 == 0 ? "" : "", $4 "x" $5, d, h, m, t; if (d != "") sep = "; "; d = "" }
		/^TIME decode/ { d = sprintf("%.1f s", strtonum("0x" $3) / 8e6) }
		/^TIME histogram/ { hc = strtonum("0x" $3); h = sprintf("%.1f s", hc / 8e6) }
		/^TIME median cut/ { m = sprintf("%.1f s", (strtonum("0x" $4) - hc) / 8e6) }
		/^TIME dither/ { t = sprintf("%.1f s", strtonum("0x" $3) / 8e6) }
		END { print "" }'
}
echo "times at 8 MHz (the emulator's cycle counter; each picture's first showing): $(times "$R")"
# (V455, V457) the quick copies' and the wallpaper's
echo "quick copies at 8 MHz: $(lines "$R/console.txt" | awk '/^TIME quick save/ { s += strtonum("0x" $4); ns++ }
	/^TIME quick open/ { o += strtonum("0x" $4); no++ }
	END { printf "%d written, %.2f s each on average; %d opened, %.2f s each", ns, s / (ns ? ns : 1) / 8e6, no, o / (no ? no : 1) / 8e6 }')"
rd() {
	tr -d '\r' < "$1/console.txt" | sed -n 's/^PICS READ \([0-9A-F]*\) \([0-9A-F]*\) \([0-9A-F]*\)$/\1 \2 \3/p' \
		| awk '{ n = strtonum("0x" $1); a = strtonum("0x" $2) / 8e6; b = strtonum("0x" $3) / 8e6
			printf "%d bytes: 256 a call %.2f s (%.0f KB/s), 8,192 a call into a bank %.2f s (%.0f KB/s)", n, a, n / a / 1024, b, n / b / 1024 }'
}
echo "read speed, host folder (the emulator's): $(rd "$R")"

# ---------------------------------------------------------------- 3. on an SD card image
S=$OUT/sd
mkdir -p "$S/card" "$S/out"
cp "$F"/* "$S/card/"
cp "$OUT/test/Pictures.cvt" "$S/card/AUTOSTART.cvt"
cp build/VERANDA.SYS "$S/card/"
$PY tools/vcard.py make --mb 64 "$S/sd.img" "$S/card" >/dev/null || fail "vcard make"
cp build/VERANDA.PRG "$S/"
(cd "$S" && SDL_VIDEODRIVER=dummy timeout -s INT 900 "$EMU" -rom "$ROM" -sdcard sd.img -prg VERANDA.PRG -run -warp \
	-sound none -echo > console.txt 2>&1) || true
st() { lines "$1/console.txt" | grep -a '^PICS STEP'; }
[ -n "$(st "$S")" ] && [ "$(st "$S")" = "$(st "$R")" ] || { st "$S" | tail -3; fail "the SD card's session: its steps are not the host's"; }
for k in 01:Cat.gif 02:Dunes.gif 09:Harbour.jpg 10:Kite.png 11:"Lake 1024.bmp" 14:Map.png 16:Portrait.jpg; do
	n=${k%%:*}
	$PY tools/vcard.py get "$S/sd.img" SHOT$n.RAW "$S/out/SHOT$n.RAW" >/dev/null || fail "vcard get SHOT$n.RAW"
	cmp -s "$S/out/SHOT$n.RAW" "$R/SHOT$n.RAW" || fail "the SD card's step $n (${k#*:}) is not the host's"
done
ok "the session on an SD card image: the same $(st "$S" | wc -l) steps, steps 1, 2, 9-11, 14, 16 (the GIFs, the JPEGs, the PNGs, Lake 1024.bmp) the same bytes"
echo "read speed, SD card image (the emulator's): $(rd "$S")"

# ---------------------------------------------------------------- 4. from the desktop
mkdir -p "$OUT/shell"
cp -r shell/* "$OUT/shell/"
rm -f "$OUT/shell"/*.cvt "$OUT/shell"/*.bin
make -s -C "$OUT/shell" SDK="$SDK" >"$OUT/shell.log" 2>&1 || { tail "$OUT/shell.log"; fail "the shell does not build"; }
# (V325) a .jpeg names no slot of its own: the shell takes it for JPG
for k in Cat.gif:Cat.gif:01 Portrait.jpg:Photo.jpeg:16; do
	src=${k%%:*}
	k=${k#*:}
	doc=${k%%:*}
	step=${k#*:}
	D=$OUT/doc-${doc%%.*}
	mkdir -p "$D"
	cp "$OUT/shell/SHELL.cvt" build/VERANDA.SYS build/VERANDA.PRG "$D/"
	cp "$OUT/test/Pictures.cvt" "$D/Pictures.cvt"
	cp "$F/$src" "$D/$doc"
	$PY tests/view_fixture.py --shell "$D" "$doc" || fail "the shell's script"
	(cd "$D" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run -warp -sound none -echo \
		> console.txt 2>&1) || true
	tr -d '\r' < "$D/console.txt" | grep -a -q "^PICS DOC $doc$" || { tail -5 "$D/console.txt"; fail "the shell did not start Veranda Pictures with $doc"; }
	cmp -s -n 77312 "$D/SHOT00.RAW" "$R/SHOT$step.RAW" || fail "$doc from the desktop: its canvas and palette are not the session's"
done
ok "a double click on Cat.gif, and on Photo.jpeg, in the shell starts Veranda Pictures with it (PICS DOC), its canvas and palette the session's"

# ---------------------------------------------------------------- 5. the wallpaper on the desktop
D=$OUT/wall
mkdir -p "$D/VERANDA/APPS" "$D/DOCUMENTS"             # (the card's layout: the shell finds /VERANDA again)
cp build/VERANDA.SYS build/VERANDA.PRG "$D/"
cp "$OUT/shell/SHELL.cvt" "$D/VERANDA/"
cp "$OUT/test/Pictures.cvt" "$D/VERANDA/APPS/Pictures.cvt"
cp "$F/Harbour.jpg" "$D/DOCUMENTS/Wall Harbour.jpg"
$PY tests/pictures_wall.py script "$D" "Wall Harbour.jpg" || fail "tests/pictures_wall.py script"
(cd "$D" && SDL_VIDEODRIVER=dummy timeout -s INT 600 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run -warp -sound none -echo \
	-dump V > console.txt 2>&1) || true
for l in "PICS DOC Wall Harbour.jpg" "PICS WALLPAPER Wall Harbour" "PICS DESKTOP" "SHELL DONE"; do  # (a DOS command's echo may come first)
	tr -d '\r' < "$D/console.txt" | grep -a -q "$l" || { tr -d '\r' < "$D/console.txt" | grep -a "PICS\|SHELL" | tail -5; fail "the wallpaper's run: no $l"; }
done
$PY tests/pictures_wall.py check "$D" "Wall Harbour.jpg" || fail "the wallpaper against the model"
n=$($PY tools/mkwall.py --check "$D/VERANDA/WALLPAPERS/Wall Harbour.cvt" | sed -n '1s/^version 3, variant 0: \([0-9]*\) tiles.*/\1/p')
[ -n "$n" ] && [ "$n" -lt 150 ] || fail "Wall Harbour.cvt: mkwall.py --check: $n tiles (fewer than 150 wanted)"
$PY tests/check_tile.py desk "$D/dump.bin" "$D/VERANDA/WALLPAPERS/Wall Harbour.cvt" 0 --skip 2,4,62,50 \
	|| fail "the desktop does not show the wallpaper"
$PY tools/vram2png.py --color "$D/dump.bin" "$OUT/pictures/wallpaper-desktop.png" 2>/dev/null || true
wt=$(lines "$D/console.txt" | awk '/^TIME wall file/ { printf "%.1f", strtonum("0x" $4) / 8e6 }')
ok "W in Veranda Pictures ($wt s at 8 MHz), then the desktop: Wall Harbour.cvt ($n tiles, mkwall.py --check), the shell shows it (gate tile's check: tiles, palette rows, the map outside window 0): $OUT/pictures/wallpaper-desktop.png"
echo "screenshots: $OUT/png/NN-<picture>-light.png and -dark.png (each step, 640 x 480), $OUT/png/end.png (the dump at Esc); $OUT/pictures/: zoom, info, the filmstrip, the animation's frames, the progressive JPEG, the wallpaper on the desktop"
echo "GATE pictures: PASS"
