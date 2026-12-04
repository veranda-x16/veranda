#!/bin/bash
# Gate composer (DECISIONS V217, V218): Veranda Composer (apps/composer) under
# ROM R49 at 512 KB. The test build (tests/composer_play.c, make test: its
# overlay 7) works the program from its main loop and logs the engine's
# events; the songs are made by tests/composer_files.py (through
# tools/vcs.py); tests/check_composer.py reads the console against them.
#
#   tools/gate_composer.sh            (OUT=... where the results go, default build/gate/composer)
#   SPIKE=1 tools/gate_composer.sh    also Stage 0's spike (real time, the GIF recorder)
#
# 1. the kernel and the SDK; Composer built against it (Composer.cvt: an
#    application, banked overlays: the frame, the piano roll, the drum grid,
#    Arrange, the file dialog, the files) and its test build; the sizes
# 2. spike (SPIKE=1; real time: the emulator's GIF recorder takes frames
#    the test asks for, $9FB5): the presets captured twice (the same bytes),
#    the KC table against the ROM's; a note-on's and a patch's cost; a
#    4-bar phrase from the 60 Hz tick and from the line interrupt 4 times a
#    frame (cycles, gaps); the roll drawn; the playhead's sprites over the
#    roll, hidden under a menu (spike.gif)
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/composer}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }

# (V235) a real YM2151 drops a value written sooner than 10 cycles after
# its address; the emulator does not, so this is checked in the source
$PY tools/check_ymwrite.py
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

# 1. the application and its test build
A=$OUT/app
mkdir -p "$A/rel" "$A/test"
make -s -C apps/composer all SDK="$SDK" OUT="$A/rel" > "$A/rel.log" 2>&1 || { cat "$A/rel.log"; fail "apps/composer does not build"; }
make -s -C apps/composer test SDK="$SDK" OUT="$A/test" > "$A/test.log" 2>&1 || { cat "$A/test.log"; fail "apps/composer's test build"; }
$PY - "$A/rel" "$A/test" <<'EOF' || fail "the sizes"
import re, sys
def sizes(d):
    m = open(d + '/composer.map').read()
    seg = {g[0]: (int(g[1], 16), int(g[2], 16)) for g in re.findall(r'^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+[0-9A-F]{6}', m, re.M)}
    end = max(seg[s][1] for s in ('CODE', 'RODATA', 'DATA', 'BSS'))
    ov = {}
    for n in range(1, 25):
        e = [seg[k][1] for k in seg if k == 'OVERLAY%d' % n or re.match(r'OVL%d[A-Z]' % n, k)]
        if e:
            ov[n] = max(e) - 0x9FFF
    return end, ov
r, t = sizes(sys.argv[1]), sizes(sys.argv[2])
cvt = len(open(sys.argv[1] + '/Composer.cvt', 'rb').read())
tn = max(t[1])
print('ok    the sizes: Composer.cvt %d bytes; main RAM $0801-$%04X (%d bytes; the C stack 2 KB below $8800: '
      '%d free; the test build to $%04X, %d free); overlays %s (the test build\'s driver, %d: %d)'
      % (cvt, r[0], r[0] - 0x801, 0x8000 - r[0] - 1, t[0], 0x8000 - t[0] - 1,
         ', '.join('%d: %d' % (n, v) for n, v in sorted(r[1].items())), tn, t[1][tn]))
if t[0] >= 0x8000 or max(list(r[1].values()) + list(t[1].values())) > 8191:
    sys.exit('FAIL  out of room')
EOF
ca65 --cpu 65C02 -I "$SDK/include" -o "$A/desk.o" tests/term_desk.s || fail "tests/term_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/desk.bin" "$A/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = TermDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/SHELL.cvt" "$A/desk.hdr" "$A/desk.bin" >/dev/null || fail "vpack the test desktop"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -C "$SDK/cfg/app-c.cfg" -o "$A/docdesk.bin" tests/composer_desk.c "$SDK/lib/veranda.lib" \
	> "$A/docdesk.log" 2>&1 || { cat "$A/docdesk.log"; fail "tests/composer_desk.c"; }
