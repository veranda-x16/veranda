#!/bin/bash
# Gate shop (DECISIONS V480-V489): Veranda Shop (apps/shop) under ROM R49,
# through vrnet and the emulator's Zimodem back-end (-uart 9FE0 modem),
# against GitHub played on localhost (tests/update_fake.py, as gate
# update: a 302 from the GitHub stand-in to the tag's download, then to
# another host with a signed address) and the real tools: the releases
# are made by tools/mkshop.py, mkmanifest.py and mkrelease.py from made-up
# packages (tests/check_shop.py). No real GitHub, no network. The test
# build (tests/shop_play.c) runs the steps of SHOP.TST; the sessions share
# one card, each starting where the one before left it.
#
#   tools/gate_shop.sh        (OUT=... where the results go, default build/gate/shop)
#
# EMU_NET: an x16emu with "-uart <addr> ... modem" whose modem knows ATCS
# (default ~/Projects/x16-emulator-modem/build/x16emu); R49: the ROM.
#
# 1. the kernel and the SDK (V481: vrhttp.c and vrcard.inc in src/net);
#    Veranda Shop built against it (Shop.cvt: class VerandaShop, its
#    orange tile, banked overlays) and its test build; the sizes; Veranda
#    Update's builds (its http.c and files.inc's first part the SDK's now)
# 2. host: tests/check_shop.py host (mkshop, the split package, the opt
#    lines, the release's SHOP.LST, the zips, a bad catalogue refused),
#    tests/test_mkrelease.py (the allowlist names Veranda Shop)
# 3. the sessions (card0: the main package of build A with the user's
#    files; releases A and B; after each the user's files checked):
#      list      the card looked at, the catalogue fetched and kept;
#                (V502) Veranda Claude's picture fetched for its page;
#                screenshots list.png (All), page.png (a program's page),
#                dark.png (the list in dark mode)
#      install   Veranda Claude and Veranda Composer installed (progress.png,
#                done.png); (V688) the status line names Claude after its
#                install from its page with its picture
#      crc       Lighthouse Pinball's file with a byte changed: refused
#      drop      VeraBASIC's third file dropped half way: nothing in place,
#                the two verified kept
#      resume    Install again: the kept ones not fetched; the long path
#                copied in by way of UP.TMP
#      esc       Esc half way: nothing in place
#      offline   no server: the list kept, "Offline", Remove works
#                (offline.png); Composer's demo song kept; (V501) its pins
#                taken off the desktop's desk file (SHELL.DSK)
#      tick      Remove with its settings and documents
#      pinstall  Lighthouse Pinball 1 from release A
#      update    release B: Pinball "Update ready", updated (update.png)
#      cut, cut2 the power cut after a move of Composer's install; the next
#                start finishes it from SHOP.ON
#      space     no room: said, nothing fetched
# 4. an old full card (every program in place, as before the Shop):
#    Veranda Update's test build updates it from release B (the main
#    files, and Pinball, an optional program the card has: its opt line);
#    Composer, deleted from that card, is not put back; every other
#    program kept; then the Shop shows them installed (shopold)
# 5. the Apps folder after an install: the real desktop starts the Shop
#    (its test build as /VERANDA/APPS/Veranda Shop.cvt), which installs
#    Veranda Claude and quits; the desktop's Apps window lists it at once
#    (apps.png)
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/shop}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU_NET=${EMU_NET:-$HOME/Projects/x16-emulator-modem/build/x16emu}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

. tools/zimreal.inc.sh
ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$ROM" ] || fail "no ROM at $ROM"
"$EMU_NET" -h 2>&1 | grep -q -- "modem\[:<options>\]" || fail "$EMU_NET has no -uart modem back-end (the emulator's modem branch)"
rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
[ -f "$SDK/src/net/vrhttp.c" ] && [ -f "$SDK/src/net/vrcard.inc" ] && [ -f "$SDK/include/vrhttp.h" ] || fail "the SDK has no src/net (V481)"

