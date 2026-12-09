#!/bin/bash
# Gate sdk (docs/PLAN.md phase 5): the SDK, installed, builds applications.
#
#   tools/gate_sdk.sh
#
# 1. make api, the kernel, tools/mksdk.sh into build/sdk
# 2. both templates (C, assembly) built against the INSTALLED copy only
#    (copied out of the tree, SDK=build/sdk: no build/gen, no inc/)
# 3. each CVT: type APPLICATION, its class, load and start $0801, VRND,
#    API level 1, mode 640x480 (tools/vpack.py --list)
# 4. the C program's map: cc65's zero page within $A9-$FF, nothing at or
#    above $8800
# 5. they run: the kernel's loader starts each CVT (as AUTOSTART.cvt) and it
#    logs its line; a C test of the callbacks (as TEST.PRG)
#    (tests/sdk_irq.c: a C function in the interrupt, one as appMain)
# 6. (V720-V725) the C template (a window, menus, Open and Save, its icons):
#    vpack.py --check finds nothing wrong in it; a copy of the SDK builds it
#    with a plain "make" (VSDK found), a copy elsewhere with VSDK=; its
#    files (tests/template_test.c linked in): three dots saved through
#    vr_commit and opened again; tools/newapp.py (in the SDK) makes and
#    builds a new program with its name, class and author; --check finds
#    a cut short file, a colour icon at the wrong offset and an API level
#    too new, and no error in any other CVT this gate built (V268's cut
#    short one aside)
set -e
cd "$(dirname "$0")/.."
OUT=build/gate/sdk
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
ok "the SDK installs ($OUT/sdk)"

# field value from vpack --list
field() { $PY "$SDK/tools/vpack.py" --list "$1" | sed -n "s/^$2 *//p"; }

