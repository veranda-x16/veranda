#!/bin/bash
# Gate pdf: Veranda PDF (apps/pdf, DECISIONS V550-V559, stage 2 V580-V589,
# stage 3 V591-V599) reads the test PDFs (tests/pdf: tests/pdf/mkpdfs.py's,
# Veranda Write's own export, LibreOffice's and Chromium's through
# Ghostscript, qpdf's) as the same parser does on the PC, shows their
# pages and contents, and refuses what it cannot read with a box that
# says why.
#
#   tools/gate_pdf.sh
#
# 1. the kernel, the SDK; Veranda PDF built against it (main RAM below its
#    C stack, every overlay in its 8 KB), its test build (tests/pdf_play.c,
#    tests/term_play.s) and pdfhost (the same parser compiled with cc and
#    zlib: apps/pdf/host.c); tests/check_pdfwords.py: pdfhost and
#    pdftotext (when it is there) find the same words on each page of the
#    stage 2 files (object streams, Type0 fonts, the filters, LibreOffice's
#    and Chromium's) and the stage 3 ones (RC4 40 and 128 bits, AES-128,
#    the contents' test, qpdf's AES with object streams: pdftotext's own
#    decryption)
# 2. the main session on the host folder: each file of the list opened in
#    turn, its text (every page) and its first page's screen written;
#    tests/check_pdf.py: the text equals pdfhost's page by page, the
#    refusals (a password, AES-256, not a PDF, pictures only) are the
#    expected ones, each screen equals its drawing of the page; the moves
#    (the next page, a line, Page Down past a page's end) and Find (Polish
#    letters and case, Find again on a later page); the contents of
#    outline.pdf and rc4x.pdf as pdfhost's (pdfhost -T), their screen,
#    Return on an item; book.pdf opened again at the page it was left at
# 3. the same on an SD card image (FSeek on FAT32), under R49 when it is
#    there (ROM_R49); the times to open each file and read its pages
#    (8 MHz: the emulator's cycle counter) printed
# 4. the screenshots: write-letter.pdf (Write's export), flate.pdf,
#    office.pdf (LibreOffice's, Polish), web.pdf (object streams, Type0
#    fonts) and toc.pdf (a table of contents) open, the Go to page box,
#    the refusal of encrypted.pdf (it needs a password), outline.pdf's
#    contents, aes.pdf
# 5. the shell opens write-letter.pdf with Veranda PDF (a double click: its
#    info block's documents, PDF)
set -e
cd "$(dirname "$0")/.."
OUT=build/gate/pdf
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
R49=${ROM_R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
[ -f "$R49" ] || R49=$ROM
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
LIST="write-letter.pdf plain.pdf flate.pdf polish.pdf book.pdf repair.pdf scanned.pdf encrypted.pdf objstm.pdf notpdf.pdf
	xrefstm.pdf hybrid.pdf type0.pdf filters.pdf toc.pdf office.pdf web.pdf
	rc4.pdf rc4x.pdf aes.pdf outline.pdf aesobj.pdf aes256.pdf"
WORDS="objstm.pdf xrefstm.pdf hybrid.pdf type0.pdf filters.pdf toc.pdf office.pdf web.pdf
	rc4.pdf rc4x.pdf aes.pdf outline.pdf aesobj.pdf"

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)