# 1. the application, its test build; Veranda Update's
A=$OUT/app
mkdir -p "$A/rel" "$A/test" "$A/upd" "$A/updt"
make -s -C apps/shop all SDK="$SDK" OUT="$A/rel" > "$A/rel.log" 2>&1 || { cat "$A/rel.log"; fail "apps/shop does not build"; }
make -s -C apps/shop test SDK="$SDK" OUT="$A/test" > "$A/test.log" 2>&1 || { cat "$A/test.log"; fail "apps/shop's test build"; }
make -s -C apps/update all SDK="$SDK" OUT="$A/upd" > "$A/upd.log" 2>&1 || { cat "$A/upd.log"; fail "apps/update does not build with the SDK's vrhttp.c"; }
make -s -C apps/update test SDK="$SDK" OUT="$A/updt" > "$A/updt.log" 2>&1 || { cat "$A/updt.log"; fail "apps/update's test build"; }
$PY - "$A/rel" "$A/test" <<'EOF' || fail "the sizes"
import re, sys
def sizes(d):
    m = open(d + '/shop.map').read()
    seg = {g[0]: int(g[3], 16) for g in re.findall(r'^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})', m, re.M)}
    end = max(int(g[1], 16) for g in re.findall(r'^(CODE|RODATA|DATA|BSS)\s+[0-9A-F]{6}\s+([0-9A-F]{6})', m, re.M))
    o = [sum(seg.get(s % n, 0) for s in ('OVERLAY%d', 'OVL%dRO', 'OVL%dDATA', 'OVL%dBSS')) for n in (1, 2, 3, 4)]
    return end, o
end, o = sizes(sys.argv[1])
tend, to = sizes(sys.argv[2])
cvt = len(open(sys.argv[1] + '/Shop.cvt', 'rb').read())
print('ok    the sizes: Shop.cvt %d bytes; main RAM $0801-$%04X (%d bytes; the C stack, 512 bytes below $8800: %d free; '
      'the test build to $%04X, %d free); overlay 1 (the jobs) %d bytes (%d spare), overlay 2 (the catalogue) %d (%d '
      'spare), overlay 3 (the window) %d (%d spare), overlay 4 (the card) %d (%d spare); RAM banks: the overlays 4, '
      'the programs 1, the files 2, the texts 2, the CRC table 1, the journal 1, the picture 1, vrnet 2 while the modem is on: 14'
      % (cvt, end, end - 0x801, 0x8600 - end - 1, tend, 0x8600 - tend - 1, o[0], 8192 - o[0], o[1], 8192 - o[1],
         o[2], 8192 - o[2], o[3], 8192 - o[3]))
if end >= 0x8600 or tend >= 0x8600 or max(o + to) > 8192:
    sys.exit('FAIL  out of room')
EOF
$PY "$SDK/tools/vpack.py" --list "$A/rel/Shop.cvt" > "$A/list.txt" || fail "vpack --list"
grep -q "^class *VerandaShop *V1.0" "$A/list.txt" && grep -q "^tile *orange" "$A/list.txt" || { cat "$A/list.txt"; fail "Shop.cvt: its class or its tile"; }
ok "Veranda Shop builds against the installed SDK (Shop.cvt: class VerandaShop, its orange tile; and its test build); Veranda Update builds with the SDK's vrhttp.c and vrcard.inc"

# 2. host
echo "== host: the catalogue, the split package, the release, the zips"
FX=$OUT/fx
$PY tests/check_shop.py fixture "$FX" || fail "the fixtures"
$PY tests/check_shop.py host "$FX" || fail "host"
$PY tests/test_mkrelease.py "$OUT/host" > "$OUT/host.log" 2>&1 || { tail -5 "$OUT/host.log"; fail "tests/test_mkrelease.py"; }
grep "^ok" "$OUT/host.log" | tail -3
CARD=$OUT/card
cp -r "$FX/card0" "$CARD"

