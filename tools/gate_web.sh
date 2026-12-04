#!/bin/bash
# Gate web (DECISIONS V340-V343): Veranda Web (apps/web) under ROM R49,
# through vrnet and the emulator's Zimodem back-end (-uart 9FE0 modem),
# against a stand-in for the web's simple sites on localhost
# (tests/web_server.py: veranda-dist/web-samples' saved pages with their
# real headers, and the gate's own, tests/web_pages.py). No live internet.
#
#   tools/gate_web.sh        (OUT=... where the results go, default build/gate/web)
#
# EMU_NET: an x16emu with "-uart <addr> ... modem" (default
# ~/Projects/x16-emulator-modem/build/x16emu); R49: the ROM; WEB_SAMPLES:
# the saved pages (default ~/Projects/veranda-dist/web-samples); MODEM=real:
# through tests/zimreal.py (Zimodem as its firmware behaves, a Wi-Fi's
# latency: tools/zimreal.inc.sh).
#
# 1. the kernel and the SDK; Veranda Web built against it (Web.cvt and its
#    test build), the sizes (main RAM and each overlay, the RAM banks);
#    apps/web/tables.h as apps/web/mktab.py makes it
# 2. host: apps/web/html.c (model.c, tags.c, ent.c) built for the PC
#    (tests/web_host.c): every saved page and the gate's own in packets of
#    random sizes, each dump byte for byte tests/web_model.py's
# 3. main: the session (tests/web_play.c): FrogFind's home typed, its
#    News clicked (gzip and chunked; 159 links, the heap spilled to
#    WEB.URL), Back (the connection kept), 68k.news' redirect, http to
#    https, read.php to read, the one-click page, CNN Lite's front and an
#    article (gzip; 267 KB and 644 KB), wiby's search (chunked), no
#    charset, Polish in UTF-8, windows-1250 and ISO-8859-2, the
#    tokenizer's corners (gzip and not), text/plain, a page cut, 2,100
#    links, a slow server, a dropped connection, 30 s of nothing: every
#    page's model (MNN.RAW) byte for byte tests/web_model.py's of what the
#    server sent (tests/check_web.py); the server's log (the requests,
#    their headers, the kept connection); the times
# 4. the look (V365): every screen snapped (light and dark) pixel for pixel
#    tests/web_look.py's (veranda-dist/web-design/mock.py's renderer made
#    exact) from the page's dump and the state the test wrote
#    (tests/check_look.py); the scrolling's times (the emulator's cycle
#    counter)
# 5. stage W3 (V378), the same session on through the stand-in FrogFind
#    (WEB.SET's frogfind= the server): the search field typed into and its
#    results, a result, Back from the cache with no request, NPR opened
#    simplified (FrogFind's one-click page, Continue), Find, a bookmark
#    added (the star), the page saved as text (byte for byte the model's,
#    tests/check_web.py's page_text), the Bookmarks page, FrogFind's form
#    with Polish typed, the options form's radio buttons and Save, the size
#    warning and Open anyway, a picture's address kept as a file: each
#    request line checked (tests/check_web.py w3)
# 6. stage W4 (V390-V395), pictures in pages: FrogFind's logo on its home
#    (every visit), the gate's pictures page (an interlaced GIF shown in its
#    own colours, a PNG diffused, a JPEG too large: its placeholder, a
#    progressive JPEG's and a missing picture's placeholders) and a page
#    down, the large one's full view and S (kept in /DOCUMENTS), Esc, a
#    FrogNews article with its thumbnail, a slow picture stopped with Esc:
#    the pictures' requests, their ends, the kept file, the times
#    (tests/check_web.py w4); every screen's pictures pixel for pixel
#    tests/web_picmodel.py's (the references' decoding, the scaling, the
#    15 colours, the diffusion, the tiles)
# 7. (V410-V414) the pictures by the modem's optional firmware (Veranda
#    Zimodem's AT+VPIC): the session "pics" through the emulator's modem
#    with vpic= (EMU_VPIC: the x16-emulator-vpic branch's x16emu; its
#    AT+VPIC runs veranda-zimodem's host/vpic, the firmware's conversion
#    built for the PC, built here from VPIC_SRC): FrogFind's home and its
#    logo, pics.html (the kite, the sky, the progressive JPEG made by the
#    modem; the photograph too large for the page: its placeholder), its
#    full view (the modem's, 624 x 408), S (the file itself fetched by the
#    X16 and kept), the article's thumbnail, a picture stopped, then
#    Settings' "Pictures made by the modem: Off" and the thumbnail made by
#    the X16 again (tests/check_web.py wm); every screen pixel for pixel
#    tests/web_look.py's with tests/web_vpicmodel.py's pictures (the same
#    conversion). Without EMU_VPIC or VPIC_SRC: skipped, said so.
#    WEBPART=pics: this session only. (V470-V474) The session runs twice:
#    with VPIC 1.0 (veranda-zimodem's host/Makefile's vpic10, its 1.0
#    commit: every picture asked and shown exactly as before; screenshots
#    $OUT/modem10) and with the firmware's own, 1.1 (a page's pictures in
#    up to 9 palettes, the full view in the canvas, 320 x 240 in 236
#    colours, and back; $OUT/modem); stock Zimodem is the main session's.
# Screenshots: $OUT/start.png, home.png, homed.png (dark), news.png, news2.png
# (scrolled), home2.png (a link visited), article.png, cnn.png, polish.png,
# edge.png, each with its dark one; side-home.png, side-news.png,
# side-article.png (the approved mock-up beside the screen); W3's searcht.png
# (the search field typed into), search.png, backc.png, continue.png,
# simple.png, find.png, starred.png, marks.png, formt.png, warn.png; W4's
# pics.png, pics2.png (a page down), view.png (the full view), picart.png
# (the thumbnail; side-picart.png beside the mock-up), picstop.png, each
# with its dark one; (V414) $OUT/modem/*.png the modem's session's.
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/web}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU_NET=${EMU_NET:-$HOME/Projects/x16-emulator-modem/build/x16emu}
SAMPLES=${WEB_SAMPLES:-$HOME/Projects/veranda-dist/web-samples}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}

