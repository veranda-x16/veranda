#!/bin/bash
# Gate vb_compile (VeraBASIC's compiler, docs/DECISIONS.md V760-V769,
# docs/vbasic/COMPILE.md): compiled programs log as the interpreted ones.
#
#   tools/gate_vb_compile.sh    (OUT=dir; R49=the ROM image; VB_FUZZ=n fuzz seeds)
#
# 1. the kernel, the SDK; VeraBASIC Run (the release build: main RAM left
#    for a program's names, 2048 bytes at least) and its test build
# 2. every program of gate vb_core (tests/vbasic/core, the manual's
#    listings), the speed programs and the special ones (Ctrl+C, put
#    aside) compiled (vbasic.py compile): the same bytes twice; how many
#    statements are native
# 3. VeraBASIC Run's test build runs the compiled documents (record 4
#    loaded, its code run): each log equals the reference interpreter's
#    (tests/vbasic/check_core.py), Ctrl+C stops a compiled loop and a
#    FUNCTION deep in recursion, a compiled loop put aside comes back
# 4. random programs (tests/vbasic/compfuzz.py seeds): each runs
#    interpreted and compiled on the X16, the two logs equal
# 5. the speed: tests/vbasic/speed's table and BM1-BM8 (floats and
#    integers) interpreted and compiled, the cycles of each (reported)
# 6. a compiled application (vbasic.py app --compiled, the release
#    build's Run) started as the session's first program: what it writes
#    equals what the reference interpreter writes
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/vb_compile}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
BATCH=${VB_BATCH:-70}
NFUZZ=${VB_FUZZ:-100}

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$R49" ] || fail "no ROM R49 at $R49"
rm -rf "$OUT"
mkdir -p "$OUT"
TOP=$(pwd)

# 1. the builds
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
mkdir -p "$OUT/app" "$OUT/test" "$OUT/desk"
make -s -C apps/vbasic SDK="$SDK" OUT="$TOP/$OUT/app" >"$OUT/app/build.log" 2>&1 \
	|| { cat "$OUT/app/build.log"; fail "VeraBASIC Run does not build"; }
