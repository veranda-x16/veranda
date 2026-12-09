# Veranda Radio, a Veranda application in C and assembly (DECISIONS V430-V439)
#   make        "Veranda Radio.cvt" (Radio.cvt), against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: tests/radio_play.c linked in (RD_TEST)
# OUT: where the results go (default here)
#
# main RAM: main.c, play.s, MooingLemur's Melodius MIDI engine (MIDI
# Player's copy, apps/midiplay/vendor/melodius: midi.s, math.s, assembled
# from there), ../sysui/sysui.c, vrnet (veranda.lib); overlay 1 (appBank):
# ui.c.
SDK      ?= ../../build/sdk
OUT      ?= .
STACK    ?= 0x600
MEL      := ../midiplay/vendor/melodius
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include -I $(SDK)/src --asm-include-dir $(SDK)/include --asm-define VRCS_OVL=2 \
            --asm-include-dir . --asm-include-dir ../midiplay --asm-include-dir $(MEL)
SRC      := main.c menus.c ui.c net.c http.c csnear.c $(SDK)/src/vrcs.s play.s $(MEL)/midi.s $(MEL)/math.s ../sysui/sysui.c
HDRS     := radio.h net.h ui.h ../midiplay/pics.h ../sysui/sysui.h app.hdr $(MEL)/x16.inc $(MEL)/audio.inc $(MEL)/macros.inc
TEST_SRC ?= ../../tests/radio_play.c

all: $(OUT)/Radio.cvt

$(OUT)/radio.bin: $(SRC) $(HDRS)
	$(CC65) $(CFLAGS) $(AFLAGS) -C $(SDK)/cfg/app-c-ovl.cfg -Wl -D,__STACKSIZE__=$(STACK) -m $(OUT)/radio.map -o $@ $(SRC) $(EXTRA) $(SDK)/lib/veranda.lib

$(OUT)/Radio.cvt: $(OUT)/radio.bin icon.pbm tile.txt icon.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/radio.bin $(OUT)/radio.bin.1 $(OUT)/radio.bin.2 $(OUT)/radio.bin.3 $(TESTOVL)

test:
	rm -f $(OUT)/radio.bin
	$(MAKE) OUT=$(OUT) CFLAGS="-DRD_TEST -DSYSUI_TEST $(TESTFLAGS)" AFLAGS="--asm-define RD_TEST" EXTRA="$(TEST_SRC)" TESTOVL=$(OUT)/radio.bin.4 all

clean:
	rm -f *.o ../sysui/*.o $(MEL)/*.o radio.bin radio.bin.* radio.map Radio.cvt

.PHONY: all test clean
