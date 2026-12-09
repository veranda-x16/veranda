# Veranda Gemini, a Veranda application in C (DECISIONS V118)
#   make        "Veranda Gemini.cvt" (Gemini.cvt) and the Wikipedia launcher
#               (Wikipedia.cvt, V128), against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: tests/gemini_play.c (overlay 8), gemini_pics.c (9) and tests/term_play.s linked in
#   make run    in the emulator (tools/vrun)
# OUT: where the results go (default here)
SDK      ?= ../../build/sdk
OUT      ?= .
STACK    ?= 0x0400
# (gate gemini measures its depth: "GE STACK")
PIC      := $(SDK)/src/pic
# (V300: the SDK's shared decoders, their overlays, the work area's default)
PICDEFS  := --asm-define PNG_OVL=5 --asm-define JPG_OVL=7 --asm-define JPG_ZP2=1 --asm-define PIC_SLICE=1
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include --asm-include-dir $(SDK)/include -I . -I $(PIC) --asm-include-dir $(PIC)
PICO     := $(OUT)/picvars.o $(OUT)/png.o $(OUT)/pngcore.o $(OUT)/jpghdr.o $(OUT)/jpegcore.o
SRC      := main.c net.c doc.c copy.s ui.c marks.c box.c rows.s url.c web.c wiki.c pic.c pngplan.c $(OUT)/png.o $(OUT)/pngcore.o pngtile.s picglue.c tool.c $(OUT)/jpghdr.o $(OUT)/jpegcore.o jpgtile.s $(OUT)/picvars.o
TEST_SRC ?= ../../tests/gemini_play.c ../../tests/gemini_pics.c ../../tests/term_play.s
# main RAM: main.c, net.c, doc.c, copy.s and vrnet (veranda.lib); overlay
# 1 (appBank) ui.c; overlay 2 marks.c, box.c, rows.s (a scroll's colours, V274); overlay 3 url.c;
# overlay 4 web.c (web pages, V124), wiki.c (Wikipedia, V128), pic.c and
# pngplan.c (pictures, V125);
# overlay 5 png.c and pngcore.s (the PNG decoder, V125: the SDK's src/pic
# since V300), pngtile.s (its sink: the 16 colours, the tiles) and
# picglue.c's first half (pic.c's calls);
# overlay 6 tool.c (the toolbar, from main RAM), the SDK's vrwin and
# vrscroll (the window's chrome, the scroll bar: V149; vrwin was in
# overlay 2);
# overlay 6 also jpghdr.c (the JPEG header, V192: the SDK's; its jfill in
# main RAM) and picglue.c's jpg_open_v;
# overlay 7 jpegcore.s (the JPEG decoder, V192: the SDK's) and jpgtile.s
# (its sink); main RAM also the SDK's picvars.c (the picture's numbers);
# overlays 8 and 9 the test's

all: $(OUT)/Gemini.cvt $(OUT)/Wikipedia.cvt

# the Wikipedia launcher (V128): a document of Veranda Gemini's for APPS
$(OUT)/Wikipedia.cvt: wiki.hdr wiki.pbm wikitile.txt
	python3 -I -B $(SDK)/tools/vpack.py -o $@ --doc wiki.hdr

# the window's chrome and the scroll bar (vrwin.h): the SDK's sources
# compiled into overlay 6 (vrwin's variables in main RAM: the kernel
# reads its texts with the font's bank mapped; vrscroll's there)
VRW      := $(OUT)/vrwin.o $(OUT)/vrscroll.o
$(OUT)/vrwin.o: $(SDK)/src/vrwin.c $(SDK)/include/vrwin.h
	$(CC65) --code-name OVERLAY6 -c -o $@ $<
$(OUT)/vrscroll.o: $(SDK)/src/vrscroll.c $(SDK)/include/vrwin.h
	$(CC65) --code-name OVERLAY6 --bss-name OVL6BSS -c -o $@ $<

# the SDK's shared decoders (src/pic, V300): png.c, pngcore.s in overlay 5;
# jpghdr.c in overlay 6 (jfill in main RAM); jpegcore.s in overlay 7
$(OUT)/picvars.o: $(PIC)/picvars.c $(PIC)/pixsink.h
	$(CC65) -c -o $@ $<
$(OUT)/png.o: $(PIC)/png.c $(PIC)/pixsink.h picconf.h gemini.h png.h
	$(CC65) $(CFLAGS) --code-name OVERLAY5 --rodata-name OVL5RO --bss-name OVL5BSS -c -o $@ $<
$(OUT)/pngcore.o: $(PIC)/pngcore.s $(PIC)/pixsink.inc
	$(CC65) $(CFLAGS) $(PICDEFS) -c -o $@ $<
$(OUT)/jpghdr.o: $(PIC)/jpghdr.c $(PIC)/jpeg.h $(PIC)/pixsink.h picconf.h gemini.h png.h
	$(CC65) $(CFLAGS) --code-name OVERLAY6 --rodata-name OVL6RO --bss-name OVL6BSS -c -o $@ $<
$(OUT)/jpegcore.o: $(PIC)/jpegcore.s $(PIC)/pixsink.inc
	$(CC65) $(CFLAGS) $(PICDEFS) -c -o $@ $<

$(OUT)/gemini.bin: $(SRC) gemini.h png.h picconf.h app.hdr $(VRW)
	$(CC65) $(CFLAGS) $(PICDEFS) -C $(SDK)/cfg/app-c-ovl.cfg -Wl -D,__STACKSIZE__=$(STACK) -m $(OUT)/gemini.map -o $@ $(SRC) $(EXTRA) $(VRW) $(SDK)/lib/veranda.lib

$(OUT)/Gemini.cvt: $(OUT)/gemini.bin icon.pbm tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/gemini.bin $(OUT)/gemini.bin.1 $(OUT)/gemini.bin.2 $(OUT)/gemini.bin.3 $(OUT)/gemini.bin.4 $(OUT)/gemini.bin.5 $(OUT)/gemini.bin.6 $(OUT)/gemini.bin.7 $(OVLT)

test:
	rm -f $(OUT)/gemini.bin $(PICO)
	$(MAKE) OUT=$(OUT) CFLAGS="-DGEMINI_TEST --asm-define GEMINI_TEST=1 --asm-define PNG_ROWSUM=1 $(TESTFLAGS)" EXTRA="$(TEST_SRC)" OVLT='$(OUT)/gemini.bin.8 $(OUT)/gemini.bin.9' all

run: $(OUT)/Gemini.cvt
	$(SDK)/tools/vrun $(OUT)/Gemini.cvt

clean:
	rm -f *.o gemini.bin gemini.bin.* gemini.map Gemini.cvt Wikipedia.cvt

.PHONY: all test run clean
