# Veranda PDF, a Veranda application in C: the text of PDF files
# (DECISIONS V550-V559, stage 2 V580-V589, stage 3 V591-V599)
#   make        "Veranda PDF.cvt" (as PDF.cvt), against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: tests/pdf_play.c linked in (PDF_TEST: it opens
#               the files PDFTEST.LST names and writes their text; tools/gate_pdf.sh)
#   make host   pdfhost, the same parser on the PC (cc, zlib): its text, page by
#               page (pdfhost -t, -T: the contents)
#   make run    in the emulator (tools/vrun)
# OUT: where the results go (default here)
#
# Main RAM: plat.c (the file, the banks, inflate's door, the doors), walk.c
# and tstr.s (the tokenizer, a string's bytes), lex.c's bytes (lex_feed:
# the content streams); overlay 1 (appBank) ui.c, disp.c; 2 the Open box
# (vrchoose); 3 inflate (the SDK's inflate.s, its tables in the same bank
# at $B400); 4 obj.c (a page, the area's streams, object streams); 5
# font.c with its tables (enc.h, mkenc.py); 6 lex.c's operators (lex_feed,
# the bytes, in main RAM); 7 the test's code; 8 cmap.c (ToUnicode, Type0
# fonts); 9 filt.c (ASCII85, ASCIIHex, LZW, RunLength, the predictors, the
# decryption's steps); 10 doc.c (the cross-reference tables and streams,
# the repair, the page tree); 11 crypt.c and crypta.s (the security
# handler: MD5, RC4, AES-128); 12 outl.c (the contents); 13 alert.c and
# the SDK's vralert (a refusal's box, the pages last read: PDF.PAGES).
SDK      ?= ../../build/sdk
OUT      ?= .
CC       ?= cc
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include --asm-include-dir $(SDK)/include
PIC      := $(SDK)/src/pic
TEST_SRC ?= ../../tests/pdf_play.c ../../tests/term_play.s

all: $(OUT)/PDF.cvt

$(OUT)/alerticon.c: icon.txt
	python3 -I -B $(SDK)/tools/vicon.py --alert icon.txt $@

enc.h: mkenc.py
	python3 -I -B mkenc.py $@

$(OUT)/vrchoose.o: $(SDK)/src/vrchoose.c $(SDK)/include/vrchoose.h
	$(CC65) --code-name OVERLAY2 -c -o $@ $<

$(OUT)/vralert.o: $(SDK)/src/vralert.c $(SDK)/include/vralert.h
	$(CC65) --code-name OVERLAY13 --rodata-name OVL13RO -c -o $@ $<

$(OUT)/inflate.o: $(PIC)/inflate.s $(PIC)/pixsink.inc
	$(CC65) --asm-include-dir $(PIC) --asm-define INFL_OVL=3 --asm-define INFL_IOBSZ=256 --asm-define INFL_EOF -c -o $@ $<

SRC := plat.c disp.c walk.c lex.c ui.c obj.c font.c cmap.c filt.c doc.c crypt.c outl.c alert.c tstr.s crypta.s

$(OUT)/pdf.bin: $(SRC) pdf.h ui.h enc.h app.hdr $(OUT)/alerticon.c $(OUT)/vrchoose.o $(OUT)/vralert.o $(OUT)/inflate.o
	rm -f $(OUT)/pdf.bin.*
	$(CC65) $(CFLAGS) -Wl -D,__STACKSIZE__=0x0300 -C $(SDK)/cfg/app-c-ovl.cfg -m $(OUT)/pdf.map -o $@ \
	    $(SRC) $(OUT)/alerticon.c $(EXTRA) $(OUT)/vrchoose.o $(OUT)/vralert.o $(OUT)/inflate.o $(SDK)/lib/veranda.lib

$(OUT)/PDF.cvt: $(OUT)/pdf.bin icon.pbm tile.txt icon.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/pdf.bin \
	    $$(for i in 1 2 3 4 5 6 7 8 9 10 11 12 13; do [ -f $(OUT)/pdf.bin.$$i ] && echo $(OUT)/pdf.bin.$$i; done)

test:
	rm -f $(OUT)/pdf.bin
	$(MAKE) OUT=$(OUT) CFLAGS="-DPDF_TEST $(TESTFLAGS)" EXTRA="$(TEST_SRC)" all

host: $(OUT)/pdfhost
HOSTSRC := host.c walk.c doc.c obj.c font.c cmap.c filt.c lex.c crypt.c outl.c
$(OUT)/pdfhost: $(HOSTSRC) pdf.h enc.h $(SDK)/src/vrcsnear.c
	$(CC) -O2 -DPDF_HOST -D__fastcall__= -I $(SDK)/include -o $@ $(HOSTSRC) $(SDK)/src/vrcsnear.c -lz

run: $(OUT)/PDF.cvt
	$(SDK)/tools/vrun $(OUT)/PDF.cvt

clean:
	rm -f *.o pdf.bin pdf.bin.* pdf.map PDF.cvt alerticon.c pdfhost

.PHONY: all test host run clean
