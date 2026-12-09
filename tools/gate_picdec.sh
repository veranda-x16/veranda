#!/bin/bash
# Gate picdec (DECISIONS V300): the SDK's shared picture decoders (src/pic,
# sdk/lib/pic: PNG, JPEG, GIF, BMP, inflate with gzip and CRC-32) on the
# X16's own runtime (cc65's cx16 target, x16emu with ROM R49, no
# Veranda), against references in Python.
#
#   tools/gate_picdec.sh        (OUT=... where the results go, default build/gate/picdec)
#
# EMU: x16emu (default ~/Projects/x16-emulator/build/x16emu); R49 or ROM:
# the ROM; WEB_SAMPLES: the saved web pages and pictures
# (~/Projects/veranda-dist/web-samples: FrogFind's logo and thumbnail,
# NPR's and CNN's front pages gzipped here); without them those are
# skipped (they are not in this tree).
#
# 1. the SDK installed (tools/mksdk.sh): src/pic there
# 2. tests/picdec.c built once a decoder against the installed src/pic
#    (PDPNG, PDJPG, PDGIF, PDBMP, PDGZ.PRG), its sink keeping the scaled
#    rows in RAM banks; (V321-V323) JPEG and PNG as Veranda Pictures
#    builds them (JPEG at 1/2 and 1/4 too, its Huffman by tables, EXIF's
#    orientation; PNG through inflate.s, Adam7, alpha over a background)
# 3. tests/check_picdec.py: each picture decoded on the emulated X16, the
#    rows (x16emu -dump B) byte for byte the reference's scaled by the
#    decoders' rules: png_ref.py's pictures (and one of every colour type
#    and bit depth), jpeg_ref.py's (with VERA FX's multiplier and without),
#    gif_ref.py's, bmp_ref.py's, the web samples'; at their size, scaled
#    down and up, PNG's colours as chosen and forced to RGB; the refused
#    ones' errors; gzip members (FNAME, FEXTRA, FCOMMENT, FHCRC; stored,
#    noise, runs, empty; a bad CRC, not gzip) against Python's gzip;
#    Pillow as a second opinion for the GIF and BMP references
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/picdec}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
WEB_SAMPLES=${WEB_SAMPLES:-$HOME/Projects/veranda-dist/web-samples}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$ROM" ] || fail "no ROM at $ROM"
[ -x "$EMU" ] || fail "no x16emu at $EMU"
$PY -c "import PIL" 2>/dev/null || fail "Python's Pillow is needed (tests/jpeg_ref.py makes its JPEGs with it)"
rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
P=$OUT/sdk/src/pic
for f in pixsink.h pixsink.inc picvars.c picscale.c picscale.s picfs.h png.c pngcore.s jpghdr.c jpegcore.s jpeg.h gif.c giflzw.s bmp.c bmprow.s \
	inflate.s crc32.s gzip.c; do
	[ -f "$P/$f" ] || fail "the SDK has no src/pic/$f"
done
ok "the SDK installs its shared decoders (src/pic)"

B=$OUT/prg
mkdir -p "$B"
for k in PNG JPG JPGP GIF GIFV BMP GZ; do
	D=""
	case $k in
	PNG) F="$P/png.c $P/pngcore.s $P/inflate.s"   # (V323: Veranda Pictures' PNG: the table inflate, Adam7, alpha's background)
		D="-D PNG_ZTAB -D PNG_ADAM7 -D PNG_BG --asm-define PNG_ZTAB --asm-define PNG_ADAM7 --asm-define PNG_BG --asm-define INFL_IOBSZ=256" ;;
	JPG) F="$P/jpghdr.c $P/jpegcore.s"            # (V321, V322: Pictures' JPEG: 1/2, 1/4, the table Huffman, EXIF)
		D="-D JPG_SCALED -D JPG_FASTHUF -D JPG_EXIF --asm-define JPG_SCALED --asm-define JPG_FASTHUF" ;;
	JPGP) F="$P/jpghdr.c $P/jpegcore.s"           # (V451-V453: Pictures' JPEG of P3, P4: progressive's first scan, the window, EXIF's strings)
		D="-D PD_JPG -D JPG_SCALED -D JPG_FASTHUF -D JPG_EXIF -D JPG_PROG -D JPG_CROP -D JPG_INFO -D PIC_CROP --asm-define PD_JPG=1 --asm-define JPG_SCALED --asm-define JPG_FASTHUF --asm-define JPG_PROG --asm-define JPG_CROP" ;;
	GIF) F="$P/gif.c $P/giflzw.s" ;;
	GIFV) F="$P/gif.c $P/giflzw.s"               # (V393: Veranda Web's: the LZW's tables in VRAM)
		D="-D PD_GIF --asm-define PD_GIF=1 --asm-define GIF_VRAM" ;;
	BMP) F="$P/bmp.c $P/bmprow.s" ;;
	GZ) F="$P/gzip.c $P/inflate.s $P/crc32.s" ;;
	esac
	X="$P/picvars.c $P/picscale.c $P/picscale.s tests/picdec_sink.s"
	[ $k = GZ ] && X="$P/picvars.c"
	# shellcheck disable=SC2086
	# shellcheck disable=SC2086
	cl65 -t cx16 -O --cpu 65C02 -D PD_$k --asm-define PD_$k=1 $D -I tests -I "$P" --asm-include-dir "$P" \
		-m "$B/PD$k.map" -o "$B/PD$k.PRG" tests/picdec.c $X $F > "$B/$k.log" 2>&1 \
		|| { cat "$B/$k.log"; fail "tests/picdec.c (PD_$k) does not build"; }
done
rm -f tests/*.o "$P"/*.o
ok "tests/picdec.c builds for each decoder: $(for k in PNG JPG JPGP GIF GIFV BMP GZ; do printf '%s %d bytes; ' PD$k.PRG "$(stat -c %s "$B/PD$k.PRG")"; done)"

$PY tests/check_picdec.py "$B" "$EMU" "$ROM" "$OUT/runs" "$WEB_SAMPLES" || fail "the decoders against the references"
echo "GATE picdec: PASS"