. tools/zimreal.inc.sh
ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$ROM" ] || fail "no ROM at $ROM"
# (tools/ci/gates.sh: without the saved pages, or without the modem's
# emulator, the parts that can run: the build and the tokenizer on the PC)
HOSTONLY=
[ -d "$SAMPLES" ] || { HOSTONLY="no saved pages at $SAMPLES (WEB_SAMPLES): the gate's own pages only"; SAMPLES=; }
"$EMU_NET" -h 2>&1 | grep -q -- "modem\[:<options>\]" || HOSTONLY="$EMU_NET has no -uart modem back-end (the emulator's modem branch): no session"
rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)

# 1. the application, the test build, the test desktop
$PY apps/web/mktab.py check || fail "apps/web/tables.h"
A=$OUT/app
mkdir -p "$A/rel" "$A/test"
make -s -C apps/web all SDK="$SDK" OUT="$A/rel" > "$A/rel.log" 2>&1 || { cat "$A/rel.log"; fail "apps/web does not build"; }
make -s -C apps/web test SDK="$SDK" OUT="$A/test" > "$A/test.log" 2>&1 || { cat "$A/test.log"; fail "apps/web's test build"; }
$PY tools/web_sizes.py "$A/rel" release "$A/test" test || fail "the sizes"
echo "ok    RAM banks: 21 (the stream 8, the rows 3, the links 1, the heap 4, CRC-32 with the links visited, the fields and the pictures 1, the cache of 2 pages with the bookmarks 4), the overlays 16 and the loader's 2 spare (the history), vrnet 2: 41 of a 512 KB X16's 43 (the test build 43: its 2 overlays)"
ca65 --cpu 65C02 -I "$SDK/include" -o "$A/desk.o" tests/term_desk.s || fail "tests/term_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/desk.bin" "$A/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = TermDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/SHELL.cvt" "$A/desk.hdr" "$A/desk.bin" >/dev/null || fail "vpack the test desktop"
ok "Veranda Web builds against the installed SDK (and its test build)"

# 2. the tokenizer on the PC
cc -O1 -w -D__fastcall__= "-DENT_CALL(b,f,n)=f(n)" -I tests/web_host -o "$A/web_host" tests/web_host.c apps/web/html.c apps/web/model.c \
	apps/web/tags.c apps/web/ent.c apps/web/meta.c tests/web_host/entb.c tests/web_host/entc.c || fail "tests/web_host.c does not build"
$PY tests/check_web.py host "$A/web_host" "${SAMPLES:-none}" || fail "the tokenizer on the PC"
if [ -n "$HOSTONLY" ]; then
	echo "      ($HOSTONLY)"
	echo "GATE web: PASS (the build and the tokenizer only: $HOSTONLY)"
	exit 0
fi

