# Veranda Web, a Veranda application in C (DECISIONS V340-V343, V360-V365, V370-V378, V390-V397, V460-V469)
#   make        "Veranda Web.cvt" (Web.cvt), against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: tests/web_play.c (overlay 17), tests/web_pics.c (18) and tests/term_play.s linked in
#   make tables apps/web/tables.h made again from mktab.py
# OUT: where the results go (default here)
# main RAM: main.c, http.c, doc.c, model.c, tk.s, pdoor.s, crc32.s, the
# SDK's picvars.c and jpghdr.c's jfill, and vrnet (veranda.lib);
# overlay 1 (appBank) ui.c; overlay 2 html.c; overlay 3 inflate.s (INFL_EOF)
# (the SDK's src/pic) and (V410-V414) mpic.s; overlay 4 url.c; overlay 5 chrome.c;
# overlay 6 tags.c, ent.c; overlay 7 typekit.s (and its fonts, mktk.py's
# tkfont.s); overlay 8 lay.c; overlay 9 draw.c; overlay 10 nav.c; overlay
# 11 marks.c; (W4, V390-V393) overlay 12 pic.c; 13 quant.c and qpx.s; 14
# the SDK's jpghdr.c, gif.c and giflzw.s (its tables in VRAM: GIF_VRAM)
# with picgif.c and pnear.s; 15 its jpegcore.s and the JPEG sink; 16 its
# png.c and pngcore.s (inflate: overlay 3's), the PNG sink and picdraw.c;
# (V411) pkeep.s (lnkeep) in 14, the SDK's gzip.c and vrnetcmd.c in 15;
# overlays 17 and 18 the test's. (W5, V460-V469) entl.s, the entities'
# lookup, assembled three times beside ent.c's three tables (overlays 6,
# 14 and 11); meta.s (a <meta> refresh) in 4; ptext.c (the panels' words
# and pictures, data) in 11, the test build's 18. web.cfg: the SDK's
# app-c-ovl.cfg with the pictures' zero page.
SDK      ?= ../../build/sdk
OUT      ?= .
P        := $(SDK)/src/pic
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include -I . -I $(P) --asm-include-dir $(SDK)/include --asm-include-dir $(P)
SRC      := main.c http.c doc.c model.c ui.c html.c tags.c ent.c url.c ptext.c chrome.c lay.c draw.c nav.c marks.c ours.c status.c text.c \
	pic.c quant.c picgif.c picdraw.c
TEST_SRC ?= ../../tests/web_play.c ../../tests/web_pics.c ../../tests/term_play.s

all: $(OUT)/Web.cvt

OBJ      := iobuf.s tk.s pdoor.s pnear.s qpx.s mpic.s pkeep.s meta.s $(OUT)/entb.o $(OUT)/entc.o $(OUT)/entl.o $(OUT)/entlb.o $(OUT)/entlc.o $(OUT)/vrnetcmd.o $(OUT)/crc32.o $(OUT)/inflate.o $(OUT)/gzip.o $(OUT)/typekit.o \
	$(OUT)/gif.o $(OUT)/giflzw.o $(OUT)/jpghdr.o $(OUT)/jpegcore.o $(OUT)/jsink.o \
	$(OUT)/png.o $(OUT)/pngcore.o $(OUT)/psink.o
# (V461) the entities' second and third tables: ent.c built again for overlays 14 and 11
$(OUT)/entb.o: ent.c tables.h web.h
	$(CC65) -D ENT_B -c -o $@ ent.c
$(OUT)/entc.o: ent.c tables.h web.h
	$(CC65) -D ENT_C -c -o $@ ent.c
$(OUT)/entl.o: entl.s
	$(CC65) -c -o $@ entl.s
$(OUT)/entlb.o: entl.s
	$(CC65) --asm-define ENT_B -c -o $@ entl.s
$(OUT)/entlc.o: entl.s
	$(CC65) --asm-define ENT_C -c -o $@ entl.s
$(OUT)/crc32.o: $(P)/crc32.s
	$(CC65) -c -o $@ $<
$(OUT)/inflate.o: $(P)/inflate.s $(P)/pixsink.inc
	$(CC65) --asm-define INFL_OVL=3 --asm-define INFL_EOF --asm-define INFL_IOBSZ=256 -c -o $@ $<
