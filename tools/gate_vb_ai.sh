#!/bin/bash
# Gate vb_ai (DECISIONS V600): VeraBASIC's AI help (the Ask menu: Fix my
# program, Write a program..., Explain the error) through Veranda Ask's
# request mode (docs/AIREQ.md, the action custom), end to end: the real
# desktop starts VeraBASIC's test build (tests/edit_play.s plays IDE.PLY:
# tests/vbasic/ide_ai.py), which writes its request and goes aside; the
# desktop starts Veranda Ask's test build (tests/ask_play.c, ASK.TST's
# mode); Ask sends through vrnet and the emulator's Zimodem back-end to a
# fake of OpenAI's API on localhost (tests/fake_openai.py; the real
# servers are never called), then brings VeraBASIC back with the answer.
#
#   tools/gate_vb_ai.sh     (OUT=... where the results go, default build/gate/vb_ai;
#                            VB_AI_KINDS=... the runs, default all of ide_ai.py's)
#
# EMU_NET, R49: as gate ask (the emulator's modem branch).
#
# 1. the kernel, the SDK, the shell, VeraBASIC's test build, Veranda Ask's
#    test build; the editor's bank calls (tests/vbasic/check_ide_banks.py)
# 2. each kind (tests/vbasic/ide_ai.py): fix (the answer's code block in
#    place of the program, Latin-1 and ISO-8859-16 both ways, then Undo),
#    write (the box's description; the program put in), explain (a run
#    stopped by error 11: the error's words sent; the answer as a help
#    page), break (stopped at a breakpoint: the call stack and the
#    variables sent), cancel (Esc in Ask: nothing sent), limit (an error
#    reply, 429: Ask's box, Cancel), notsetup (Ask has no key: its box, the
#    editor's box), toolong (11,904 characters: the editor's box, nothing
#    asked); after each, no request file left in /VERANDA/.SYSTEM
# Screenshots: $OUT/<kind>.png (the editor at the end).
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/vb_ai}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU_NET=${EMU_NET:-$HOME/Projects/x16-emulator-modem/build/x16emu}
PLAIN=plain; grep -q -a "plain TCP here: no TLS" "$EMU_NET" 2>/dev/null && PLAIN=
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}

. tools/zimreal.inc.sh
ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$ROM" ] || fail "no ROM at $ROM"
"$EMU_NET" -h 2>&1 | grep -q -- "modem\[:<options>\]" || fail "$EMU_NET has no -uart modem back-end (the emulator's modem branch)"
rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)

# 1. the builds
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
mkdir -p "$OUT/k"
cp build/VERANDA.SYS build/VERANDA.PRG "$OUT/k/"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$OUT/sdk
mkdir -p "$OUT/ide" "$OUT/ask"
make -s -C apps/vbasic SDK="$SDK" OUT="$OUT/ide" idetest > "$OUT/ide/build.log" 2>&1 \
	|| { grep -v Warning "$OUT/ide/build.log" | tail; fail "VeraBASIC's test build does not build"; }
make -s -C apps/ask test SDK="$SDK" OUT="$OUT/ask" > "$OUT/ask/build.log" 2>&1 \
	|| { tail "$OUT/ask/build.log"; fail "Veranda Ask's test build does not build"; }
