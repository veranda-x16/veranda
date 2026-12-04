#!/bin/bash
# Gate maps (DECISIONS V440-V449): Veranda Maps (apps/maps) under ROM R49,
# through vrnet and the emulator's Zimodem back-end (-uart 9FE0 modem),
# against a stand-in tile server and Nominatim on localhost
# (tests/maps_server.py: tiles made by Pillow, or veranda-dist/maps-samples'
# real OpenStreetMap tiles and search answer when they are there). No live
# internet.
#
#   tools/gate_maps.sh        (OUT=... where the results go, default build/gate/maps)
#
# EMU_NET: an x16emu with "-uart <addr> ... modem" (default
# ~/Projects/x16-emulator-modem/build/x16emu); EMU_VPIC: its vpic branch
# (~/Projects/x16-emulator-vpic/build/x16emu) and VPIC_SRC (veranda-zimodem:
# its host/vpic, the firmware's conversion built for the PC); R49: the ROM;
# MAPS_SAMPLES: the saved tiles (default ~/Projects/veranda-dist/maps-samples).
#
# 1. the kernel and the SDK; Veranda Maps built against it (Maps.cvt and its
#    test build): the CVT's fields, main RAM below the C stack, each overlay
#    under $C000; apps/maps/geotab.h as mkgeo.py writes it
# 2. host: geo.c's steps (tests/maps_model.py's, the same integers) against
#    the floating-point Web Mercator: within a pixel at zoom 19 (to 70
#    degrees); a tile made and PackBits round trip
# 3. the sessions (tests/maps_play.c reads MAPS.TST), each screen made again
#    by tests/maps_model.py and compared byte for byte (tests/check_maps.py:
#    the canvas, the palette's entries in use, the attribution and the scale's
#    text on the 1 bpp screen), the cache's files, the server's log (every
#    tile asked for was in view, none twice, the User-Agent, a second between
#    searches):
#      x16     stock Zimodem (AT+VPIC? ERROR): the X16's own PNG decoder, said
#              once: the first view, panned right and down, zoomed in and
#              out (the wheel), dragged, a search ("Lodz": three places, UTF-8
#              and \u escapes, chunked), the second chosen, Go to, the menu,
#              the settings (the map switched to OpenTopoMap: its attribution;
#              back), a place kept, the places, home
#      vpic11  the modem's firmware VPIC 1.1 (up to 15 palettes a tile): the same
#      vpic10  VPIC 1.0 (one palette of 15 colours): the first view, a pan, a zoom
#      cache   vpic11's cache again: the first view with no tile asked for; one
#              tile made older than the days kept: shown, then fetched again;
#              the cache's size 1 MB: the oldest files go
#      nomodem no modem behind the UART: "No modem", the attribution
# Screenshots: $OUT/<session>/*.png; the times (8 MHz, the emulator's cycles).
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/maps}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU_NET=${EMU_NET:-$HOME/Projects/x16-emulator-modem/build/x16emu}
EMU_VPIC=${EMU_VPIC:-$HOME/Projects/x16-emulator-vpic/build/x16emu}
VPIC_SRC=${VPIC_SRC:-$HOME/Projects/veranda-zimodem}
SAMPLES=${MAPS_SAMPLES:-$HOME/Projects/veranda-dist/maps-samples}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$ROM" ] || fail "no ROM at $ROM"
$PY -c "import PIL" 2>/dev/null || fail "Python's Pillow is needed (the tiles, the screenshots)"
rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)

