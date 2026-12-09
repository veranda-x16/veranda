#!/bin/bash
# Gate progs (DECISIONS V510-V512): the Veranda menu's Programs (a list a
# category folder of /VERANDA/APPS), its recent programs and documents
# (/VERANDA/.SYSTEM/RECENT.LST, kept across the shell's starts), the Apps
# window's search finding programs in the category folders.
#
#   tools/gate_progs.sh        (OUT=... where the results go, default build/gate/progs)
#
# 1. the kernel, the SDK, the shell (its overlays' room printed); three
#    test programs (tests/shell_app.s): Web Test (opens .txt files) and
#    Chat Test in Internet, Note Test (a desk accessory) in Office
# 2. the runs of tests/progs_gate.py on a card's layout (host folder;
#    the SD card image where it says so):
#    - programs: Veranda > Programs > Internet: the folder read once (its
#      time), its two programs in the order of their names
#    - start: a program started from the list, a document opened, the
#      desk accessory from Office: each kept in RECENT.LST, written when
#      the list changed; Veranda > Recent documents
#    - reopen (the card as start left it, the shell started again):
#      Recent documents > Letter.txt opens with Web Test; Recent
#      programs > Web Test starts it
#    - gone: items not there any more taken off the list ("It is gone")
#    - old: a RECENT.LST of another version is left out
#    - empty: a category with no programs
#    - search (host folder and SD card image): the Apps window's search
#      "test" lists Internet/Chat Test, Internet/Web Test, Office/Note
#      Test; Web Test double-clicked there starts it
# Screenshots: $OUT/programs.png, recent-docs.png, search.png
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/progs}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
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
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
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
for o in (3, 9, 17, 19):
    end = max(v for k, v in seg.items() if k in ('OVERLAY%d' % o, 'OVL%dRO' % o, 'OVL%dDATA' % o, 'OVL%dBSS' % o))
    top = 0xB0FF if o == 17 else 0xBFFF         # (17: its small icons from $B100, V492)
    if end > top:
        sys.exit('overlay %d ends at $%04X, past $%04X' % (o, end, top))
    print('ok    overlay %d ends at $%04X: %d bytes free' % (o, end, top - end))
print('ok    the shell\'s main RAM to $%04X: %d bytes free below $8000' % (seg['BSS'], 0x7FFF - seg['BSS']))
EOF
A=$OUT/apps
mkdir -p "$A"
# app <name> <APPN> <hdr lines> [ca65 -D ...]
app() {
	local nm=$1 n=$2 extra=$3
	shift 3
	ca65 --cpu 65C02 -I "$SDK/include" -D APPN=$n "$@" -o "$A/$n.o" tests/shell_app.s || fail "tests/shell_app.s ($nm)"
	ld65 -C "$SDK/cfg/app.cfg" -o "$A/$n.bin" "$A/$n.o" || fail "$nm does not link"
	printf 'name = %s\nclass = Test%s\napi = 1\nicon = %s\n%b' "$nm" "$n" "$SDK/template/c/icon.pbm" "$extra" > "$A/$n.hdr"
	$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/$nm.cvt" "$A/$n.hdr" "$A/$n.bin" >/dev/null || fail "vpack $nm"
}
app "Web Test" 1 'mode = 640x480\ndocuments = TXT\n'
app "Chat Test" 2 'mode = 640x480\n'
app "Note Test" 3 'type = deskacc\n' -D DA
ok "built: the kernel, the SDK, the shell, Web Test and Chat Test (Internet), Note Test (a desk accessory, Office)"

# the card: $1 its top
card() {
	local c
	mkdir -p "$1/VERANDA/.SYSTEM" "$1/DOCUMENTS"
	cp "$C" "$1/VERANDA/"
	cp build/VERANDA.SYS "$1/"
	for c in Office Internet AI Graphics "Music and Video" Games Programming Tools; do mkdir -p "$1/VERANDA/APPS/$c"; done
	cp "$A/Web Test.cvt" "$A/Chat Test.cvt" "$1/VERANDA/APPS/Internet/"
	cp "$A/Note Test.cvt" "$1/VERANDA/APPS/Office/"
	echo "a letter" > "$1/DOCUMENTS/Letter.txt"
	: > "$1/VERANDA/.SYSTEM/LAYOUT.LOG"
	: > "$1/VERANDA/.SYSTEM/FOLDERS.LOG"
}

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
' "$@" || { tr -d '\r' < "$c" | grep -a "SHELL\|APP\|DA RAN" | tail -30; fail "$where: the console is not as expected"; }
}
nothave() {     # nothave <console> <where> <regex>
	if tr -d '\r' < "$1" | grep -a -q "$3"; then fail "$2: \"$3\" on the console"; fi
}

