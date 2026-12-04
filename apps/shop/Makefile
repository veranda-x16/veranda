# Veranda Shop, a Veranda application in C (DECISIONS V480-V489)
#   make        "Veranda Shop.cvt" (Shop.cvt), against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: tests/shop_play.c, tests/sysui_test.c and tests/term_play.s linked in
#   make run    in the emulator (tools/vrun)
# OUT: where the results go (default here)
SDK      ?= ../../build/sdk
OUT      ?= .
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include -I $(SDK)/src/net --asm-include-dir $(SDK)/include -DHTTP_NUM=ui_num
PIC      := $(SDK)/src/pic
SRC      := main.c $(SDK)/src/net/vrhttp.c $(OUT)/crc32.o job.c cat.c ui.c swap.c ../sysui/sysui.c
TEST_SRC ?= ../../tests/shop_play.c ../../tests/sysui_test.c ../../tests/term_play.s
# main RAM: main.c (the overlays' wrappers, the tables' banks, the menus),
# the SDK's vrhttp.c (HTTP on vrnet, Veranda Update's: V481) and
# src/pic/crc32.s, vrnet and sysui (veranda.lib, sysui.c); overlay 1
# (appBank, mapped for good): job.c; overlay 2: cat.c; overlay 3: ui.c;
# overlay 4: swap.c with the SDK's src/net/vrcard.inc (Veranda Update's
# file calls: V481); a C stack of 512 bytes

all: $(OUT)/Shop.cvt

$(OUT)/crc32.o: $(PIC)/crc32.s
	$(CC65) -c -o $@ $<

$(OUT)/shop.bin: $(SRC) shop.h ../sysui/sysui.h app.hdr $(SDK)/src/net/vrcard.inc
	$(CC65) $(CFLAGS) -C $(SDK)/cfg/app-c-ovl.cfg -Wl -D,__STACKSIZE__=0x0200 -m $(OUT)/shop.map -o $@ $(SRC) $(EXTRA) $(SDK)/lib/veranda.lib

$(OUT)/Shop.cvt: $(OUT)/shop.bin icon.pbm tile.txt icon.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/shop.bin $(OUT)/shop.bin.1 $(OUT)/shop.bin.2 $(OUT)/shop.bin.3 $(OUT)/shop.bin.4

test:
	rm -f $(OUT)/shop.bin
	$(MAKE) OUT=$(OUT) CFLAGS="-DSHOP_TEST -DSYSUI_TEST $(TESTFLAGS)" EXTRA="$(TEST_SRC)" all

run: $(OUT)/Shop.cvt
	$(SDK)/tools/vrun $(OUT)/Shop.cvt

clean:
	rm -f *.o ../sysui/*.o shop.bin shop.bin.* shop.map Shop.cvt crc32.o

.PHONY: all test run clean