printf 'name = SHELL\nclass = CoDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/docdesk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/DOCDESK.cvt" "$A/docdesk.hdr" "$A/docdesk.bin" >/dev/null || fail "vpack the document's test desktop"
# (V255) a file box's title is read with the box's own overlay mapped: never a literal in another overlay
if grep -nE 'dlg_title *= *"' apps/composer/*.c; then fail "a dlg_title literal (an overlay's read-only data: garbled in the box)"; fi
ok "Composer builds against the installed SDK (and its test build)"

echo "== host: tools/vcs.py"
$PY tests/test_vcs.py || fail "tools/vcs.py"

# a session's folder: $1 the folder, $2 the session
tree() {
	local R=$1
	mkdir -p "$R/VERANDA/.SYSTEM/TASKS" "$R/DOCUMENTS"
	echo "$2" > "$R/CO.TST"
	cp "$A/test/Composer.cvt" "$R/AUTOSTART.cvt"
	# (V661) the main session (Alt+Tab at 512 KB) with the first driver's record alone
	[ "$2" != main ] || cp "$A/test/ComposerM.cvt" "$R/AUTOSTART.cvt"
	cp build/VERANDA.PRG build/VERANDA.SYS "$A/SHELL.cvt" "$R/"
	cp "$A/SHELL.cvt" "$R/VERANDA/"
	$PY tests/composer_files.py "$R/DOCUMENTS" || fail "tests/composer_files.py"
	cp "apps/composer/songs/World 1.vcs" "$R/DOCUMENTS/W1.VCS"
}

# a session in warp: $1 its name
run() {
	R=$OUT/$1
	tree "$R" "$1"
	(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT 180 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V -rtc -ram 512 > console.txt 2>&1) || true
	[ -f "$R/dump.bin" ] || { tr '\r' '\n' < "$R/console.txt" | grep -a -o 'CO .*\|TERMDESK.*' | tail -20; fail "$1: the session did not end"; }
}

echo "== main, 512 KB: the engine (three songs), edits while playing, the model, the files, Alt+Tab, quit"
run main
$PY tests/check_composer.py main "$R/console.txt" "$R" || fail "main"

echo "== zsm: MIDI Player (ZSMKit) plays Composer's ZSM exports (V233)"
ZD=$R/DOCUMENTS
mkdir -p "$A/mp"
make -s -C apps/midiplay test SDK="$SDK" OUT="$A/mp" > "$A/mp.log" 2>&1 || { cat "$A/mp.log"; fail "apps/midiplay's test build"; }
mptree() {
	local M=$1
	mkdir -p "$M/VERANDA/.SYSTEM/TASKS" "$M/MUSIC"
	echo "$2" > "$M/MP.TST"
	cp "$A/mp/MIDIPlay.cvt" "$M/AUTOSTART.cvt"
	cp build/VERANDA.PRG build/VERANDA.SYS "$A/SHELL.cvt" "$M/"
	cp "$A/SHELL.cvt" "$M/VERANDA/"
	cp "$ZD"/*.ZSM "$M/MUSIC/"
}
M=$OUT/zsm
mptree "$M" vzsm
(cd "$M" && SDL_VIDEODRIVER=dummy timeout -s INT 180 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo -dump V -rtc -ram 512 > console.txt 2>&1) || true
[ -f "$M/dump.bin" ] || { tr '\r' '\n' < "$M/console.txt" | grep -a -o 'MP .*' | tail -20; fail "zsm: the session did not end"; }
$PY tests/check_composer.py zsmplay "$M/console.txt" "$M" || fail "zsm"
if [ "${COMPOSER_WAV:-1}" != 0 ]; then
	M=$OUT/zsmwav
	mptree "$M" vwav
	(cd "$M" && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s INT 120 "$EMU" -rom "$ROM" -prg VERANDA.PRG \
		-run -echo -dump V -rtc -ram 512 -wav song.wav,wait > console.txt 2>&1) || true
	[ -s "$M/song.wav" ] || { tail -5 "$M/console.txt"; fail "zsmwav: no recording"; }
	$PY tests/check_composer.py zsmwav "$M/console.txt" "$M/song.wav" "$M" || fail "zsmwav"
fi

echo "== ui: notes drawn, resized, moved, erased by the pointer; drum steps; light and dark"
run ui
$PY tests/check_composer.py ui "$R/console.txt" "$R" || fail "ui"
for s in ARR ARR2 ROLL DRUMS HATS SOUNDS MIXER TPL LONG LONGE BAR100 DARKARR DARKROLL DARKDRUM DARKHATS DARKSND DARKMIX DARKTPL; do
	$PY tests/ftp_shot.py "$R/$s.RAW" "$OUT/$(echo $s | tr A-Z a-z).png" || fail "$s.RAW"
done

echo "== perf: the Tracks view's drawing timed with World 1 (V237)"
run perf
$PY tests/check_composer.py perf "$R/console.txt" || fail "perf"

echo "== undo: four edits undone and two done again, the depth with and without samples (V238)"
for u in undo undodark; do
	run $u
	$PY tests/check_composer.py undo "$R/console.txt" "$R" || fail "$u"
	$PY tools/vram2png.py --color "$R/dump.bin" "$OUT/$u.png" >/dev/null || fail "$u.png"
done

echo "== sel: Notes' rubber band, the nudge, copy and paste, the paste undone (V239)"
run sel
$PY tests/check_composer.py sel "$R/console.txt" "$R" || fail "sel"
for s in SEL DARKSEL; do
	$PY tests/ftp_shot.py "$R/$s.RAW" "$OUT/$(echo $s | tr A-Z a-z).png" || fail "$s.RAW"
done

echo "== psg: PSG tracks played (events, the volume registers), saved, exported as ZSM; an older .VCS (V660)"
run psg
$PY tests/check_composer.py psg "$R/console.txt" "$R" || fail "psg"
for s in PSGSND PSGMIX PSGTONE; do
	$PY tests/ftp_shot.py "$R/$s.RAW" "$OUT/$(echo $s | tr A-Z a-z).png" || fail "$s.RAW"
done

echo "== midi: File > Export MIDI read back by tests/smf.py; File > Import MIDI against the model (V662, V663)"
run midi
$PY tests/check_composer.py midi "$R/console.txt" "$R" || fail "midi"
$PY tests/ftp_shot.py "$R/MIDIIMP.RAW" "$OUT/midiimp.png" || fail "MIDIIMP.RAW"
$PY tools/vram2png.py --color "$R/dump.bin" "$OUT/midibox.png" >/dev/null || fail "midibox.png"

echo "== edit: a range of drum steps copied and pasted; a region dragged to another track (V664, V665)"
run edit
$PY tests/check_composer.py edit "$R/console.txt" "$R" || fail "edit"
for s in DRSEL RDRAG; do
	$PY tests/ftp_shot.py "$R/$s.RAW" "$OUT/$(echo $s | tr A-Z a-z).png" || fail "$s.RAW"
done

echo "== rec2: takes on two tracks set no solo or mute; the Q label redrawn clean (V668, V669)"
run rec2
for s in QA QB; do
	$PY tests/ftp_shot.py "$R/$s.RAW" "$OUT/$(echo $s | tr A-Z a-z).png" || fail "$s.RAW"
done
$PY tests/check_composer.py rec2 "$R/console.txt" "$R" "$OUT/qa.png" "$OUT/qb.png" || fail "rec2"

echo "== quit: a changed song, Quit, Cancel in \"Save the changes?\": still running (V242)"
run quit
grep -a -q "CO STILL RUNNING" "$R/console.txt" || fail "quit: Cancel quit the program"
$PY tests/check_composer.py quit "$R/console.txt" || fail "quit"
ok "Quit, then Cancel in the save question: the program goes on (then quits)"

echo "== dlg: every file box's title (Open, Save as, Import, Export ZSM), light and dark (V236)"
for d in dlg dlgdark; do
	run $d
	$PY tests/check_composer.py dlg "$R/console.txt" || fail "$d"
	$PY tools/vram2png.py --color "$R/dump.bin" "$OUT/$d.png" >/dev/null || fail "$d.png"
done

echo "== rec: two takes from the keyboard (the key hook), the quantize, the kit's steps, the undo, the hook put back"
run rec
$PY tests/check_composer.py rec "$R/console.txt" "$R" || fail "rec"
for s in REC DARKREC RECNOTES DARKNOTES; do
	$PY tests/ftp_shot.py "$R/$s.RAW" "$OUT/$(echo $s | tr A-Z a-z).png" || fail "$s.RAW"
done

echo "== reg: regions copied, moved, synced, resized by the pointer; the cycle band's ends"
run reg
$PY tests/check_composer.py reg "$R" || fail "reg"
$PY tests/ftp_shot.py "$R/REGARR.RAW" "$OUT/regarr.png" || fail "REGARR.RAW"

echo "== smp: samples imported, the mixer against the model, the FIFO's flags, a song with samples saved"
run smp
$PY tests/check_composer.py smp "$R/console.txt" "$R" || fail "smp"
for s in SAMPLES DARKSMP; do
	$PY tests/ftp_shot.py "$R/$s.RAW" "$OUT/$(echo $s | tr A-Z a-z).png" || fail "$s.RAW"
done

BG=${BG:-$HOME/Projects/BlastGrid}
if [ -f "$BG/tools/mk_music.py" ]; then
	echo "== bg: the BLAST GRID songs converted (tools/bg2vcs.py), played, against mk_music.py's playback"
	R=$OUT/bg
	tree "$R" bg
	$PY tools/bg2vcs.py "$BG" --all "$OUT/bgsongs" > "$OUT/bgsongs.txt" || fail "tools/bg2vcs.py"
	i=0
	for n in $(grep -v '^#' "$BG/data/music/manifest.txt" | awk 'NF == 3 {print $2}'); do
		cp "$OUT/bgsongs/$n.VCS" "$R/DOCUMENTS/BG$i.VCS"
		i=$((i + 1))
	done
	(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT 180 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V -rtc -ram 512 > console.txt 2>&1) || true
	$PY -c "import sys; sys.path.insert(0, 'tests'); import check_composer as c; c.bg('$R/console.txt', '$BG')" \
		|| fail "bg"
	sed 's/^/      /' "$OUT/bgsongs.txt" | cut -c1-160
	for s in BGARR BGDARK; do
		$PY tests/ftp_shot.py "$R/$s.RAW" "$OUT/$(echo $s | tr A-Z a-z).png" || fail "$s.RAW"
	done
else
	echo "skip  bg: no BLAST GRID folder at $BG"
fi

echo "== a document: /DOCUMENTS/ENG1.VCS opened as the shell opens it"
R=$OUT/doc
tree "$R" doc
rm "$R/AUTOSTART.cvt"
mkdir -p "$R/VERANDA/APPS"
cp "$A/test/Composer.cvt" "$R/VERANDA/APPS/Veranda Composer.cvt"
cp "$A/DOCDESK.cvt" "$R/SHELL.cvt"
cp "$A/DOCDESK.cvt" "$R/VERANDA/SHELL.cvt"
(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT 120 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo -dump V -rtc -ram 512 > console.txt 2>&1) || true
[ -f "$R/dump.bin" ] || { tr '\r' '\n' < "$R/console.txt" | grep -a -o 'CO.*' | tail -20; fail "doc: the session did not end"; }
$PY tests/check_composer.py doc "$R/console.txt" "$R" || fail "doc"

if [ "${COMPOSER_WAV:-1}" != 0 ]; then
	echo "== wav (real time): sound while playing, silence stopped and after the quit"
	R=$OUT/wav
	tree "$R" wav
	(cd "$R" && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s INT 120 "$EMU" -rom "$ROM" -prg VERANDA.PRG \
		-run -echo -dump V -rtc -ram 512 -wav song.wav,wait > console.txt 2>&1) || true
	[ -s "$R/song.wav" ] || { tail -5 "$R/console.txt"; fail "wav: no recording"; }
	$PY tests/check_composer.py wav "$R/console.txt" "$R/song.wav" || fail "wav"
	# (V667) the desktop after the quit (the playhead's sprites used): the
	# pointer's sprite, pictures and palette as at the main session's quit
	$PY tests/check_ptrexit.py "$R/dump.bin" "$OUT/main/dump.bin" - - || fail "wav: the pointer after the quit"
	echo "== wavs (real time): SMP.VCS, a kick sample alone on the beats: sound from VERA PCM, silence after"
	R=$OUT/wavs
	tree "$R" wavs
	(cd "$R" && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s INT 120 "$EMU" -rom "$ROM" -prg VERANDA.PRG \
		-run -echo -dump V -rtc -ram 512 -wav song.wav,wait > console.txt 2>&1) || true
	[ -s "$R/song.wav" ] || { tail -5 "$R/console.txt"; fail "wavs: no recording"; }
	$PY tests/check_composer.py wav "$R/console.txt" "$R/song.wav" || fail "wavs"
fi

if [ "${SPIKE:-0}" != 0 ]; then
	echo "== spike (real time): the tick, the line interrupt, the YM2151, the playhead, drawing"
	mkdir -p "$A/spike"
	make -s -C apps/composer test SDK="$SDK" OUT="$A/spike" TESTFLAGS=-DCO_SPIKE > "$A/spike.log" 2>&1 \
		|| { cat "$A/spike.log"; fail "apps/composer's spike build"; }
	R=$OUT/spike
	tree "$R" spike
	cp "$A/spike/Composer.cvt" "$R/AUTOSTART.cvt"
	(cd "$R" && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s INT 120 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
		-echo -dump V -rtc -ram 512 -gif spike.gif,wait > console.txt 2>&1) || true
	[ -f "$R/dump.bin" ] || { tr '\r' '\n' < "$R/console.txt" | grep -a -o 'CO .*' | tail -20; fail "spike: the session did not end"; }
	$PY tests/check_composer.py spike "$R/console.txt" "$R/spike.gif" || fail "spike"
	$PY tests/ftp_shot.py "$R/ROLL.RAW" "$OUT/spike-roll.png" || fail "spike-roll.png"
fi
echo "== the screenshots: the card rule (as the mock-ups' audit), the layout against the approved mock-ups"
for p in "bgarr arrange" "bgdark" "regarr" "arr arrange" "roll roll" "drums drums" "sounds sounds" "samples samples" "arr2" "darkarr" "darkroll" \
	"darkdrum" "darksnd" "darksmp" "mixer" "darkmix" "tpl" "darktpl" "rec" "darkrec" "recnotes" "darknotes" \
	"psgsnd sounds" "psgmix" "psgtone" "midiimp" "drsel drums" "rdrag"; do
	set -- $p
	r=$($PY tests/screen_audit.py "$OUT/$1.png" $2) || { echo "$r"; fail "$1.png"; }; echo "ok    $r"
done
echo "screenshots: $OUT/arr.png arr2.png roll.png drums.png sounds.png samples.png darkarr.png darkroll.png darkdrum.png darksnd.png darksmp.png"
echo "GATE composer: PASS"