cp -r shell "$OUT/shsrc"
rm -f "$OUT/shsrc"/*.cvt "$OUT/shsrc"/*.bin "$OUT/shsrc"/*.map "$OUT/shsrc"/*.o
make -s -C "$OUT/shsrc" SDK="$SDK" > "$OUT/shsrc/build.log" 2>&1 || { tail "$OUT/shsrc/build.log"; fail "the shell does not build"; }
$PY tests/vbasic/check_ide_banks.py apps/vbasic || fail "the editor's calls across its banks"
ok "the kernel, the SDK, the shell, VeraBASIC's and Veranda Ask's test builds"
# (V670) the system prompt as tools/vbgen.py makes it, every keyword in it, VBASICAI.BIN's tail
$PY tools/vbgen.py --out "$OUT/gen" >/dev/null || fail "vbgen.py"
cmp -s "$OUT/gen/vbasic/gen/AISYS.TXT" vbasic/gen/AISYS.TXT || fail "vbasic/gen/AISYS.TXT is not what vbgen.py makes"
$PY tests/vbasic/ide_ai.py prompt "$OUT/ide/idetest/VBASICAI.BIN" || fail "the system prompt"
# (V673) the user's line: LINE INPUT works; TASK$ is a keyword (TASK$(i)), not a variable: the run's Syntax error
printf 'LINE INPUT "What did you forget to do?  "; note$\nPRINT "got "; note$\n' > "$OUT/li_ok.bas"
printf 'LINE INPUT "What did you forget to do?  "; task$\nPRINT "got "; task$\n' > "$OUT/li_kw.bas"
printf 'walk\r' > "$OUT/li.keys"
$PY tools/vbasic.py run "$OUT/li_ok.bas" --input "$OUT/li.keys" 2>/dev/null | grep -q "got walk" || fail "LINE INPUT with a prompt"
$PY tools/vbasic.py run "$OUT/li_kw.bas" --input "$OUT/li.keys" 2>/dev/null | grep -q "Error 2, Syntax error, in line 1" \
	|| fail "LINE INPUT into TASK\$: not the Syntax error expected"
$PY tools/vbasic.py check "$OUT/li_kw.bas" >/dev/null || fail "Check refuses LINE INPUT into TASK\$ (the lint is for what it passes)"
ok "LINE INPUT \"...  \"; note\$ reads a line; into TASK\$ (a keyword: the name of a program put aside) the run says Syntax error while Check passes it: AI help's lint stops it"

# 2. the runs
n=0
for K in ${VB_AI_KINDS:-$($PY tests/vbasic/ide_ai.py kinds)}; do
	R=$OUT/$K
	H=$R/card
	mkdir -p "$R/srv" "$H/VERANDA/APPS/AI" "$H/VERANDA/.SYSTEM" "$H/VERANDA/HELP" "$H/DOCUMENTS"
	set -- $($PY tests/vbasic/ide_ai.py prep "$K" "$H") || fail "$K: prep"
	MODE=$1 SETUP=$2
	shift 2
	TEXT="$*"                       # (V676: what ASK.TST's player types in Ask's field)
	cp "$OUT/shsrc/SHELL.cvt" "$H/VERANDA/SHELL.cvt"
	cp "$OUT/ide/idetest/VeraBASIC.cvt" "$H/VERANDA/APPS/VeraBASIC.cvt"
	cp "$OUT/ask/Ask.cvt" "$H/VERANDA/APPS/AI/Veranda Ask.cvt"
	cp vbasic/gen/HELP/*.HLP "$OUT/ide/idetest/VBASICAI.BIN" "$H/VERANDA/HELP/"
	printf '/VERANDA/APPS/VeraBASIC\r\n' > "$H/VERANDA/.SYSTEM/START.REQ"
	: > "$H/VERANDA/.SYSTEM/LAYOUT.LOG"
	: > "$H/VERANDA/.SYSTEM/FOLDERS.LOG"
	SEED=
	[ "$SETUP" = plan ] && SEED=1   # (V676: the ChatGPT plan, signed in: the fake's seed pair)
	FAKE_PAUSES=${FAKE_PAUSES:-0} FAKE_PACE=${FAKE_PACE:-0} FAKE_SEED=$SEED $PY tests/fake_openai.py "$R/srv" > "$R/srv/server.log" 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -f "$R/srv/ready" ] && break; sleep 0.1; done
	[ -f "$R/srv/ready" ] || fail "the fake OpenAI does not start"
	read -r SPORT CPORT < "$R/srv/ready"
	if [ "$SETUP" = plan ]; then
		$PY - "$R/srv/seed.json" "$SPORT" > "$H/VERANDA/.SYSTEM/ASK.CFG" <<'EOF2' || fail "the seed"
import json, sys
s = json.load(open(sys.argv[1]))
p = sys.argv[2]
sys.stdout.write('\r\n'.join(['server=plan', 'model=gpt-6.2-sol', 'host_id=urn:uuid:12345678-1234-4234-8234-123456789abc',
    'client_id=' + s['client_id'], 'expires=3600', 'm=gpt-6.2-sol GPT-6.2 Sol', 'notice=1',
    'api=127.0.0.1:' + p, 'auth=127.0.0.1:' + p, 'access=' + s['access'], 'refresh=' + s['refresh'], '']))
EOF2
	elif [ "$SETUP" = api ]; then
		printf 'server=api\r\nkey=sk-gate-0000-openai-dummy-key-for-tests-ABCD\r\napi=127.0.0.1:%s\r\nauth=127.0.0.1:%s\r\n' "$SPORT" "$SPORT" > "$H/VERANDA/.SYSTEM/ASK.CFG"
	else
		printf 'server=api\r\napi=127.0.0.1:%s\r\nauth=127.0.0.1:%s\r\n' "$SPORT" "$SPORT" > "$H/VERANDA/.SYSTEM/ASK.CFG"
	fi
	echo "q $SPORT 9 $PLAIN m=$MODE${TEXT:+ t=$TEXT}" > "$H/ASK.TST"
	cp "$OUT/k/VERANDA.PRG" "$OUT/k/VERANDA.SYS" "$H/"
	t0=$(date +%s)
	# (V677) writebig: the long answer at warp through the emulator's modem, 2 MB (at 512 KB Check of a
	# 12 KB program says "Not enough memory (RAM banks)": not this gate's matter); VB_BIG_MODEM=real:
	# through tests/zimreal.py in real time with the line damaged (gate ask's vbbig run does that, with
	# Veranda Ask alone: VeraBASIC's test player, tests/edit_play.s, counts the frames it is aside as
	# busy, and minutes of them as hung; so here the fake sends with no pauses: FAKE_PAUSES, FAKE_PACE 0)
	ZMODE= RAMK=
	[ "$K" = writebig ] && ZMODE=${VB_BIG_MODEM:-} && RAMK="-ram 2048"
	MODEM=$ZMODE ZIMREAL=${ZIMREAL_BIG---corrupt 0.003 --lose 0.002 --stallp 0.004 --stall 3500} \
		zim_uart "$R" "modem:baud=57600,log=$R/modem.log"
	(cd "$H" && SDL_VIDEODRIVER=dummy timeout -s INT $((600 * ZMUL)) "$EMU_NET" -rom "$ROM" -prg VERANDA.PRG -run \
		$WARP $RAMK -sound none -echo -dump V -uartclock 14.7456 -uart 9FE0 "$UART" \
		> "$R/console.txt" 2>&1) || true
	zim_end
	tr '\r' '\n' < "$R/console.txt" > "$R/log.txt"
	kill "$SRVPID" 2>/dev/null || true
	wait "$SRVPID" 2>/dev/null || true
	echo "      ($K: $(( $(date +%s) - t0 )) s)"
	[ -f "$H/dump.bin" ] && $PY "$SDK/tools/vram2png.py" --color "$H/dump.bin" "$OUT/$K.png" >/dev/null
	rm -f "$H"/*.RAW "$H/dump.bin"
	$PY tests/vbasic/ide_ai.py check "$K" "$R" || { grep -a "^IDE\|^CL\|^TASK\|^S:\|STANDIN\|^SHELL" "$R/log.txt" | tail -40; fail "vb_ai $K"; }
	n=$((n + 1))
done
echo "screenshots: $(ls "$OUT"/*.png 2>/dev/null | tr '\n' ' ')"
echo "GATE vb_ai: PASS ($n runs)"
