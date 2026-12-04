#!/bin/bash
# Gate shutdown's autoboot part (tools/gate_shutdown.sh; DECISIONS V385-V387):
# Preferences' "At power on" and the card's top AUTOBOOT.X16.
#
#   tests/autoboot_gate.sh <out>     (gate shutdown's folder: its sdk, src/SHELL.cvt)
#
# A card in the package's layout on the host folder (/VERANDA with
# VERANDA.PRG, its copy AUTOBOOT.X16, VERANDA.SYS, the shell; Preferences'
# test build in /VERANDA/APPS: tests/autoboot_gate.py's session clicks
# the At power on button, Save, closes; /DOCUMENTS), started as BASIC
# would (DOS"CD:/VERANDA", BOOT) or by the X16 itself at power on (no
# -prg: the ROM runs the top AUTOBOOT.X16); one card through all the runs:
#  1. turned on: the top AUTOBOOT.X16 is Veranda's (tests/autoboot_gate.py
#     check); switched on again: the X16 starts Veranda by itself
#  2. turned off: the box says how to start Veranda from BASIC
#     (a screenshot); the top AUTOBOOT.X16 gone; switched on again: BASIC
#     (READY., no shell); the hint's line typed: Veranda starts
#  3. another program's AUTOBOOT.X16 at the top: Preferences shows
#     "Another program"; turned on: the desktop asks (a screenshot); No:
#     the file as it was; Yes: kept as AUTOBOOT.OLD, Veranda's written;
#     turned off: Veranda's deleted, AUTOBOOT.OLD back, byte for byte
#  4. the package onto that card (tools/tocard.sh, Veranda Update's and
#     Setup's file lists: VERANDA/AUTOBOOT.X16 only): the top AUTOBOOT.X16
#     and AUTOBOOT.OLD as they were
# Screenshots: $OUT/prefs-row.png, hint.png, ask.png.
set -e
cd "$(dirname "$0")/.."
OUT=$1
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
SDK=$OUT/sdk
C=$OUT/src/SHELL.cvt
TOP=$(pwd)

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

B=$OUT/boot
rm -rf "$B"
mkdir -p "$B"
shot=$($PY tests/autoboot_gate.py prefs "$B/h") || fail "Preferences' session"
mkdir -p "$B/prefs" "$B/prefshot"
make -s -C apps/prefs test SDK="$SDK" OUT="$B/prefs" TESTFLAGS="-I$B/h" >"$B/prefs.log" 2>&1 \
	|| { cat "$B/prefs.log"; fail "Preferences' test build"; }
make -s -C apps/prefs test SDK="$SDK" OUT="$B/prefshot" TESTFLAGS="-I$B/h -DDA_STOP=$shot" >"$B/prefshot.log" 2>&1 \
	|| { cat "$B/prefshot.log"; fail "Preferences' test build (DA_STOP)"; }