# run <name> [sd] [<from run>]: the card (or the card another run left),
# its script, the emulator; D its folder, K the card's top
run() {
	local n=$1 how=${2:-host} from=${3:-}
	D=$OUT/run/$n
	rm -rf "$D"
	mkdir -p "$D"
	K=$D/card
	if [ -n "$from" ]; then
		cp -r "$OUT/run/$from/card" "$K"
		rm -f "$K/SHELL.TST" "$K/SHELL.STP" "$K/dump.bin" "$K/console.txt"
	else
		card "$K"
	fi
	[ $n = gone ] && printf 'VRECENT 1\nP/VERANDA/APPS/Games/Gone App\nP/VERANDA/APPS/Internet/Web Test\nD/DOCUMENTS/Missing.txt\nD/DOCUMENTS/Letter.txt\n' > "$K/VERANDA/.SYSTEM/RECENT.LST"
	[ $n = old ] && printf 'VRECENT 9\nP/VERANDA/APPS/Internet/Web Test\n' > "$K/VERANDA/.SYSTEM/RECENT.LST"
	$PY tests/progs_gate.py $n "$K" || fail "tests/progs_gate.py $n"
	if [ $how = sd ]; then
		$PY tools/vcard.py make --mb 64 "$D/sd.img" "$K" >/dev/null || fail "$n: vcard make"
		cp build/VERANDA.PRG "$D/"
		(cd "$D" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU" -rom "$ROM" -ram 512 -sdcard sd.img -prg VERANDA.PRG -run \
			-warp -sound none -echo -dump V > console.txt 2>&1) || true
	else
		cp build/VERANDA.PRG "$K/"
		(cd "$K" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU" -rom "$ROM" -ram 512 -prg VERANDA.PRG -run \
			-warp -sound none -echo -dump V > ../console.txt 2>&1) || true
		[ ! -f "$K/dump.bin" ] || mv "$K/dump.bin" "$D/"
	fi
}
shot() {        # shot <run> <png>
	[ -f "$D/dump.bin" ] || { tr -d '\r' < "$D/console.txt" | tail -12; fail "$1: the session did not end with a dump"; }
	$PY tools/vram2png.py --color "$D/dump.bin" "$OUT/$2" >/dev/null || fail "$1: vram2png"
}
recent() {      # recent <where> <the file's text, printf's>
	local want
	want=$(printf "$2")
	[ "$(cat "$K/VERANDA/.SYSTEM/RECENT.LST" 2>/dev/null)" = "$want" ] || { cat "$K/VERANDA/.SYSTEM/RECENT.LST"; fail "$1: RECENT.LST is not as it should be"; }
}

# 2. Programs
run programs
shot programs programs.png
inorder "$D/console.txt" programs "SHELL STARTED" "SHELL PROGRAMS READ /VERANDA/APPS/Internet MS [0-9]+" \
	"SHELL MENU LIST 2" "^Chat Test" "^Web Test" "SHELL MENU LIST 2" "SHELL DONE"
[ "$(tr -d '\r' < "$D/console.txt" | grep -a -c 'SHELL PROGRAMS READ')" = 1 ] || fail "programs: the folder read more than once"
ok "Veranda > Programs > Internet: its folder read when the list opened (once), Chat Test and Web Test by name ($OUT/programs.png)"
run programssd sd
inorder "$D/console.txt" "programs (SD card)" "SHELL PROGRAMS READ /VERANDA/APPS/Internet MS [0-9]+" "SHELL MENU LIST 2" "SHELL DONE"
ok "the same on an SD card image: $(tr -d '\r' < "$D/console.txt" | grep -a -o 'SHELL PROGRAMS READ .*' | head -1)"
run empty
inorder "$D/console.txt" empty "SHELL PROGRAMS READ /VERANDA/APPS/Games" "SHELL MENU LIST 1" "^No programs" "SHELL DONE"
ok "Programs > Games, a folder with no programs: \"No programs\""

# the recent items
run start
shot start recent-docs.png
inorder "$D/console.txt" start "SHELL PROGRAMS START Web Test" "APP 1 RAN" "SHELL STARTED" \
	"APP 1 DOC Letter.txt IN /DOCUMENTS" "SHELL STARTED" "SHELL PROGRAMS READ /VERANDA/APPS/Office" \
	"SHELL PROGRAMS START Note Test" "DA RAN" "SHELL MENU LIST 1" "^Letter.txt" "SHELL DONE"
[ "$(tr -d '\r' < "$D/console.txt" | grep -a -c 'SHELL RECENT SAVED')" = 3 ] || fail "start: RECENT.LST not written three times"
recent start 'VRECENT 1\nP/VERANDA/APPS/Office/Note Test\nP/VERANDA/APPS/Internet/Web Test\nD/DOCUMENTS/Letter.txt'
ok "a program from Programs, a document, a desk accessory: each kept in /VERANDA/.SYSTEM/RECENT.LST (written three times: when the list changed); Recent documents ($OUT/recent-docs.png)"
run reopen host start
inorder "$D/console.txt" reopen "SHELL STARTED" "SHELL MENU LIST 1" "^Letter.txt" "SHELL RECENT OPEN /DOCUMENTS/Letter.txt" \
	"APP 1 DOC Letter.txt IN /DOCUMENTS" "SHELL STARTED" "SHELL MENU LIST 2" "^Web Test" "^Note Test" \
	"SHELL RECENT OPEN /VERANDA/APPS/Internet/Web Test" "APP 1 RAN" "SHELL STARTED" "SHELL MENU LIST 2" "^Web Test" "SHELL DONE"
recent reopen 'VRECENT 1\nP/VERANDA/APPS/Internet/Web Test\nP/VERANDA/APPS/Office/Note Test\nD/DOCUMENTS/Letter.txt'
ok "the shell started again: Recent documents > Letter.txt opens it with Web Test, Recent programs > Web Test starts it (the list read from the card)"
run gone
inorder "$D/console.txt" gone "SHELL MENU LIST 2" "^Gone App" "^Web Test" "SHELL RECENT OPEN /VERANDA/APPS/Games/Gone App" \
	"SHELL RECENT GONE" "SHELL RECENT SAVED" "SHELL RECENT OPEN /DOCUMENTS/Missing.txt" "SHELL RECENT GONE" \
	"SHELL MENU LIST 1" "^Web Test" "SHELL DONE"
nothave "$D/console.txt" gone "APP [0-9] RAN"
recent gone 'VRECENT 1\nP/VERANDA/APPS/Internet/Web Test\nD/DOCUMENTS/Letter.txt'
ok "a recent program and document not there any more: \"It is gone\", taken off the list (RECENT.LST written)"
run old
inorder "$D/console.txt" old "SHELL MENU LIST 1" "^No programs yet" "SHELL DONE"
ok "a RECENT.LST of another version: left out (\"No programs yet\")"

# the search
run searchshot
shot searchshot search.png
inorder "$D/console.txt" "search (picture)" "SHELL SEARCH test" "SHELL STATUS 0 /VERANDA/APPS: 3 files" "SHELL DONE"
ok "the Apps window's search \"test\": its folders' Chat Test, Web Test, Note Test ($OUT/search.png)"
for how in host sd; do
	run search $how
	inorder "$D/console.txt" "search ($how)" "SHELL SEARCH test" "SHELL STATUS 0 /VERANDA/APPS: 3 files" \
		"SHELL FOUND OPEN Internet/Web Test.cvt" "APP 1 RAN" "SHELL STARTED" "SHELL DONE"
	ok "$how: Internet/Web Test double-clicked in the search's results: it starts"
done

echo "pictures: $OUT/programs.png $OUT/recent-docs.png $OUT/search.png"
echo "GATE progs: PASS"
