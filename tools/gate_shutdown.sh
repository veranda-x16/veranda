#!/bin/bash
# Gate shutdown (DECISIONS V380-V389): Veranda > Shut down..., the power
# off and restart through the SMC, Exit to BASIC; Preferences' "start at
# power on" (the card's top AUTOBOOT.X16).
#
#   tools/gate_shutdown.sh        (OUT=... where the results go, default build/gate/shutdown)
#
# 1. the kernel as released and a test kernel (-D SHUT_TEST: the SMC asked
#    at an address nothing answers; the safe screen and BASIC's hint end
#    the emulator with a dump); the SDK; the shell; ShutApp
#    (tests/shut_app.s: work not saved, appUnsaved, put aside by itself)
# 2. the runs of tests/shutdown_gate.py on the host folder, 512 KB:
#    - the box, Cancel: the screen as the probe's (nothing else drawn);
#      the Veranda menu with Shut down...; the box, light and dark;
#      Alt+F4 on the keyboard (MEMU: the mouse-script emulator) opens it
#    - ShutApp aside: Shut down asks about it (SHUT ASK ShutApp); Cancel
#      there: nothing more (no SHUT OFF, ShutApp still aside); Yes: it
#      comes back (SHUTAPP BACK); No: it is dropped, "Shutting down...",
#      ToBASIC (every file closed), the SMC's register 1 written with 0
#      and the emulator's "SMC Power Off."
#    - (V644) ShutApp aside: Quit Veranda asks about it too; Cancel there:
#      Veranda stays
#    - the "Shutting down..." box; the safe screen (no SMC: test kernel)
#    - Restart: the SMC's reset; the X16 starts again from the card's
#      top AUTOBOOT.X16 (Veranda's, as Preferences writes it) into the
#      shell
#    - Exit to BASIC: Veranda gone, BASIC's hint (DOS"CD:/VERANDA", BOOT)
# 3. the autoboot part (tests/autoboot_gate.sh)
# Screenshots: $OUT/menu.png, box-light.png, box-dark.png, unsaved.png,
# unsaved-paint.png (V500: Paint with a line drawn, aside),
# down.png, safe.png, basic.png (and the autoboot part's).
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/shutdown}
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
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
SIZES=$($PY tools/kbuild.py) || fail "the kernel does not build"
echo "      ${SIZES#kbuild: }"
TOP=$(pwd)
$PY tools/kbuild.py --out "${OUT#$TOP/}/k" -D SHUT_TEST >/dev/null || fail "the test kernel (SHUT_TEST) does not build"
K=$OUT/k
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
cp -r shell "$OUT/src"
rm -f "$OUT/src"/*.cvt "$OUT/src"/*.bin "$OUT/src"/*.map
make -s -C "$OUT/src" SDK="$SDK" >"$OUT/build.log" 2>&1 || { cat "$OUT/build.log"; fail "the shell does not build"; }
C=$OUT/src/SHELL.cvt
$PY tools/check_ovl.py shell || fail "a call between overlays not through XCALL (tools/check_ovl.py)"
$PY - "$OUT/src/shell.map" <<'EOF' || fail "the shell's sizes"
import re, sys
m = open(sys.argv[1]).read()
seg = {g[0]: int(g[2], 16) for g in re.findall(r'^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})', m, re.M)}
for o in (7, 8, 9):
    end = max(v for k, v in seg.items() if k in ('OVERLAY%d' % o, 'OVL%dRO' % o, 'OVL%dDATA' % o, 'OVL%dBSS' % o))
    print('ok    overlay %d (Shut down\'s %s) ends at $%04X: %d bytes free' % (o, {7: 'code', 8: 'texts', 9: 'pictures and the programs aside'}[o], end, 0xBFFF - end))
print('ok    the shell\'s main RAM to $%04X: %d bytes free below $8000' % (seg['BSS'], 0x7FFF - seg['BSS']))
EOF
A=$OUT/apps
mkdir -p "$A"
ca65 --cpu 65C02 -I "$SDK/include" -o "$A/shutapp.o" tests/shut_app.s || fail "tests/shut_app.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/shutapp.bin" "$A/shutapp.o" || fail "ShutApp does not link"
printf 'name = ShutApp\nclass = ShutApp\nmode = 640x480\napi = 10\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/shutapp.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/ShutApp.cvt" "$A/shutapp.hdr" "$A/shutapp.bin" >/dev/null || fail "vpack ShutApp"
mkdir -p "$A/paint"
make -s -C apps/paint all SDK="$SDK" OUT="$A/paint" >"$A/paint.log" 2>&1 || { cat "$A/paint.log"; fail "Paint does not build"; }
ok "built: the kernel, the test kernel (SHUT_TEST), the shell, ShutApp, Paint"

# the console's lines, in this order: $1 console, $2 where, $3... regexes
inorder() {
	local c=$1 where=$2
	shift 2
	tr -d '\r' < "$c" | $PY -c '
import re, sys
text = sys.stdin.read()
pos = 0
for pat in sys.argv[1:]:
    m = re.compile(pat, re.M).search(text, pos)
    if not m:
        print("      missing, after offset %d: %s" % (pos, pat))
        sys.exit(1)
    pos = m.end()
' "$@" || { tr -d '\r' < "$c" | tail -20; fail "$where: the console is not as expected"; }
}
nothave() {     # nothave <console> <where> <regex>
	if tr -d '\r' < "$1" | grep -a -q "$3"; then fail "$2: \"$3\" on the console"; fi
}

# run <name> [test]: a run folder (the root), its script, the emulator
run() {
	local n=$1 k=build
	D=$OUT/run/$n
	rm -rf "$D"
	mkdir -p "$D"
	[ "${2:-}" = test ] && k=$K
	cp "$C" "$k/VERANDA.SYS" "$k/VERANDA.PRG" "$D/"
	case $n in unsaved | ucancel | usave | off | uquit) cp "$A/ShutApp.cvt" "$D/" ;; paint) cp "$A/paint/Paint.cvt" "$D/"; : > "$D/keys.txt" ;; esac     # (keys.txt: in the listing the script counts)
	[ $n = boxdark ] && $PY tests/check_theme.py prefs "$D/Veranda Prefs.cvt" 3 14 5 5 129
	$PY tests/shutdown_gate.py $n "$D" console.txt || fail "tests/shutdown_gate.py $n"
	(cd "$D" && SDL_VIDEODRIVER=dummy timeout -s INT 120 "$EMU" -rom "$ROM" -ram 512 -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V > console.txt 2>&1) || true
}
shot() {        # shot <run> <png>
	[ -f "$D/dump.bin" ] || { tr -d '\r' < "$D/console.txt" | tail -12; fail "$1: the session did not end with a dump"; }
	$PY tools/vram2png.py --color "$D/dump.bin" "$OUT/$2" >/dev/null || fail "$1: vram2png"
}

# 2. the box
run probe
shot probe probe.png
run cancel
shot cancel cancel.png
inorder "$D/console.txt" cancel "SHUT BOX" "SHUT CANCEL" "SHELL DONE"
cmp -s "$OUT/probe.png" "$OUT/cancel.png" || fail "the box's Cancel: the screen is not the probe's ($OUT/probe.png, $OUT/cancel.png)"
ok "the box, Esc (Cancel): SHUT CANCEL, the desktop's screen pixel for pixel as without the box"
run menu
shot menu menu.png
ok "the Veranda menu with Shut down...: $OUT/menu.png"
run box
shot box box-light.png
run boxdark
shot boxdark box-dark.png
inorder "$D/console.txt" "box, dark" "SHELL THEME 3 14 5 DARK" "SHUT BOX"
ok "the box, light and dark: $OUT/box-light.png, $OUT/box-dark.png"
# Alt+F4 on the keyboard, through the SMC and the ROM's key handler (the
# mouse-script emulator's keydown, as gate switch's Alt+Tab): the box
MEMU=${MEMU:-$HOME/Projects/x16-emulator-mouse/build/x16emu}
if [ -x "$MEMU" ] && grep -q keydown "$(dirname "$MEMU")/../src/mousescript.c" 2>/dev/null; then
	run keys
	rm -f "$D/dump.bin" "$D/SHELL.STP"
	printf '400 keydown 60\n410 keydown 115\n420 keyup 115\n430 keyup 60\n' > "$D/keys.txt"
	(cd "$D" && SDL_VIDEODRIVER=dummy timeout -s INT 120 "$MEMU" -rom "$ROM" -ram 512 -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V -mousescript keys.txt > console.txt 2>&1) || true
	inorder "$D/console.txt" "Alt+F4" "SHUT BOX" "SHELL DONE"
	ok "Alt+F4 on the keyboard ($(basename "$(dirname "$ROM")")): the box (SHUT BOX)"
else
	echo "skip  Alt+F4 on the keyboard: no -mousescript emulator with keydown ($MEMU)"
fi

# a program aside with work not saved
run unsaved
shot unsaved unsaved.png
inorder "$D/console.txt" unsaved "SHUTAPP RAN" "SHELL STARTED" "SHUT BOX" "SHUT ASK" "ShutApp" "SHELL DONE"
ok "ShutApp aside with work not saved: Shut down asks about it ($OUT/unsaved.png)"
# (V500) Paint with a line drawn, put aside with Alt+Tab (the mouse-script
# emulator: the pointer to the drawing area, a line, then Alt+Tab once
# appUnsaved ($057F) has bit 7): Shut down asks about it
if [ -x "$MEMU" ] && grep -q keydown "$(dirname "$MEMU")/../src/mousescript.c" 2>/dev/null; then
	run paint
	rm -f "$D/dump.bin" "$D/SHELL.STP"
	# (Paint's pointer over its picture is the crosshair, PTR_CROSS 3 at
	# $0559, which the desktop never shows: Paint runs; the frames before
	# are the emulator's own count)
	# (the pointer put at 200, 160 every 400 frames: once Paint runs it is
	# over the picture; the emulator's frames are not the program's)
	for f in $(seq 400 400 16000); do printf '%d move -700 -500\n%d move 200 160\n' $f $((f + 2)); done > "$D/keys.txt"
	printf '%s\n' 'wait 0559 03' '30 move -700 -500' '40 move 200 160' '50 down' '60 move 40 20' '70 move 60 30' \
		'80 move 40 -10' '90 up' 'wait 057F 80 80' '20 keydown 60' '30 keydown 16' '40 keyup 16' '50 keyup 60' >> "$D/keys.txt"
	(cd "$D" && SDL_VIDEODRIVER=dummy timeout -s INT 600 "$MEMU" -rom "$ROM" -ram 512 -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V -mousescript keys.txt > console.txt 2>&1) || true
	shot paint unsaved-paint.png
	inorder "$D/console.txt" paint "PAINT RUNNING" "SHELL STARTED" "SHUT BOX" "SHUT ASK" "Paint" "SHELL DONE"
	ok "(V500) Paint with a line drawn, aside: Shut down asks about it ($OUT/unsaved-paint.png)"
else
	echo "skip  Paint aside with work not saved: no -mousescript emulator with keydown ($MEMU)"
fi
run ucancel
[ -f "$D/dump.bin" ] || fail "ucancel: no dump"
inorder "$D/console.txt" ucancel "SHUTAPP RAN" "SHUT ASK" "ShutApp" "SHUT CANCEL" "SHELL DONE"
nothave "$D/console.txt" ucancel "SHUT OFF"
nothave "$D/console.txt" ucancel "SMC"
ok "its box's Cancel: the shut down stops (no SHUT OFF, no SMC write)"
# (V644) the desktop's Quit Veranda goes through the programs aside first,
# as the shut down does
run uquit
[ -f "$D/dump.bin" ] || fail "uquit: no dump (Quit Veranda did not stop)"
inorder "$D/console.txt" uquit "SHUTAPP RAN" "SHELL STARTED" "SHUT QUIT" "SHUT ASK" "ShutApp" "SHUT CANCEL" "SHELL DONE"
nothave "$D/console.txt" uquit "SHUT BOX"
ok "(V644) Quit Veranda with ShutApp aside, its work not saved: asked (SHUT ASK ShutApp); Cancel: Veranda stays"
# (V682) Quit Veranda (Ctrl+Q) asks first: "Quit Veranda to BASIC?"
run quitbox
shot quitbox quitbox.png
inorder "$D/console.txt" quitbox "SHELL STARTED" "SHUT QUIT" "SHELL DONE"
run qcancel
shot qcancel qcancel.png
inorder "$D/console.txt" qcancel "SHUT QUIT" "SHUT CANCEL" "SHELL DONE"
nothave "$D/console.txt" qcancel "SHUT ASK"
cmp -s "$OUT/probe.png" "$OUT/qcancel.png" || fail "Quit Veranda's Cancel: the screen is not the probe's ($OUT/probe.png, $OUT/qcancel.png)"
ok "(V682) Quit Veranda asks \"Quit Veranda to BASIC?\" ($OUT/quitbox.png); Esc (Cancel): Veranda stays, the screen as before"
run usave
[ -f "$D/dump.bin" ] || fail "usave: no dump"
inorder "$D/console.txt" usave "SHUT ASK" "ShutApp" "SHUT SAVE" "SHUTAPP BACK" "SHELL STARTED" "SHELL DONE"
nothave "$D/console.txt" usave "SHUT OFF"
ok "its box's Yes: ShutApp comes back to save its work (SHUTAPP BACK), no shut down"
run off
inorder "$D/console.txt" off "SHUT ASK" "ShutApp" "SHUT DONT SAVE" "SHUT OFF" "SMC1" "SMC Power Off"
nothave "$D/console.txt" off "SHELL DONE"
ok "No: ShutApp dropped, Shutting down..., ToBASIC (every file closed), the SMC's power off: the emulator ended (SMC Power Off.)"
run down
shot down down.png
inorder "$D/console.txt" down "SHUT BOX" "SHUT OFF" "SHELL DONE"
ok "the Shutting down... box: $OUT/down.png"
run safe test
inorder "$D/console.txt" safe "SHUT OFF" "SMC1" "SAFE"
[ -f "$D/dump.bin" ] || fail "safe: no dump"
$PY tools/text2png.py "$D/dump.bin" "$OUT/safe.png" >/dev/null || fail "safe: text2png"
ok "no SMC (the test kernel): It's now safe to turn off your computer ($OUT/safe.png)"
run basic test
inorder "$D/console.txt" basic "SHUT BASIC" "VERANDA IS CLOSED. TO START IT AGAIN, TYPE" "CD:/VERANDA" "BOOT"
nothave "$D/console.txt" basic "SMC"
[ -f "$D/dump.bin" ] || fail "basic: no dump"
$PY tools/text2png.py "$D/dump.bin" "$OUT/basic.png" >/dev/null || fail "basic: text2png"
ok "Exit to BASIC: Veranda gone, BASIC's hint ($OUT/basic.png)"

# Restart: the card's layout, Veranda's AUTOBOOT.X16 at the top; started
# by it (no -prg), reset by the SMC, started by it again
D=$OUT/run/restart
rm -rf "$D"
mkdir -p "$D/VERANDA" "$D/DOCUMENTS"
cp "$C" build/VERANDA.SYS build/VERANDA.PRG "$D/VERANDA/"
cp build/VERANDA.PRG "$D/VERANDA/AUTOBOOT.X16"
$PY tests/autoboot_gate.py stub "$D/AUTOBOOT.X16" || fail "the top AUTOBOOT.X16"
$PY tests/shutdown_gate.py restart "$D" console.txt || fail "tests/shutdown_gate.py restart"
(cd "$D" && SDL_VIDEODRIVER=dummy timeout -s INT 120 "$EMU" -rom "$ROM" -ram 512 \
	-warp -sound none -echo -dump V > console.txt 2>&1) || true
[ -f "$D/dump.bin" ] || { tr -d '\r' < "$D/console.txt" | tail -12; fail "restart: no dump"; }
inorder "$D/console.txt" restart "SHELL STARTED" "SHUT RESTART" "SMC2" "SHELL STARTED" "SHELL DONE"
ok "Restart: the SMC's reset; the X16 started again from the card's top AUTOBOOT.X16 into the shell"

# 3. Preferences: Veranda at power on
bash tests/autoboot_gate.sh "$OUT" || fail "the autoboot part"

echo "pictures: $OUT/menu.png $OUT/box-light.png $OUT/box-dark.png $OUT/unsaved.png $OUT/down.png $OUT/safe.png $OUT/basic.png"
echo "GATE shutdown: PASS"