check_cvt() {           # cvt class api
	[ "$(field "$1" 'geos type')" = 6 ] || fail "$1: not an APPLICATION"
	[ "$(field "$1" class)" = "$2" ] || fail "$1: class $(field "$1" class)"
	[ "$(field "$1" load)" = '$0801' ] && [ "$(field "$1" start)" = '$0801' ] || fail "$1: load or start"
	[ "$(field "$1" veranda)" = True ] && [ "$(field "$1" api)" = "$3" ] || fail "$1: no VRND or API level $3"
	[ "$(field "$1" mode)" = 640x480 ] || fail "$1: mode"
	end=$(field "$1" end)
	[ $((16#${end#\$})) -le $((16#8800)) ] || fail "$1: ends at $end"
}

# run a raw program ($0801) as TEST.PRG; $2: the line it must log
run_raw() {
	d=$(dirname "$1")/run
	mkdir -p "$d"
	$PY -c "import sys; d=open(sys.argv[1],'rb').read(); open(sys.argv[2],'wb').write(bytes([1,8])+d)" "$1" "$d/TEST.PRG"
	cp build/VERANDA.PRG build/VERANDA.SYS "$d/"
	(cd "$d" && SDL_VIDEODRIVER=dummy timeout -s INT 20 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo > console.txt 2>&1) || true
	grep -q "$2" "$d/console.txt" || { tail -3 "$d/console.txt"; fail "$1 did not log \"$2\""; }
}

for t in c asm; do
	W=$OUT/$t
	cp -r "$SDK/template/$t" "$W"
	make -s -C "$W" SDK="$SDK" >"$W/build.log" 2>&1 || { cat "$W/build.log"; fail "template $t does not build"; }
	grep -q -e "build/gen" -e "/inc " "$W/build.log" && fail "template $t used the source tree"
	V="$W/$([ $t = c ] && echo 'Hello C' || echo 'Hello Asm').cvt"
	[ -f "$V" ] || fail "template $t: no \"$(basename "$V")\""
	[ -e "$W/app.cvt" ] && fail "template $t: a second copy, app.cvt (V786)"
	cp "$V" "$W/hello.cvt"              # (the steps below: a name without spaces)
	check_cvt "$W/hello.cvt" "$([ $t = c ] && echo 'HelloC      V1.0' || echo 'HelloAsm    V1.0')" "$([ $t = c ] && echo 10 || echo 1)"
	$PY "$SDK/tools/vpack.py" --check "$W/hello.cvt" > "$W/check.txt" || { cat "$W/check.txt"; fail "template $t: vpack.py --check finds an error"; }
	ok "template $t: builds against the installed SDK; one program file, its name from app.hdr (no app.cvt: V786); a Veranda application (\$0801; API 10 for C, 1 for assembly)"
done

M=$OUT/c/app.map
zp=$(sed -n 's/^ZEROPAGE *\(00[0-9A-F]*\) *\(00[0-9A-F]*\).*/\1 \2/p' "$M" | head -1)
set -- $zp
[ $((16#$1)) -ge $((16#A9)) ] && [ $((16#$2)) -le $((16#FF)) ] || fail "cc65's zero page at $1-$2"
top=$(sed -n '/^Segment list/,/^$/s/^[A-Z]* *[0-9A-F]* *\([0-9A-F]*\).*/\1/p' "$M" | sort | tail -1)
[ $((16#$top)) -lt $((16#8800)) ] || fail "the C program reaches \$$top"
ok "C: cc65's zero page at \$$1-\$$2; the program ends at \$$top (below \$8800)"

# run an application CVT through the loader: VERANDA.PRG starts it as
# AUTOSTART.cvt (docs/APPFORMAT.md); $2: the line it must log
run_cvt() {
	d=$(dirname "$1")/runcvt
	rm -rf "$d"
	mkdir -p "$d"
	cp "$1" "$d/AUTOSTART.cvt"
	cp build/VERANDA.PRG build/VERANDA.SYS "$d/"
	(cd "$d" && SDL_VIDEODRIVER=dummy timeout -s INT 20 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo > console.txt 2>&1) || true
	grep -q "$2" "$d/console.txt" || { tail -3 "$d/console.txt"; fail "$1 did not log \"$2\" (loaded as AUTOSTART.cvt)"; }
}
run_cvt "$OUT/c/hello.cvt" "TEMPLATE C RUNNING"
run_cvt "$OUT/asm/hello.cvt" "TEMPLATE ASM RUNNING"
ok "both templates load and start through the kernel's loader (AUTOSTART.cvt) and log their line"

T=$OUT/irq
mkdir -p "$T"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -C "$SDK/cfg/app-c.cfg" -o "$T/app.bin" tests/sdk_irq.c \
	"$SDK/lib/veranda.lib" || fail "tests/sdk_irq.c does not build"
run_raw "$T/app.bin" "SDK IRQ OK"
ok "C callbacks: a C function in the interrupt (vr_set_irq) and one as appMain"
# a VLIR application: its overlay (record 1) read into banks at the start,
# copied to $4000 by LoadOverlay and called
O=$OUT/ovl
mkdir -p "$O"
ca65 --cpu 65C02 -I "$SDK/include" -o "$O/main.o" tests/ovl/main.s || fail "tests/ovl/main.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$O/main.bin" "$O/main.o" || fail "tests/ovl/main.s does not link"
ca65 --cpu 65C02 -I "$SDK/include" -o "$O/one.o" tests/ovl/one.s || fail "tests/ovl/one.s"
ld65 -C tests/ovl/one.cfg -o "$O/one.bin" "$O/one.o" || fail "tests/ovl/one.s does not link"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$O/app.cvt" tests/ovl/app.hdr "$O/main.bin" "$O/one.bin" >/dev/null \
	|| fail "vpack (VLIR)"
run_cvt "$O/app.cvt" "OVL ONE"
grep -q "OVL OK" "$O/runcvt/console.txt" || { tail -3 "$O/runcvt/console.txt"; fail "the overlay application"; }
ok "a VLIR application: its overlay loaded (LoadOverlay) and called; a missing record is INV_RECORD"
# C overlays that run in place (API 2): sdk/cfg/app-c-ovl.cfg, each record
# at $A000 of a bank of its own (app.hdr: overlays = banked), mapped by a
# store to $00; they call the kernel and a resident routine that maps
# another bank (tests/ovlc)
O=$OUT/ovlc
mkdir -p "$O"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -C "$SDK/cfg/app-c-ovl.cfg" -m "$O/app.map" -o "$O/app.bin" \
	tests/ovlc/main.c tests/ovlc/one.c tests/ovlc/two.c "$SDK/lib/veranda.lib" || fail "tests/ovlc does not build"
[ -s "$O/app.bin.1" ] && [ -s "$O/app.bin.2" ] || fail "tests/ovlc: no overlay files"
zp=$(sed -n 's/^ZEROPAGE *\(00[0-9A-F]*\) *\(00[0-9A-F]*\).*/\1 \2/p' "$O/app.map" | head -1)
set -- $zp
[ $((16#$1)) -ge $((16#50)) ] && [ $((16#$2)) -le $((16#7F)) ] || fail "app-c-ovl.cfg: cc65's zero page at $1-$2"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$O/app.cvt" tests/ovlc/app.hdr "$O/app.bin" "$O/app.bin.1" "$O/app.bin.2" >/dev/null \
	|| fail "vpack (banked overlays)"
[ "$(field "$O/app.cvt" flags)" = 1 ] && [ "$(field "$O/app.cvt" api)" = 2 ] || fail "vpack: flags or API level"
run_cvt "$O/app.cvt" "OVLC 0175 [0-9A-F]* OK"
for l in "OVLC ONE" "OVLC TWO" "OVLC ONE AGAIN" "OVLC FREE 0 OK"; do
	grep -q "^$l" "$O/runcvt/console.txt" || fail "tests/ovlc: no \"$l\""
done
ok "C overlays in place: two records at \$A000 in consecutive banks, run there; they call the kernel and a heap accessor; their data stays (cc65's zero page at \$$1-\$$2)"
# (V260) their BSS 0 at the start when the banks held something else: a
# test kernel that fills every free bank with $FF before a program loads
# (-D DIRTY_BANKS, gate dirty's); overlay 1's counter, overlay 2's 6000 bytes
$PY tools/kbuild.py --out "$OUT/dirtyk" -D DIRTY_BANKS=1 >/dev/null || fail "the DIRTY_BANKS kernel does not build"
d=$O/dirty
mkdir -p "$d"
cp "$O/app.cvt" "$d/AUTOSTART.cvt"
cp "$OUT/dirtyk/VERANDA.PRG" "$OUT/dirtyk/VERANDA.SYS" "$d/"
(cd "$d" && SDL_VIDEODRIVER=dummy timeout -s INT 30 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo > console.txt 2>&1) || true
grep -q "OVLC 0175 [0-9A-F]* OK" "$d/console.txt" && grep -q "OVLC ONE$" "$d/console.txt" \
	&& grep -q "^OVLC BSS 0" "$d/console.txt" \
	|| { grep -a OVLC "$d/console.txt"; fail "banked overlays in banks that held \$FF: their BSS is not 0"; }
ok "the overlays' BSS 0 at the start in banks that held \$FF (a DIRTY_BANKS kernel): the loader clears each bank after its record"
# (V268) a .cvt cut short (its last 100 bytes gone: padding, the program whole) is refused, not started
d=$O/short
mkdir -p "$d"
$PY -c "import sys; d=open(sys.argv[1],'rb').read(); open(sys.argv[2],'wb').write(d[:-100])" "$O/app.cvt" "$d/AUTOSTART.cvt"
cp build/VERANDA.PRG build/VERANDA.SYS "$d/"
(cd "$d" && SDL_VIDEODRIVER=dummy timeout -s INT 20 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo > console.txt 2>&1) || true
grep -a -q "OVLC" "$d/console.txt" && fail "a .cvt cut short was started"
ok "a .cvt cut short is refused (the loader checks what each read brought)"
# a C program with a menu and a dialog box, played by a script
U=$OUT/cui
mkdir -p "$U"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" --asm-include-dir "$SDK/include" -C "$SDK/cfg/app-c.cfg" -o "$U/app.bin" tests/sdk_ui.c \
	tests/sdk_play.s "$SDK/lib/veranda.lib" || fail "tests/sdk_ui.c does not build"
run_raw "$U/app.bin" "C PRESS AFTER THE BOX"
grep -q "C DIALOG 01 AC$" "$U/run/console.txt" || fail "tests/sdk_ui.c: no \"C DIALOG 01 AC\""
ok "C: a menu action opens a dialog box; the script types A, B, Backspace, C into its field and presses OK; DoDlgBox returns OK to C, the field's text \"AC\" 0-terminated (V39); a press where its OK icon was reaches otherPressVec (V40)"
# (V266) no overlay of a program here uses another overlay's variables, or
# keeps a pointer to its constants where another overlay reads it: each
# program with banked overlays built with cl65's debug information
# (tools/check_ovlvars.py)
$PY tools/check_ovlvars.py --sdk "$SDK" --out "$(pwd)/$OUT/ovlvars" > "$OUT/ovlvars.txt" 2>&1 \
	|| { grep -v '^ok' "$OUT/ovlvars.txt"; fail "an overlay uses another's variables (tools/check_ovlvars.py)"; }
ok "tools/check_ovlvars.py: $(grep -c '^ok' "$OUT/ovlvars.txt") programs with banked overlays, none uses another overlay's variables or keeps a pointer to its constants"
# (V720-V725) the C template: everything the --check looks at, no warning;
# built from a copy of the SDK alone (make with no VSDK) and from elsewhere (VSDK=)
grep -q "good: no errors, no warnings" "$OUT/c/check.txt" || { cat "$OUT/c/check.txt"; fail "the C template: vpack.py --check warns"; }
for k in "colour icon (32 x 32)" "small icon (16 x 16)" "class \"HelloC\", version 1.0" "API level 10" "tile: "; do
	grep -q "ok  *$k" "$OUT/c/check.txt" || { cat "$OUT/c/check.txt"; fail "the C template: no \"$k\""; }
done
cp -r "$SDK" "$OUT/sdkcopy"
make -s -C "$OUT/sdkcopy/template/c" > "$OUT/sdkcopy.log" 2>&1 || { cat "$OUT/sdkcopy.log"; fail "make in a copy of the SDK's template/c (no VSDK)"; }
[ -s "$OUT/sdkcopy/template/c/Hello C.cvt" ] || fail "make in the SDK's template/c: no \"Hello C.cvt\""
mkdir -p "$OUT/elsewhere"
cp "$SDK"/template/c/* "$OUT/elsewhere/"
make -s -C "$OUT/elsewhere" VSDK="$SDK" > "$OUT/elsewhere.log" 2>&1 || { cat "$OUT/elsewhere.log"; fail "make VSDK=<the SDK> in a copy of template/c"; }
cmp -s "$OUT/elsewhere/app.bin" "$OUT/c/app.bin" || fail "the template built elsewhere is not the same program"
ok "the C template: vpack --check finds no error or warning (colour and small icons, tile, class, API 10); built in a copy of the SDK with a plain make, and elsewhere with make VSDK="
# its files, through its own save_to and open_from (the Open and Save dialog itself not played)
F=$OUT/cfiles
mkdir -p "$F"
cp "$SDK"/template/c/* "$F/"
make -s -C "$F" VSDK="$SDK" CFLAGS="-Dmain=app_main" EXTRA="$(pwd)/tests/template_test.c" > "$F/build.log" 2>&1 \
	|| { cat "$F/build.log"; fail "the C template with tests/template_test.c does not build"; }
run_cvt "$F/Hello C.cvt" "TEMPLATE FILES OK"
grep -q "TEMPLATE C RUNNING" "$F/runcvt/console.txt" || fail "the template's test build did not start as the template"
$PY - "$F/runcvt" <<'EOF' || fail "the C template's saved file"
import os, struct, sys
d = sys.argv[1]
f = open(os.path.join(d, 'Test dots.dot'), 'rb').read()
assert f[:5] == b'DOT1\x03' and len(f) == 17, f
assert struct.unpack('<6H', f[5:]) == (180, 300, 260, 340, 340, 300), f[5:]
for t in ('~APP.TMP', '~BAK.TMP'):
    assert not os.path.exists(os.path.join(d, t)), t + ' left'
EOF
ok "the C template's files: three dots saved (\"DOT1\", 3, their x and y: 17 bytes) through its temporary file and vr_commit, none left behind; opened again, the three back and nothing unsaved"
# newapp.py from the installed SDK
N=$OUT/newapp
(cd "$OUT" && $PY "$SDK/tools/newapp.py" "Gate Sketch" newapp --author "Gate author" --description "Made by gate sdk." > newapp.log 2>&1) \
	|| { cat "$OUT/newapp.log"; fail "newapp.py"; }
[ -s "$N/Gate Sketch.cvt" ] || { cat "$OUT/newapp.log"; fail "newapp.py did not build \"Gate Sketch.cvt\""; }
[ "$(field "$N/Gate Sketch.cvt" class)" = 'GateSketch  V1.0' ] && [ "$(field "$N/Gate Sketch.cvt" author)" = 'Gate author' ] \
	&& [ "$(field "$N/Gate Sketch.cvt" description)" = 'Made by gate sdk.' ] || fail "newapp.py: the name, class, author or description"
grep -q '#define APP_NAME "Gate Sketch"' "$N/main.c" && grep -q "GATESKETCH RUNNING" "$N/main.c" "$N/Makefile" \
	|| fail "newapp.py: main.c's name or log line"
grep -q "^VSDK ?= $SDK\$" "$N/Makefile" || fail "newapp.py: the Makefile does not name the SDK"
(cd "$OUT" && $PY "$SDK/tools/newapp.py" "Gate Sketch" newapp --no-build > /dev/null 2>&1) && fail "newapp.py wrote into a folder that is not empty"
run_cvt "$N/Gate Sketch.cvt" "GATESKETCH RUNNING"
ok "newapp.py (in the SDK): \"Gate Sketch\" made from template/c (class GateSketch, its author, description, log line, the SDK in its Makefile), built, checked and started; a folder not empty refused"
# --check: what it must find
B=$OUT/badcvt
mkdir -p "$B"
$PY - "$OUT/c/hello.cvt" "$B" <<'EOF'
import sys
d = open(sys.argv[1], 'rb').read()
open(sys.argv[2] + '/short.cvt', 'wb').write(d[:-100])
b = bytearray(d)
b[227] ^= 1                             # the I3 offset one off
open(sys.argv[2] + '/i3.cvt', 'wb').write(bytes(b))
b = bytearray(d)
b[254 + 141 - 2] = 99                   # an API level above any
open(sys.argv[2] + '/api.cvt', 'wb').write(bytes(b))
EOF
for c in "short:colour icon" "i3:offset (I3)" "api:API level 99"; do
	$PY "$SDK/tools/vpack.py" --check "$B/${c%%:*}.cvt" > "$B/${c%%:*}.txt" && fail "vpack.py --check passed a bad file (${c%%:*})"
	grep -q "error.*${c#*:}" "$B/${c%%:*}.txt" || { cat "$B/${c%%:*}.txt"; fail "vpack.py --check: no error about \"${c#*:}\""; }
done
find "$OUT" -name '*.cvt' -not -path "$B/*" -not -path "$OUT/ovlc/short/*" -print0 | xargs -0 $PY "$SDK/tools/vpack.py" --check --quiet > "$OUT/checkall.txt" \
	|| { grep -B3 "error" "$OUT/checkall.txt"; fail "vpack.py --check finds an error in a CVT this gate built"; }
ok "vpack.py --check: errors for a file cut short, a colour icon's offset one off, an API level too new; none in the $(grep -c 'cvt:$' "$OUT/checkall.txt") CVT files this gate built"
echo "GATE sdk: PASS"
