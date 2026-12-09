#!/bin/bash
# Gate robot (DECISIONS V530-V534): the Robot sound scheme (the settings'
# PREFS_ROBOT), its sounds, its events and the owner of the sound chips.
#
#   tools/gate_robot.sh           (ROBOT_WAV=0: skip the WAV recording;
#                                  ROBOT_WAVDIR=dir: the WAVs copied there too)
#
# 0. the kernel writes no YM2151 register but Silence's key-offs (V267, a
#    program's start): its sounds are VERA's PSG voices 14 and 15
# 1. table: tests/sound.s (TEST.PRG) with tests/sound_script.py robot: with
#    the settings as at power-on SND_QUIT, SND_ASIDE, SND_DONE, SND_ALERT
#    write nothing; the Robot scheme on: every id; the menu ticks; volume 31;
#    sndOwner set: nothing but the alarm; AFLOW's interrupt on (a PCM
#    player): nothing; off again: a sound; the sounds off: only the alarm;
#    PREFS_ROBOT without PREFS_VOLSET: the standard sounds.
#    tests/check_robot.py replays the run in tools/mksounds.py's model: the
#    PSG registers at every frame as the tables give them
# 2. shell: the shell with "Veranda Prefs" in the Robot scheme: AppOne
#    started and back, SwOne started and put aside (TaskCtl TASK_ASIDE, as
#    Alt+Tab), a desk accessory with an OK box and a progress box
#    (tests/audio/robotda.c), empty trash (YES), BASIC (keep): bank G2's log
#    of sounds played STARTUP APP QUIT APP ASIDE OPEN ALERT DONE CLOSE
#    WARNING TRASH EXIT; the same with the settings as at power-on: STARTUP
#    APP APP OPEN CLOSE WARNING TRASH EXIT (nothing new)
# 3. wav: every Robot sound recorded by the emulator (-wav, real time, SDL's
#    dummy audio driver), cut at the silences into build/gate/robot/wav,
#    each its table's length and at least half a full PSG voice's peak
set -e
cd "$(dirname "$0")/.."
OUT=build/gate/robot
PY="python3 -I -B"
EMU=${EMU:-$HOME/Projects/x16-emulator/build/x16emu}
ROM=${ROM:-$HOME/Projects/x16-rom/build/x16/rom.bin}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}

ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)
cp -r shell "$OUT/src"
rm -f "$OUT/src"/*.cvt "$OUT/src"/*.bin "$OUT/src"/*.map
make -s -C "$OUT/src" SDK="$SDK" >"$OUT/build.log" 2>&1 || { cat "$OUT/build.log"; fail "the shell does not build"; }
A=$OUT/apps
mkdir -p "$A"
ca65 --cpu 65C02 -I "$SDK/include" -D APPN=1 -o "$A/app1.o" tests/shell_app.s || fail "tests/shell_app.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/app1.bin" "$A/app1.o" || fail "tests/shell_app.s does not link"
printf 'name = AppOne\nclass = Test1\nmode = 640x480\napi = 1\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/app1.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/AppOne.cvt" "$A/app1.hdr" "$A/app1.bin" >/dev/null || fail "vpack AppOne"
ca65 --cpu 65C02 -I "$SDK/include" -D APPN=1 -o "$A/sw1.o" tests/switch_app.s || fail "tests/switch_app.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/sw1.bin" "$A/sw1.o" || fail "tests/switch_app.s does not link"
printf 'name = SwOne\nclass = SwOne\nmode = 640x480\napi = 6\nstay = no\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/sw1.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/SwOne.cvt" "$A/sw1.hdr" "$A/sw1.bin" >/dev/null || fail "vpack SwOne"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -C "$SDK/cfg/app-c.cfg" -o "$A/robotda.bin" tests/audio/robotda.c tests/audio/robotdas.s \
	"$SDK/lib/veranda.lib" >"$A/robotda.log" 2>&1 || { cat "$A/robotda.log"; fail "RobotDA does not build"; }
(cd tests/audio && $PY "$SDK/tools/vpack.py" --load 0x0801 -o "$OLDPWD/$A/RobotDA.cvt" robotda.hdr \
	"$OLDPWD/$A/robotda.bin") >/dev/null || fail "RobotDA does not pack"
testprg() {     # testprg <script> <dir>: TEST.PRG of tests/sound.s with that script
	mkdir -p "$2"
	$PY tests/sound_script.py "$1" "$2/steps.inc" || fail "tests/sound_script.py $1"
	ca65 --cpu 65C02 -I build/gen -I inc -I "$2" tests/sound.s -o "$2/sound.o" || fail "tests/sound.s"
	ca65 tests/prghdr.s -o "$2/prghdr.o"
	ld65 -C cfg/testprg.cfg "$2/prghdr.o" "$2/sound.o" -o "$2/TEST.PRG" || fail "tests/sound.s does not link"
	rm -f "$2/steps.inc" "$2"/*.o
	cp build/VERANDA.PRG build/VERANDA.SYS "$2/"
}
ok "built: the kernel, the SDK, the shell, AppOne, SwOne, RobotDA, TEST.PRG"

# 0. no YM2151 write in the kernel
Y=$(grep -rnE '^[^;]*\bst[axyz][[:space:]]+(\$9F4[01]|YM_[A-Za-z]*)\b' kernel | grep -v '^kernel/s/init.s:' || true)
[ -z "$Y" ] || fail "the kernel writes the YM2151: $Y"
N=$(grep -cE '^[^;]*\bst[axyz][[:space:]]+(\$9F4[01]|YM_[A-Za-z]*)\b' kernel/s/init.s || true)
[ "$N" = 2 ] || fail "kernel/s/init.s: $N YM2151 stores (Silence's two, V267)"
ok "the kernel's only YM2151 writes are Silence's key-offs at a program's start (V267); the sound player (both schemes) writes PSG voices 14 and 15 only"

# 1. the table, both schemes, the owner
R=$OUT/table
testprg robot "$R"
(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT 180 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo > console.txt 2>&1) || true
grep -q '^E ' "$R/console.txt" || { tail -20 "$R/console.txt"; fail "table: the session did not end"; }
$PY tests/check_robot.py "$R/console.txt" | grep -v "^$" || true
$PY tests/check_robot.py "$R/console.txt" >/dev/null || fail "table: the registers are not the tables'"

# the kernel's log of sounds played (bank G2's sndLog) in a dump of the banked RAM
sndlog() {      # sndlog <dump.bin>: the ids, oldest first
	$PY - "$1" build <<'EOF'
import sys
d = open(sys.argv[1], 'rb').read()
ram = d[:len(d) - 132878]
n = len(ram) // 8192
base = n - 10                           # the kernel banks: the top 10 (G G2 U F S X P T W C, V165)
lab = {ln.split()[2].lstrip('.'): int(ln.split()[1], 16) for ln in open(sys.argv[2] + '/k/bank_G2.lab')}
g2 = ram[(base + 1) * 8192:(base + 2) * 8192]
log = g2[lab['sndLog'] - 0xA000:lab['sndLog'] - 0xA000 + 16]
k = g2[lab['sndLogN'] - 0xA000]
ids = [log[(k - m + i) % 16] for i in range(m)] if (m := min(k, 16)) else []
print(' '.join(str(x) for x in ids))
EOF
}
names() {
	$PY -c "
import sys; sys.path.insert(0, 'tools'); import mksounds as m
n = {v: k for k, v in m.api_ids().items()}
print(' '.join(n.get(int(x), x) for x in sys.argv[1:]))" $1
}

# 2. the shell: the kernel's events in both schemes
shellrun() {    # shellrun <run> <want>
	local R=$OUT/$1
	mkdir -p "$R/TRASH"
	cp "$OUT/src/SHELL.cvt" build/VERANDA.SYS build/VERANDA.PRG build/RBOOT "$A/AppOne.cvt" "$A/SwOne.cvt" \
		"$A/RobotDA.cvt" "$R/"
	echo "junk" > "$R/TRASH/Junk.txt"
	$PY tests/sound_shell.py "$1" "$R" console.txt || fail "tests/sound_shell.py $1"
	(cd "$R" && SDL_VIDEODRIVER=dummy timeout -s INT 300 "$EMU" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo -dump BV > console.txt 2>&1) || true
	[ -f "$R/dump.bin" ] || { tail -20 "$R/console.txt"; fail "$1: the session did not end (no dump)"; }
	grep -a -q 'TASK ASIDE\|SW 1 SUM' "$R/console.txt" || { tail -20 "$R/console.txt"; fail "$1: SwOne did not run"; }
	grep -a -q 'ROBOTDA DONE' "$R/console.txt" || { tail -20 "$R/console.txt"; fail "$1: RobotDA did not run"; }
	grep -a -q 'SHELL EMPTIED' "$R/console.txt" || { tail -20 "$R/console.txt"; fail "$1: the trash was not emptied"; }
	grep -a -q 'VERANDA STAYS IN MEMORY' "$R/console.txt" || fail "$1: not in BASIC"
	L=$(names "$(sndlog "$R/dump.bin")")
	[ "$L" = "$2" ] || fail "$1: the sounds played: $L (want $2)"
}
shellrun robot "STARTUP APP QUIT APP ASIDE OPEN ALERT DONE CLOSE WARNING TRASH EXIT"
ok "robot: the Robot scheme: the sounds played, in order: $L (the program's end SND_QUIT; put aside SND_ASIDE and no SND_QUIT; the OK box SND_ALERT; vr_progress SND_DONE)"
shellrun plain "STARTUP APP APP OPEN CLOSE WARNING TRASH EXIT"
ok "plain: the settings as at power-on: $L (nothing new: no SND_QUIT, SND_ASIDE, SND_ALERT, SND_DONE)"

# 3. the WAVs
if [ "${ROBOT_WAV:-1}" != 0 ]; then
	R=$OUT/wavrun
	testprg robotwav "$R"
	(cd "$R" && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s INT 120 "$EMU" -rom "$ROM" \
		-prg VERANDA.PRG -run -echo -wav all.wav > console.txt 2>&1) || true
	[ -s "$R/all.wav" ] || { tail -5 "$R/console.txt"; fail "wav: no recording"; }
	$PY tools/sndwav.py "$R/all.wav" "$OUT/wav" --robot || fail "wav: the recording is not as the table"
	if [ -n "$ROBOT_WAVDIR" ]; then
		mkdir -p "$ROBOT_WAVDIR"
		cp "$OUT"/wav/*.wav "$ROBOT_WAVDIR/"
	fi
fi
echo "GATE robot: PASS"
