# Veranda Maps, a Veranda application in C and assembly (DECISIONS V440-V449)
#   make        Maps.cvt, against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: tests/maps_play.c linked in (MAPS_TEST: a
#               scripted session, each step's screen written to a file;
#               tools/gate_maps.sh)
# OUT: where the results go (default here)
# Main RAM: main.c, view.c, conv.c, io.s, sink.s, the SDK's picvars.c and
# crc32.s, vrnet (veranda.lib); overlay 1 ui.c; 2 net.c; 3 geo.c; 6 set.c;
# 4 cache.c and search.c; 5 the SDK's png.c and pngcore.s (the X16's own decoder, its
# window over the canvas: PIC_WORK $02800) with pglue.c; 7 the test's.
SDK      ?= ../../build/sdk
OUT      ?= .
P        := $(SDK)/src/pic
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include -I $(SDK)/src -I . -I $(P) --asm-include-dir $(SDK)/include --asm-include-dir $(P)
TEST_SRC ?= ../../tests/maps_play.c ../../tests/term_play.s
PW       := -D PIC_WORK=0x02800UL -D PIC_WORKSZ=0x9600u
PWA      := --asm-define PIC_WORK=0x02800 --asm-define PIC_WORKSZ=0x9600
SRC      := main.c view.c conv.c ui.c net.c geo.c set.c cache.c search.c csnear.c pglue.c io.s sink.s $(P)/picvars.c $(P)/crc32.s

all: $(OUT)/Maps.cvt

$(OUT)/maps.bin: $(SRC) maps.h picconf.h geotab.h app.hdr $(P)/png.c $(P)/pngcore.s $(P)/pixsink.h $(P)/pixsink.inc
	rm -rf $(OUT)/obj; mkdir -p $(OUT)/obj
	for f in $(SRC) $(EXTRA); do $(CC65) $(CFLAGS) $(PW) -c -o $(OUT)/obj/$$(basename $$f).o $$f || exit 1; done
	$(CC65) $(CFLAGS) $(PW) -D PNG_PAL256 --code-name OVERLAY5 --rodata-name OVL5RO --bss-name OVL5BSS --data-name OVL5DATA \
		-c -o $(OUT)/obj/png.c.o $(P)/png.c
	$(CC65) $(PWA) --asm-define PNG_OVL=5 -c -o $(OUT)/obj/pngcore.s.o $(P)/pngcore.s
	$(CC65) -C $(SDK)/cfg/app-c-ovl.cfg -Wl -D,__STACKSIZE__=0x300 -m $(OUT)/maps.map -o $@ \
		$(OUT)/obj/*.o $(SDK)/lib/veranda.lib

$(OUT)/Maps.cvt: $(OUT)/maps.bin icon.pbm icon.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/maps.bin $(OUT)/maps.bin.1 \
		$(OUT)/maps.bin.2 $(OUT)/maps.bin.3 $(OUT)/maps.bin.4 $(OUT)/maps.bin.5 $(OUT)/maps.bin.6 $(OVLT)

test:
	rm -rf $(OUT)/maps.bin $(OUT)/obj
	$(MAKE) OUT=$(OUT) CFLAGS="-DMAPS_TEST $(TESTFLAGS)" EXTRA="$(TEST_SRC)" OVLT='$(OUT)/maps.bin.7' all

clean:
	rm -rf obj maps.bin maps.bin.* maps.map Maps.cvt

.PHONY: all test clean
