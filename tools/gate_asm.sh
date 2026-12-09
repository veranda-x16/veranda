#!/bin/bash
# Gate asm (DECISIONS V750-V759): Veranda Asm (apps/asm), the 65C02
# assembler that runs on the X16 and writes Veranda programs.
#
#   tools/gate_asm.sh     (OUT=dir, default build/gate/asm; R49=the ROM image)
#
# 1. the kernel, the SDK, Veranda Asm (release and test build: an
#    application, class VerandaAsm, documents S ASM INC, its colour and
#    small icons); its PC build (asmhost) of the same core
# 2. the PC: each of tests/asm/*.s (not e_*, inc_*) and the example
#    (apps/asm/example/hello.s) by ca65 + ld65 (the SDK's app.cfg) and by
#    asmhost: byte for byte the same; also each after another source
#    (-p: nothing left over from an assembly before); e_errors.s: an
#    error on each line marked "; ERROR" and on no other
# 3. the X16 (R49, 512 KB, the test build's ASM.TST session): the same
#    sources assembled there to .prg (the load address, then ca65's
#    bytes); hello.s to Hello.cvt: vpack.py's file from ca65's bytes and
#    hello.hdr, byte for byte but the directory entry's date; e_errors.s
#    as on the PC (the same messages on the same lines, nothing written);
#    big.s (tests/asm/mkbig.py, 2,025 lines): ca65's bytes; its speed in
#    source lines a second, from the emulator's cycle counter (8 MHz)
# 4. the hand-offs through the real desktop: START.REQ starts the test
#    build as /VERANDA/APPS/Veranda Asm; ASM.REQ (file /SRC/hello.s,
#    action run) read and deleted; Hello.cvt written; the assembler goes
#    aside and the desktop starts Hello from the assembler's START.REQ:
#    its window on the screen (the GIF's last frame)
# Screenshots: $OUT/asm-hello.png (Hello assembled), asm-errors.png
# (e_errors.s's list), hello-run.png (Hello running).
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/asm}
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$ROM" ] || fail "no ROM at $ROM"
[ -x "$EMU" ] || fail "no emulator at $EMU"
rm -rf "$OUT"
mkdir -p "$OUT"
TOP=$(pwd)
OUT=$(cd "$OUT" && pwd)

# 1. the builds
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
mkdir -p "$OUT/k"
cp build/VERANDA.SYS build/VERANDA.PRG "$OUT/k/"
K=$OUT/k
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$OUT/sdk
mkdir -p "$OUT/app" "$OUT/test"
make -s -C apps/asm SDK="$SDK" OUT="$OUT/app" all >"$OUT/app.log" 2>&1 || { grep -v Warning "$OUT/app.log" | tail; fail "Veranda Asm does not build"; }
make -s -C apps/asm SDK="$SDK" OUT="$OUT/test" test >"$OUT/test.log" 2>&1 || { grep -v Warning "$OUT/test.log" | tail; fail "Veranda Asm's test build does not build"; }
make -s -C apps/asm SDK="$SDK" OUT="$OUT" host >"$OUT/host.log" 2>&1 || { tail "$OUT/host.log"; fail "asmhost does not build"; }
A=$OUT/app/Asm.cvt
T=$OUT/test/Asm.cvt
[ -f "$OUT/app/Veranda Asm.cvt" ] || fail "no Veranda Asm.cvt"
field() { $PY "$SDK/tools/vpack.py" --list "$1" | sed -n "s/^$2 *//p"; }
[ "$(field "$A" 'geos type')" = 6 ] && [ "$(field "$A" veranda)" = True ] && [ "$(field "$A" mode)" = 640x480 ] \
	&& [ "$(field "$A" documents)" = "S ASM INC" ] && case "$(field "$A" class)" in "VerandaAsm "*V1.0) true ;; *) false ;; esac \
	|| { $PY "$SDK/tools/vpack.py" --list "$A"; fail "Asm.cvt: not an application (VRND, 640x480, class VerandaAsm, documents S ASM INC)"; }
