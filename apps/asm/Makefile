# Veranda Asm, the assembler: a Veranda application in C (DECISIONS V750-V759)
#   make        "Veranda Asm.cvt" (Asm.cvt), against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: tests/asm_play.c in overlay 12 (the session: ASM.TST)
#   make host   the PC's build of the same core (asmhost: the gate runs it beside ca65)
#   make run    in the emulator (tools/vrun)
# OUT: where the results go (default here)
#
# Main RAM: the core (core.c, expr.c, lex.c, sym.c, mem.c) and x16.c;
# overlay 1 dir.c (the directives), 2 ui.c and sysui's code (appBank),
# 3 the SDK's Open dialog, 4 the SDK's window chrome and hand.c, 5 pack.c,
# 6 icons.c,
# 7 expr.c and lex.c, 8-10 the built-in symbols (mkbuiltin.py from the SDK's
# veranda.inc and x16hw.inc), 11 the SDK's macros.inc, 12 (the test
# build) tests/asm_play.c.
SDK      ?= ../../build/sdk
OUT      ?= .
.DEFAULT_GOAL := all
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include --asm-include-dir $(SDK)/include
CORE     := core.c expr.c lex.c sym.c mem.c
HDRS     := as.h core.h optab.h x16.h
TEST_SRC ?= ../../tests/asm_play.c

all: $(OUT)/Asm.cvt

# the core, static locals where nothing recurses (expr.c does)
$(OUT)/core.o $(OUT)/lex.o $(OUT)/sym.o $(OUT)/mem.o: $(OUT)/%.o: %.c $(HDRS)
	$(CC65) $(CFLAGS) -Cl -c -o $@ $<
$(OUT)/expr.o: expr.c $(HDRS)
	$(CC65) $(CFLAGS) -c -o $@ $<
$(OUT)/dir.o: dir.c $(HDRS)
	$(CC65) $(CFLAGS) -Cl -c -o $@ $<
$(OUT)/getraw.o: getraw.s
	ca65 --cpu 65C02 -o $@ $<
$(OUT)/x16.o: x16.c $(HDRS)
	$(CC65) $(CFLAGS) -c -o $@ $<
$(OUT)/ui.o: ui.c $(HDRS) ../sysui/sysui.h
	$(CC65) $(CFLAGS) -c -o $@ $<
$(OUT)/pack.o: pack.c $(HDRS) $(OUT)/deficon.h
	$(CC65) $(CFLAGS) -I $(OUT) -c -o $@ $<
$(OUT)/hand.o: hand.c $(HDRS)
	$(CC65) $(CFLAGS) -c -o $@ $<
$(OUT)/icons.o: icons.c $(HDRS)
	$(CC65) $(CFLAGS) -Cl -c -o $@ $<
# sysui's code in overlay 2 (its texts and variables in main RAM); the
# window's chrome through x16.c's w_vr_win (vrwin is overlay 4)
$(OUT)/sysui.o: ../sysui/sysui.c ../sysui/sysui.h
	$(CC65) $(CFLAGS) --code-name OVERLAY2 -Dvr_win=w_vr_win -Dvr_win_status=w_vr_win_status -c -o $@ $<
$(OUT)/vrchoose.o: $(SDK)/src/vrchoose.c $(SDK)/include/vrchoose.h
	$(CC65) --code-name OVERLAY3 --rodata-name OVL3RO -c -o $@ $<
$(OUT)/vrwin.o: $(SDK)/src/vrwin.c $(SDK)/include/vrwin.h
	$(CC65) --code-name OVERLAY4 -c -o $@ $<
$(OUT)/asm_play.o: $(TEST_SRC) $(HDRS)
	$(CC65) $(CFLAGS) -c -o $@ $(TEST_SRC)

$(OUT)/deficon.h: $(SDK)/tools/vicon.py
	python3 -I -B $(SDK)/tools/vicon.py --default $(OUT)/deficon.bin
	python3 -I -B -c "import sys; d=open(sys.argv[1],'rb').read(); open(sys.argv[2],'w').write(','.join('0x%02X' % b for b in d) + '\n')" $(OUT)/deficon.bin $@

# the built-in symbols (3 records) and macros.inc's text (0-terminated)
$(OUT)/builtin.1: mkbuiltin.py $(SDK)/include/veranda.inc $(SDK)/include/x16hw.inc
	python3 -I -B mkbuiltin.py $(SDK)/include/veranda.inc $(SDK)/include/x16hw.inc $(OUT)/builtin
$(OUT)/macros.bin: $(SDK)/include/macros.inc
	python3 -I -B -c "import sys; d=open(sys.argv[1],'rb').read() + b'\0'; assert len(d) <= 8191, 'macros.inc too long'; open(sys.argv[2],'wb').write(d)" $< $@

OBJS     := $(addprefix $(OUT)/,core.o getraw.o expr.o lex.o sym.o mem.o x16.o dir.o ui.o sysui.o vrchoose.o vrwin.o hand.o pack.o icons.o)

$(OUT)/asm.bin: $(OBJS) $(EXTRA) app.hdr
	cl65 -t none -C $(SDK)/cfg/app-c-ovl.cfg -Wl -D,__STACKSIZE__=0x0400 -m $(OUT)/asm.map -o $@ $(OBJS) $(EXTRA) $(SDK)/lib/veranda.lib

$(OUT)/Asm.cvt: $(OUT)/asm.bin $(OUT)/builtin.1 $(OUT)/macros.bin icon.pbm icon.txt tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/asm.bin $(OUT)/asm.bin.1 $(OUT)/asm.bin.2 \
	    $(OUT)/asm.bin.3 $(OUT)/asm.bin.4 $(OUT)/asm.bin.5 $(OUT)/asm.bin.6 $(OUT)/asm.bin.7 $(OUT)/builtin.1 $(OUT)/builtin.2 \
	    $(OUT)/builtin.3 $(OUT)/macros.bin $(OVL12)
	cp $@ "$(OUT)/Veranda Asm.cvt"

test:
	rm -f $(OUT)/asm.bin $(OUT)/*.o
	$(MAKE) OUT=$(OUT) CFLAGS="-DASM_TEST $(TESTFLAGS)" EXTRA="$(OUT)/asm_play.o" OVL12=$(OUT)/asm.bin.12 all

# the PC's build (gcc): the same core, host.c for its files
host: $(OUT)/asmhost
$(OUT)/asmhost: $(CORE) dir.c host.c $(HDRS)
	$(HOSTCC) -O2 -o $@ $(CORE) dir.c host.c
HOSTCC   ?= cc

run: $(OUT)/Asm.cvt
	$(SDK)/tools/vrun $(OUT)/Asm.cvt

clean:
	rm -f *.o asm.bin asm.bin.* asm.map builtin.* macros.bin deficon.* asmhost Asm.cvt "Veranda Asm.cvt"

.PHONY: all test host run clean
