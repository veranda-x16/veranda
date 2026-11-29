#!/bin/bash
# Gate boxes (DECISIONS V240): a dialog box at the default position fits
# its texts (kernel/c/dlgfit.s), and the programs' box texts fit.
#
#   tools/gate_boxes.sh        (OUT=... where the results go, default build/gate/boxes)
#
# 1. tools/check_boxes.py: every text the programs here give a box (the
#    literals of ui_message, ui_confirm, ui_ask, vr_alert, the programs'
#    own message, yesno, ask and the like, the DBTXTSTR items, the
#    kernel's own boxes) measured with the UI font: none cut with the
#    new sizing (the ones GEOS's box cut are listed)
# 2. each case of tests/boxes.py (short, the two questions of Veranda
#    Update, long, very long, Polish, 30 cards asked for, a text input,
#    a word wider than a line, a bold headline, no DB_WIDTH) as TEST.PRG:
#    the box on the screen (the VRAM dump) against the model: no ink
#    outside the box and its shadow, the frame where the model puts it,
#    every word of the texts where the model wraps it; the short one the
#    size GEOS's is (24 x 12 cards)
# 3. BASE=<a git revision>: the same cases on that revision's kernel,
#    drawn only (the "before" pictures), into $OUT/before
# Pictures: $OUT/<case>.png (the box and its surroundings).
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/boxes}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"

# 1. the programs' texts
$PY tools/check_boxes.py > "$OUT/texts.txt" || { cat "$OUT/texts.txt"; fail "a program's box text is cut"; }
grep -E '^(ok|SUMMARY)' "$OUT/texts.txt"

# 2. the cases
run() {     # case, dir, kernel dir [--old]
	local T=$2/$1
	mkdir -p "$T"
	$PY tests/boxes.py inc "$1" "$T/case.inc" $4
	ca65 --cpu 65C02 -I build/gen -I inc -I "$T" $BOXDEFS tests/boxes.s -o "$T/boxes.o" || fail "tests/boxes.s ($1)"
	ca65 tests/prghdr.s -o "$T/prghdr.o"
	ld65 -C cfg/testprg.cfg "$T/prghdr.o" "$T/boxes.o" -o "$T/TEST.PRG" || fail "tests/boxes.s does not link ($1)"
	cp "$3/VERANDA.PRG" "$3/VERANDA.SYS" "$T/"
	(cd "$T" && SDL_VIDEODRIVER=dummy timeout -s INT 60 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V > console.txt 2>&1) || true
	[ -f "$T/dump.bin" ] || { tail -20 "$T/console.txt"; fail "the test did not finish ($1)"; }
	grep -q "BOXES the box closed" "$T/console.txt" && fail "the box closed by itself ($1)"
	return 0
}
for c in $($PY tests/boxes.py cases); do
	run "$c" "$OUT/run" build
	$PY tests/boxes.py check "$c" "$OUT/run/$c/dump.bin" "$OUT/$c.png" | tee "$OUT/$c.txt" | grep -v '^LINE' \
		|| fail "the box of $c"
	grep -q '^FAIL' "$OUT/$c.txt" && fail "the box of $c"
done
grep -q 'BOX   short 224,192-415,287 (24 x 12 cards)' "$OUT/short.txt" || fail "the short box is not GEOS's (24 x 12 cards at 224,192)"
ok "the short box is GEOS's own (24 x 12 cards, centred)"
# (V264) Return and Esc typed before the box opened do not answer it: the
# short case with both in the ROM's keyboard queue first, the box still
# there 150 frames later, drawn the same
BOXDEFS="-D TYPEAHEAD" run short "$OUT/run/ahead" build
BOXDEFS=
$PY tests/boxes.py check short "$OUT/run/ahead/short/dump.bin" "$OUT/ahead.png" | grep -v '^LINE' > "$OUT/ahead.txt" \
	|| { cat "$OUT/ahead.txt"; fail "the box after keys typed ahead"; }
