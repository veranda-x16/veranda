#!/bin/bash
# Gate radio (DECISIONS V430-V439): Veranda Radio (apps/radio) under ROM R49
# at 512 KB.
#
#   tools/gate_radio.sh        (OUT=... where the results go, default build/gate/radio)
#
# 1. the kernel and the SDK; Veranda Radio built against it (Radio.cvt:
#    main RAM, overlays 1-3) and its test build (overlay 4: tests/radio_play.c);
#    the sizes; tools/check_ymwrite.py (play.s's YM2151 writes: 10 cycles
#    or more between the address and the value)
# 2. the songs: veranda-zimodem's host/vchipfiles.py (VCHIP_SRC, its own
#    test songs: a YM2151 VGZ at 4 MHz with a loop, an SN76489 VGM, a ZSM,
#    a ZIP of three tracks) and tests/midiplay_files.py (a MIDI file, a ZSM
#    for the card), served by host/vchipserve.py (HTTP/1.1 with Range, its
#    log of every request); host/vchip (the firmware's conversion built for
#    the PC) the reference stream
# 3. main: the emulator with the modem's stand-in and the firmware's
#    (EMU_VCHIP: x16-emulator-vchip, -uart ... modem:vchip=host/vchip;
#    -chiplog, every YM2151 and PSG write with its frame): the firmware
#    found; ym4m.vgz 65 s with the window drawn again every 40 frames: the
#    YM2151 writes the X16 makes, each at the reference's tick (frames from
#    the first), no underrun, no tick more than 1.03 frames after the one
#    before; Next: sn.vgm on the PSG (the same check), the pack's tracks
#    1-3 (Range: at most 3 requests a track, never the whole pack), the
#    ZSM; pause (no key-on, the PSG silent) and resume; dark mode; stop
#    (silent); the MIDI station (fetched whole: one GET; key-ons); the
#    card's ZSM and MIDI; (V503) Gate Sans in /VERANDA/FONTS: the tags in
#    it, the test tune's composer (Lucja Pioro with its Polish letters)
#    as Veranda's bytes
# 4. nofw: the stand-in without the firmware (stock Zimodem): the box
#    "Veranda Radio needs the optional Veranda Zimodem firmware", then
#    MIDI and a ZSM fetched by the X16 still play
# 5. nocard: no UART: the card's songs play, the web's say why not
# Without EMU_VCHIP or VCHIP_SRC (tools/ci/gates.sh on GitHub): steps 1-2
# only, said so.
# ONLY=main|nofw|nocard: that session only (no screenshots).
# Screenshots: $OUT/start.png play.png sn.png dark.png midi.png box.png nocard.png
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/radio}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU_VCHIP=${EMU_VCHIP:-$HOME/Projects/x16-emulator-vchip/build/x16emu}
VCHIP_SRC=${VCHIP_SRC:-$HOME/Projects/veranda-zimodem-vchip}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$ROM" ] || fail "no ROM at $ROM"
rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)

# 1. the application and its test build
A=$OUT/app
mkdir -p "$A/rel" "$A/test"
make -s -C apps/radio all SDK="$SDK" OUT="$A/rel" > "$A/rel.log" 2>&1 || { cat "$A/rel.log"; fail "apps/radio does not build"; }
make -s -C apps/radio test SDK="$SDK" OUT="$A/test" > "$A/test.log" 2>&1 || { cat "$A/test.log"; fail "apps/radio's test build"; }
$PY tests/check_radio.py sizes "$A/rel" "$A/test" || fail "the sizes"
$PY tools/check_ymwrite.py > "$A/ymwrite.log" 2>&1 || { cat "$A/ymwrite.log"; fail "a YM2151 write too soon after its address"; }
ok "the YM2151 writes: $(tail -1 "$A/ymwrite.log")"
ca65 --cpu 65C02 -I "$SDK/include" -o "$A/desk.o" tests/term_desk.s || fail "tests/term_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/desk.bin" "$A/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = TermDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/SHELL.cvt" "$A/desk.hdr" "$A/desk.bin" >/dev/null || fail "vpack the test desktop"
$PY tools/fontcvt.py testfonts "$A/fonts" > /dev/null || fail "Gate Sans (tools/fontcvt.py testfonts)"
ok "Veranda Radio builds against the installed SDK (and its test build)"

# 2. the songs
if [ ! -f "$VCHIP_SRC/host/Makefile" ] || [ ! -f "$VCHIP_SRC/host/vchipfiles.py" ]; then
	echo "      (no $VCHIP_SRC/host: the sessions, V430-V439, not run)"
	echo "GATE radio: PASS (build only)"
	exit 0
fi
V=$OUT/vchip
mkdir -p "$V"
make -s -C "$VCHIP_SRC/host" OUT="$V" "$V/vchip" > "$V/build.log" 2>&1 || { cat "$V/build.log"; fail "veranda-zimodem's host/vchip does not build"; }
VCHIP=$V/vchip
SRV=$OUT/srv
mkdir -p "$SRV" "$OUT/mid"
$PY "$VCHIP_SRC/host/vchipfiles.py" "$SRV" > /dev/null || fail "host/vchipfiles.py"
$PY tests/midiplay_files.py "$OUT/mid" > /dev/null || fail "tests/midiplay_files.py"
cp "$OUT/mid/More/DESERT.MID" "$SRV/tune.mid"
for f in ym4m.vgz sn.vgm song.zsm; do
	"$VCHIP" convert "$SRV/$f" 5952,1,0 > "$V/$f.ref" || fail "host/vchip convert $f"
