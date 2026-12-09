#!/bin/bash
# Gate update (DECISIONS V130): Veranda Update (apps/update) under ROM R49,
# through vrnet and the emulator's Zimodem back-end (-uart 9FE0 modem),
# against GitHub played on localhost (tests/update_fake.py: a 302 from the
# GitHub stand-in, 127.0.0.1, to another host, localhost, with a signed
# address of about 950 bytes; bodies with Content-Length and chunked) and
# the real PC source (tools/update_server.py on localhost). No real
# GitHub, no network. The program connects with ATCS (the modem's TLS):
# the emulator's modem makes that a plain TCP connection. The test build
# (tests/update_play.c) runs the steps of UPDATE.TST; every session's card
# is the same folder, so each starts where the one before left it.
#
#   tools/gate_update.sh        (OUT=... where the results go, default build/gate/update)
#
# EMU_NET: an x16emu with "-uart <addr> ... modem" whose modem knows ATCS
# (default ~/Projects/x16-emulator-modem/build/x16emu); R49: the ROM.
#
# 1. the kernel and the SDK; Veranda Update built against it (Update.cvt:
#    an application, class VerandaUpd, banked overlays, its tile) and its
#    test build; the sizes
# 2. host: (V198) mkdist's copy_dict: only SPELL.OVL of Write's DICT;
#    tests/test_mkrelease.py (the allowlist: no geoWrite, TopDesk or
#    geoChess file can enter a release; the manifest; update_server.py's
#    answers and its LAN-only rule); the fixtures (tests/check_update.py:
#    three builds of a made-up Veranda, A, B1, B2; releases A (its own
#    tag), B1 (tagged v1.0.1, as release.yml tags) and At (A on the Test
#    channel, tagged "test") by tools/mkrelease.py; the card at A with the
#    user's files). The stand-in serves each as GitHub would (V140):
#    latest/download 302 to the tag's download, then 302 to the asset
#    host; only the list's tag has assets; a pre-release is never latest
# 3. the sessions, on one card:
#      uptodate  release A: Check: "Up to date" (the list through both 302s)
#      chan      release At, the Test channel (UPDATE.CFG channel=test): Check asks
#                releases/download/test/UPDATE.LST, never .../latest/
#      crc       release B1, Paint.cvt's asset with a byte changed: Update
#                refused, the card unchanged
#      missing   release B1 without Veranda Gemini's asset (404): refused
#      drop      release B1, Gemini's connection closed half way: the card
#                unchanged, what was verified kept in .SYSTEM/UPD
#      resume    release B1: Check shows it kept; Update fetches the rest
#                (Alt+Tab half way through a file: fetched again), the
#                card at B1, the old files in .SYSTEM/OLD/<A>; screenshots
#                check.png (the list) and progress.png
#      undo      Undo last update: the card at A byte for byte
#      lan       the PC source, package B2 (system files, new files, a
#                doc-sample): the system files swapped last, Restart to finish
#      undo2     Undo: at A again, Restart to finish
#    (V198) Veranda Write's dictionaries (their own release, dict-1 of
#    veranda-x16/veranda-write, served beside release A; the card has an
#    older PL.DIC, as a package before V198 put there):
#      dcrc      UPDATE.REQ ("dict", "back Veranda Write") read and deleted
#                at the start, the dictionaries' list checked at once;
#                EN.DIC's asset with a byte changed: refused, the card
#                unchanged
#      dspace    Dictionaries for Write with 100 KB free (the test's
#                CalcBlksFree): refused before anything is fetched
#      dict      English chosen, Polish not: EN.DIC and EN.DIC.txt in
#                /VERANDA/DICT, the older PL.DIC as it was, Veranda's
#                UPDATE.LST unchanged; screenshots dict.png, dictdone.png
#      dundo     Undo: the card as it was
#      handoff   on a copy of the card with the real desktop, which
#                starts a stand-in (tests/dict_standin.c) as
#                /VERANDA/APPS/Veranda Write from a START.REQ; it writes
#                START.REQ and UPDATE.REQ as Write does and puts itself
#                aside; the shell starts Veranda Update from START.REQ;
#                English fetched; Quit brings the stand-in back
#    after each: the user's files (/DOCUMENTS, .SYSTEM's settings, an
#    application of the user's own, README.txt) checksummed against the start
#    (V210) the pack: B1's release has one (crc: its part and the file's
#    own corrupt; drop: its connection dropped; resume: from it, its
#    address refused once (expire 1) and its kept connection closed by
#    the server (keepmax 1)); missing runs on B1 without a pack
#    (B1p, as releases before V210)
# 4. (V210, first) the time of an update, on a card of its own: build T,
#    A with twelve programs of the sizes of twelve of 1.0.4's (616 KB,
#    bytes that deflate about 2:1) and a short help file, GitHub's header
#    lengths (realheaders): timing0 from a release without a pack,
#    timing with one; each reports the emulated X16's seconds, the
#    seconds before each file's first body byte, vrnet's XONs and
#    packets (UP TIME ...). The emulated modem answers an XON at once
#    and makes no TLS, so these are this side's and the line's times.
#    ONLY=timing: these two sessions only; ONLY=notiming: all but these;
#    ONLY=cuts: the power cuts only (5, below). (V213) MODEM=real: run()'s
#    sessions through tests/zimreal.py (tools/zimreal.inc.sh), in real time.
# 5. (V280-V284, after the fixtures) the power cuts, on a card of their
#    own with real system files, booted from its /VERANDA (the ROM starts
#    its AUTOBOOT.X16), the PC source: a cut in the applications' pass
#    (the next start asks; Finish), two updates in a row (one backup
#    left), a cut in Undo (the next start finishes it), a cut in a copy to
#    UP.TMP (Undo: the card byte for byte), a cut between the system
#    renames (the loader stops on the build stamp; RESCUE; Undo), a cut
#    after VERANDA.SYS (Finish), a file missing in UPD at the swap (said;
#    Quit asks, then BASIC; Undo), a full card. ONLY=cuts: these only.
# Screenshots: $OUT/check.png, progress.png, done.png, lan.png.
set -e
cd "$(dirname "$0")/.."
OUT=${OUT:-build/gate/update}
PY="python3 -I -B"
R49=${R49:-$HOME/Downloads/Release.R49.ROM.Image/rom.bin}
ROM=${ROM:-$R49}
EMU_NET=${EMU_NET:-$HOME/Projects/x16-emulator-modem/build/x16emu}
export CC65_HOME=${CC65_HOME:-$HOME/.local/share/cc65}
export PATH=$CC65_HOME/bin:$PATH