# the server: its folder; sets SPORT, TPORT
server() {
	mkdir -p "$1"
	rm -f "$1/ready"
	$PY tests/web_server.py "$1" "$SAMPLES" > "$1/server.log" 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -f "$1/ready" ] && break; sleep 0.1; done
	[ -f "$1/ready" ] || fail "the web server does not start"
	read -r SPORT TPORT < "$1/ready"
}
server_end() {
	kill "$SRVPID" 2>/dev/null || true
	wait "$SRVPID" 2>/dev/null || true
}
run() {
	local dir=$1 tst=$2 secs=$3 uart=$4 emu=${5:-$EMU_NET}
	mkdir -p "$dir/VERANDA/.SYSTEM" "$dir/DOCUMENTS"
	cp "$A/test/Web.cvt" "$dir/AUTOSTART.cvt"
	cp "$A/SHELL.cvt" build/VERANDA.PRG build/VERANDA.SYS "$dir/"
	cp "$A/SHELL.cvt" "$dir/VERANDA/"
	mkdir -p "$dir/VERANDA/HELP"
	cp apps/web/help.htm "$dir/VERANDA/HELP/WEB.HTM"     # (V464: the help, the start page)
	echo "$tst" > "$dir/WEB.TST"
	local t0=$(date +%s.%N)
	if [ "$emu" = "$EMU_NET" ]; then
		zim_uart "$dir" "$uart"
	else
		UART=$uart WARP=-warp ZMUL=1
	fi
	(cd "$dir" && SDL_VIDEODRIVER=dummy timeout -s INT "$((secs * ZMUL))" "$emu" -rom "$ROM" -prg VERANDA.PRG -run \
		$WARP -sound none -echo -dump V $EMUX -uartclock 14.7456 -uart 9FE0 "$UART" \
		> console.txt 2>&1) || true
	zim_end
	tr '\r' '\n' < "$dir/console.txt" > "$dir/log.txt"
	echo "      ($(basename "$dir"): $(python3 -c "import time; print('%.1f' % (time.time() - $t0))") s)"
}

