#!/bin/bash
# Gate switch (DECISIONS V83): the switcher, in the kernel.
#
#   tools/gate_switch.sh        (SWITCH_SHELL=0: skip the shell's dock part)
#
# 1. the kernel and the SDK; test programs from tests/switch_app.s: SwOne,
#    SwTwo (native, API 6, 640 x 480), SwPort (as a GEOS port: API 1,
#    640 x 240, no long names, a record file kept open), SwBig (it holds
#    every free RAM bank but the switcher's reserve); a test desktop
#    (tests/switch_desk.s as SHELL.cvt) that drives TaskCtl one step a
#    start (its comment)
# 2. a session (tests/check_switch.py): three programs started and put
#    aside, each brought back with its zero page, RAM, bank 1, both screens,
#    the colour map, the palette and the video mode as they were (the CRC
#    each logs before and after), put aside again, brought back and quit;
#    one dropped from the dock (TASK_END); SwBig cannot be put aside: the
#    kernel's box asks, Return, it quits; SwPort's record (written while it
#    was aside twice) read back and written to the card when it quits;
#    with a program aside, BASIC (keep Veranda) and SYS 35328: Veranda
#    back, nothing aside, every bank free again
# 3. at 512 KB and 2 MB on the host folder, and at 512 KB on an SD card
#    image under R49 (~/Downloads/Release.R49.ROM.Image/rom.bin); the
#    banks each program held and the time of each switch
# 4. the shell's dock (tests/dock_script.py; gate part 2); the dock as a
#    launcher (tests/dock2_gate.sh, DECISIONS V163: drag to pin, reorder,
#    unpin, a full dock, the desk file over a restart, version 3's pins,
#    Preferences' Dock page, the defaults)
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/switch}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
A=$OUT/apps
mkdir -p "$A"
app() {         # app <name> <n> <api> <mode> [defines]
	nm=$1 n=$2 api=$3 mode=$4
	shift 4
	stay=no
	[ "$1" = stay ] && { stay=yes; shift; }
	ca65 --cpu 65C02 -I "$SDK/include" -D APPN=$n "$@" -o "$A/$nm.o" tests/switch_app.s || fail "tests/switch_app.s ($nm)"
	ld65 -C "$SDK/cfg/app.cfg" -o "$A/$nm.bin" "$A/$nm.o" || fail "$nm does not link"
	printf 'name = %s\nclass = %s\nmode = %s\napi = %s\nstay = %s\nicon = %s\n' $nm $nm $mode $api $stay \
		"$SDK/template/c/icon.pbm" > "$A/$nm.hdr"
	# (V84) SwTwo has a tile of its own (Calc's): the dock shows it when
	# SwTwo is aside, from the path the shell gave it as its note
	[ "$nm" = SwTwo ] && echo "tile = $(pwd)/apps/calc/tile.txt" >> "$A/$nm.hdr"
	$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/$nm.cvt" "$A/$nm.hdr" "$A/$nm.bin" >/dev/null || fail "vpack $nm"
}
app SwOne 1 6 640x480
app SwTwo 2 6 640x480
app SwPort 3 1 640x240 -D PORT
app SwBig 4 6 640x480 -D BIG
ca65 --cpu 65C02 -I "$SDK/include" -o "$A/desk.o" tests/switch_desk.s || fail "tests/switch_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/desk.bin" "$A/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = SwDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/SHELL.cvt" "$A/desk.hdr" "$A/desk.bin" >/dev/null || fail "vpack the desktop"
ok "SwOne, SwTwo (native), SwPort (a GEOS port's ways), SwBig and a test desktop (tests/switch_desk.s) built"

files() {       # files <dir> [the switcher's mode: fast, roomy; none: the machine's]
	mkdir -p "$1"
	cp "$A"/Sw*.cvt "$A/SHELL.cvt" build/VERANDA.SYS "$1/"
	case "${2:-}" in
	fast) prefs "$1" 16 ;;
	roomy) prefs "$1" 32 ;;
	esac
}
prefs() {       # prefs <dir> <bits>: Veranda Prefs.cvt with the settings' byte 6 PREFS_SWITCH (V145)
	$PY -c 'import sys; d=bytearray(open("tests/sound_prefs_v65.cvt","rb").read()); d[508+6] = (d[508+6] & ~0x30) | int(sys.argv[2]); open(sys.argv[1],"wb").write(d)' "$1/Veranda Prefs.cvt" "$2"
}