. tools/zimreal.inc.sh
ok() { echo "ok    $*"; }
fail() { echo "FAIL  $*"; exit 1; }

[ -f "$ROM" ] || fail "no ROM at $ROM"
"$EMU_NET" -h 2>&1 | grep -q -- "modem\[:<options>\]" || fail "$EMU_NET has no -uart modem back-end (the emulator's modem branch)"
grep -q -a "plain TCP here: no TLS" "$EMU_NET" || fail "$EMU_NET's modem has no ATCS (the modem branch from 1db040b on)"
rm -rf "$OUT"
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
$PY tools/apigen.py api/veranda.api build/gen >/dev/null || fail "the API table"
$PY tools/kbuild.py >/dev/null || fail "the kernel does not build"
tools/mksdk.sh "$OUT/sdk" >/dev/null || fail "the SDK does not install"
SDK=$(cd "$OUT/sdk" && pwd)

# 1. the application, its test build, the test desktop
A=$OUT/app
mkdir -p "$A/rel" "$A/test"
make -s -C apps/update all SDK="$SDK" OUT="$A/rel" > "$A/rel.log" 2>&1 || { cat "$A/rel.log"; fail "apps/update does not build"; }
make -s -C apps/update test SDK="$SDK" OUT="$A/test" > "$A/test.log" 2>&1 || { cat "$A/test.log"; fail "apps/update's test build"; }
$PY - "$A/rel" "$A/test" <<'EOF' || fail "the sizes"
import re, sys
def sizes(d):
    m = open(d + '/update.map').read()
    seg = {g[0]: int(g[3], 16) for g in re.findall(r'^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})', m, re.M)}
    end = max(int(g[1], 16) for g in re.findall(r'^(CODE|RODATA|DATA|BSS)\s+[0-9A-F]{6}\s+([0-9A-F]{6})', m, re.M))
    o = [sum(seg.get(s % n, 0) for s in ('OVERLAY%d', 'OVL%dRO', 'OVL%dDATA', 'OVL%dBSS')) for n in (1, 2, 3, 4, 5, 6)]
    return end, o
end, o = sizes(sys.argv[1])
tend, to = sizes(sys.argv[2])
cvt = len(open(sys.argv[1] + '/Update.cvt', 'rb').read())
print('ok    the sizes: Update.cvt %d bytes; main RAM $0801-$%04X (%d bytes; the C stack, 512 bytes below $8800: %d free; '
      'the test build to $%04X, %d free); overlay 1 (Check, Update) %d bytes (%d spare; the test build %d), overlay 2 '
      '(the list, the window) %d (%d spare; %d), overlay 3 (the swap) %d (%d spare; %d), overlay 4 (V210: inflate) %d '
      '(%d spare below its ring at $B800; %d), overlay 5 (V280: the question after a cut, Undo) %d (%d spare; %d), '
      'overlay 6 (V289: the settings, a request, the speed) %d (%d spare; %d); RAM banks: '
      'the overlays 6, the list 2, a text 1, the CRC table 1, vrnet 2 while the modem is on: 12'
      % (cvt, end, end - 0x801, 0x8600 - end - 1, tend, 0x8600 - tend - 1, o[0], 8192 - o[0], 8192 - to[0], o[1],
         8192 - o[1], 8192 - to[1], o[2], 8192 - o[2], 8192 - to[2], o[3], 6144 - o[3], 6144 - to[3], o[4],
         8192 - o[4], 8192 - to[4], o[5], 8192 - o[5], 8192 - to[5]))
if end >= 0x8600 or tend >= 0x8600 or max(o[:3] + to[:3] + o[4:] + to[4:]) > 8192 or max(o[3], to[3]) > 6144:
    sys.exit('FAIL  out of room')
EOF
$PY "$SDK/tools/vpack.py" --list "$A/rel/Update.cvt" > "$A/list.txt" || fail "vpack --list"
grep -q "^class *VerandaUpd *V1.0" "$A/list.txt" && grep -q "^tile *green" "$A/list.txt" || { cat "$A/list.txt"; fail "Update.cvt: its class or its tile"; }
ca65 --cpu 65C02 -I "$SDK/include" -o "$A/desk.o" tests/term_desk.s || fail "tests/term_desk.s"
ld65 -C "$SDK/cfg/app.cfg" -o "$A/desk.bin" "$A/desk.o" || fail "the test desktop does not link"
printf 'name = SHELL\nclass = TermDesk\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$A/desk.hdr"
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$A/SHELL.cvt" "$A/desk.hdr" "$A/desk.bin" >/dev/null || fail "vpack the test desktop"
ok "Veranda Update builds against the installed SDK (Update.cvt: class VerandaUpd, its green tile; and its test build)"