# 3. the session
EMUX=
if [ -z "${WEBPART:-}" ] || [ "$WEBPART" = main ]; then
echo "== main: FrogFind, FrogNews, Back, the redirects, an article, CNN Lite, wiby, charsets, the corners, the errors"
R=$OUT/main
S=$R/srv
server "$S"
mkdir -p "$R/VERANDA/.SYSTEM"
printf 'frogfind=http://127.0.0.1:%s/\n' "$SPORT" > "$R/VERANDA/.SYSTEM/WEB.SET"   # (the stand-in is FrogFind: V378)
run "$R" "main $SPORT $TPORT" 1500 "modem:baud=57600,log=$R/modem.log"
server_end
grep -q "^WT END$" "$R/log.txt" || { grep "^WT" "$R/log.txt" | tail -30; fail "main: the session did not end"; }
$PY tests/check_web.py session main "$R" "$SAMPLES" "$S" || fail "main: the pages' models"
$PY tests/check_web.py log main "$R" "$SAMPLES" "$S" || fail "main: the session"
$PY tests/check_web.py w3 main "$R" "$SAMPLES" "$S" || fail "main: stage W3's session"
$PY tests/check_web.py w4 main "$R" "$SAMPLES" "$S" || fail "main: stage W4's session (pictures)"
MOCK=$(dirname "$SAMPLES")/web-design/png
ROM="$ROM" $PY tests/check_look.py "$R" "$OUT" "$MOCK" "$SAMPLES" || fail "main: the look"
[ -f "$R/SLOW.RAW" ] && $PY -c "import importlib.util as u, sys; s = u.spec_from_file_location('l', 'tests/web_look.py'); m = u.module_from_spec(s); s.loader.exec_module(m); m.shot(sys.argv[1]).save(sys.argv[2])" "$R/SLOW.RAW" "$OUT/slow.png"
if [ -z "${KEEPRAW:-}" ]; then          # (KEEPRAW=1: the dumps and screens kept)
	rm -f "$R"/dump.bin "$R"/*.RAW
fi
fi

# 8. (V460-V468) stage W5: the help (F1), Polish in windows-1252, windows-1250
#    and ISO-8859-2 byte for byte, every entity, tables on tab stops, a
#    refresh followed after 2 s and one of 30 s not, the failed fetches'
#    panels (refused and Try again, the secure connection refused, no
#    answer: the modem's stall=9, the connection dropped mid-page, nothing
#    for 30 s), Alt+Tab while a page comes (the emulator with 2 MB: the
#    switcher puts the test build's 43 banks aside in RAM); then no modem
#    behind the UART: its panel, Try again (tests/check_web.py w5)
if [ -z "${WEBPART:-}" ] || [ "$WEBPART" = w5 ]; then
	echo "== w5: the help, charsets, entities, tables, a refresh, the panels, Alt+Tab; no modem"
	R=$OUT/w5
	S=$R/srv
	server "$S"
	EMUX="-ram 2048"
	run "$R" "w5 $SPORT $TPORT" 900 "modem:baud=57600,stall=9,ctimeout=20,log=$R/modem.log"
	EMUX=
	server_end
	grep -q "^WT END$" "$R/log.txt" || { grep "^WT" "$R/log.txt" | tail -30; fail "w5: the session did not end"; }
	R2=$OUT/nomodem
	mkdir -p "$R2"
	run "$R2" "nomodem 1 1" 300 "file:,"
	grep -q "^WT END$" "$R2/log.txt" || { grep "^WT" "$R2/log.txt" | tail -30; fail "nomodem: the session did not end"; }
	$PY tests/check_web.py session w5 "$R" "$SAMPLES" "$S" || fail "w5: the pages' models"
	$PY tests/check_web.py w5 w5 "$R" "$SAMPLES" "$S" || fail "w5: stage W5's session"
	$PY tests/check_web.py nomodem nomodem "$R2" "$SAMPLES" "$S" || fail "nomodem: its panel"
	mkdir -p "$OUT/w5shots"
	LOOK_NOSCROLL=1 ROM="$ROM" $PY tests/check_look.py "$R" "$OUT/w5shots" "" "$SAMPLES" || fail "w5: the look"
	LOOK_NOSCROLL=1 ROM="$ROM" $PY tests/check_look.py "$R2" "$OUT/w5shots" "" "$SAMPLES" || fail "nomodem: the look"
	rm -f "$R"/dump.bin "$R"/*.RAW "$R2"/dump.bin "$R2"/*.RAW
	echo "screenshots (W5's): $(ls "$OUT"/w5shots/*.png | grep -v diff- | tr '\n' ' ')"
fi

# 7. (V410-V414) the pictures by the modem's optional firmware
EMU_VPIC=${EMU_VPIC:-$HOME/Projects/x16-emulator-vpic/build/x16emu}
VPIC_SRC=${VPIC_SRC:-$HOME/Projects/veranda-zimodem}
if [ -z "${WEBPART:-}" ] || [ "$WEBPART" = pics ]; then
if [ -x "$EMU_VPIC" ] && [ -f "$VPIC_SRC/host/Makefile" ]; then
	mkdir -p "$OUT/vpic"
	make -s -C "$VPIC_SRC/host" OUT="$OUT/vpic" "$OUT/vpic/vpic" "$OUT/vpic/vpic10" > "$OUT/vpic/build.log" 2>&1 || { cat "$OUT/vpic/build.log"; fail "veranda-zimodem's host/vpic does not build"; }
	# (V470-V474) the session twice: VPIC 1.0 (the firmware's 1.0, host/Makefile's vpic10: every
	# picture as before) and the firmware's own (1.1: more colours); stock Zimodem is main's (no vpic=)
	for lv in ${PICSLV:-10 11}; do                # (PICSLV: the levels to run)
		if [ $lv = 10 ]; then VH=$OUT/vpic/vpic10; R=$OUT/pics10; SH=$OUT/modem10; else VH=$OUT/vpic/vpic; R=$OUT/pics; SH=$OUT/modem; fi
		export VPIC_HOST=$VH
		echo "== pics ($("$VH" info | cut -d' ' -f1-2)): the pictures made by the modem's firmware (AT+VPIC), then Settings' Off"
		ok "the firmware's conversion built for the PC: $("$VPIC_HOST" info) ($VPIC_SRC, $(git -C "$VPIC_SRC" log -1 --format=%h 2>/dev/null || echo '?')$([ $lv = 10 ] && echo ', its 1.0 commit'))"
		mkdir -p "$SH"
		S=$R/srv
		server "$S"
		mkdir -p "$R/VERANDA/.SYSTEM"
		printf 'frogfind=http://127.0.0.1:%s/\n' "$SPORT" > "$R/VERANDA/.SYSTEM/WEB.SET"
		run "$R" "pics $SPORT $TPORT" 900 "modem:baud=57600,log=$R/modem.log,vpic=$VPIC_HOST,vpiclog=$R/vpic.log" "$EMU_VPIC"
		server_end
		grep -q "^WT END$" "$R/log.txt" || { grep "^WT" "$R/log.txt" | tail -30; fail "pics: the session did not end"; }
		$PY tests/check_web.py wm pics "$R" "$SAMPLES" "$S" || fail "pics: the modem's pictures"
		LOOK_NOSCROLL=1 ROM="$ROM" $PY tests/check_look.py "$R" "$SH" "" "$SAMPLES" || fail "pics: the look (the modem's pictures)"
		[ -n "${KEEPRAW:-}" ] || rm -f "$R"/dump.bin "$R"/*.RAW
		echo "screenshots (the modem's): $(ls "$SH"/*.png | tr '\n' ' ')"
	done
else
	echo "      (no $EMU_VPIC or $VPIC_SRC/host: the modem's pictures, V410-V414, not run)"
fi
fi

echo "screenshots: $(ls "$OUT"/*.png 2>/dev/null | tr '\n' ' ')"
echo "GATE web: PASS${MODEM:+ (MODEM=$MODEM)}"
