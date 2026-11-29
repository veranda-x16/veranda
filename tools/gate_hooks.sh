#!/bin/bash
# Gate hooks (DECISIONS V261): a program's own key hook ($032E), interrupt
# vector ($0314) and BRK vector ($0316) go with it, and a crash while the
# screen is blanked leaves the panic box on the screen (V263).
#
#   tools/gate_hooks.sh
#
# 1. tests/hooks_app.s: HookA (AUTOSTART) chains the three vectors onto
#    its own routines, sees its interrupt routine run and quits without
#    putting them back; HookB (as SHELL, the desktop EnterDeskTop starts,
#    loaded over HookA) finds the three in the kernel's resident core and
#    the interrupt running, then runs into a BRK: the panic box, its OK (a
#    Return typed before), HookB again: the same, and the end. The console
#    in that order, one panic. (V267) HookA quits and HookB crashes with
#    PSG voices 0 and 13 sounding: HookB finds voices 0-13 silent.
# 2. tests/crash_app.s -D BLANK (Crash1Brk with the blanking 1 s away, the
#    BRK once VERA's output is off) on a PANIC_SHOT kernel, which dumps once
#    the panic box is drawn: DC_VIDEO's output mode on (VGA) in the dump,
#    and the box's frame there
set -e
cd "$(dirname "$0")/.."
OUT=build/gate/hooks
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)

# $1 source, $2 KIND, $3 name, $4 out dir, $5... ca65 defines
app() {
	src=$1 k=$2 nm=$3 d=$4
	shift 4
	ca65 --cpu 65C02 -I "$SDK/include" -D KIND=$k "$@" -o "$d/$nm.o" "$src" || fail "$src ($k)"
	ld65 -C "$SDK/cfg/app.cfg" -o "$d/$nm.bin" "$d/$nm.o" || fail "$src ($k) does not link"
	printf 'name = %s\nclass = %s\nmode = 640x480\napi = 2\nicon = %s\n' $nm $nm "$SDK/template/c/icon.pbm" > "$d/$nm.hdr"
	$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$d/$nm.cvt" "$d/$nm.hdr" "$d/$nm.bin" >/dev/null || fail "vpack $nm"
}

# 1. the hooks
H=$OUT/host
mkdir -p "$H"
app tests/hooks_app.s 1 HookA "$OUT"
app tests/hooks_app.s 2 HookB "$OUT"
cp "$OUT/HookA.cvt" "$H/AUTOSTART.cvt"
cp "$OUT/HookB.cvt" "$H/SHELL.cvt"
cp build/VERANDA.PRG build/VERANDA.SYS "$H/"
(cd "$H" && SDL_VIDEODRIVER=dummy timeout -s INT 120 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo > console.txt 2>&1) || true
$PY - "$H/console.txt" <<'EOF' || fail "the hooks session"
import re, sys
log = re.sub(r'\\X[0-9A-F]{2}', '', open(sys.argv[1], 'rb').read().decode('latin-1'))
ev = re.findall(r'HOOKS [A-Z\' ]+|PANIC [^\n]*', log)
ev = [e.strip() for e in ev]
b = ['HOOKS B START', 'HOOKS B PSG SILENT', "HOOKS B VECTORS THE KERNEL'S", 'HOOKS B INTERRUPT RUNS']
want = ['HOOKS A START', 'HOOKS A CHAINED'] + b + ['HOOKS B CRASHES'] + ['PANIC'] + b + ['HOOKS B DONE']
got = [('PANIC' if e.startswith('PANIC') else e) for e in ev]
if got != want:
    print('FAIL  the console: %s' % got)
    sys.exit(1)
p = [e for e in ev if e.startswith('PANIC')][0]
if 'It ran into a BRK' not in p:
    print('FAIL  the panic: %s' % p)
    sys.exit(1)
print('ok    HookA chained $032E, $0314 and $0316 and quit; HookB, loaded over it, found the three '
      'in the resident core, the interrupt running and the PSG\'s voices 0-13 silent, crashed (%s), '
      'its panic box\'s OK, the same again'
      % p[6:60])
EOF
ok "a program's own vectors went with it: keys, the interrupt and a later crash as before"

# 2. a crash while the screen is blanked
T=$OUT/blank
mkdir -p "$T/k" "$T/run"
app tests/crash_app.s 1 Crash1Brk "$T" -D NOKEY -D BLANK
$PY tools/kbuild.py --out "$T/k" -D PANIC_SHOT=1 >/dev/null || fail "the PANIC_SHOT kernel does not build"
cp "$T/Crash1Brk.cvt" "$T/run/AUTOSTART.cvt"
cp "$T/k/VERANDA.PRG" "$T/k/VERANDA.SYS" "$T/run/"
(cd "$T/run" && SDL_VIDEODRIVER=dummy timeout -s INT 60 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo -dump V > console.txt 2>&1) || true
[ -f "$T/run/dump.bin" ] || { tail -10 "$T/run/console.txt"; fail "no dump with the panic box"; }
grep -a -q "CRASH BLANKED" "$T/run/console.txt" || fail "the program did not see the screen blanked"
grep -a -q "PANIC AUTOSTART It ran into a BRK" "$T/run/console.txt" || fail "no panic line"
$PY tools/vram2png.py --color "$T/run/dump.bin" "$OUT/blank-panic.png" || fail "vram2png"
$PY - "$T/run/dump.bin" <<'EOF' || fail "the panic box after a crash while blanked"
import sys
v = open(sys.argv[1], 'rb').read()[-132878:]
dcv = v[131072]
assert dcv & 3 == 1, 'DC_VIDEO $%02X: the output mode %d (0: video off)' % (dcv, dcv & 3)
px = lambda x, y: v[y * 80 + x // 8] >> (7 - x % 8) & 1
L, R, T, B = 144, 495, 192, 287
assert all(px(x, T) and px(x, B) for x in range(L, R + 1)), 'no box frame'
print('ok    DC_VIDEO $%02X (VGA): the panic box on the screen, its frame at %d-%d x %d-%d' % (dcv, L, R, T, B))
EOF
ok "a crash while blanked: the panic box shown ($OUT/blank-panic.png)"
echo "GATE hooks: PASS"