grep -q '^FAIL' "$OUT/ahead.txt" && { cat "$OUT/ahead.txt"; fail "the box after keys typed ahead"; }
ok "Return and Esc typed before a box opened: the box stays (the queues emptied when it opens)"

# (V265) vr_alert in the 320 x 240 mode, with texts that would take 70
# cards at 640: on the screen, its frame whole (tests/vralert320.c)
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
A=$OUT/run/alert320
mkdir -p "$A"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" --asm-include-dir "$SDK/include" -C "$SDK/cfg/app-c.cfg" -o "$A/app.bin" \
	tests/vralert320.c tests/vralert320s.s "$SDK/lib/veranda.lib" || fail "tests/vralert320.c does not build"
$PY -c "import sys; d=open(sys.argv[1],'rb').read(); open(sys.argv[2],'wb').write(bytes([1,8])+d)" "$A/app.bin" "$A/TEST.PRG"
cp build/VERANDA.PRG build/VERANDA.SYS "$A/"
(cd "$A" && SDL_VIDEODRIVER=dummy timeout -s INT 60 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo -dump V > console.txt 2>&1) || true
[ -f "$A/dump.bin" ] || { tail -10 "$A/console.txt"; fail "the 320 x 240 alert: no dump"; }
grep -q "the box closed" "$A/console.txt" && fail "the 320 x 240 alert closed by itself"
$PY tools/vram2png.py --color "$A/dump.bin" "$OUT/alert320.png" 320 240 >/dev/null || fail "vram2png"
$PY - "$A/dump.bin" <<'EOF' || fail "vr_alert at 320 x 240"
import sys
v = open(sys.argv[1], 'rb').read()[-132878:]
px = lambda x, y: v[y * 40 + x // 8] >> (7 - x % 8) & 1
def run(y):     # the longest run of ink in row y: (length, left, right)
    best, x = (0, 0, 0), 0
    while x < 320:
        if px(x, y):
            a = x
            while x < 320 and px(x, y):
                x += 1
            best = max(best, (x - a, a, x - 1))
        x += 1
    return best
rows = [(y,) + run(y) for y in range(240)]
long = [r for r in rows if r[1] >= 160]
assert long, 'no frame: the box is not on the screen'
top, bot = long[0], long[-1]
assert bot[0] - top[0] >= 60, 'the frame\'s top at %d, no bottom below it' % top[0]
w = top[3] - top[2] + 1
assert w <= 304, 'the box %d pixels wide (the screen less 16 is 304)' % w
ink = sum(px(x, y) for y in range(top[0] + 2, bot[0] - 2) for x in range(top[2] + 2, top[3] - 1))
assert ink > 500, 'the box holds %d ink pixels (no text?)' % ink
print('ok    vr_alert at 320 x 240: the box %d pixels wide at %d-%d, its frame lines %d to %d, %d ink pixels in it'
      % (w, top[2], top[3], top[0], bot[0], ink))
EOF
ok "vr_alert in the 320 x 240 mode on the screen ($OUT/alert320.png)"


# 3. before
if [ -n "$BASE" ]; then
	B=$OUT/base
	rm -rf "$B"
	mkdir -p "$B"
	git archive "$BASE" | tar -x -C "$B"
	(cd "$B" && $PY tools/kbuild.py >/dev/null) || fail "the kernel of $BASE"
	mkdir -p "$OUT/before"
	for c in $($PY tests/boxes.py cases); do
		run "$c" "$OUT/brun" "$B/build" --old
		$PY tests/boxes.py check "$c" "$OUT/brun/$c/dump.bin" "$OUT/before/$c.png" --old
	done
	rm -rf "$B" "$OUT/brun"
fi
rm -rf "$OUT/run"/*/VERANDA.SYS "$OUT/run"/*/VERANDA.PRG
echo "pictures: $OUT/<case>.png${BASE:+, before: $OUT/before/<case>.png}"
echo "GATE boxes: PASS"