check() {       # check <console> <what> <ram>
	$PY tests/check_switch.py "$1" "$3" || { tail -40 "$1"; fail "$2"; }
}

for ram in ${FAST_RAMS-512 2048}; do
	H=$OUT/host-$ram
	files "$H" fast
	cp build/VERANDA.PRG "$H/"
	(cd "$H" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU" -rom "$ROM" -ram $ram -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V > console.txt 2>&1) || true
	echo "== host folder, $ram KB"
	check "$H/console.txt" "host folder, $ram KB" $ram
	grep -q "Written back after" "$H/SwData.cvt" || fail "host folder, $ram KB: SwPort's record not written back to SwData.cvt"
	ok "host folder, $ram KB: SwData.cvt holds the record SwPort changed after it came back"
done

if [ -f "$R49" ] && [ -z "${NO_FAST_SD:-}" ]; then
	S=$OUT/sd49
	files "$S/card" fast
	$PY tools/vcard.py make --mb 64 "$S/sd.img" "$S/card" >/dev/null || fail "vcard make"
	cp build/VERANDA.PRG "$S/"
	(cd "$S" && SDL_VIDEODRIVER=dummy timeout -s INT 400 "$EMU" -rom "$R49" -ram 512 -sdcard sd.img -prg VERANDA.PRG \
		-run -warp -sound none -echo -dump V > console.txt 2>&1) || true
	echo "== SD card image, R49, 512 KB"
	check "$S/console.txt" "SD card, R49" 512
	$PY tools/vcard.py get "$S/sd.img" SwData.cvt "$S/SwData.cvt" >/dev/null || fail "SD card: no SwData.cvt"
	grep -q "Written back after" "$S/SwData.cvt" || fail "SD card: SwPort's record not written back"
	ok "SD card, R49: SwData.cvt holds the record SwPort changed after it came back"
fi

# (V145) Roomy mode: SwBig built -D HUGE (every bank TASK_ROOM allows,
# each with a pattern, in its CRC) and the test desktop -D ROOMY
# (tests/check_roomy.py); the programs in VERANDA (the system folder:
# the task files go to VERANDA/.SYSTEM/TASKS), a stale task file (T3)
# there before the start; at 512 KB on the host folder and on an SD card
# image under R49
app SwBig 4 6 640x480 -D HUGE
app SwTwo 2 6 640x480 -D SOME=6         # (V183: banks of its own, aside in RAM, then onto the card)
app SwOne 1 6 640x480 -D OWNFONT        # (V183: a font loaded while SwBig is on the card, held aside)
$PY tools/fontcvt.py testfonts "$OUT/fonts" >/dev/null || fail "the test fonts"
ca65 --cpu 65C02 -I "$SDK/include" -D ROOMY -o "$A/rdesk.o" tests/switch_desk.s || fail "tests/switch_desk.s (ROOMY)"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/rdesk.bin" "$A/rdesk.o" || fail "the Roomy test desktop does not link"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/RSHELL.cvt" "$A/desk.hdr" "$A/rdesk.bin" >/dev/null || fail "vpack the Roomy desktop"
rfiles() {      # rfiles <dir> [new]: the Roomy session's folder (new: no
	mkdir -p "$1/VERANDA/.SYSTEM"   # TASKS folder yet: the kernel makes it)
	cp "$A"/Sw*.cvt "$1/VERANDA/"
	cp build/VERANDA.SYS "$1/"
	cp "$A/RSHELL.cvt" "$1/VERANDA/SHELL.cvt"
	prefs "$1/VERANDA" 32
	mkdir -p "$1/VERANDA/FONTS"
	cp "$OUT/fonts/Gate Sans.cvt" "$1/VERANDA/FONTS/"
	[ "${2:-}" = new ] && return
	mkdir -p "$1/VERANDA/.SYSTEM/TASKS"
	echo stale > "$1/VERANDA/.SYSTEM/TASKS/T3"
}
rcheck() {      # rcheck <console> <what>
	$PY tests/check_roomy.py "$1" 512 || { tr -d '\r' < "$1" | grep -a "TASK\|SW" | tail -30; fail "$2"; }
}
R=$OUT/roomy-host
rfiles "$R"
cp build/VERANDA.PRG "$R/"
(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT 900 "$EMU" -rom "$ROM" -ram 512 -prg VERANDA.PRG -run \
	-warp -sound none -echo > console.txt 2>&1) || true
echo "== Roomy, host folder, 512 KB"
rcheck "$R/console.txt" "Roomy, host folder"
[ -e "$R/VERANDA/.SYSTEM/TASKS/T3" ] && fail "Roomy: the stale task file T3 is still there after the start"
left=$(ls "$R/VERANDA/.SYSTEM/TASKS")
[ -z "$left" ] || fail "Roomy: task files left: $left"
ok "Roomy, host folder: the stale task file (T3) deleted at the start; no task file left at the end"
if [ -f "$R49" ]; then
	S=$OUT/roomy-sd49
	rfiles "$S/card" new
	$PY tools/vcard.py make --mb 64 "$S/sd.img" "$S/card" >/dev/null || fail "vcard make"
	cp build/VERANDA.PRG "$S/"
	(cd "$S" && SDL_VIDEODRIVER=dummy timeout -s INT 1200 "$EMU" -rom "$R49" -ram 512 -sdcard sd.img -prg VERANDA.PRG \
		-run -warp -sound none -echo > console.txt 2>&1) || true
	echo "== Roomy, SD card image, R49, 512 KB"
	rcheck "$S/console.txt" "Roomy, SD card, R49"
	$PY tools/vcard.py ls "$S/sd.img" | grep -q "TASKS/T" && fail "Roomy, SD card: a task file left (or the stale T3)"
	grep -a -q "MD:/VERANDA/.SYSTEM/TASKS" "$S/console.txt" || fail "Roomy, SD card: the TASKS folder not made"
	ok "Roomy, SD card: the TASKS folder made when the first program went onto the card; no task file left at the end"
	# the card full (128 KB free): SwBig (HUGE, BIG's Return, DBG's
	# parts) cannot go to the card; the box says so (OK alone), Return: it
	# goes on (tests/check_roomy.py --full)
	app SwBig 4 6 640x480 -D HUGE -D BIG -D DBG
	F=$OUT/roomy-full
	rfiles "$F/card" new
	$PY tools/vcard.py make --mb 64 "$F/sd.img" "$F/card" >/dev/null || fail "vcard make (full)"
	free=$($PY tools/vcard.py free "$F/sd.img")
	head -c $(( free - 128 * 1024 )) /dev/zero > "$F/FILLER.BIN"
	$PY tools/vcard.py add "$F/sd.img" "$F/FILLER.BIN" >/dev/null || fail "vcard add (the filler)"
	cp build/VERANDA.PRG "$F/"
	(cd "$F" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU" -rom "$R49" -ram 512 -sdcard sd.img -prg VERANDA.PRG \
		-run -warp -sound none -echo > console.txt 2>&1) || true
	$PY tests/check_roomy.py --full "$F/console.txt" || fail "Roomy, the card full"
fi

# (V610-V619) the card's failures and the desktop's room: each a session
# of the test desktop built -D ROOMY and one of BAD, FULL2, CRASHT, CWDT,
# FASTD (tests/switch_desk.s); the console checked here: no panic but the
# one asked for, the steps to the end
vdesk() {       # vdesk <name> <defines>: the test desktop as RSHELL-<name>.cvt
	nm=$1
	shift
	ca65 --cpu 65C02 -I "$SDK/include" -D ROOMY "$@" -o "$A/d$nm.o" tests/switch_desk.s || fail "tests/switch_desk.s ($nm)"
	ld65 -C "$SDK/cfg/app.cfg" -o "$A/d$nm.bin" "$A/d$nm.o" || fail "the test desktop ($nm) does not link"
}
vrun() {        # vrun <dir> <seconds> [sd]: a session at 512 KB (host folder, or the SD card image)
	if [ "${3:-}" = sd ]; then
		(cd "$1" && SDL_VIDEODRIVER=dummy timeout -s INT "$2" "$EMU" -rom "$R49" -ram 512 -sdcard sd.img \
			-prg VERANDA.PRG -run -warp -sound none -echo > console.txt 2>&1) || true
	else
		(cd "$1" && SDL_VIDEODRIVER=dummy timeout -s INT "$2" "$EMU" -rom "$ROM" -ram 512 -prg VERANDA.PRG -run \
			-warp -sound none -echo > console.txt 2>&1) || true
	fi
	tr -d '\r' < "$1/console.txt" > "$1/con.txt"
}
vhas() {        # vhas <dir> <what> <text>...: each text in the console, in order of the list
	d=$1 w=$2
	shift 2
	for t in "$@"; do
		grep -a -q -- "$t" "$d/con.txt" || { grep -a "SWD\|SW [0-9]\|TASK \|PANIC" "$d/con.txt" | tail -25; fail "$w: no \"$t\""; }
	done
}
vnot() {        # vnot <dir> <what> <text>: not in the console
	grep -a -q -- "$3" "$1/con.txt" && { grep -a "SWD\|SW [0-9]\|TASK \|PANIC" "$1/con.txt" | tail -25; fail "$2: \"$3\""; }
	return 0
}
vfiles() {      # vfiles <dir> <desk> [fast]: the session's folder (the programs as built now)
	mkdir -p "$1/VERANDA/.SYSTEM" "$1/VERANDA/FONTS"
	cp "$A"/Sw*.cvt "$1/VERANDA/"
	cp build/VERANDA.SYS build/VERANDA.PRG "$1/"
	cp "$OUT/fonts/Gate Sans.cvt" "$1/VERANDA/FONTS/"
	if [ -f "$A/d$2.cvt" ]; then cp "$A/d$2.cvt" "$1/VERANDA/SHELL.cvt"
	else $PY "$SDK/tools/vpack.py" --load 0x0801 -o "$1/VERANDA/SHELL.cvt" "$A/desk.hdr" "$A/d$2.bin" >/dev/null || fail "vpack ($2)"; fi
	prefs "$1/VERANDA" $([ "${3:-}" = fast ] && echo 16 || echo 32)
}
# 1. (V610, V614) a task file cut short: bringing it back is refused, it
# stays aside (TS_ERR TASK_STAYS, 21), no panic; dropped, its file goes
app SwBig 4 6 640x480 -D HUGE
vdesk bad -D BAD
V=$OUT/v-bad
vfiles "$V" bad
vrun "$V" 600
vhas "$V" "a task file cut short" "TASK CARD SwBig" "SWD 2 TASKS 1 FREE [0-9]* OF [0-9]* ERR 21" "SWD DONE"
vnot "$V" "a task file cut short" "PANIC"
vnot "$V" "a task file cut short" "SW 4 BACK"
[ -z "$(ls "$V/VERANDA/.SYSTEM/TASKS")" ] || fail "a task file cut short: the file left after TASK_END"
ok "a task file cut short (V610, V614): SwBig not brought back, no panic; it stayed aside (TS_ERR 21), dropped after"
# 2. (V612) a crash with a program on the card: it is still there, and
# comes back exactly (twice); no stale-file message (TS_ERR TASK_OLD)
app SwOne 1 6 640x480 -D CRASH
vdesk crash -D CRASHT
V=$OUT/v-crash
vfiles "$V" crash
vrun "$V" 600
vhas "$V" "a crash with a program on the card" "TASK CARD SwBig" "PANIC SwOne" "SWD 2 TASKS 1" "SW 4 SAME" "SWD DONE"
[ "$(grep -a -c "SW 4 SAME" "$V/con.txt")" = 2 ] || fail "a crash with a program on the card: SwBig not back twice the same"
vnot "$V" "a crash with a program on the card" "ERR 23"
ok "a crash with a program on the card (V612): SwBig kept, brought back twice exactly after the panic box"
# 3. (V616) a program in another folder than curDirName takes every bank:
# SwOne, aside in RAM, goes onto the card; the program's folder is still
# the current one (it opens a file there)
app SwOne 1 6 640x480
app SwTwo 2 6 640x480 -D CWD
vdesk cwd -D CWDT
V=$OUT/v-cwd
vfiles "$V" cwd
vrun "$V" 600
vhas "$V" "a program's folder" "TASK EVICT SwOne" "SW 2 CWD OK" "SW 1 SAME" "SWD DONE"
vnot "$V" "a program's folder" "PANIC"
ok "a program in /VERANDA/FONTS took every bank, SwOne went onto the card: its folder still current (V616)"
# 4. (V613, V615) Fast mode, 512 KB: a desktop that needs every bank (42
# banked records, 43 banks) with SwOne aside in RAM: SwOne goes onto the
# card for it; the card not usable (no .SYSTEM): SwOne is closed for it
# (TS_ERR TASK_LOST, 22); the desktop starts both times, no loop
app SwTwo 2 6 640x480
vdesk fast -D FASTD
printf 'name = SHELL\nclass = SwDesk\nmode = 640x480\napi = 6\noverlays = banked\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/dfast.hdr"
recs=""
for i in $(seq 1 41); do printf 'R%02d' $i > "$A/rec$i.bin"; recs="$recs $A/rec$i.bin"; done
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/dfast.cvt" "$A/dfast.hdr" "$A/dfast.bin" $recs >/dev/null || fail "vpack (the Fast desktop)"
V=$OUT/v-fast
vfiles "$V" fast fast
vrun "$V" 600
vhas "$V" "Fast, the desktop needs every bank" "TASK ASIDE SwOne" "TASK EVICT SwOne" "SWD 1 TASKS 1" "SW 1 SAME" "SWD DONE"
vnot "$V" "Fast, the desktop needs every bank" "PANIC"
ok "Fast, 512 KB: the desktop needing every bank put SwOne (aside in RAM) onto the card; it came back the same (V615)"
if [ -f "$R49" ]; then         # (the card full: an SD card image under R49; a
	V=$OUT/v-fast-drop      # host folder without .SYSTEM has the root for them, V616)
	vfiles "$V/card" fast fast
	cp build/VERANDA.PRG "$V/"
	$PY tools/vcard.py make --mb 64 "$V/sd.img" "$V/card" >/dev/null || fail "vcard make (fast-drop)"
	free=$($PY tools/vcard.py free "$V/sd.img")
	head -c "$free" /dev/zero > "$V/FILLER.BIN"
	$PY tools/vcard.py add "$V/sd.img" "$V/FILLER.BIN" >/dev/null || fail "vcard add (the filler, fast-drop)"
	rm -f "$V/FILLER.BIN"
	vrun "$V" 300 sd
	vhas "$V" "Fast, the card full" "TASK ASIDE SwOne" "SWD 1 TASKS 0 FREE [0-9]* OF [0-9]* ERR 22" "SWD DONE"
	vnot "$V" "Fast, the card full" "PANIC"
	ok "Fast, 512 KB, the card full: SwOne closed for the desktop (TS_ERR 22), the desktop started, no loop (V615)"
fi
# (V616) a host folder without /VERANDA/.SYSTEM (gate shutdown's flat run
# folders, a card laid out before V71): the task file in the root, and
# the program back from it
V=$OUT/v-flat
vfiles "$V" fast fast
rm -rf "$V/VERANDA/.SYSTEM"
vrun "$V" 600
vhas "$V" "Fast, no .SYSTEM" "TASK ASIDE SwOne" "TASK EVICT SwOne" "SWD 1 TASKS 1" "SW 1 SAME" "SWD DONE"
vnot "$V" "Fast, no .SYSTEM" "PANIC"
ok "Fast, 512 KB, no /VERANDA/.SYSTEM: SwOne's task file in the root, it came back the same (V616)"
# 5. (V614) the card full when SwBig comes back (SD card image, R49): the
# programs aside in RAM cannot go there; SwBig stays (TS_ERR 21), its file
# kept: with them dropped it comes back from it exactly
if [ -f "$R49" ]; then
	app SwBig 4 6 640x480 -D HUGE -D ONCE
	app SwTwo 2 6 640x480 -D SOME=6
	app SwOne 1 6 640x480
	vdesk full2 -D FULL2
	V=$OUT/v-full2
	vfiles "$V/card" full2
	cp build/VERANDA.PRG "$V/"
	$PY tools/vcard.py make --mb 64 "$V/sd.img" "$V/card" >/dev/null || fail "vcard make (full2)"
	free=$($PY tools/vcard.py free "$V/sd.img")
	head -c $(( free - 1536 * 1024 )) /dev/zero > "$V/FILLER.BIN"
	$PY tools/vcard.py add "$V/sd.img" "$V/FILLER.BIN" >/dev/null || fail "vcard add (the filler, full2)"
	vrun "$V" 1200 sd
	vhas "$V" "the card full at a return" "TASK CARD SwBig" "SWD FULL" "SWD 4 TASKS 3 FREE [0-9]* OF [0-9]* ERR 21" \
		"TASK BACK SwBig" "SW 4 SAME" "SW 4 QUIT" "SWD 5 TASKS 0" "SWD DONE"
	vnot "$V" "the card full at a return" "PANIC"
	vnot "$V" "the card full at a return" " DIFF"
	ok "the card full when SwBig came back: refused, it stayed (TS_ERR 21); then back from its file exactly (V614)"
fi
app SwBig 4 6 640x480 -D BIG
app SwTwo 2 6 640x480
app SwOne 1 6 640x480
[ -n "${ROOMY_ONLY:-}" ] && { echo "GATE switch: (the Roomy part only)"; exit 0; }

# a program that is never put aside (stay = yes: APPF_STAY): the kernel
# asks; Return (OK): it quits (SwOne built so, the session's first step)
app SwOne 1 6 640x480 stay -D KEYS
Y=$OUT/stay
files "$Y"
cp build/VERANDA.PRG "$Y/"
(cd "$Y" && SDL_VIDEODRIVER=dummy timeout -s INT 60 "$EMU" -rom "$ROM" -ram 512 -prg VERANDA.PRG -run \
	-warp -sound none -echo > console.txt 2>&1) || true
grep -a -q "TASK ASK BUSY SwOne" "$Y/console.txt" && grep -a -q "TASK QUIT SwOne" "$Y/console.txt" \
	&& grep -a -q "SWD 1 TASKS 0" "$Y/console.txt" || { tail -20 "$Y/console.txt"; fail "APPF_STAY"; }
ok "SwOne with stay = yes (APPF_STAY): the kernel's box asked (TASK ASK BUSY), OK: it quit, nothing put aside"

# (V117) Alt + Tab on the keyboard, through the SMC, the ROM's key handler
# and the kernel's hook (R49's Alt map has no Tab: KeyPut never saw it):
# SwOne built never to ask itself; the mouse script's emulator presses the
# keys once SwOne has set $7F to $A5; it is put aside, the test desktop
# starts with one task aside
MEMU=${MEMU:-$HOME/Projects/x16-emulator-mouse/build/x16emu}
if [ -x "$MEMU" ] && "$MEMU" -help 2>&1 | grep -q mousescript && grep -q keydown "$(dirname "$MEMU")/../src/mousescript.c" 2>/dev/null; then
	app SwOne 1 6 640x480 -D ALTTAB
	K=$OUT/alttab
	files "$K"
	cp build/VERANDA.PRG "$K/"
	printf 'wait 7F A5\n30 keydown 60\n40 keydown 16\n50 keyup 16\n60 keyup 60\n900 exit\n' > "$K/keys.txt"
	R=$ROM
	[ -f "$R49" ] && R=$R49
	(cd "$K" && SDL_VIDEODRIVER=dummy timeout -s INT 120 "$MEMU" -rom "$R" -ram 512 -prg VERANDA.PRG -run \
		-warp -sound none -echo -mousescript keys.txt > console.txt 2>&1) || true
	grep -a -q "TASK ASIDE SwOne" "$K/console.txt" && grep -a -q "SWD 1 TASKS 1" "$K/console.txt" \
		|| { tr -d '\r' < "$K/console.txt" | tail -5; fail "Alt + Tab from the keyboard did not put SwOne aside"; }
	ok "Alt + Tab on the keyboard ($(basename "$(dirname "$R")")): SwOne put aside (TASK ASIDE), the desktop with one task aside"
else
	echo "skip  Alt + Tab on the keyboard: no -mousescript emulator with keydown ($MEMU)"
fi
app SwOne 1 6 640x480

# a picture of a program brought back (SwPort: 640 x 240, its colours, the
# colour map), the session's step 5 ending there
app SwPort 3 1 640x240 -D PORT -D SHOT
P=$OUT/back
files "$P"
cp build/VERANDA.PRG "$P/"
(cd "$P" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU" -rom "$ROM" -ram 512 -prg VERANDA.PRG -run \
	-warp -sound none -echo -dump V > console.txt 2>&1) || true
grep -a -q "SW 3 SAME" "$P/console.txt" && [ -f "$P/dump.bin" ] || fail "the picture of SwPort brought back"
$PY tools/vram2png.py --color "$P/dump.bin" "$OUT/back.png" >/dev/null || fail "vram2png"
ok "SwPort brought back (640 x 240, its colours and colour map): $OUT/back.png"

if [ "${SWITCH_SHELL:-1}" != 0 ] && [ -f tests/dock_gate.sh ]; then
	bash tests/dock_gate.sh "$OUT" || fail "the dock"
fi
echo "GATE switch: PASS"
