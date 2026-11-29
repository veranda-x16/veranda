#!/bin/bash
# Gate dirty (DECISIONS V260): programs with banked overlays in RAM banks
# that held something else before, as on a real X16 (whose banks come up
# with what was in them) or when a program starts again.
#
#   tools/gate_dirty.sh [gate ...]   (default: the list below)
#
# Each gate runs with a test kernel that fills every free RAM bank with $FF
# whenever a program is loaded (KBUILD_DEFS="DIRTY_BANKS=1", which
# tools/kbuild.py passes to the kernel's sources: kernel/w/banks.s), so an
# overlay's BSS holds $FF unless the loader clears it (kernel/f/load.s,
# Clr), and a bank a program asks for holds $FF. The gates are the
# programs whose overlays read their BSS before writing it: Colour
# Paint's clipboard, VeraBASIC's PLAY state and made-application fields,
# Ask's notice, Gemini's FX flag, Update's, IRC's, Claude's and Ask's
# names, and the MIDI Player. Each must pass as it does with clean banks;
# its log is in build/gate/dirty/<gate>.log.
set -e
cd "$(dirname "$0")/.."
OUT=build/gate/dirty
LIST=${*:-"cpaint vb_ide ask gemini update irc claude midiplay"}

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
export KBUILD_DEFS="DIRTY_BANKS=1"
for g in $LIST; do
	echo "== gate $g, every free bank \$FF at each program's load"
	if ! tools/gate_$g.sh > "$OUT/$g.log" 2>&1; then
		tail -15 "$OUT/$g.log" | sed 's/^/    /'
		fail "gate $g with dirty banks (log: $OUT/$g.log)"
	fi
	grep -q "^GATE .*: PASS" "$OUT/$g.log" || fail "gate $g: no PASS line"
	ok "gate $g passes with every free bank \$FF before each load"
done
unset KBUILD_DEFS
python3 -I -B tools/kbuild.py >/dev/null || fail "the kernel (clean again) does not build"
echo "GATE dirty: PASS"