# 2. host
echo "== host: the release's allowlist, the manifest, the PC's update server"
mkdir -p "$OUT/host"
$PY tests/test_mkrelease.py "$OUT/host" || fail "tests/test_mkrelease.py"
TMPDIR="$OUT" tests/test_tocard.sh "$OUT/tocard" | grep "^ok\|^FAIL\|^TEST" || fail "tests/test_tocard.sh"
tests/test_publish.sh "$OUT/publish" > "$OUT/publish.log" 2>&1 || { tail -20 "$OUT/publish.log"; fail "tests/test_publish.sh"; }
grep "^ok\|^TEST" "$OUT/publish.log"
# (V198) mkdist's copy_dict (the function itself, from tools/mkdist.sh): of
# a Write build's DICT (as a build before W61 filled it) only SPELL.OVL
# goes into the package
T=$OUT/copydict
mkdir -p "$T/src" "$T/pkg"
for f in SPELL.OVL PL.DIC PL.DIC.txt EN.DIC EN.DIC.txt; do echo "$f" > "$T/src/$f"; done
(V=$T/pkg; eval "$(sed -n '/^copy_dict() {/,/^}/p' tools/mkdist.sh)"; copy_dict "$T/src") || fail "mkdist's copy_dict"
[ "$(ls "$T/pkg/DICT" | tr '\n' ' ')" = "SPELL.OVL " ] || fail "mkdist's copy_dict put $(ls "$T/pkg/DICT" | tr '\n' ' ')in the package"
ok "mkdist: of a Write build's DICT only SPELL.OVL goes into the package; the dictionaries and their licences do not (V198)"
FX=$OUT/fx
$PY tests/check_update.py fixture "$FX" "$A/SHELL.cvt" || fail "the fixtures"
CARD=$OUT/card
cp -r "$FX/card0" "$CARD"