end=$(sed -n '/^Segment list/,/^$/s/^BSS *[0-9A-F]* *00\([0-9A-F]*\).*/\1/p' "$B/prefs/prefs.map")
[ $((16#$end)) -lt $((16#8000)) ] || fail "Preferences' test build ends at \$$end"
ok "Preferences' test build (the At power on session) ends at \$$end"
$PY tests/autoboot_gate.py stub "$B/stub.bin" || fail "Veranda's AUTOBOOT.X16 (shell/boot.s's Stub is the tokenizer's)"
$PY tests/autoboot_gate.py other "$B/other.bin"
ok "Veranda's AUTOBOOT.X16 for the card's top folder: 10 DOS\"CD:/VERANDA\":BOOT, as the ROM tokenizes it"

D=$B/card
mkdir -p "$D/VERANDA/APPS" "$D/DOCUMENTS"
cp "$C" build/VERANDA.SYS build/VERANDA.PRG "$D/VERANDA/"
cp build/VERANDA.PRG "$D/VERANDA/AUTOBOOT.X16"
cp "$B/prefs/Preferences.cvt" "$D/VERANDA/APPS/"
printf 'DOS"CD:/VERANDA"\nBOOT\n' > "$B/start.txt"
part=0
# go <name> <run> [bas|power] [seconds]: the shell's part $part plays <run>
go() {
	local n=$1 r=$2 how=${3:-bas} secs=${4:-120} a
	$PY tests/autoboot_gate.py shell "$D" $part $r console.txt || fail "$n: the script"
	part=$((part + 1))
	rm -f "$D/dump.bin" "$D/console.txt"
	a="-bas $B/start.txt"
	[ "$how" = power ] && a=""
	(cd "$D" && SDL_VIDEODRIVER=dummy timeout -s INT $secs "$EMU" -rom "$ROM" -ram 512 $a \
		-warp -sound none -echo -dump V > console.txt 2>&1) || true
	cp "$D/console.txt" "$B/$n.console.txt"
}
top() { [ -f "$D/AUTOBOOT.X16" ] && cmp -s "$D/AUTOBOOT.X16" "$1"; }

# 1. on (first a picture of the row: Preferences' test build stopped there)
cp "$B/prefshot/Preferences.cvt" "$D/VERANDA/APPS/"
go prefshot prefs bas 60
cp "$B/prefs/Preferences.cvt" "$D/VERANDA/APPS/"
[ -f "$D/dump.bin" ] || { tail -12 "$B/prefshot.console.txt"; fail "the row's picture: no dump"; }
$PY tools/vram2png.py --color "$D/dump.bin" "$OUT/prefs-row.png" >/dev/null || fail "the Preferences row's picture"
ok "Preferences' row, At power on clicked: $OUT/prefs-row.png"
go on prefs
[ -f "$D/dump.bin" ] || { tail -12 "$B/on.console.txt"; fail "on: the session did not end"; }
grep -a -q "PREFS SAVED" "$D/console.txt" || fail "on: Preferences did not save"
top "$B/stub.bin" || fail "on: the top AUTOBOOT.X16 is not Veranda's"
ok "At power on: Veranda, Save, closed: the desktop wrote Veranda's AUTOBOOT.X16 in the card's top folder"
go poweron end power
grep -a -q "SHELL STARTED" "$D/console.txt" && [ -f "$D/dump.bin" ] || { tail -8 "$D/console.txt"; fail "switched on: Veranda did not start by itself"; }
ok "switched on again (no -prg, no typing): the X16 ran the top AUTOBOOT.X16, Veranda started"

# 2. off
go hint prefs power
[ -f "$D/dump.bin" ] || fail "off: the session did not end"
[ -e "$D/AUTOBOOT.X16" ] && fail "off: the top AUTOBOOT.X16 is still there"
$PY tools/vram2png.py --color "$D/dump.bin" "$OUT/hint.png" >/dev/null || fail "the hint's picture"
ok "At power on: BASIC: Veranda's AUTOBOOT.X16 deleted; the box says how to start Veranda from BASIC ($OUT/hint.png)"
rm -f "$D/dump.bin"
(cd "$D" && SDL_VIDEODRIVER=dummy timeout -s INT 15 "$EMU" -rom "$ROM" -ram 512 \
	-warp -sound none -echo -dump V > console.txt 2>&1) || true
grep -a -q "READY" "$D/console.txt" && ! grep -a -q "SHELL STARTED" "$D/console.txt" \
	|| { tail -5 "$D/console.txt"; fail "off: switched on, the X16 did not stay in BASIC"; }
ok "switched on again: BASIC (READY.), Veranda not started"
go typed end bas
grep -a -q "SHELL STARTED" "$D/console.txt" && [ -f "$D/dump.bin" ] || fail "the hint's line (DOS\"CD:/VERANDA\", BOOT) did not start Veranda"
ok "the hint's line typed in BASIC (DOS\"CD:/VERANDA\", BOOT): Veranda started"

# 3. another program's AUTOBOOT.X16
cp "$B/other.bin" "$D/AUTOBOOT.X16"
go ask prefs
[ -f "$D/dump.bin" ] || fail "another: the session did not end"
$PY tools/vram2png.py --color "$D/dump.bin" "$OUT/ask.png" >/dev/null || fail "the question's picture"
top "$B/other.bin" || fail "another: written over before the answer"
ok "another program's AUTOBOOT.X16: Preferences offered Veranda, the desktop asks ($OUT/ask.png)"
go no no
top "$B/other.bin" || fail "another, No: the file changed"
[ -e "$D/AUTOBOOT.OLD" ] && fail "another, No: AUTOBOOT.OLD made"
ok "No: the other program's AUTOBOOT.X16 as it was"
go yes yes
top "$B/stub.bin" || fail "another, Yes: the top AUTOBOOT.X16 is not Veranda's"
cmp -s "$D/AUTOBOOT.OLD" "$B/other.bin" || fail "another, Yes: AUTOBOOT.OLD is not the other program's"
ok "Yes: the other program's kept as AUTOBOOT.OLD, Veranda's written"
go back ok
top "$B/other.bin" || fail "off again: the other program's AUTOBOOT.X16 not back"
[ -e "$D/AUTOBOOT.OLD" ] && fail "off again: AUTOBOOT.OLD still there"
ok "BASIC again: Veranda's deleted, the other program's back as AUTOBOOT.X16, byte for byte"

# 4. the package onto the card: the top files left alone
cp "$B/stub.bin" "$D/AUTOBOOT.X16"
cp "$B/other.bin" "$D/AUTOBOOT.OLD"
PKG=${PKG:-}
[ -z "$PKG" ] && [ -n "${APPS:-}" ] && PKG=$(dirname "$(dirname "$APPS")")
if [ -n "$PKG" ] && [ -f "$PKG/VERANDA/UPDATE.LST" ]; then
	! grep -a -E '^file .* (AUTOBOOT\.X16|AUTOBOOT\.OLD)$' "$PKG/VERANDA/UPDATE.LST" \
		|| fail "the package's UPDATE.LST names a top-level AUTOBOOT file"
	grep -a -q ' VERANDA/AUTOBOOT.X16$' "$PKG/VERANDA/UPDATE.LST" || fail "the package's UPDATE.LST: no VERANDA/AUTOBOOT.X16"
	[ -e "$PKG/AUTOBOOT.X16" ] && fail "the package has a top AUTOBOOT.X16"
	K=$B/tocard
	rm -rf "$K"
	mkdir -p "$K/card" "$K/bk"
	cp "$D/AUTOBOOT.X16" "$D/AUTOBOOT.OLD" "$K/card/"
	mkdir -p "$K/card/VERANDA"
	BACKUPS=$K/bk TOCARD_KEEP=/dev/null tools/tocard.sh "$PKG" "$K/card" > "$K/tocard.log" 2>&1 \
		|| { tail -12 "$K/tocard.log"; fail "tools/tocard.sh onto a card with the top AUTOBOOT files"; }
	cmp -s "$K/card/AUTOBOOT.X16" "$B/stub.bin" && cmp -s "$K/card/AUTOBOOT.OLD" "$B/other.bin" \
		|| fail "tools/tocard.sh changed the top AUTOBOOT.X16 or AUTOBOOT.OLD"
	ok "tools/tocard.sh ($PKG): the card's top AUTOBOOT.X16 and AUTOBOOT.OLD as they were; UPDATE.LST (Veranda Update's list) names VERANDA/AUTOBOOT.X16 only"
else
	echo "skip  the package onto a card: no package (PKG or APPS)"
fi
grep -q '"AUTOBOOT.X16"' apps/setup/setup.c && ! grep -q 'AUTOBOOT.OLD' apps/setup/setup.c apps/update/*.c \
	|| fail "Veranda Setup or Update names the top AUTOBOOT files"
ok "Veranda Setup's list (the files that stay in /VERANDA) and Veranda Update's (UPDATE.LST's paths) leave the card's top folder alone"
echo "pictures: $OUT/prefs-row.png $OUT/hint.png $OUT/ask.png"