$(OUT)/gzip.o: $(P)/gzip.c $(P)/pixsink.h picconf.h
	$(CC65) --code-name OVERLAY15 --rodata-name OVL15RO --bss-name OVL15BSS -c -o $@ $<
# (V410-V414) the modem's pictures: mpic.s beside inflate (overlay 3), the SDK's vrnetcmd.c (net_opencmd) in 15
$(OUT)/vrnetcmd.o: $(SDK)/src/vrnetcmd.c
	$(CC65) -I $(SDK)/src --code-name OVERLAY15 --rodata-name OVL15RO --bss-name OVL15BSS -c -o $@ $<
$(OUT)/tkfont.s: mktk.py ../../tools/mkfont.py
	python3 -I -B mktk.py $@
$(OUT)/typekit.o: typekit.s $(OUT)/tkfont.s
	$(CC65) --asm-include-dir $(OUT) -c -o $@ typekit.s
# (V390-V393) the SDK's decoders
$(OUT)/gif.o: $(P)/gif.c $(P)/pixsink.h picconf.h
	$(CC65) --code-name OVERLAY14 --rodata-name OVL14RO --bss-name OVL14BSS --data-name OVL14DATA -c -o $@ $<
$(OUT)/giflzw.o: $(P)/giflzw.s $(P)/pixsink.inc
	$(CC65) --asm-define GIF_VRAM --asm-define GIF_OVL=14 --asm-define PIC_ZPU -c -o $@ $<
$(OUT)/jpghdr.o: $(P)/jpghdr.c $(P)/jpeg.h $(P)/pixsink.h picconf.h
	$(CC65) --code-name OVERLAY14 --rodata-name OVL14RO --bss-name OVL14BSS -c -o $@ $<
$(OUT)/jpegcore.o: $(P)/jpegcore.s $(P)/pixsink.inc
	$(CC65) --asm-define JPG_OVL=15 --asm-define JPG_ZP2 --asm-define PIC_SLICE -c -o $@ $<
$(OUT)/jsink.o: psinks.s
	$(CC65) -c -o $@ $<
$(OUT)/png.o: $(P)/png.c $(P)/pixsink.h picconf.h
	$(CC65) -D PNG_ZTAB -D PNG_BG --code-name OVERLAY16 --rodata-name OVL16RO --bss-name OVL16BSS --data-name OVL16DATA \
		-c -o $@ $<
$(OUT)/pngcore.o: $(P)/pngcore.s $(P)/pixsink.inc
	$(CC65) --asm-define PNG_ZTAB --asm-define PNG_BG --asm-define PNG_ZPU --asm-define PNG_OVL=16 -c -o $@ $<
$(OUT)/psink.o: psinks.s
	$(CC65) --asm-define PSINK_PNG -c -o $@ $<

$(OUT)/web.bin: $(SRC) web.h html.h tables.h app.hdr web.cfg $(OBJ)
	$(CC65) $(CFLAGS) -C web.cfg -Wl -D,__STACKSIZE__=0x0200 -m $(OUT)/web.map -o $@ $(SRC) $(EXTRA) \
		$(OBJ) $(SDK)/lib/veranda.lib

$(OUT)/Web.cvt: $(OUT)/web.bin icon.pbm icon.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/web.bin $(OUT)/web.bin.1 $(OUT)/web.bin.2 \
		$(OUT)/web.bin.3 $(OUT)/web.bin.4 $(OUT)/web.bin.5 $(OUT)/web.bin.6 $(OUT)/web.bin.7 $(OUT)/web.bin.8 \
		$(OUT)/web.bin.9 $(OUT)/web.bin.10 $(OUT)/web.bin.11 $(OUT)/web.bin.12 $(OUT)/web.bin.13 $(OUT)/web.bin.14 \
		$(OUT)/web.bin.15 $(OUT)/web.bin.16 $(OVL17)

tables: mktab.py
	python3 -I -B mktab.py write

test:
	rm -f $(OUT)/web.bin
	$(MAKE) OUT=$(OUT) CFLAGS="-DWEB_TEST $(TESTFLAGS)" EXTRA="$(TEST_SRC)" OVL17='$(OUT)/web.bin.17 $(OUT)/web.bin.18' all

clean:
	rm -f *.o web.bin web.bin.* web.map Web.cvt tkfont.s

.PHONY: all test tables clean
