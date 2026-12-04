#!/bin/bash
# Gate saver (DECISIONS V350-V352): the screen saver over a program that
# keeps running, and the program's screen as it was after the wake.
#
#   tools/gate_saver.sh        (OUT=... where the results go, default build/gate/saver)
#
# The kernel as released (its sizes), and a test kernel (-D SAVER_PERF,
# kernel/res/savperf.s: the saver's cycles a frame by the emulator's
# counter, the emulator's GIF recording while it shows). ROM R49, 512 KB.
#
# 1. tests/saver.s (TEST.PRG), once for each saver (1 pipes, 2 stars, 3
#    the clock): its own screen (patterns, the colour map on, palette
#    rows 11-15 its own, a sprite of its own), its interrupt and main
#    loop counting; the saver starts by itself after 1 s, the program
#    draws under it, a key wakes it; the sums of all of VRAM's parts and
#    of the display's registers after the wake equal the same drawing
#    without the saver, and undone those before; then a preview, the
#    hold-off (blankDelay 0) and a layer the program turned on, each
#    ending it with everything as before (tests/check_saver.py prg)
# 2. MIDI Player's test build (MP_SAVER, session saverN): More/DESERT.MID
#    plays, the saver starts over it by itself, a Space wakes it: every
#    note at its frame, none lost, the key not passed on, the tick never
#    late (tests/check_saver.py midi)
# Screenshots and videos of each saver: $OUT/<kind>-1.png, <kind>-2.png,
# <kind>.gif (every 3rd frame, half size), <kind>.mp4 (all of it, when
# ffmpeg is there).
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/saver}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$ROM" ] || fail "no ROM at $ROM"
[ -x "$EMU" ] || fail "no emulator at $EMU"
rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
TOP=$(pwd)
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
SIZES=$($PY tools/kbuild.py) || fail "the kernel does not build"
echo "      ${SIZES#kbuild: }"
$PY tools/kbuild.py --out "${OUT#$TOP/}/k" -D SAVER_PERF >/dev/null || fail "the test kernel (SAVER_PERF) does not build"
K=$OUT/k
$PY - build/k/bank_C.map build/k/resident.map <<'EOF' || fail "the sizes"
import re, sys
m = open(sys.argv[1]).read()
seg = {g[0]: (int(g[1], 16), int(g[2], 16), int(g[3], 16)) for g in
       re.findall(r'^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})', m, re.M)}
end = max(seg[s][1] for s in ('CODE', 'RODATA', 'BSS') if s in seg)
print('ok    bank C (the saver\'s, with the canvas, the box fitting, the pack images): its code and variables to $%04X '
      '(%d bytes free before the pack images at $BA00), the saver\'s own $BDD0-$%04X (%d free before $BF00)'
      % (end, 0xB9FF - end, seg['SAVBSS'][1], 0xBEFF - seg['SAVBSS'][1]))
EOF

KINDS="1:pipes 2:stars 3:clock"
# 1. TEST.PRG, each saver
for kk in $KINDS; do
	k=${kk%%:*}
	n=${kk#*:}
	d=$OUT/prg-$n
	mkdir -p "$d"
	W=240
	[ $k = 1 ] && W=1500            # (the pipes: long enough to fill the screen and start again)
	ca65 --cpu 65C02 -I build/gen -I inc -D KIND=$k -D WAIT_KEY=$W tests/saver.s -o "$d/saver.o" || fail "tests/saver.s"
	ca65 tests/prghdr.s -o "$d/prghdr.o"
	ld65 -C cfg/testprg.cfg "$d/prghdr.o" "$d/saver.o" -o "$d/TEST.PRG" || fail "tests/saver.s does not link"
	cp "$K/VERANDA.PRG" "$K/VERANDA.SYS" "$d/"
	(cd "$d" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU" -rom "$ROM" -ram 512 -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V -rtc -gif saver.gif,wait > console.txt 2>&1) || true
	[ -f "$d/dump.bin" ] || { tr '\r' '\n' < "$d/console.txt" | tail -12; fail "$n: the session did not end"; }
	$PY tests/check_saver.py prg "$d/console.txt" $k || fail "$n"
	$PY tests/check_saver.py shots "$d/saver.gif" "$OUT/$n" >/dev/null || fail "$n: the pictures"
	if command -v ffmpeg >/dev/null; then
		ffmpeg -loglevel error -y -i "$d/saver.gif" -movflags faststart -pix_fmt yuv420p -r 30 "$OUT/$n.mp4" \
			|| fail "$n: the video"
	fi
	rm -f "$d/saver.gif"            # (hundreds of MB: kept as the MP4 and the small GIF)
done

# 2. MIDI Player playing under each saver
$PY tools/apigen.py api/veranda.api build/gen >/dev/null
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
A=$OUT/mp
mkdir -p "$A/test"
make -s -C apps/midiplay test SDK="$SDK" OUT="$A/test" TESTFLAGS=-DMP_SAVER > "$A/test.log" 2>&1 \
	|| { cat "$A/test.log"; fail "MIDI Player's test build (MP_SAVER)"; }
ca65 --cpu 65C02 -I "$SDK/include" -o "$A/desk.o" tests/term_desk.s || fail "tests/term_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/desk.bin" "$A/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = TermDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/SHELL.cvt" "$A/desk.hdr" "$A/desk.bin" >/dev/null || fail "vpack the test desktop"
for kk in $KINDS; do
	k=${kk%%:*}
	n=${kk#*:}
	R=$A/$n
	mkdir -p "$R/VERANDA/.SYSTEM/TASKS" "$R/MUSIC/More"
	$PY tests/midiplay_files.py "$R/MUSIC" >/dev/null || fail "tests/midiplay_files.py"
	mv "$R/MUSIC/expect.json" "$R/"
	echo "saver$k" > "$R/MP.TST"
	cp "$A/test/MIDIPlay.cvt" "$R/AUTOSTART.cvt"
	cp "$A/SHELL.cvt" "$K/VERANDA.PRG" "$K/VERANDA.SYS" "$R/"
	cp "$A/SHELL.cvt" "$R/VERANDA/"
	(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT 180 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V -rtc -ram 512 > console.txt 2>&1) || true
	[ -f "$R/dump.bin" ] || { tr '\r' '\n' < "$R/console.txt" | grep -a -o 'MP .*' | tail -12; fail "MIDI Player, $n: the session did not end"; }
	$PY tests/check_saver.py midi "$R/console.txt" "$R/expect.json" $k || fail "MIDI Player, $n"
done
p=""
for kk in $KINDS; do
	n=${kk#*:}
	p="$p $OUT/$n-1.png $OUT/$n-2.png $OUT/$n.gif"
	[ -f "$OUT/$n.mp4" ] && p="$p $OUT/$n.mp4"
done
echo "pictures and videos:$p"
echo "GATE saver: PASS"