done
ok "the songs ($(ls "$SRV" | tr '\n' ' ')) and the reference streams ($("$VCHIP" info))"
if [ ! -x "$EMU_VCHIP" ] || ! "$EMU_VCHIP" -h 2>&1 | grep -q -- "-chiplog"; then
	echo "      (no $EMU_VCHIP with -chiplog and the modem's vchip=: the sessions, V430-V439, not run)"
	echo "GATE radio: PASS (build and songs only)"
	exit 0
fi

SRVPID=
server() {
	mkdir -p "$(dirname "$1")"
	rm -f "$1.port"
	$PY "$VCHIP_SRC/host/vchipserve.py" "$SRV" --log "$1.log" --portfile "$1.port" > /dev/null 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -s "$1.port" ] && break; sleep 0.1; done
	[ -s "$1.port" ] || fail "the songs' server does not start"
	PORT=$(cat "$1.port")
}
server_end() {
	[ -n "$SRVPID" ] && kill "$SRVPID" 2>/dev/null || true
	wait "$SRVPID" 2>/dev/null || true
	SRVPID=
}
trap server_end EXIT

# a session: $1 the folder, $2 the session, $3 seconds at most, $4 the UART's back-end ("" none)
run() {
	local R=$1 uart=$4
	mkdir -p "$R/VERANDA/.SYSTEM/TASKS" "$R/VERANDA/FONTS" "$R/MUSIC" "$R/DOCUMENTS"
	cp "$A/fonts/Gate Sans.cvt" "$R/VERANDA/FONTS/"     # (V503: the tags in Gate Sans 12)
	cp "$OUT/mid/SONG.ZSM" "$OUT/mid/More/DESERT.MID" "$R/MUSIC/"
	cat > "$R/VERANDA/STATIONS.TXT" <<EOF
# gate radio's stations
[Gate chip]
http://127.0.0.1:$PORT/ym4m.vgz
http://127.0.0.1:$PORT/sn.vgm
http://127.0.0.1:$PORT/pack.zip
http://127.0.0.1:$PORT/song.zsm
[Gate MIDI]
http://127.0.0.1:$PORT/tune.mid
[Gate card]
/MUSIC/SONG.ZSM
/MUSIC/DESERT.MID
[Gate ZSM]
http://127.0.0.1:$PORT/song.zsm
EOF
	echo "$2" > "$R/RADIO.TST"
	cp "$A/test/Radio.cvt" "$R/AUTOSTART.cvt"
	cp "$A/SHELL.cvt" build/VERANDA.PRG build/VERANDA.SYS "$R/"
	cp "$A/SHELL.cvt" "$R/VERANDA/"
	local t0 U=""
	t0=$(date +%s.%N)
	[ -n "$uart" ] && U="-uartclock 14.7456 -uart 9FE0 $uart"
	[ "$2" = nofw ] && [ -z "${NOGIF:-}" ] && U="$U -gif box.gif,wait"     # (the box's picture: the emulator's GIF, a frame the test asks for)
	(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT "$3" "$EMU_VCHIP" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V -rtc -ram 512 -chiplog chip.log $U > console.txt 2>&1) || true
	tr '\r' '\n' < "$R/console.txt" > "$R/log.txt"
	echo "      ($2: $(python3 -c "import time; print('%.1f' % (time.time() - $t0))") s)"
	grep -q "^RD END" "$R/log.txt" || { grep -a "^RD\|^MP\|ERR" "$R/log.txt" | tail -30; fail "$2: the session did not end"; }
}

if [ -z "${ONLY:-}" ] || [ "$ONLY" = main ]; then
echo "== main: the firmware's chip music, the pack, ZSM, pause, stop, MIDI, the card"
R=$OUT/main
server "$R/server"
run "$R" main 900 "modem:baud=57600,vchip=$VCHIP,vchiplog=$R/vchip.log,log=$R/modem.log"
server_end
$PY tests/check_radio.py main "$R" "$V" "$R/server.log" || fail "main"
fi

if [ -z "${ONLY:-}" ] || [ "$ONLY" = nofw ]; then
echo "== nofw: stock Zimodem: the box, then MIDI and ZSM fetched by the X16"
R=$OUT/nofw
server "$R/server"
run "$R" nofw 600 "modem:baud=57600,log=$R/modem.log"
server_end
$PY tests/check_radio.py nofw "$R" "$V" "$R/server.log" || fail "nofw"
fi

if [ -z "${ONLY:-}" ] || [ "$ONLY" = nocard ]; then
echo "== nocard: no Wi-Fi card: the card's songs"
R=$OUT/nocard
PORT=1
run "$R" nocard 300 ""
$PY tests/check_radio.py nocard "$R" "$V" "" || fail "nocard"
fi
[ -n "${ONLY:-}" ] && { echo "GATE radio: $ONLY only"; exit 0; }

$PY -c "from PIL import Image; import sys; Image.open(sys.argv[1]).convert('RGB').save(sys.argv[2])" "$OUT/nofw/box.gif" "$OUT/box.png" \
	|| fail "box.png (the emulator's GIF of the firmware's box)"
for p in main/START main/PLAY main/SN main/DARK main/MIDI nocard/NOCARD; do
	f=$OUT/$p.RAW
	[ -f "$f" ] || fail "no screen $p"
	$PY tests/ftp_shot.py "$f" "$OUT/$(basename "$p" | tr 'A-Z' 'a-z').png" || fail "$p.png"
done
[ -n "${KEEPRAW:-}" ] || rm -f "$OUT"/*/dump.bin "$OUT"/*/*.RAW
echo "screenshots: $(cd "$OUT" && ls *.png | tr '\n' ' ')"
echo "GATE radio: PASS"