# ---------------------------------------------------------------- 1. the builds
$PY apps/maps/mkgeo.py --check || fail "apps/maps/geotab.h is not what mkgeo.py writes"
A=$OUT/app
mkdir -p "$A/rel" "$A/test"
make -s -C apps/maps all SDK="$SDK" OUT="$A/rel" > "$A/rel.log" 2>&1 || { cat "$A/rel.log"; fail "apps/maps does not build"; }
make -s -C apps/maps test SDK="$SDK" OUT="$A/test" > "$A/test.log" 2>&1 || { cat "$A/test.log"; fail "apps/maps' test build"; }
C=$A/rel/Maps.cvt
field() { $PY "$SDK/tools/vpack.py" --list "$1" | sed -n "s/^$2 *//p"; }
[ "$(field "$C" class)" = 'VerandaMaps V1.0' ] && [ "$(field "$C" mode)" = 320x240 ] || fail "Maps.cvt: class, mode"
case "$(field "$C" icon3)" in [0-9]" tiles,"*) ;; *) fail "Maps.cvt: its colour icon is not of 9 tiles or fewer" ;; esac
sizes() {
	local m=$1 what=$2 end
	end=$(sed -n 's/^BSS *[0-9A-F]* *\([0-9A-F]*\).*/\1/p' "$m" | head -1)
	end=$(printf '%04X' $((16#$end)))
	[ $((16#$end)) -lt $((16#8500)) ] || fail "$what: main RAM to \$$end, past the C stack (\$8500)"
	for o in 1 2 3 4 5 6 7; do
		local e
		e=$(sed -n "s/^OVL${o}BSS *[0-9A-F]* *\([0-9A-F]*\).*/\1/p" "$m" | head -1)
		[ -z "$e" ] && e=$(sed -n "s/^OVERLAY${o} *[0-9A-F]* *\([0-9A-F]*\).*/\1/p" "$m" | head -1)
		[ -z "$e" ] || [ $((16#$e)) -lt $((16#C000)) ] || fail "$what: overlay $o to \$$e"
	done
	echo "$end"
}
E1=$(sizes "$A/rel/maps.map" release)
E2=$(sizes "$A/test/maps.map" "the test build")
ok "Veranda Maps builds against the installed SDK: main RAM \$0801-\$$E1 ($((16#8500 - 16#$E1)) bytes free below the C stack; the test build \$$E2), overlays 1-6 (the test build 7), RAM banks 5 (the palette's, the LUTs', a fetch's, CRC-32's, the X16's PNG colours)"

# ---------------------------------------------------------------- 2. the host's checks
$PY tests/check_maps.py --geo || fail "geo.c's steps"

if ! "$EMU_NET" -h 2>&1 | grep -q -- "modem\[:<options>\]"; then
	echo "      ($EMU_NET has no -uart modem back-end (the emulator's modem branch): no sessions)"
	echo "GATE maps: PASS (the builds and the host's checks only)"
	exit 0
fi

# ---------------------------------------------------------------- 3. the sessions
$PY tools/fontcvt.py testfonts "$A/fonts" > /dev/null || fail "Gate Sans (tools/fontcvt.py testfonts)"
DESK=$A/desk
mkdir -p "$DESK"
ca65 --cpu 65C02 -I "$SDK/include" -o "$DESK/desk.o" tests/term_desk.s || fail "tests/term_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$DESK/desk.bin" "$DESK/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = TermDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$DESK/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$DESK/SHELL.cvt" "$DESK/desk.hdr" "$DESK/desk.bin" >/dev/null || fail "vpack the test desktop"
[ -d "$SAMPLES" ] || SAMPLES=

VPIC_OK=
if [ -x "$EMU_VPIC" ] && [ -f "$VPIC_SRC/host/Makefile" ]; then
	mkdir -p "$OUT/vpic"
	make -s -C "$VPIC_SRC/host" OUT="$OUT/vpic" "$OUT/vpic/vpic" "$OUT/vpic/vpic10" > "$OUT/vpic/build.log" 2>&1 || { cat "$OUT/vpic/build.log"; fail "veranda-zimodem's host/vpic does not build"; }
	export VPIC_HOST=$OUT/vpic/vpic VPIC_HOST10=$OUT/vpic/vpic10
	VPIC_OK=1
	ok "the firmware's conversion built for the PC: $("$VPIC_HOST" info) ($VPIC_SRC, $(git -C "$VPIC_SRC" log -1 --format=%h 2>/dev/null || echo '?'))"
fi

# a session: <name> <script> <uart's extra options> [emulator]; the folder
# $OUT/<name>, its server; KEEP=<folder>: its cache's files first
SPID=
session() {
	local name=$1 script=$2 extra=$3 emu=${4:-$EMU_NET} secs=${SECS:-1500}
	local R=$OUT/$name
	rm -rf "$R"
	mkdir -p "$R/VERANDA/.SYSTEM/MAPS" "$R/VERANDA/FONTS" "$R/srv"
	cp "$A/fonts/Gate Sans.cvt" "$R/VERANDA/FONTS/"     # (V503: the names in Gate Sans 12)
	cp "$A/test/Maps.cvt" "$R/AUTOSTART.cvt"
	cp "$DESK/SHELL.cvt" build/VERANDA.PRG build/VERANDA.SYS "$R/"
	cp "$DESK/SHELL.cvt" "$R/VERANDA/"
	printf '%b' "$script" > "$R/MAPS.TST"
	if [ -n "${KEEP:-}" ]; then
		cp "$KEEP"/VERANDA/.SYSTEM/MAPS/*.vmt "$R/VERANDA/.SYSTEM/MAPS/"
		cp -r "$KEEP/srv/sent" "$R/srv/"
	fi
	rm -f "$R/srv/ready"
	$PY tests/maps_server.py "$R/srv" "${SAMPLES:-none}" > "$R/srv/server.out" 2>&1 &
	SPID=$!
	for _ in $(seq 50); do [ -f "$R/srv/ready" ] && break; sleep 0.1; done
	[ -f "$R/srv/ready" ] || fail "$name: the stand-in server does not start"
	local P
	P=$(cat "$R/srv/ready")
	printf 'tiles=osm\nosm.url=http://127.0.0.1:%s/osm/{z}/{x}/{y}.png\ntopo.url=http://127.0.0.1:%s/topo/{z}/{x}/{y}.png\nsearch=http://127.0.0.1:%s/search\n%b' \
		"$P" "$P" "$P" "${SET:-}" > "$R/VERANDA/.SYSTEM/MAPS/MAPS.SET"
	local t0
	t0=$(date +%s.%N)
	(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT "$secs" "$emu" -rom "$ROM" -prg VERANDA.PRG -run -warp -sound none -echo \
		-uartclock 14.7456 -uart 9FE0 "$extra" > console.txt 2>&1) || true
	kill "$SPID" 2>/dev/null || true
	wait "$SPID" 2>/dev/null || true
	tr '\r' '\n' < "$R/console.txt" > "$R/log.txt"
	echo "      ($name: $($PY -c "import time; print('%.1f' % (time.time() - $t0))") s)"
	grep -aq "MAPS QUIT" "$R/log.txt" || { grep -a "MAPS" "$R/log.txt" | tail -20; fail "$name: the session did not end"; }
}

# the main session's script (shots' names after it)
MAIN='k ^G\nw\nk ^D\nw\nk +\nw\nz 1\nw\nd 100 40\nw\na Lodz\nk /\nw\nk ^D^R\nw\na 52.2297, 21.0122, 14\nk g\nw\nk m\np\nk ^E\nk s\np\nk ^R\nw\nk ^E\nw\nk s\nk ^R\nk ^E\nw\na Old Town\nk b\nw\nk h\nw\nk p\np\nk ^D^R\nw\nq\n'
MAINN="first right down zoomin zoomout drag results lodz goto menu settings settings-topo topo settings-back kept home places place"

check() {
	local name=$1 level=$2
	shift 2
	$PY tests/check_maps.py "$OUT/$name" "$level" "$OUT/$name/shots" "$@" || fail "$name: the screens"
}

echo "== x16: stock Zimodem (no AT+VPIC): the X16's own PNG decoder"
session x16 "$MAIN" "modem:baud=57600,log=$OUT/x16.modem.log"
grep -aq "MAPS VPIC NONE" "$OUT/x16/log.txt" && grep -aq "MAPS SAY X16" "$OUT/x16/log.txt" || fail "x16: AT+VPIC? not asked, or the X16's decoding not said"
check x16 x16 $MAINN
# (V503) Gate Sans from /VERANDA/FONTS; the search's Lodz in its own
# letters, Veranda's set's bytes (the emulator's console writes a byte
# above $7E as \XNN or as UTF-8)
$PY - "$OUT/x16/log.txt" <<'EOF' || fail "x16: Polish letters in the places' names"
import re, sys
t = open(sys.argv[1], encoding='latin-1').read()
t = re.sub(r'\\X([0-9A-F]{2})', lambda m: chr(int(m.group(1), 16)), t)
want = '\u0141\u00f3d\u017a'.encode('iso8859_16').decode('latin-1')
if 'MAPS FONT GATE SANS' not in t:
    sys.exit('FAIL  Gate Sans not loaded (MAPS FONT GATE SANS)')
def u8(v):                      # (the emulator writes a byte above $7F as its Latin-1 character in UTF-8)
    try:
        return v.encode('latin-1').decode('utf-8')
    except UnicodeError:
        return v
if not any(want in u8(l) or want in l for l in t.splitlines() if 'MAPS TEXT' in l):
    sys.exit('FAIL  no place named %s on the top bar (MAPS TEXT)' % ascii(want))
print('ok    (V503) the places in Gate Sans 12: %s kept as the set\'s bytes' % ascii(want))
EOF

if [ -n "$VPIC_OK" ]; then
	echo "== vpic11: the modem's firmware, VPIC 1.1"
	session vpic11 "$MAIN" "modem:baud=57600,log=$OUT/vpic11.modem.log,vpic=$VPIC_HOST,vpiclog=$OUT/vpic11.vpic.log" "$EMU_VPIC"
	grep -aq "MAPS VPIC 1.1" "$OUT/vpic11/log.txt" || fail "vpic11: VPIC 1.1 not found"
	check vpic11 vpic11 $MAINN

	echo "== vpic10: VPIC 1.0"
	session vpic10 'k ^G\nw\nk +\nw\nq\n' "modem:baud=57600,log=$OUT/vpic10.modem.log,vpic=$VPIC_HOST10,vpiclog=$OUT/vpic10.vpic.log" "$EMU_VPIC"
	grep -aq "MAPS VPIC 1.0" "$OUT/vpic10/log.txt" || fail "vpic10: VPIC 1.0 not found"
	check vpic10 vpic10 first right zoomin

	echo "== cache: vpic11's tiles kept: none asked for"
	KEEP=$OUT/vpic11 session cache 'k ^G\nw\nq\n' "modem:baud=57600,log=$OUT/cache.modem.log,vpic=$VPIC_HOST,vpiclog=$OUT/cache.vpic.log" "$EMU_VPIC"
	check cache cache first right
	grep -aq "MAPS CACHE [1-9]" "$OUT/cache/log.txt" || fail "cache: the files not counted"

	echo "== stale and the size: a tile older than 14 days fetched again; the cache at 1 MB, the oldest go"
	mkdir -p "$OUT/old"
	cp -r "$OUT/vpic11/VERANDA" "$OUT/vpic11/srv" "$OUT/old/"
	$PY tests/check_maps.py --age "$OUT/old/VERANDA/.SYSTEM/MAPS" 12 2286 1348 30
	SET='cache=1\n' KEEP=$OUT/old session stale 'q\n' "modem:baud=57600,log=$OUT/stale.modem.log,vpic=$VPIC_HOST,vpiclog=$OUT/stale.vpic.log" "$EMU_VPIC"
	check stale stale first
	grep -aq "MAPS EVICT" "$OUT/stale/log.txt" || fail "stale: no file went (the cache at 1 MB)"
	grep -q "/osm/12/2286/1348.png" "$OUT/stale/srv/maps.log" || fail "stale: the old tile was not fetched again"
else
	echo "      (no $EMU_VPIC or $VPIC_SRC/host: the modem's firmware's sessions not run)"
fi

echo "== nomodem: no modem behind the UART"
session nomodem 'q\n' "file:," "$EMU_NET"
grep -aq "MAPS NOMODEM" "$OUT/nomodem/log.txt" || fail "nomodem: not said"
check nomodem none first

echo "screenshots: $OUT/*/shots/"
echo "GATE maps: PASS"
