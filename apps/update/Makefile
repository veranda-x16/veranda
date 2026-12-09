# Veranda Update, a Veranda application in C (DECISIONS V130)
#   make        "Veranda Update.cvt" (Update.cvt), against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: tests/update_play.c, tests/sysui_test.c and tests/term_play.s linked in
#   make run    in the emulator (tools/vrun)
# OUT: where the results go (default here)
SDK      ?= ../../build/sdk
OUT      ?= .
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include -I $(SDK)/src/net --asm-include-dir $(SDK)/include -DHTTP_NUM=ui_num
PIC      := $(SDK)/src/pic
SRC      := main.c $(SDK)/src/net/vrhttp.c $(OUT)/crc32.o job.c man.c ui.c swap.c undo.c cfg.c $(OUT)/inflate.o pick.c ../sysui/sysui.c
TEST_SRC ?= ../../tests/update_play.c ../../tests/sysui_test.c ../../tests/term_play.s
# main RAM: main.c (with the overlays' wrappers), the SDK's vrhttp.c (V481:
# http.c until then; and src/net/vrcard.inc, files.inc's first part), crc32.s, vrnet and
# sysui (veranda.lib, sysui.c); overlay 1 (appBank, mapped for good):
# job.c; overlay 2: man.c, ui.c; overlay 3: swap.c (a string the kernel
# reads stays in main RAM or goes through K()); overlay 4 (V210):
# inflate.s, pick.c (V300: crc32.s and inflate.s are the SDK's, src/pic);
# overlay 5 (V280): undo.c (overlays 3 and 5 each with
# their own copy of files.inc); overlay 6 (V289): cfg.c; a C stack of 512 bytes (V210: gate update
# measures its deepest, UP CSTACK, under 100 bytes)

all: $(OUT)/Update.cvt

# CRC-32 and inflate: the SDK's shared decoders (src/pic, V300)
$(OUT)/crc32.o: $(PIC)/crc32.s
	$(CC65) -c -o $@ $<
$(OUT)/inflate.o: $(PIC)/inflate.s $(PIC)/pixsink.inc
	$(CC65) --asm-include-dir $(PIC) --asm-define INFL_OVL=4 -c -o $@ $<

$(OUT)/update.bin: $(SRC) up.h files.inc ../sysui/sysui.h app.hdr
	$(CC65) $(CFLAGS) -C $(SDK)/cfg/app-c-ovl.cfg -Wl -D,__STACKSIZE__=0x0200 -m $(OUT)/update.map -o $@ $(SRC) $(EXTRA) $(SDK)/lib/veranda.lib

$(OUT)/Update.cvt: $(OUT)/update.bin icon.pbm tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/update.bin $(OUT)/update.bin.1 $(OUT)/update.bin.2 $(OUT)/update.bin.3 $(OUT)/update.bin.4 $(OUT)/update.bin.5 $(OUT)/update.bin.6 $(OVLT)

test:
	rm -f $(OUT)/update.bin
	$(MAKE) OUT=$(OUT) CFLAGS="-DUP_TEST -DSYSUI_TEST $(TESTFLAGS)" EXTRA="$(TEST_SRC)" all

run: $(OUT)/Update.cvt
	$(SDK)/tools/vrun $(OUT)/Update.cvt

clean:
	rm -f *.o ../sysui/*.o update.bin update.bin.* update.map Update.cvt

.PHONY: all test run clean