for b in app test; do
	mkdir -p "$OUT/$b"
	cp apps/pdf/*.c apps/pdf/*.h apps/pdf/*.s apps/pdf/mkenc.py apps/pdf/app.hdr apps/pdf/icon.pbm apps/pdf/tile.txt \
		apps/pdf/icon.txt apps/pdf/Makefile "$OUT/$b/"
done
make -s -C "$OUT/app" SDK="$SDK" >"$OUT/build.log" 2>&1 || { cat "$OUT/build.log"; fail "Veranda PDF does not build"; }
make -s -C "$OUT/test" SDK="$SDK" TEST_SRC="$PWD/tests/pdf_play.c $PWD/tests/term_play.s" test >>"$OUT/build.log" 2>&1 \
	|| { cat "$OUT/build.log"; fail "Veranda PDF's test build does not build"; }
for b in app test; do
	top=$(sed -n '/^Segment list/,/^$/s/^[A-Z0-9]* *\(00[0-9][0-9A-F]*\) *\([0-9A-F]*\).*/\2/p' "$OUT/$b/pdf.map" | grep -v '^00[AB]' | sort | tail -1)
	[ $((16#$top)) -lt $((16#8500)) ] || fail "Veranda PDF ($b) reaches \$$top (its C stack, 768 bytes, is at \$8500)"
	for n in 1 2 3 4 5 6 7 8 9 10 11 12 13; do
		[ -f "$OUT/$b/pdf.bin.$n" ] || continue
		s=$(stat -c %s "$OUT/$b/pdf.bin.$n")
		[ "$s" -le 8192 ] || fail "overlay $n of $b: $s bytes"
	done
	eval "top_$b=$top"
done
make -s -C "$OUT/app" host SDK="$SDK" CC="${CC:-cc}" >>"$OUT/build.log" 2>&1 || { cat "$OUT/build.log"; fail "pdfhost does not build"; }
HOST=$PWD/$OUT/app/pdfhost
field() { $PY "$SDK/tools/vpack.py" --list "$1" | sed -n "s/^$2 *//p"; }
[ "$(field "$OUT/app/PDF.cvt" documents)" = PDF ] || fail "PDF.cvt does not declare the PDF documents"
ok "Veranda PDF builds against the installed SDK (\$0801-\$${top_app#00}, its test build \$${top_test#00}: below its C stack), its overlays fit, it declares PDF; pdfhost builds"
$PY tests/check_pdfwords.py "$HOST" $(for f in $WORDS; do echo tests/pdf/$f; done) || fail "pdfhost and pdftotext differ"

# the files of a run ($1): the PDFs, the program as AUTOSTART, the session $2
files() {
	mkdir -p "$1"
	cp tests/pdf/*.pdf "$OUT/test/PDF.cvt" build/VERANDA.SYS "$1/"
	mv "$1/PDF.cvt" "$1/AUTOSTART.cvt"
	echo "$2" > "$1/PDF.TST"
	for f in $LIST; do echo "$f"; done > "$1/PDFTEST.LST"
}
steps() {
	tr -d '\r' < "$1" | grep -a -o -E 'PDF (RUNNING|SESSION [a-z]*|FILE [a-z0-9.-]*|OPEN [a-z0-9.-]* PAGES [0-9]*( REPAIRED)?|REFUSED [0-9]*|DONE)' | tr '\n' ','
}
want="PDF RUNNING,PDF SESSION main,"
for f in $LIST; do
	want="${want}PDF FILE $f,"
	case $f in
	write-letter.pdf) want="${want}PDF OPEN $f PAGES 9," ;;
	flate.pdf) want="${want}PDF OPEN $f PAGES 3," ;;
	book.pdf) want="${want}PDF OPEN $f PAGES 40," ;;
	repair.pdf) want="${want}PDF OPEN $f PAGES 1 REPAIRED," ;;
	scanned.pdf) want="${want}PDF REFUSED 11," ;;
	encrypted.pdf) want="${want}PDF REFUSED 2," ;;
	aes256.pdf) want="${want}PDF REFUSED 6," ;;
	rc4.pdf) want="${want}PDF OPEN $f PAGES 2," ;;
	rc4x.pdf) want="${want}PDF OPEN $f PAGES 4," ;;
	aes.pdf) want="${want}PDF OPEN $f PAGES 3," ;;
	outline.pdf | aesobj.pdf) want="${want}PDF OPEN $f PAGES 6," ;;
	objstm.pdf) want="${want}PDF OPEN $f PAGES 3," ;;
	xrefstm.pdf | toc.pdf) want="${want}PDF OPEN $f PAGES 2," ;;
	filters.pdf) want="${want}PDF OPEN $f PAGES 7," ;;
	notpdf.pdf) want="${want}PDF REFUSED 1," ;;
	*) want="${want}PDF OPEN $f PAGES 1," ;;
	esac
done
want="${want}PDF OPEN write-letter.pdf PAGES 9,PDF OPEN polish.pdf PAGES 1,PDF OPEN book.pdf PAGES 40,"
want="${want}PDF OPEN outline.pdf PAGES 6,PDF OPEN rc4x.pdf PAGES 4,PDF OPEN plain.pdf PAGES 1,"
want="${want}PDF OPEN book.pdf PAGES 40,PDF OPEN plain.pdf PAGES 1,PDF OPEN book.pdf PAGES 40,"
want="${want}PDF OPEN plain.pdf PAGES 1,PDF OPEN book.pdf PAGES 40,PDF DONE,"

times() {
	tr -d '\r' < "$1" | grep -a -o -E 'PDF TIME [A-Z]+ [a-z0-9.-]+ [0-9A-F]+' | while read -r _ _ what name hex; do
		awk -v w="$what" -v n="$name" -v c=$((16#$hex)) 'BEGIN { printf "      %-5s %-17s %6.2f s at 8 MHz\n", w, n, c / 8000000 }'
	done
}

echo "== the host folder"
H=$OUT/host
files "$H" main
cp build/VERANDA.PRG "$H/"
(cd "$H" && SDL_VIDEODRIVER=dummy timeout -s INT 900 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo -dump V > console.txt 2>&1) || true
[ "$(steps "$H/console.txt")" = "$want" ] || { tail -5 "$H/console.txt"; fail "host folder: the console has $(steps "$H/console.txt")"; }
$PY tests/check_pdf.py "$H" "$ROM" "$HOST" "$OUT/png" || fail "host folder: the text or the screens"
stk=$(tr -d '\r' < "$H/console.txt" | grep -a -o "PDF STACK [0-9]*" | tail -1 | cut -d" " -f3)
[ -n "$stk" ] && [ "$stk" -le 512 ] || fail "host folder: the C stack's deepest use is ${stk:-not known} bytes (at most 512 of its 768)"
ok "host folder: every file opened or refused as it should; the C stack's deepest use $stk bytes of 768; the times:"
times "$H/console.txt"

sdrun() {
	C=$1
	files "$C/card" main
	$PY tools/vcard.py make --mb 64 "$C/sd.img" "$C/card" >/dev/null || fail "vcard make"
	cp build/VERANDA.PRG "$C/"
	(cd "$C" && SDL_VIDEODRIVER=dummy timeout -s INT 900 "$EMU" -rom "$2" -sdcard sd.img -prg VERANDA.PRG \
		-run -warp -sound none -echo -dump V > console.txt 2>&1) || true
	[ "$(steps "$C/console.txt")" = "$want" ] || { tail -5 "$C/console.txt"; fail "SD card ($2): the console has $(steps "$C/console.txt")"; }
	mkdir -p "$C/out"
	cp tests/pdf/*.pdf "$C/console.txt" "$C/card/PDFTEST.LST" "$C/out/"
	for f in PDFOUT.TXT $(i=0; for n in $LIST; do i=$((i + 1)); case $n in scanned.pdf | encrypted.pdf | notpdf.pdf | aes256.pdf) ;;
		*) echo S$i.RAW ;; esac; done) NAV1.RAW NAV2.RAW NAV3.RAW FIND1.RAW FIND2.RAW TOC1.RAW TOC1.TXT TOC2.TXT \
		TOC3.TXT; do
		$PY tools/vcard.py get "$C/sd.img" "$f" "$C/out/$f" >/dev/null || fail "SD card: no $f"
	done
	$PY tests/check_pdf.py "$C/out" "$2" "$HOST" "$3" || fail "SD card ($2): the text or the screens"
}
echo "== an SD card image under R49"
sdrun "$OUT/sd49" "$R49" "$OUT/png-sd49"
ok "SD card under $R49: the same; the times:"
times "$OUT/sd49/console.txt"

# the screenshots: a session that ends with the screen dumped
shot() {        # $1 name, $2 session, $3 file (shot), $4 keys (shot)
	C=$OUT/shot-$1
	files "$C" "$2"
	[ -z "$3" ] || echo "$3" > "$C/SHOT.LST"
	[ -z "$4" ] || echo "$4" > "$C/SHOT.KEY"
	cp build/VERANDA.PRG "$C/"
	(cd "$C" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU" -rom "$R49" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump V > console.txt 2>&1) || true
	[ -f "$C/dump.bin" ] || { tail -5 "$C/console.txt"; fail "the $1 screenshot's run did not end"; }
	$PY tools/vram2png.py "$C/dump.bin" "$OUT/$1.png" >/dev/null || fail "vram2png $1"
}
shot letter shot write-letter.pdf ""
shot letter2 shot write-letter.pdf "r"
shot flate shot flate.pdf ""
shot book shot book.pdf "rrn"
shot office shot office.pdf ""
shot web shot web.pdf ""
shot toc shot toc.pdf ""
shot goto goto
tr -d '\r' < "$OUT/shot-goto/console.txt" | grep -a -q "PDF DONE" && fail "the Go to page box: the run did not stop in it"
shot refuse refuse
shot contents shot outline.pdf "tv"
shot aes shot aes.pdf ""
tr -d '\r' < "$OUT/shot-refuse/console.txt" | grep -a -q "PDF REFUSED 2" || fail "encrypted.pdf was not refused"
ok "the screenshots (R49): $OUT/letter.png, letter2.png, flate.png, book.png, office.png, web.png, toc.png, goto.png (the Go to page box), refuse.png (encrypted.pdf: a password), contents.png (outline.pdf's contents), aes.png (AES-128)"

echo "== the shell opens write-letter.pdf with Veranda PDF"
D=$OUT/doc
mkdir -p "$D" "$OUT/shell"
cp -r shell/* "$OUT/shell/"
rm -f "$OUT/shell"/*.cvt "$OUT/shell"/*.bin
make -s -C "$OUT/shell" SDK="$SDK" >>"$OUT/build.log" 2>&1 || fail "the shell does not build"
cp "$OUT/shell/SHELL.cvt" "$OUT/test/PDF.cvt" tests/pdf/write-letter.pdf build/VERANDA.SYS build/VERANDA.PRG "$D/"
$PY tests/view_fixture.py --shell "$D" write-letter.pdf || fail "the shell's script"
(cd "$D" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo > console.txt 2>&1) || true
tr -d '\r' < "$D/console.txt" | grep -a -q "PDF DOC write-letter.pdf" || { tail -5 "$D/console.txt"; fail "the shell did not start Veranda PDF with write-letter.pdf"; }
$PY tests/check_pdf.py doc "$D" "$ROM" "$HOST" write-letter.pdf || fail "the shell's document"
ok "a double click on write-letter.pdf in the shell starts Veranda PDF with it (PDF DOC write-letter.pdf), its first page shown"
echo "screenshots: $OUT/*.png; the checked screens: $OUT/png/*.png"
echo "GATE pdf: PASS"