# the GitHub stand-in: $1 its folder, $2 the release, $3 the JSON's rest; sets GPORT
fake() {
	mkdir -p "$1"
	rm -f "$1/ready"
	printf '{"repo": "veranda-x16/veranda", "release": "%s"%s}\n' "$2" "$3" > "$1/fake.json"
	$PY tests/update_fake.py "$1" > "$1/server.log" 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -f "$1/ready" ] && break; sleep 0.1; done
	[ -f "$1/ready" ] || fail "the GitHub stand-in does not start"
	read -r GPORT _ < "$1/ready"
}
lan() {
	mkdir -p "$1"
	rm -f "$1/ready"
	$PY tools/update_server.py "$2" --port 0 --bind 127.0.0.1 --ready "$1/ready" > "$1/server.log" 2>&1 &
	SRVPID=$!
	for _ in $(seq 50); do [ -f "$1/ready" ] && break; sleep 0.1; done
	[ -f "$1/ready" ] || fail "update_server.py does not start"
	read -r GPORT < "$1/ready"
}
server_end() {
	kill "$SRVPID" 2>/dev/null || true
	wait "$SRVPID" 2>/dev/null || true
}
# a session: $1 its name, $2 the steps, $3 UPDATE.CFG's text; the card's
# folder is the emulator's host folder
run() {
	local s=$1 steps=$2 R=$OUT/$1
	mkdir -p "$R" "$CARD/VERANDA/.SYSTEM"
	printf '%b' "$3" > "$CARD/VERANDA/.SYSTEM/UPDATE.CFG"
	cp "$A/test/Update.cvt" "$CARD/AUTOSTART.cvt"
	cp build/VERANDA.PRG build/VERANDA.SYS "$CARD/"
	echo "run $steps" > "$CARD/UPDATE.TST"
	rm -f "$CARD"/*.RAW "$CARD/dump.bin"
	local t0=$(date +%s.%N)
	zim_uart "$R" "modem:baud=57600,log=$R/modem.log"
	(cd "$CARD" && SDL_VIDEODRIVER=dummy timeout -s INT "$((900 * ZMUL))" "$EMU_NET" -rom "$ROM" -prg VERANDA.PRG -run \
		$WARP -sound none -echo -dump V -uartclock 14.7456 -uart 9FE0 "$UART" \
		> "$R/console.txt" 2>&1) || true
	zim_end
	tr '\r' '\n' < "$R/console.txt" > "$R/log.txt"
	echo "      ($s: $(python3 -c "import time; print('%.1f' % (time.time() - $t0))") s)"
	for f in "$CARD"/*.RAW; do
		[ -f "$f" ] && mv "$f" "$R/"
	done
	[ -f "$CARD/dump.bin" ] && mv "$CARD/dump.bin" "$R/"
	rm -f "$CARD/AUTOSTART.cvt" "$CARD/UPDATE.TST" "$CARD/VERANDA.PRG" "$CARD/VERANDA.SYS"
	grep -a -q "UP END" "$R/log.txt" || { grep -a "^UP\|^BOX" "$R/log.txt" | tail -30; fail "$s: the session did not end"; }
}
# (no repo=: the default, veranda-x16/veranda, the only one the stand-in
# answers; GHOLD: a card that saved the repository before, sandlbn/veranda-x16,
# which Veranda Update reads as the new one: DECISIONS V139)
GH='source=github\r\ngithub=127.0.0.1:%s\r\n'
GHOLD='source=github\r\nrepo=sandlbn/veranda-x16\r\ngithub=127.0.0.1:%s\r\n'

# (V280-V284) the power cuts, on a card of their own with real system files
# (the build's VERANDA.PRG, AUTOBOOT.X16, VERANDA.SYS, RBOOT, RESCUE), booted
# from its own /VERANDA as BOOT does (Veranda Update's test build its
# AUTOSTART there), updated from the PC source: P1 to P2 (the loader and
# the kernel of another build stamp, RBOOT, an application, a help file of
# a long name that only a copy moves, Veranda Update itself), P3 after P2.
# (The new files are put in UPD first, as fetched and verified, so that
# Check fetches only the list: these sessions are about the swap, and an
# overloaded host can drop a byte of the emulated UART in a long fetch.)
# A cut: the test build stops dead at the n-th step of a kind (cut:Kn: UP
# CUT) and the emulator is killed there, as a power cut
echo "== (V280) power cuts: during the applications' pass, during a copy to UP.TMP, between the system files' renames (RESCUE), during Undo; two updates in a row; a file missing at the swap; a full card"
PC=$OUT/cut
P1=$PC/pkgP1
P2=$PC/pkgP2
P3=$PC/pkgP3
rm -rf "$PC"
mkdir -p "$PC"
cp -r "$FX/pkgA" "$P1"
rm -f "$P1/VERANDA/APPS/geoWrite.cvt" "$P1/VERANDA/UPDATE.LST"
cp build/VERANDA.PRG build/VERANDA.SYS build/RBOOT build/RESCUE "$P1/VERANDA/"
cp build/VERANDA.PRG "$P1/VERANDA/AUTOBOOT.X16"
LONG="VERANDA/HELP/Veranda manual 4 - Music games and BASIC.txt"
$PY - "$P1" "$P2" "$P3" "$LONG" <<'EOF' || fail "the cut sessions' packages"
import os, random, shutil, sys
p1, p2, p3, long = sys.argv[1:5]
def rnd(seed, n):
    r = random.Random(seed)
    return bytes(r.getrandbits(8) for _ in range(n))
def put(pkg, path, b):
    f = os.path.join(pkg, *path.split('/'))
    os.makedirs(os.path.dirname(f), exist_ok=True)
    open(f, 'wb').write(b)
def get(pkg, path):
    return open(os.path.join(pkg, *path.split('/')), 'rb').read()
put(p1, long, rnd('long1', 3000))
put(p1, 'VERANDA/APPS/Veranda Update.cvt', rnd('upd1', 2500))
def stamped(src, dst, x):
    """src with the build stamp (VERANDA.SYS's header, VERANDA.PRG's last two bytes) another build's"""
    sys_ = bytearray(get(src, 'VERANDA/VERANDA.SYS'))
    prg = bytearray(get(src, 'VERANDA/VERANDA.PRG'))
    assert sys_[0:2] == prg[-2:], 'the build stamp of VERANDA.SYS is not VERANDA.PRG\'s'
    for b in (sys_, ):
        b[0] ^= x
        b[1] ^= x
    prg[-2] ^= x
    prg[-1] ^= x
    shutil.rmtree(dst, ignore_errors=True)
    shutil.copytree(src, dst)
    if os.path.exists(os.path.join(dst, 'VERANDA', 'UPDATE.LST')):
        os.remove(os.path.join(dst, 'VERANDA', 'UPDATE.LST'))
    put(dst, 'VERANDA/VERANDA.SYS', bytes(sys_))
    put(dst, 'VERANDA/VERANDA.PRG', bytes(prg))
    put(dst, 'VERANDA/AUTOBOOT.X16', bytes(prg))
stamped(p1, p2, 0x5A)
put(p2, 'VERANDA/RBOOT', get(p1, 'VERANDA/RBOOT') + b'\0')
put(p2, 'VERANDA/APPS/Graphics/Paint.cvt', rnd('paintP2', 12000))
put(p2, long, rnd('long2', 3100))
put(p2, 'VERANDA/APPS/Veranda Update.cvt', rnd('upd2', 2600))
stamped(p2, p3, 0x33)
put(p3, 'VERANDA/APPS/Graphics/Paint.cvt', rnd('paintP3', 12100))
EOF
$PY tools/mkmanifest.py "$P1" --build p1p1p1p --date 2026-11-01 --note "P1" > /dev/null || fail "mkmanifest P1"
$PY tools/mkmanifest.py "$P2" --build p2p2p2p --date 2026-11-02 --note "P2" > /dev/null || fail "mkmanifest P2"
$PY tools/mkmanifest.py "$P3" --build p3p3p3p --date 2026-11-03 --note "P3" > /dev/null || fail "mkmanifest P3"
CP0=$PC/card0
cp -r "$FX/card0" "$CP0"
rm -rf "$CP0/VERANDA/.SYSTEM/OLD" "$CP0/VERANDA/.SYSTEM/UPD"
cp -r "$P1/VERANDA" "$P1/PC" "$CP0/"
$PY tests/check_update.py snap "$CP0" "$PC/p1.json"
CC=$PC/card
# a session on the card booted from its /VERANDA: $1 the name, $2 the steps,
# $3 the program (AUTOBOOT.X16 or RESCUE), $4 a line that ends it (the
# emulator killed when the console has it), $5 the PC source's port
runp() {
	local s=$1 R=$PC/$1 t=0
	mkdir -p "$R"
	: > "$R/console.txt"
	printf 'source=pc\r\nrepo=veranda-x16/veranda\r\npc=127.0.0.1:%s\r\n' "${5:-1}" > "$CC/VERANDA/.SYSTEM/UPDATE.CFG"
	cp "$A/test/Update.cvt" "$CC/VERANDA/AUTOSTART.cvt"
	echo "run $2" > "$CC/UPDATE.TST"
	# (RESCUE from the card's top, as a user types it at READY.: the ROM
	# starts the AUTOBOOT.X16 of the folder it starts in by itself)
	local d=$CC/VERANDA prg=$3
	[ "$3" = RESCUE ] && d=$CC && prg=VERANDA/RESCUE
	(cd "$d" && SDL_VIDEODRIVER=dummy exec stdbuf -oL "$EMU_NET" -fsroot "$CC" -rom "$ROM" -prg "$prg" -run \
		-warp -sound none -echo -uartclock 14.7456 -uart 9FE0 "modem:baud=57600,log=$R/modem.log" > "$R/console.txt" 2>&1) &
	local pid=$!
	while kill -0 $pid 2>/dev/null && [ $t -lt 600 ]; do
		tr '\r' '\n' < "$R/console.txt" | grep -a -q -- "$4" && break
		sleep 0.5
		t=$((t + 1))
	done
	kill -9 $pid 2>/dev/null || true
	wait $pid 2>/dev/null || true
	tr '\r' '\n' < "$R/console.txt" > "$R/log.txt"
	rm -f "$CC/VERANDA/AUTOSTART.cvt" "$CC/UPDATE.TST" "$CC/dump.bin" "$CC/VERANDA/dump.bin" "$CC"/*.RAW "$CC/VERANDA"/*.RAW
	grep -a -q -- "$4" "$R/log.txt" || { grep -a "^UP\|^BOX\|BUILD\|PUT BACK\|READY" "$R/log.txt" | tail -20; fail "$s: no \"$4\" (${t} half seconds)"; }
}
plog() { grep -a -q -- "$2" "$PC/$1/log.txt" || { grep -a "^UP\|^BOX" "$PC/$1/log.txt" | tail -20; fail "$1: no \"$2\" in the log"; }; }
nolog() { ! grep -a -q -- "$2" "$PC/$1/log.txt" || fail "$1: \"$2\" in the log"; }
same() { $PY tests/check_update.py same "$CC" "$PC/p1.json" "$@" || fail "$1"; }
oldonly() {
	local got
	got=$(cd "$CC/VERANDA/.SYSTEM/OLD" && ls | tr '\n' ' ')
	[ "$got" = "LAST.UPD $1 " ] || fail "$2: .SYSTEM/OLD holds $got, not only $1"
	[ -n "$3" ] || [ ! -e "$CC/VERANDA/.SYSTEM/UPD" ] || fail "$2: .SYSTEM/UPD left behind"
}
fresh() { rm -rf "$CC"; cp -r "$CP0" "$CC"; }
lan "$PC/srv2" "$P2"
G2=$GPORT
S2=$SRVPID
lan "$PC/srv3" "$P3"
G3=$GPORT
S3=$SRVPID

# 1. a cut in the applications' pass (the second step); the card still
# starts (no system file touched); the next start asks: Finish
fresh
$PY tests/check_update.py stage "$CC" "$P2"
runp cuta "cut:a2 check update" AUTOBOOT.X16 "UP CUT" $G2
runp cuta2 "" AUTOBOOT.X16 "UP END" $G2
plog cuta2 "BOX An update is not finished"
plog cuta2 "UP DONE p2p2p2p"
plog cuta2 "UP RESTART"
same "a cut in the applications' pass, then Finish" "$P2"
oldonly p1p1p1p "cuta2"
ok "a cut in the applications' pass: the card starts, Veranda Update asks to finish or undo before anything else; Finish puts the rest in place (the system files' new build stamp read back)"
# 2. two updates in a row: one backup left, P2's; then Undo: back to P2
$PY tests/check_update.py stage "$CC" "$P3"
runp twice "check update" AUTOBOOT.X16 "UP END" $G3
plog twice "UP DONE p3p3p3p"
oldonly p2p2p2p "twice"
ok "two updates in a row: P1's backup deleted when P3's update ended well, only OLD/p2p2p2p left"
# 3. a cut in Undo (P3 back to P2): the next start finishes the Undo
runp cutu "cut:u2 undo" AUTOBOOT.X16 "UP CUT" $G3
runp cutu2 "" AUTOBOOT.X16 "UP END" $G3
plog cutu2 "BOX An undo was cut short."
plog cutu2 "UP UNDONE p2p2p2p"
$PY - "$CC" "$P2" <<'EOF' || fail "cutu2: the card is not at P2"
import os, sys, zlib
sys.path.insert(0, 'tools')
import mkmanifest
card, pkg = sys.argv[1:3]
_, ents = mkmanifest.parse(open(os.path.join(pkg, 'VERANDA', 'UPDATE.LST'), encoding='latin-1').read())
for e in ents:
    if e['kind'] == 'doc-sample':
        continue
    b = open(os.path.join(card, *e['path'].split('/')), 'rb').read()
    if (len(b), zlib.crc32(b) & 0xFFFFFFFF) != (e['size'], e['crc']):
        sys.exit('FAIL  cutu2: %s is not P2\'s' % e['path'])
EOF
[ ! -e "$CC/VERANDA/.SYSTEM/OLD/p2p2p2p" ] || fail "cutu2: OLD/p2p2p2p left behind"
ok "a cut during Undo: the next start asks to finish the Undo, and the card is back at P2, every file of its list"
# (V285) an older build (P1 offered to a card at P2): the question says so
# (answered Cancel: nothing changes)
lan "$PC/srv1" "$P1"
runp older "check no update" AUTOBOOT.X16 "UP END" $GPORT
server_end
plog older "BOX2 This build is older than the one installed."
plog older "Veranda restarts at the end"
nolog older "UP SWAP START"
ok "an older build than the card's: the question before Update says so (and that Veranda restarts); Cancel: nothing changed"

# 4. a cut during a copy to UP.TMP (the long help file, which no rename
# command can move); the next start: Cancel (Finish), OK (Undo): the card
# as it was, byte for byte
fresh
$PY tests/check_update.py stage "$CC" "$P2"
runp cutt "cut:t2 check update" AUTOBOOT.X16 "UP CUT" $G2
ls "$CC/VERANDA/.SYSTEM/OLD/p1p1p1p/UP.TMP" > /dev/null 2>&1 || fail "cutt: the cut was not in a copy to OLD's UP.TMP"
runp cutt2 "nos:1" AUTOBOOT.X16 "UP END" $G2
plog cutt2 "BOX Undo the update instead?"
plog cutt2 "UP UNDONE p1p1p1p"
same "a cut during a copy to UP.TMP, then Undo"
[ ! -e "$CC/VERANDA/.SYSTEM/OLD/p1p1p1p" ] && [ ! -e "$CC/VERANDA/.SYSTEM/UPD" ] || fail "cutt2: OLD or UPD left behind"
ok "a cut during a copy to UP.TMP: the half copy never had a real name; Undo puts the card back as it was"

# (V291) the loader's stamp check either way: a VERANDA.SYS whose header is
# below the loader's stamp (its low byte, or its high byte with the low the
# same) or above it is refused (the check's carry came from its compares,
# so a header below the stamp started the kernel; cuts2 caught it only when
# the two builds' stamps happened to compare that way)
for k in lo- hi- lo+; do
	LS=$PC/stamp$k
	rm -rf "$LS"
	mkdir -p "$LS/VERANDA"
	cp build/VERANDA.PRG "$LS/VERANDA/"
	$PY -c '
import sys
b = bytearray(open(sys.argv[1], "rb").read())
i = 0 if sys.argv[3][:2] == "lo" else 1
b[i] = (b[i] + (1 if sys.argv[3][2] == "+" else -1)) & 0xFF
open(sys.argv[2], "wb").write(bytes(b))
' build/VERANDA.SYS "$LS/VERANDA/VERANDA.SYS" $k || fail "the stamp check's VERANDA.SYS"
	(cd "$LS/VERANDA" && SDL_VIDEODRIVER=dummy exec timeout 30 "$EMU_NET" -fsroot "$LS" -rom "$ROM" -prg VERANDA.PRG -run \
		-warp -sound none -echo > "$LS/console.txt" 2>&1) &
	lp=$!
	t=0
	while kill -0 $lp 2>/dev/null && [ $t -lt 50 ]; do
		tr '\r' '\n' < "$LS/console.txt" | grep -a -q "NOT OF ONE BUILD" && break
		sleep 0.5
		t=$((t + 1))
	done
	kill -9 $lp 2>/dev/null || true
	wait $lp 2>/dev/null || true
	tr '\r' '\n' < "$LS/console.txt" | grep -a -q "NOT OF ONE BUILD" || fail "the loader started a VERANDA.SYS of another build stamp ($k)"
	rm -rf "$LS"
done
ok "the loader refuses a VERANDA.SYS of another build stamp, its header below or above the loader's (V291)"

# 5. a cut between the system files' renames (AUTOBOOT.X16 and VERANDA.PRG
# of P2 in place, VERANDA.SYS still P1's): the loader says the two are not
# of one build and does not start the kernel; RESCUE puts the system files
# back; then Veranda starts, Undo: the card as it was
fresh
$PY tests/check_update.py stage "$CC" "$P2"
runp cuts "cut:s3 check update" AUTOBOOT.X16 "UP CUT" $G2
runp cuts2 "" AUTOBOOT.X16 "NOT OF ONE BUILD" $G2
nolog cuts2 "BOX "
runp rescue "" RESCUE "PUT BACK FROM" $G2
plog rescue "AUTOBOOT.X16: PUT BACK."
plog rescue "VERANDA.PRG: PUT BACK."
for f in VERANDA.PRG AUTOBOOT.X16 VERANDA.SYS RBOOT SHELL.cvt; do
	cmp -s "$CC/VERANDA/$f" "$P1/VERANDA/$f" || fail "rescue: $f is not P1's"
done
runp cuts3 "nos:1" AUTOBOOT.X16 "UP END" $G2
plog cuts3 "UP UNDONE p1p1p1p"
same "a cut between the system renames, RESCUE, then Undo"
ok "a cut between the system files' renames: the loader stops and points at RESCUE; RESCUE (ROM BASIC) puts the five back; Veranda starts; Undo: the card as it was, byte for byte"

# 6. a cut after VERANDA.SYS (loader and kernel of P2, RBOOT P1's): the card
# starts; Finish
fresh
$PY tests/check_update.py stage "$CC" "$P2"
runp cuts6 "cut:s6 check update" AUTOBOOT.X16 "UP CUT" $G2
runp cuts7 "" AUTOBOOT.X16 "UP END" $G2
plog cuts7 "UP DONE p2p2p2p"
same "a cut after VERANDA.SYS, then Finish" "$P2"
oldonly p1p1p1p "cuts7"
ok "a cut later in the system files' renames: the card starts with the new loader and kernel; Finish puts the rest in place"

# 7. a file missing at the swap (Veranda Update's own, gone from UPD after
# a cut): Finish stops before Update itself and says so, nothing lost;
# Undo: the card as it was
fresh
$PY tests/check_update.py stage "$CC" "$P2"
runp cutm "cut:a1 check update" AUTOBOOT.X16 "UP CUT" $G2
up=$($PY -c "import zlib,sys; print('%08x.bin' % (zlib.crc32(open(sys.argv[1],'rb').read()) & 0xffffffff))" "$P2/VERANDA/APPS/Veranda Update.cvt")
[ -f "$CC/VERANDA/.SYSTEM/UPD/$up" ] || fail "cutm: no $up in UPD"
rm "$CC/VERANDA/.SYSTEM/UPD/$up"
# (nos:6: Finish at the start; then Quit asks again: Cancel, Cancel: to
# BASIC, not to a desktop that may not match the kernel)
runp cutm2 "nos:6 quit" AUTOBOOT.X16 "UP QUIT TO BASIC" $G2
plog cutm2 "UP MISSING VERANDA/APPS/Veranda Update.cvt"
plog cutm2 "BOX Some files could not be put in place."
nolog cutm2 "UP DONE"
cmp -s "$CC/VERANDA/APPS/Veranda Update.cvt" "$P1/VERANDA/APPS/Veranda Update.cvt" || fail "cutm2: Veranda Update.cvt is not P1's"
runp cutm3 "nos:1" AUTOBOOT.X16 "UP END" $G2
plog cutm3 "UP UNDONE p1p1p1p"
same "a file missing at the swap, then Undo"
ok "a file missing in UPD at the swap: the step fails, the card's file stays, the window says some files could not be put in place (no \"Updated\"); Quit then asks to finish or undo, and declined goes to BASIC; Undo: the card as it was"

# 8. a full card: refused before anything is fetched
fresh
runp full "check free:1 update" AUTOBOOT.X16 "UP END" $G2
plog full "UP NOROOM"
same "a full card"
[ ! -e "$CC/VERANDA/.SYSTEM/OLD" ] || fail "full: a backup made"
ok "a full card: refused before anything is fetched, the card as it was"
kill "$S2" "$S3" 2>/dev/null || true
wait "$S2" "$S3" 2>/dev/null || true
if [ "$ONLY" = cuts ]; then echo "GATE update: the power cuts only (ONLY=cuts)"; exit 0; fi

echo "== (V210) the time of an update: build T (twelve programs and a help file more, 616 KB) through the emulated modem at 57600, GitHub's headers as long as its own; a release without a pack (as before V210), then with one"
CARD0=$CARD
for s in $( [ "$ONLY" = notiming ] || echo timing0 timing ); do  # (ONLY=notiming: the rest only)
	CARD=$OUT/card_t
	rm -rf "$CARD"
	cp -r "$FX/card0" "$CARD"
	fake "$OUT/$s/srv" "$FX/$( [ $s = timing ] && echo relT || echo relTp )" ", \"realheaders\": true"
	run $s "check update" "$(printf "$GH" "$GPORT")"
	server_end
	$PY tests/check_update.py check $s "$FX" "$CARD" "$OUT/$s/log.txt" "$OUT/$s/srv/requests.log" || { grep -a "^UP\|^BOX" "$OUT/$s/log.txt" | tail -30; fail "$s"; }
	rm -rf "$CARD"
done
CARD=$CARD0
if [ "$ONLY" = timing ]; then echo "GATE update: the timing session only (ONLY=timing)"; exit 0; fi

echo "== the sessions (one card): up to date, a CRC mismatch, a missing file, a dropped connection, resumed, undo, the PC source, undo"
for s in uptodate crc missing drop resume undo; do
	case $s in
	uptodate) fake "$OUT/$s/srv" "$FX/relA" ""; steps="check" ;;
	crc) fake "$OUT/$s/srv" "$FX/relB1" ', "corrupt": ["'$($PY -c "import zlib,sys; print('%08x.bin' % (zlib.crc32(open(sys.argv[1],'rb').read()) & 0xffffffff))" "$FX/pkgB1/VERANDA/APPS/Graphics/Paint.cvt")'"]'; steps="check update" ;;
	missing) fake "$OUT/$s/srv" "$FX/relB1p" ', "missing": ["'$($PY -c "import zlib,sys; print('%08x.bin' % (zlib.crc32(open(sys.argv[1],'rb').read()) & 0xffffffff))" "$FX/pkgB1/VERANDA/APPS/Internet/Veranda Gemini.cvt")'"]'; steps="check update" ;;
	drop) fake "$OUT/$s/srv" "$FX/relB1" ', "drop": ["'$($PY -c "import zlib,sys; print('%08x.bin' % (zlib.crc32(open(sys.argv[1],'rb').read()) & 0xffffffff))" "$FX/pkgB1/VERANDA/APPS/Internet/Veranda Gemini.cvt")'"]'; steps="check update" ;;
	resume) fake "$OUT/$s/srv" "$FX/relB1" ", \"expire\": 1, \"keepmax\": 1"; steps="check snap:CK aside:8 prog:20 update snap:DN" ;;
	undo) fake "$OUT/$s/srv" "$FX/relB1" ""; steps="undo" ;;
	esac
	g=$GH
	case $s in crc | missing) g=$GHOLD ;; esac
	run $s "$steps" "$(printf "$g" "$GPORT")"
	server_end
	$PY tests/check_update.py check $s "$FX" "$CARD" "$OUT/$s/log.txt" "$OUT/$s/srv/requests.log" || { grep -a "^UP\|^BOX" "$OUT/$s/log.txt" | tail -30; fail "$s"; }
done
s=chan
fake "$OUT/$s/srv" "$FX/relAt" ""
run $s "check" "$(printf "$GH" "$GPORT")channel=test\r\n"
server_end
$PY tests/check_update.py check $s "$FX" "$CARD" "$OUT/$s/log.txt" "$OUT/$s/srv/requests.log" || { grep -a "^UP\|^BOX" "$OUT/$s/log.txt" | tail -30; fail "$s"; }
s=lan
# (V283) two backups an older Update left (it never deleted the one before):
# the next update that ends well deletes every OLD/<build> but its own
for b in 0ld0001 0ld0002; do
	mkdir -p "$CARD/VERANDA/.SYSTEM/OLD/$b"
	printf 'VERANDA-UNDO 1\nfrom %s\nto x\nR VERANDA/APPS/Graphics/Paint.cvt\n' "$b" > "$CARD/VERANDA/.SYSTEM/OLD/$b/UNDO.LST"
	echo old > "$CARD/VERANDA/.SYSTEM/OLD/$b/Paint.cvt"
	echo old > "$CARD/VERANDA/.SYSTEM/OLD/$b/Veranda manual 4 - Music games and BASIC.txt"
done
lan "$OUT/$s/srv" "$FX/pkgB2"
# (V289: a file of the user's made at a new file's path after Check: backed up, not deleted)
run $s "check mk:Wikipedia.cvt update snap:LAN" "source=pc\r\nrepo=veranda-x16/veranda\r\npc=127.0.0.1:$GPORT\r\n"
server_end
$PY tests/check_update.py check $s "$FX" "$CARD" "$OUT/$s/log.txt" "$OUT/$s/srv/none.log" || { grep -a "^UP\|^BOX" "$OUT/$s/log.txt" | tail -30; fail "$s"; }
grep -q "UPDATE.LST" "$OUT/$s/srv/server.log" || fail "lan: update_server.py logged no request"
s=undo2
run $s "undo" "source=pc\r\nrepo=veranda-x16/veranda\r\npc=127.0.0.1:1\r\n"
[ "$(cat "$CARD/VERANDA/APPS/Internet/Wikipedia.cvt" 2>/dev/null)" = MINE ] || fail "undo2: the user's Wikipedia.cvt (made after Check) not put back"
rm "$CARD/VERANDA/APPS/Internet/Wikipedia.cvt"
$PY tests/check_update.py check $s "$FX" "$CARD" "$OUT/$s/log.txt" "$OUT/$s/none.log" || { grep -a "^UP\|^BOX" "$OUT/$s/log.txt" | tail -30; fail "$s"; }

echo "== (V198) Veranda Write's dictionaries: requested, a CRC mismatch, no room, English chosen, undo, the hand-off"
REQ='dict\r\nback Veranda Write\r\n'
DREPO=', "repos": {"veranda-x16/veranda-write": "'$FX/relD'"}'
for s in dcrc dspace dict dundo; do
	case $s in
	dcrc) printf "$REQ" > "$CARD/VERANDA/.SYSTEM/UPDATE.REQ"; fake "$OUT/$s/srv" "$FX/relA" "$DREPO"', "corrupt": ["EN.DIC"]'; steps="update" ;;
	dspace) fake "$OUT/$s/srv" "$FX/relA" "$DREPO"; steps="dict free:100 update" ;;
	dict) fake "$OUT/$s/srv" "$FX/relA" "$DREPO"; steps="dict snap:DCK nos:2 update snap:DDN" ;;
	dundo) fake "$OUT/$s/srv" "$FX/relA" "$DREPO"; steps="undo" ;;
	esac
	run $s "$steps" "$(printf "$GH" "$GPORT")"
	server_end
	$PY tests/check_update.py check $s "$FX" "$CARD" "$OUT/$s/log.txt" "$OUT/$s/srv/requests.log" || { grep -a "^UP\|^BOX" "$OUT/$s/log.txt" | tail -30; fail "$s"; }
done
# the hand-off: the real shell (from a copy of shell/), the stand-in, on a copy of the card
s=handoff
R=$OUT/$s
mkdir -p "$R"
cp -r shell "$R/shell"
rm -f "$R/shell"/*.cvt "$R/shell"/*.bin "$R/shell"/*.map "$R/shell"/*.o
make -s -C "$R/shell" SDK="$SDK" > "$R/shell.log" 2>&1 || { tail "$R/shell.log"; fail "handoff: the shell does not build"; }
printf 'name = Veranda Write\nclass = DictStandIn\nmode = 640x480\napi = 6\nicon = %s\n' "$SDK/template/c/icon.pbm" > "$R/standin.hdr"
cl65 -t none --cpu 65C02 -O -I "$SDK/include" -C "$SDK/cfg/app-c.cfg" -o "$R/standin.bin" tests/dict_standin.c "$SDK/lib/veranda.lib" \
	> "$R/standin.log" 2>&1 || { cat "$R/standin.log"; fail "handoff: the stand-in does not build"; }
$PY "$SDK/tools/vpack.py" --load 0x0801 -o "$R/standin.cvt" "$R/standin.hdr" "$R/standin.bin" >/dev/null || fail "vpack the stand-in"
H=$OUT/card_h
cp -r "$CARD" "$H"
cp "$R/shell/SHELL.cvt" "$H/VERANDA/SHELL.cvt"
cp "$A/test/Update.cvt" "$H/VERANDA/APPS/Veranda Update.cvt"
cp "$R/standin.cvt" "$H/VERANDA/APPS/Veranda Write.cvt"
# (the desktop starts the stand-in from a START.REQ too: a program put
# aside is known by the name it was started by, as Write is by the shell)
printf '/VERANDA/APPS/Veranda Write\r\n' > "$H/VERANDA/.SYSTEM/START.REQ"
: > "$H/VERANDA/.SYSTEM/LAYOUT.LOG"
: > "$H/VERANDA/.SYSTEM/FOLDERS.LOG"
fake "$R/srv2" "$FX/relA" "$DREPO"
printf '%b' "$(printf "$GH" "$GPORT")" > "$H/VERANDA/.SYSTEM/UPDATE.CFG"
echo "run nos:2 update quit" > "$H/UPDATE.TST"
cp build/VERANDA.PRG build/VERANDA.SYS "$H/"
(cd "$H" && SDL_VIDEODRIVER=dummy timeout -s INT 180 "$EMU_NET" -rom "$ROM" -prg VERANDA.PRG -run \
	-warp -sound none -echo -dump V -uartclock 14.7456 -uart 9FE0 "modem:baud=57600,log=$R/modem.log" \
	> "$R/console.txt" 2>&1) || true
tr '\r' '\n' < "$R/console.txt" > "$R/log.txt"
server_end
# (the card's own files back as they were, for the check: the shell, Update, the stand-in, the test's)
cp "$CARD/VERANDA/SHELL.cvt" "$H/VERANDA/SHELL.cvt"
rm -f "$H/VERANDA/APPS/Veranda Update.cvt" "$H/VERANDA/APPS/Veranda Write.cvt" "$H/UPDATE.TST" "$H/VERANDA.PRG" "$H/VERANDA.SYS" "$H/dump.bin"
for f in $(cd "$H/VERANDA/.SYSTEM" && ls -A); do
	[ -e "$CARD/VERANDA/.SYSTEM/$f" ] || case $f in OLD | UPD | START.REQ | UPDATE.REQ) ;; *) rm -rf "${H:?}/VERANDA/.SYSTEM/$f" ;; esac
done
$PY tests/check_update.py check $s "$FX" "$H" "$R/log.txt" "$R/srv2/requests.log" || { grep -a "^UP\|^BOX\|^STANDIN\|^SHELL" "$R/log.txt" | tail -30; fail "$s"; }
grep -q "SECURE" "$OUT/resume/modem.log" || fail "resume: the modem's log has no ATCS connection"

$PY tests/ftp_shot.py "$OUT/resume/CK.RAW" "$OUT/check.png" || fail "check.png"
$PY tests/ftp_shot.py "$OUT/resume/PROG.RAW" "$OUT/progress.png" || fail "progress.png"
$PY tests/ftp_shot.py "$OUT/resume/DN.RAW" "$OUT/done.png" || fail "done.png"
$PY tests/ftp_shot.py "$OUT/lan/LAN.RAW" "$OUT/lan.png" || fail "lan.png"
$PY tests/ftp_shot.py "$OUT/dict/DCK.RAW" "$OUT/dict.png" || fail "dict.png"
$PY tests/ftp_shot.py "$OUT/dict/DDN.RAW" "$OUT/dictdone.png" || fail "dictdone.png"
rm -f "$OUT"/*/dump.bin
echo "screenshots: $OUT/check.png progress.png done.png lan.png dict.png dictdone.png"
echo "GATE update: PASS"