case "$(field "$A" icon3)" in *tiles*) ;; *) fail "Asm.cvt: no colour icon" ;; esac
$PY - "$OUT/app/asm.map" "$OUT/test/asm.map" <<'EOF' || fail "the sizes"
import re, sys
for path in sys.argv[1:]:
    seg = {}
    for m in re.finditer(r'^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})', open(path).read(), re.M):
        seg[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 16))
    end = max(seg[s][1] for s in ('CODE', 'RODATA', 'DATA', 'BSS') if s in seg) + 1
    if end > 0x8400 - 0x400:
        sys.exit('FAIL  %s: main RAM ends at $%04X (the C stack from $8000)' % (path, end))
    for n in range(1, 13):
        parts = [seg[s] for s in ('OVERLAY%d' % n, 'OVL%dRO' % n, 'OVL%dDATA' % n, 'OVL%dBSS' % n) if s in seg]
        if parts and max(p[1] for p in parts) > 0xBFFF:
            sys.exit('FAIL  %s: overlay %d past $BFFF' % (path, n))
    print('ok    %s: main RAM to $%04X, %d bytes before the stack' % (path.split('/')[-2], end - 1, 0x8000 - end))
EOF
ok "built: the kernel, the SDK, Veranda Asm (release, test build), asmhost"

