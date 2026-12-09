#!/bin/bash
# Gate keys (DECISIONS V520): the same keys in every program.
#
#   tools/gate_keys.sh        (OUT=... where the results go, default build/gate/keys)
#
# 1. the kernel's MenuKey (tests/menukeys.s as TEST.PRG): with a menu bar
#    in the Veranda look, Ctrl S and Ctrl Q choose the items whose key
#    column shows them (their routines run, keyVector does not get the
#    keys); Shift Ctrl S, Ctrl Z (no item shows it), a plain letter go to
#    keyVector; Ctrl + Down (the ROM's key number hook with the Down key)
#    is KEY_DOWN with Ctrl and KEYM_ARROW, not Ctrl Q; with LOOK_OWNKEYS
#    Ctrl S is the program's
# 2. the programs' menus (tools/check_keys.py): every program's menu text
#    of a common command shows its key the Look 3 way ("Quit\tCtrl Q",
#    "Open...\tCtrl O", "Save\tCtrl S", "New\tCtrl N", "Undo\tCtrl Z",
#    "Find\tCtrl F"), and no item shows one of those keys for another
#    command (the exceptions listed there)
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/keys}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/run"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"

# 1. MenuKey
T=$OUT/run
ca65 --cpu 65C02 -I build/gen -I inc tests/menukeys.s -o "$T/menukeys.o" || fail "tests/menukeys.s"
ca65 tests/prghdr.s -o "$T/prghdr.o"
ld65 -C cfg/testprg.cfg "$T/prghdr.o" "$T/menukeys.o" -o "$T/TEST.PRG" || fail "tests/menukeys.s does not link"
cp build/VERANDA.PRG build/VERANDA.SYS "$T/"
(cd "$T" && SDL_VIDEODRIVER=dummy timeout -s INT 60 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo > console.txt 2>&1) || true
tr '\r' '\n' < "$T/console.txt" | grep -ao 'MK .*' > "$OUT/keys.txt" || true
cat > "$OUT/want.txt" <<'EOF'
MK SAVE
MK QUIT
MK KEY 13 03
MK KEY 1A 02
MK KEY 11 12
MK KEY 73 00
MK KEY 13 02
MK END
EOF
diff "$OUT/want.txt" "$OUT/keys.txt" || { tail -20 "$T/console.txt"; fail "the menus' keys (want: $OUT/want.txt, got: $OUT/keys.txt)"; }
ok "Ctrl S, Ctrl Q chose their menu items; Shift Ctrl S, Ctrl Z, s went to keyVector"
ok "Ctrl + Down is KEY_DOWN with Ctrl and KEYM_ARROW (\$12), not Ctrl Q"
ok "LOOK_OWNKEYS: Ctrl S is the program's"

# 2. the programs' menus
$PY tools/check_keys.py > "$OUT/menus.txt" || { cat "$OUT/menus.txt"; fail "a program's menu keys"; }
grep -E '^(ok|SUMMARY)' "$OUT/menus.txt"
echo "GATE keys: PASS"