# the GitHub stand-in: $1 its folder, $2 the release, $3 the JSON's rest; sets GPORT
fake() {
	mkdir -p "$1"
	rm -f "$1/ready"
	printf '{"repo": "veranda-x16/veranda", "release": "%s"%s}\n' "$2" "$3" > "$1/fake.json"
	$PY tests/update_fake.py "$1" > "$1/server.log" 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -f "$1/ready" ] && break; sleep 0.1; done
	[ -f "$1/ready" ] || fail "the GitHub stand-in does not start"
	read -r GPORT _ < "$1/ready"
}
server_end() {
	kill "$SRVPID" 2>/dev/null || true
	wait "$SRVPID" 2>/dev/null || true
}
GH='source=github\r\ngithub=127.0.0.1:%s\r\n'
# a session: $1 its name, $2 the steps, $3 UPDATE.CFG's text, $4 the card
# (default $CARD), $5 the program (default the Shop's test build); the
# card's folder is the emulator's host folder
run() {
	local s=$1 steps=$2 R=$OUT/$1 C=${4:-$CARD} P=${5:-$A/test/Shop.cvt} end=SHOP
	[ "$P" = "$A/updt/Update.cvt" ] && end=UP
	mkdir -p "$R" "$C/VERANDA/.SYSTEM"
	printf '%b' "$3" > "$C/VERANDA/.SYSTEM/UPDATE.CFG"
	cp "$P" "$C/AUTOSTART.cvt"
	cp build/VERANDA.PRG build/VERANDA.SYS "$C/"
	echo "run $steps" > "$C/SHOP.TST"
	echo "run $steps" > "$C/UPDATE.TST"
	rm -f "$C"/*.RAW "$C/dump.bin"
	local t0=$(date +%s.%N)
	zim_uart "$R" "modem:baud=57600,log=$R/modem.log"
	(cd "$C" && SDL_VIDEODRIVER=dummy exec timeout -s INT "$((600 * ZMUL))" "$EMU_NET" -rom "$ROM" -prg VERANDA.PRG -run \
		$WARP -sound none -echo -dump V -uartclock 14.7456 -uart 9FE0 "$UART" \
		> "$R/console.txt" 2>&1) &
	local pid=$! n=0
	# (a power cut: the test build stops dead at "SHOP CUT"; the emulator is
	# killed there, as the power would be)
	while kill -0 $pid 2>/dev/null; do
		if [ $((n % 10)) = 0 ] && tr '\r' '\n' < "$R/console.txt" | grep -a -q "SHOP CUT"; then
			pkill -9 -P $pid 2>/dev/null || true
			kill -9 $pid 2>/dev/null || true
			break
		fi
		sleep 0.1
		n=$((n + 1))
	done
	wait $pid 2>/dev/null || true
	zim_end
	tr '\r' '\n' < "$R/console.txt" > "$R/log.txt"
	echo "      ($s: $(python3 -c "import time; print('%.1f' % (time.time() - $t0))") s)"
	for f in "$C"/*.RAW; do
		[ -f "$f" ] && mv "$f" "$R/"
	done
	[ -f "$C/dump.bin" ] && mv "$C/dump.bin" "$R/"
	rm -f "$C/AUTOSTART.cvt" "$C/SHOP.TST" "$C/UPDATE.TST" "$C/VERANDA.PRG" "$C/VERANDA.SYS"
	grep -a -q "$end END\|SHOP CUT" "$R/log.txt" || { grep -a "^SHOP\|^BOX\|^SAY\|^UP" "$R/log.txt" | tail -30; fail "$s: the session did not end"; }
}
chk() {
	$PY tests/check_shop.py check "$1" "$FX" "${3:-$CARD}" "$OUT/$1/log.txt" "$2" ||
		{ grep -a "^SHOP\|^BOX\|^SAY" "$OUT/$1/log.txt" | tail -30; fail "$1"; }
}

# 3. the sessions
echo "== the sessions: the list, install, a CRC refused, a dropped connection, resume, Esc, offline, remove, update, a power cut, no room"
fake "$OUT/list/srv" "$FX/relA"
run list "snap:LIST open:claude snap:PAGE" "$(printf "$GH" "$GPORT")"
server_end
chk list "$OUT/list/srv/requests.log"
# (dark: Preferences' settings block in dark mode, the list again; then gone)
$PY tests/check_theme.py prefs "$CARD/VERANDA/.SYSTEM/Veranda Prefs.cvt" 5 14 4 5 129
fake "$OUT/dark/srv" "$FX/relA"
run dark "snap:DARK" "$(printf "$GH" "$GPORT")"
server_end
rm -f "$CARD/VERANDA/.SYSTEM/Veranda Prefs.cvt"
fake "$OUT/install/srv" "$FX/relA"
run install "open:claude install open:composer prog:8 install back snap:DONE" "$(printf "$GH" "$GPORT")"
server_end
chk install "$OUT/install/srv/requests.log"
# (V688: Claude installed from its page, its picture shown: the status line
# names it; the picture's rows were drawn through line, which held it)
grep -a -q "^SAY Veranda Claude is installed, in the Apps folder\." "$OUT/install/log.txt" ||
	{ grep -a "^SAY" "$OUT/install/log.txt" | tail -5; fail "install: the status line after the install does not name Veranda Claude"; }
PIN=$($PY -c "import sys; sys.path.insert(0, 'tests'); import check_shop as c; print(c.prog('$FX', 'relA', 'pinball')['files'][0]['asset'])")
VB3=$($PY -c "import sys; sys.path.insert(0, 'tests'); import check_shop as c; print(c.prog('$FX', 'relA', 'verabasic')['files'][2]['asset'])")
fake "$OUT/crc/srv" "$FX/relA" ', "corrupt": ["'$PIN'"]'
run crc "open:pinball install" "$(printf "$GH" "$GPORT")"
server_end
chk crc "$OUT/crc/srv/requests.log"
fake "$OUT/drop/srv" "$FX/relA" ', "drop": ["'$VB3'"]'
run drop "open:verabasic install" "$(printf "$GH" "$GPORT")"
server_end
chk drop "$OUT/drop/srv/requests.log"
fake "$OUT/resume/srv" "$FX/relA"
run resume "open:verabasic install" "$(printf "$GH" "$GPORT")"
server_end
chk resume "$OUT/resume/srv/requests.log"
fake "$OUT/esc/srv" "$FX/relA"
run esc "open:pinball esc:4 install" "$(printf "$GH" "$GPORT")"
server_end
chk esc "$OUT/esc/srv/requests.log"
# (offline: a port nothing listens on)
NOPORT=$($PY -c "import socket; s = socket.socket(); s.bind(('127.0.0.1', 0)); print(s.getsockname()[1]); s.close()")
$PY tests/check_shop.py dsk "$CARD"       # (V501: the dock's pins, Composer's taken off by Remove)
run offline "open:composer remove snap:OFF" "$(printf "$GH" "$NOPORT")"
chk offline
fake "$OUT/tick/srv" "$FX/relA"
run tick "open:claude tick remove" "$(printf "$GH" "$GPORT")"
server_end
chk tick "$OUT/tick/srv/requests.log"
fake "$OUT/pinstall/srv" "$FX/relA"
run pinstall "open:pinball install" "$(printf "$GH" "$GPORT")"
server_end
chk pinstall "$OUT/pinstall/srv/requests.log"
fake "$OUT/update/srv" "$FX/relB"
run update "checked open:pinball snap:UPD install open:verabasic install" "$(printf "$GH" "$GPORT")"
server_end
chk update "$OUT/update/srv/requests.log"
fake "$OUT/cut/srv" "$FX/relB"
run cut "open:composer cut:m2 install" "$(printf "$GH" "$GPORT")"
server_end
chk cut
[ -f "$CARD/VERANDA/.SYSTEM/SHOPDL/SHOP.ON" ] || fail "cut: no SHOP.ON after the cut"
fake "$OUT/cut2/srv" "$FX/relB"
run cut2 "" "$(printf "$GH" "$GPORT")"
server_end
chk cut2 "$OUT/cut2/srv/requests.log"
fake "$OUT/space/srv" "$FX/relB"
run space "free:40 open:claude install" "$(printf "$GH" "$GPORT")"
server_end
chk space "$OUT/space/srv/requests.log"

# 4. an old full card: Veranda Update, then the Shop
echo "== an old full card (every program in place): Veranda Update from the release without them, then the Shop"
OC=$OUT/oldcard
cp -r "$FX/cardfull" "$OC"
rm -f "$OC/VERANDA/APPS/Veranda Composer.cvt" "$OC/VERANDA/SAMPLES/VKIT/KICK.WAV" "$OC/VERANDA/SAMPLES/VKIT/SNARE.WAV"
fake "$OUT/oldupd/srv" "$FX/relB"
run oldupd "check update" "$(printf "$GH" "$GPORT")" "$OC" "$A/updt/Update.cvt"
server_end
grep -a -q "UP DONE bbbb222" "$OUT/oldupd/log.txt" || { grep -a "^UP\|^BOX" "$OUT/oldupd/log.txt" | tail -20; fail "oldupd: Veranda Update did not end its update"; }
$PY - "$FX" "$OC" <<'EOF' || fail "oldupd"
import os, sys, zlib
sys.path.insert(0, 'tests')
import check_shop as c
fx, card = sys.argv[1:3]
c.installed(card, fx, 'relB', 'pinball', docs=False)          # (opt, on the card: brought up to date)
c.installed(card, fx, 'relB', 'claude', docs=False)
c.installed(card, fx, 'relB', 'verabasic', docs=False)
if os.path.exists(os.path.join(card, 'VERANDA', 'APPS', 'Veranda Composer.cvt')):
    sys.exit('FAIL  oldupd: Veranda Update put back Composer, which the card did not have')
if not os.path.exists(os.path.join(card, 'DOCUMENTS', 'Composer Songs', 'Title.vcs')):
    sys.exit('FAIL  oldupd: a document was deleted')
print('ok    oldupd: Veranda Update on the old full card: every program it had kept, Lighthouse Pinball brought up '
      'to date (its opt line: the card has it), Veranda Composer (deleted from that card) not put back')
EOF
fake "$OUT/shopold/srv" "$FX/relB"
run shopold "" "$(printf "$GH" "$GPORT")" "$OC"
server_end
chk shopold "$OUT/shopold/srv/requests.log" "$OC"

# 5. the Apps folder after an install, on the real desktop
echo "== the desktop's Apps folder after an install"
s=apps
R=$OUT/$s
mkdir -p "$R"
cp -r shell "$R/shell"
rm -f "$R/shell"/*.cvt "$R/shell"/*.bin "$R/shell"/*.map "$R/shell"/*.o
make -s -C "$R/shell" SDK="$SDK" > "$R/shell.log" 2>&1 || { tail "$R/shell.log"; fail "apps: the shell does not build"; }
H=$OUT/card_h
cp -r "$FX/card0" "$H"
cp "$R/shell/SHELL.cvt" "$H/VERANDA/SHELL.cvt"
cp "$A/test/Shop.cvt" "$H/VERANDA/APPS/Veranda Shop.cvt"
: > "$H/VERANDA/.SYSTEM/LAYOUT.LOG"
: > "$H/VERANDA/.SYSTEM/FOLDERS.LOG"
$PY tests/shop_shell.py "$H" || fail "tests/shop_shell.py"
fake "$R/srv" "$FX/relA"
printf '%b' "$(printf "$GH" "$GPORT")" > "$H/VERANDA/.SYSTEM/UPDATE.CFG"
echo "run open:claude install quit" > "$H/SHOP.TST"
cp build/VERANDA.PRG build/VERANDA.SYS "$H/"
(cd "$H" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU_NET" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo -dump V -uartclock 14.7456 -uart 9FE0 "modem:baud=57600,log=$R/modem.log" \
	> "$R/console.txt" 2>&1) || true
tr '\r' '\n' < "$R/console.txt" > "$R/log.txt"
server_end
grep -a -q "SHOP DONE claude" "$R/log.txt" || { grep -a "^SHOP\|^BOX\|^SHELL" "$R/log.txt" | tail -20; fail "apps: the Shop did not install Veranda Claude"; }
grep -a -q "SHELL DONE" "$R/log.txt" || { grep -a "^SHOP\|^SHELL" "$R/log.txt" | tail -20; fail "apps: the desktop's script did not end"; }
$PY - "$R/log.txt" <<'EOF' || fail "apps"
import sys
t = open(sys.argv[1], encoding='latin-1', errors='replace').read()
after = t.split('SHOP END', 1)[1] if 'SHOP END' in t else ''
rows = [l for l in after.splitlines() if l.startswith('SHELL ROW ')]
if not any(r.startswith('SHELL ROW Veranda Claude.cvt|') for r in rows):
    sys.exit('FAIL  apps: the Apps window after the Shop lists %s' % [r[10:40] for r in rows])
print('ok    apps: the desktop started the Shop from its Apps window; Veranda Claude installed, the Shop quit, and '
      'the Apps window lists it at once (%d rows), no restart' % len(rows))
EOF
$PY tools/vram2png.py --color "$H/dump.bin" "$OUT/apps.png" 2>/dev/null || true

for n in list:LIST page:list/PAGE dark:dark/DARK progress:install/PROG done:install/DONE offline:offline/OFF update:update/UPD; do
	png=${n%%:*} raw=${n#*:}
	[ "$raw" = LIST ] && raw=list/LIST
	$PY tests/ftp_shot.py "$OUT/$raw.RAW" "$OUT/$png.png" || fail "$png.png"
done
rm -f "$OUT"/*/dump.bin
echo "screenshots: $OUT/list.png page.png dark.png progress.png done.png offline.png update.png apps.png"
echo "GATE shop: PASS"