end=$(sed -n 's/^BSS  *[0-9A-F]*  *\([0-9A-F]*\).*/\1/p' "$OUT/app/vbrun.map")
stk=$(sed -n 's/.*__STACKSIZE__=\(0x[0-9A-F]*\).*/\1/p' apps/vbasic/Makefile)
room=$(( 0x8800 - stk - 16#$end - 1 ))
[ "$room" -ge 2048 ] || fail "main RAM: $room bytes left for the program's names (2048 at least)"
o1=$(stat -c %s "$OUT/app/vbrun.bin.1")
o5=$(stat -c %s "$OUT/app/vbrun.bin.5")
[ "$o1" -le 8191 ] && [ "$o5" -le 8191 ] || fail "overlay 1: $o1 bytes, overlay 5: $o5"
ok "VeraBASIC Run builds with the compiled programs' support: $room bytes of main RAM for a program's names; overlay 1 $o1 bytes, 5 (the loader) $o5"
make -s -C apps/vbasic test SDK="$SDK" OUT="$TOP/$OUT/test" >"$OUT/test/build.log" 2>&1 \
	|| { cat "$OUT/test/build.log"; fail "the test build does not build"; }
ca65 --cpu 65C02 -I "$SDK/include" -o "$OUT/desk/desk.o" tests/vbasic/vb_desk.s || fail "tests/vbasic/vb_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$OUT/desk/desk.bin" "$OUT/desk/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = VbDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$OUT/desk/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$OUT/desk/SHELL.cvt" "$OUT/desk/desk.hdr" "$OUT/desk/desk.bin" >/dev/null \
	|| fail "vpack the test desktop"
ok "the test build (VB_TEST) and the test desktop"

# 2. the programs, the reference's logs, compiled
P=$OUT/progs
mkdir -p "$P" "$OUT/exp" "$OUT/docs"
cp tests/vbasic/core/*.bas "$P/"
cp tests/vbasic/core/*.key "$P/" 2>/dev/null || true
cp tests/vbasic/speed/*.bas "$P/"
$PY tests/vbasic/doclistings.py "$P" docs/vbasic/manual/getting-started.md docs/vbasic/manual/language.md \
	docs/vbasic/manual/refcard.md > "$OUT/listings.txt" || fail "the manual's listings"
for s in ctrl_c ctrl_c_fn aside hello_console; do cp tests/vbasic/special/$s.bas "$P/"; done
# compiled, the loop reaches 32767 (error 5, as interpreted would) before
# Ctrl+C is pressed: the gate's copy wraps the count
sed -i 's/^  n% = n% + 1$/  n% = (n% + 1) AND 16383/' "$P/ctrl_c.bas"
grep -q 'AND 16383' "$P/ctrl_c.bas" || fail "the gate's ctrl_c.bas"
for s in ctrl_c aside ctrl_c_fn; do
	for e in exp need; do
		[ -f "tests/vbasic/special/$s.$e" ] && cp "tests/vbasic/special/$s.$e" "$OUT/exp/"
	done
done
names=()
nat=0
all=0
for f in "$P"/*.bas; do
	n=$(basename "$f" .bas)
	$PY tools/vbasic.py compile "$f" -o "$OUT/docs/$n.cvt" --report > "$OUT/docs/$n.rep" || fail "compile $n"
	$PY tools/vbasic.py compile "$f" -o "$OUT/docs/$n.2.cvt" >/dev/null || fail "compile $n again"
	cmp -s <(tail -c +31 "$OUT/docs/$n.cvt") <(tail -c +31 "$OUT/docs/$n.2.cvt") || fail "compile $n: not the same bytes twice"
	rm "$OUT/docs/$n.2.cvt"
	read -r a b < <(sed -n 's/^\([0-9]*\) statements: \([0-9]*\) native.*/\1 \2/p' "$OUT/docs/$n.rep") || true
	all=$((all + ${a:-0}))
	nat=$((nat + ${b:-0}))
	[ -f "$P/$n.key" ] && cp "$P/$n.key" "$OUT/docs/$n.KEY"
	case $n in ctrl_c | ctrl_c_fn | table | bm*) continue ;; esac
	k=()
	[ -f "$P/$n.key" ] && k=(--input "$P/$n.key")
	$PY tools/vbasic.py run --rom "$R49" --log "${k[@]}" "$f" | grep -v '^VB GC' > "$OUT/exp/$n.log" || true
	tail -1 "$OUT/exp/$n.log" | grep -q '^VB ' || fail "the reference on $n: no end"
	[ "$n" = aside ] || names+=("$n")
done
ok "${#names[@]} programs and the speed and special ones compiled, each the same bytes twice: $all statements, $nat native ($(( 100 * nat / all ))%), the rest handed to the interpreter"
# (V785) --report: the source line as check gives it (file:line), the
# statement and why it is interpreted, "1 bank"
TT=docs/vbasic/examples/teatimer.bas
$PY tools/vbasic.py compile $TT -o "$OUT/docs/tt.cvt" --report > "$OUT/docs/tt.rep" || fail "compile --report"
grep -q '^[0-9]* statements: .* in 1 bank$' "$OUT/docs/tt.rep" || fail "--report: no '... in 1 bank' ($(head -1 "$OUT/docs/tt.rep"))"
grep -qx "$TT:45: an assignment interpreted: a float or string variable (only integers are compiled)" "$OUT/docs/tt.rep" \
	|| fail "--report: no line $TT:45 for tea\$ = \"No tea\""
grep -qx "$TT:6: OPTION interpreted: not a statement the compiler takes" "$OUT/docs/tt.rep" || fail "--report: no line $TT:6"
! grep -q 'offset\|(interpreted)' "$OUT/docs/tt.rep" || fail "--report: an offset or '(interpreted)' left"
ok "compile --report: $TT's lines as file:line, the statement and its reason, '1 bank'"

# 3. the X16: batches of compiled documents, each a session
session() {            # $1 the folder, then VBTEST.LST's lines
	local d=$1
	shift
	mkdir -p "$d"
	: > "$d/VBTEST.LST"
	for l in "$@"; do
		printf '%s\n' "$l" >> "$d/VBTEST.LST"
		n=${l##* }
		[ -f "$OUT/docs/$n.cvt" ] && cp "$OUT/docs/$n.cvt" "$d/"
		[ -f "$OUT/docs/$n.KEY" ] && cp "$OUT/docs/$n.KEY" "$d/"
	done
	cp "$OUT/test/VBRun.cvt" "$d/AUTOSTART.cvt"
	cp "$OUT/desk/SHELL.cvt" "$d/"
	cp build/VERANDA.SYS build/VERANDA.PRG "$d/"
	(cd "$d" && SDL_VIDEODRIVER=dummy timeout -s INT 900 "$EMU" -rom "$R49" -prg VERANDA.PRG -run \
		-warp -sound none -echo > console.txt 2>&1) || true
	grep -a -q "VB DONE" "$d/console.txt" || { tail -5 "$d/console.txt"; fail "the session in $d did not finish"; }
}
b=0
for ((i = 0; i < ${#names[@]}; i += BATCH)); do
	session "$OUT/host/b$b" "${names[@]:i:BATCH}" &
	b=$((b + 1))
done
session "$OUT/host/b$b" '!stop 40 ctrl_c' '!aside 12 aside' '!stop 60 ctrl_c_fn' hello_console &
wait
cat "$OUT"/host/b*/console.txt > "$OUT/all.txt"
runs=$(grep -a -c "VB RUN " "$OUT/all.txt" || true)
natives=$(grep -a -c "VB BANKS NATIVE" "$OUT/all.txt" || true)
tron=0                 # (not compiled: TRON, or nothing native)
for n in "${names[@]}" ctrl_c aside ctrl_c_fn hello_console; do
	grep -q "^not compiled" "$OUT/docs/$n.rep" && tron=$((tron + 1))
done
[ "$runs" = $((natives + tron)) ] || fail "$natives of $runs programs had their native code loaded ($tron not compiled)"
$PY tests/vbasic/check_core.py "$OUT/all.txt" "$OUT/exp" --only "${names[@]}" ctrl_c aside ctrl_c_fn hello_console \
	> "$OUT/check.txt" || { grep -v '^ok' "$OUT/check.txt"; fail "compiled programs log differently"; }
tail -1 "$OUT/check.txt"
ok "the compiled documents, ROM R49: ${#names[@]} programs log as the reference; Ctrl+C stopped a compiled loop and a FUNCTION 40 deep; a compiled loop put aside came back and went on"

# 4. random programs: interpreted and compiled on the X16, the same logs
F=$OUT/fuzz
mkdir -p "$F"
fz=()
for ((s = 1; s <= NFUZZ; s++)); do
	$PY tests/vbasic/compfuzz.py $((s * 7919)) -o "$F/fz$s.bas" || fail "compfuzz $s"
	$PY tools/vbasic.py build "$F/fz$s.bas" -o "$OUT/docs/fz$s.cvt" >/dev/null || fail "build fuzz $s"
	$PY tools/vbasic.py compile "$F/fz$s.bas" -o "$OUT/docs/fz${s}c.cvt" >/dev/null || fail "compile fuzz $s"
	fz+=("fz$s" "fz${s}c")
done
if [ "$NFUZZ" -gt 0 ]; then
	b=0
	for ((i = 0; i < ${#fz[@]}; i += 40)); do
		session "$F/s$b" "${fz[@]:i:40}" &
		b=$((b + 1))
	done
	wait
	cat "$F"/s*/console.txt > "$F/all.txt"
	$PY - "$F/all.txt" $NFUZZ <<'EOF2' || fail "random programs: interpreted and compiled differ"
import sys
sys.path.insert(0, 'tests/vbasic')
import check_core as C
runs, order = C.runs(sys.argv[1])
bad = 0
strip = lambda r: [l for l in (r or []) if not l.startswith(('VB GC', 'VB BANKS'))]
for s in range(1, int(sys.argv[2]) + 1):
    a, b = runs.get('FZ%d' % s), runs.get('FZ%dC' % s)
    if a is None or b is None or strip(a) != strip(b) or 'VB BANKS NATIVE' not in ' '.join(b):
        print('FAIL  fz%d: %s / %s' % (s, strip(a)[-3:], strip(b)[-3:]))
        bad += 1
sys.exit(1 if bad else 0)
EOF2
	ok "$NFUZZ random programs (tests/vbasic/compfuzz.py: integer work, loops, TRY, a SUB's locals, overflow): interpreted and compiled log the same on the X16"
fi

# 5. the speed: interpreted and compiled
S=$OUT/speed
sp=()
for n in table bm1 bm2 bm3 bm4 bm5 bm6 bm7 bm8 bm1i bm2i bm3i bm4i bm5i bm6i bm7i bm8i; do
	$PY tools/vbasic.py build "tests/vbasic/speed/$n.bas" -o "$OUT/docs/${n}_i.cvt" >/dev/null || fail "build $n"
	sp+=("${n}_i" "$n")
done
session "$S" "${sp[@]}"
$PY - "$S/console.txt" > "$OUT/speed.txt" <<'EOF' || fail "the speed table"
import re, sys
text = open(sys.argv[1], 'rb').read().decode('latin-1')
cur, t = None, {}
for line in text.split('\n'):
    m = re.search(r'VB RUN (\S+)', line)
    if m:
        cur = m.group(1).lower()
        continue
    m = re.search(r'VB\| T (\w+) *(-?\d+)', line)
    if m and cur:
        t[(cur.endswith('_i'), m.group(1))] = int(m.group(2))
    if 'VB ERROR' in line:
        print('FAIL  %s: %s' % (cur, line.strip()))
        sys.exit(1)
clock_i, clock_c = t.get((True, 'clock'), 0), t.get((False, 'clock'), 0)
print('%-16s %14s %14s %8s' % ('', 'interpreted', 'compiled', ''))
for (interp, name) in sorted(k for k in t if k[0]):
    if name == 'clock':
        continue
    a = t[(True, name)] - clock_i
    b = t.get((False, name))
    if b is None:
        print('FAIL  no compiled time for %s' % name)
        sys.exit(1)
    b -= clock_c
    print('%-16s %14d %14d %7.2fx' % (name, a, b, a / b))
EOF
cat "$OUT/speed.txt"
ok "the speed table and BM1-BM8 timed interpreted and compiled (8 MHz cycles; x: how many times faster compiled)"

# 6. a compiled application, the release build's Run
A=$OUT/apprun
mkdir -p "$A/ref"
cat > "$A/prog.bas" <<'EOF'
APP NAME "Compiled Sums"
' a compiled application writes what it worked out
s% = 0: n% = 0
FOR i% = 1 TO 300
  IF i% MOD 3 = 0 OR i% MOD 5 = 0 THEN s% = s% + i% MOD 1000: n% = n% + 1
NEXT
k% = 1: c% = 0
WHILE k% < 10000
  k% = k% * 3 \ 2 + 1: c% = c% + 1
WEND
OPEN #1, "RESULT.TXT", "w"
PRINT #1, s%; n%; k%; c%
CLOSE #1
END
EOF
$PY tools/vbasic.py app "$A/prog.bas" --compiled --run "$OUT/app/VBRun.cvt" -o "$A/Compiled Sums.cvt" || fail "vbasic.py app --compiled"
$PY tools/vbasic.py app "$A/prog.bas" --run "$OUT/app/VBRun.cvt" -o "$A/plain.cvt" || fail "vbasic.py app"
$PY tools/vbasic.py list "$A/Compiled Sums.cvt" > "$A/back.bas" || fail "vbasic.py list (a compiled application)"
$PY tools/vbasic.py run --rom "$R49" --dir "$A/ref" "$A/prog.bas" >/dev/null || fail "the reference on the application's program"
mkdir -p "$A/run"
cp "$A/Compiled Sums.cvt" "$A/run/AUTOSTART.cvt"
cp "$OUT/desk/SHELL.cvt" build/VERANDA.SYS build/VERANDA.PRG "$A/run/"
(cd "$A/run" && SDL_VIDEODRIVER=dummy timeout -s INT 60 "$EMU" -rom "$R49" -prg VERANDA.PRG -run \
	-warp -sound none -echo > console.txt 2>&1) || true
[ -f "$A/run/RESULT.TXT" ] || fail "the compiled application wrote nothing"
cmp -s "$A/run/RESULT.TXT" "$A/ref/RESULT.TXT" || fail "the compiled application wrote $(cat "$A/run/RESULT.TXT"), the reference $(cat "$A/ref/RESULT.TXT")"
ok "a compiled application ($(stat -c %s "$A/Compiled Sums.cvt") bytes, $(( $(stat -c %s "$A/Compiled Sums.cvt") - $(stat -c %s "$A/plain.cvt") )) more than interpreted) run by the release build: it wrote what the reference writes"
echo "GATE vb_compile: PASS"