# 2. the PC: ca65 + ld65 against asmhost
R=$OUT/ref
mkdir -p "$R" "$OUT/src"
cp tests/asm/*.s tests/asm/*.txt apps/asm/example/hello.s apps/asm/example/hello.hdr apps/asm/example/hello.icon "$OUT/src/"
$PY tests/asm/mkbig.py "$OUT/src/big.s" 100 >/dev/null || fail "mkbig.py"
SRCS="ops expr macro segs incl template hello big"
for n in $SRCS; do
	(cd "$OUT/src" && ca65 --cpu 65C02 -I "$SDK/include" -o "$R/$n.o" $n.s) >"$R/$n.ca65.txt" 2>&1 || { cat "$R/$n.ca65.txt"; fail "$n.s: ca65"; }
	ld65 -C "$SDK/cfg/app.cfg" -o "$R/$n.bin" "$R/$n.o" || fail "$n.s: ld65"
	(cd "$OUT/src" && "$OUT/asmhost" -q -b "$OUT/app/builtin" -m "$SDK/include/macros.inc" -o "$R/$n.host" $n.s) >"$R/$n.host.txt" 2>&1 || { cat "$R/$n.host.txt"; fail "$n.s: asmhost"; }
	cmp -s "$R/$n.bin" "$R/$n.host" || fail "$n.s: asmhost's bytes are not ca65's"
	(cd "$OUT/src" && "$OUT/asmhost" -q -b "$OUT/app/builtin" -m "$SDK/include/macros.inc" -p ops.s -o "$R/$n.host2" $n.s) >/dev/null 2>&1 || fail "$n.s after ops.s: asmhost"
	cmp -s "$R/$n.bin" "$R/$n.host2" || fail "$n.s after ops.s: not ca65's bytes"
done
ok "the PC: $SRCS: asmhost's bytes are ca65 + ld65's, also after another source"
(cd "$OUT/src" && "$OUT/asmhost" -b "$OUT/app/builtin" -m "$SDK/include/macros.inc" -o "$R/e.host" e_errors.s) >"$R/e_errors.host.txt" 2>&1 && fail "e_errors.s: asmhost found no error"
$PY - "$OUT/src/e_errors.s" "$R/e_errors.host.txt" <<'EOF' || fail "e_errors.s on the PC"
import re, sys
want = {i + 1 for i, l in enumerate(open(sys.argv[1])) if re.match(r'^\S*\s+\S.*;\s*ERROR', l)}
got = {int(m.group(1)) for m in re.finditer(r'^e_errors\.s:(\d+): error:', open(sys.argv[2]).read(), re.M)}
if want != got:
    sys.exit('FAIL  errors on lines %s, marked %s' % (sorted(got), sorted(want)))
print('ok    the PC: e_errors.s: an error on each of the %d lines marked, on no other' % len(want))
EOF
(cd "$OUT/src" && $PY "$SDK/tools/vpack.py" --load 0x0801 -o "$R/Hello.cvt" hello.hdr "$R/hello.bin") >/dev/null || fail "vpack Hello"

# 3. the X16: the test build's session
S=$OUT/x16
mkdir -p "$S/VERANDA/.SYSTEM" "$S/SRC"
cp "$K/VERANDA.PRG" "$K/VERANDA.SYS" "$S/"
cp "$T" "$S/AUTOSTART.cvt"
cp "$OUT/src/"* "$S/SRC/"
{
	echo "asm /SRC/hello.s cvt"
	echo "snap HELLO.RAW"
	echo "asm /SRC/e_errors.s prg"
	echo "snap ERRORS.RAW"
	for n in ops expr macro segs incl template big; do echo "asm /SRC/$n.s prg"; done
	echo "end"
} > "$S/ASM.TST"
(cd "$S" && SDL_VIDEODRIVER=dummy timeout -s INT 600 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo -dump V -rtc -ram 512 > console.txt 2>&1) || true
tr '\r' '\n' < "$S/console.txt" | grep -a -o 'ASM .*' > "$S/log.txt" || true
grep -q "^ASM END" "$S/log.txt" || { tail -20 "$S/log.txt"; fail "the X16 session did not end"; }
grep -a "PANIC\|BRK" "$S/console.txt" && fail "the X16 session: a PANIC or BRK"
$PY - "$S" "$R" <<'EOF' || fail "the X16 session"
import re, sys
S, R = sys.argv[1:3]
log = open(S + '/log.txt').read().splitlines()
done = {}
msgs = []
for l in log:
    m = re.match(r'ASM DONE (\S+) (.*)', l)
    if m:
        done[m.group(1)] = dict(kv.split('=', 1) for kv in m.group(2).split() if '=' in kv)
    m = re.match(r'ASM MSG (\S+?):(\d+): (.*)', l)
    if m:
        msgs.append((m.group(1), int(m.group(2)), m.group(3).strip()))
for n in ('ops', 'expr', 'macro', 'segs', 'incl', 'template', 'big'):
    d = done.get(n)
    if not d or d['res'] != '0' or d['errors'] != '0':
        sys.exit('FAIL  %s.s on the X16: %s' % (n, d))
    prg = open('%s/SRC/%s.prg' % (S, n), 'rb').read()
    ref = open('%s/%s.bin' % (R, n), 'rb').read()
    if prg[:2] != b'\x01\x08' or prg[2:] != ref:
        sys.exit('FAIL  %s.prg is not $0801 and ca65 + ld65\'s bytes' % n)
print('ok    the X16: ops, expr, macro, segs, incl, template, big: .prg = $0801 + ca65 + ld65\'s bytes')
d = done.get('hello')
if not d or d['res'] != '0' or d['out'] != 'Hello.cvt':
    sys.exit('FAIL  hello.s on the X16: %s' % d)
a = open(S + '/SRC/Hello.cvt', 'rb').read()
b = open(R + '/Hello.cvt', 'rb').read()
diff = [i for i in range(max(len(a), len(b))) if i >= min(len(a), len(b)) or a[i] != b[i]]
if len(a) != len(b) or any(not 23 <= i <= 27 for i in diff):
    sys.exit('FAIL  Hello.cvt is not vpack.py\'s (%d against %d bytes; first differences at %s)' % (len(a), len(b), diff[:8]))
print('ok    the X16: Hello.cvt is vpack.py\'s file (%d bytes) but the directory entry\'s date' % len(a))
d = done.get('e_errors')
if not d or d['res'] != '1' or d['out']:
    sys.exit('FAIL  e_errors.s on the X16: %s' % d)
host = [(f, int(n), t.strip()) for f, n, t in re.findall(r'^(\S+?):(\d+): error: (.*)$', open(R + '/e_errors.host.txt').read(), re.M)]
if msgs != host or int(d['errors']) != len(host):
    sys.exit('FAIL  e_errors.s: the X16\'s %d messages (%s errors) are not the PC\'s %d' % (len(msgs), d['errors'], len(host)))
print('ok    the X16: e_errors.s: the PC\'s %d messages on the same lines, nothing written' % len(msgs))
d = done['big']
lines, cyc = int(d['lines']), int(d['cycles'])
secs = cyc / 8e6
print('ok    speed: big.s, %d lines, %d passes: %.1f s at 8 MHz, %d source lines a second' % (lines, int(d['passes']), secs, lines / secs))
d = done['hello']
print('ok    speed: hello.s (%s lines, with veranda.inc and macros.inc built in): %.1f s' % (d['lines'], int(d['cycles']) / 8e6))
EOF
$PY tests/ftp_shot.py "$S/HELLO.RAW" "$OUT/asm-hello.png" || fail "asm-hello.png"
$PY tests/ftp_shot.py "$S/ERRORS.RAW" "$OUT/asm-errors.png" || fail "asm-errors.png"
ok "screenshots: asm-hello.png, asm-errors.png"

# 4. the hand-offs through the real desktop
cp -r shell "$OUT/shell"
rm -f "$OUT/shell"/*.cvt "$OUT/shell"/*.bin "$OUT/shell"/*.map "$OUT/shell"/*.o
make -s -C "$OUT/shell" SDK="$SDK" >"$OUT/shell.log" 2>&1 || { tail "$OUT/shell.log"; fail "the shell does not build"; }
H=$OUT/hand
mkdir -p "$H/VERANDA/.SYSTEM" "$H/VERANDA/APPS" "$H/SRC"
cp "$K/VERANDA.PRG" "$K/VERANDA.SYS" "$H/"
cp "$OUT/shell/SHELL.cvt" "$H/VERANDA/"
cp "$T" "$H/VERANDA/APPS/Veranda Asm.cvt"
cp "$OUT/src/hello.s" "$OUT/src/hello.hdr" "$OUT/src/hello.icon" "$H/SRC/"
printf '/VERANDA/APPS/Veranda Asm\r\n' > "$H/VERANDA/.SYSTEM/START.REQ"
printf 'ASMREQ 1\rfile /SRC/hello.s\raction run\rback Veranda Edit\r' > "$H/VERANDA/.SYSTEM/ASM.REQ"
echo "wait" > "$H/ASM.TST"
(cd "$H" && SDL_VIDEODRIVER=dummy timeout -s INT 60 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo -rtc -ram 512 -gif run.gif > console.txt 2>&1) || true
tr '\r' '\n' < "$H/console.txt" > "$H/log.txt"
grep -a -q "SHELL STARTED" "$H/log.txt" || fail "hand-off: the desktop did not start"
grep -a -q "ASM RUNNING" "$H/log.txt" || fail "hand-off: the desktop did not start Veranda Asm (START.REQ)"
grep -a -q "ASM DONE hello res=0 .*out=Hello.cvt" "$H/log.txt" || fail "hand-off: ASM.REQ's source not assembled"
grep -a -q "TASK ASIDE Veranda Asm" "$H/log.txt" || fail "hand-off: the assembler not aside"
[ "$(grep -a -c "SHELL STARTED" "$H/log.txt")" -ge 2 ] || fail "hand-off: the desktop did not come back after the assembler went aside"
[ -e "$H/VERANDA/.SYSTEM/ASM.REQ" ] && fail "hand-off: ASM.REQ not deleted"
[ -e "$H/VERANDA/.SYSTEM/START.REQ" ] && fail "hand-off: START.REQ not deleted"
cmp -s "$H/SRC/Hello.cvt" "$R/Hello.cvt" 2>/dev/null || $PY -c "
import sys; a, b = (open(p, 'rb').read() for p in sys.argv[1:3])
sys.exit(len(a) != len(b) or any(a[i] != b[i] for i in range(len(a)) if not 23 <= i <= 27))" "$H/SRC/Hello.cvt" "$R/Hello.cvt" || fail "hand-off: Hello.cvt"
$PY - "$H/run.gif" "$OUT/hello-run.png" <<'EOF' || fail "hand-off: Hello's window"
import sys
from PIL import Image
im = Image.open(sys.argv[1])
im.seek(im.n_frames - 1)
im = im.convert('RGB')
im.save(sys.argv[2])
band = sum(1 for x in range(170, 470) for y in range(121, 136) if im.getpixel((x, y)) == (170, 204, 238))   # (V791: TITLE, $ACE)
if band < 2000:
    sys.exit('FAIL  Hello\'s title band not on the screen (%d pixels)' % band)
print('ok    hand-off: Hello\'s window on the screen (its title band: %d pixels)' % band)
EOF
rm -f "$H/run.gif"
ok "hand-off: START.REQ started Veranda Asm; ASM.REQ read, deleted, assembled; aside; the desktop started Hello (hello-run.png)"
echo "GATE asm: PASS"
