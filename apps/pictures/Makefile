# Veranda Pictures, a Veranda application in C and assembly (DECISIONS V310)
#   make        Pictures.cvt, against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: tests/pictures_play.c linked in (PICS_TEST:
#               a scripted session, each step's screen written to a file;
#               tools/gate_pictures.sh)
# OUT: where the results go (default here)
# Main RAM: the program, pics.s and sinks.s (the sinks), the SDK's shared
# decoders' parts that map banks (src/pic: giflzw.s, picscale.c and
# picscale.s, picvars.c; jpghdr.c's jfill); the Open dialog (vrchoose) in
# overlay 1, quant.c and qasm.s in 2, bmp.c and bmprow.s in 3, gif.c in 4,
# jpghdr.c in 5, jpegcore.s in 6 (the MCUs) and 7 (the rows), png.c and
# pngcore.s in 8, inflate.s in 9 (V324; what they call in main RAM maps
# its banks and puts theirs back; gif.c's and jpghdr.c's DATA, what main
# RAM's parts read, in main RAM: no --data-name). The zero page:
# pictures.cfg's (the decoders share it). The objects go to OUT.
SDK      ?= ../../build/sdk
OUT      ?= .
P        := $(SDK)/src/pic
CC65     := cl65 -t none --cpu 65C02 -O -D PIC_CROP -I $(SDK)/include -I . -I $(P) --asm-include-dir $(SDK)/include --asm-include-dir $(P)
TEST_SRC ?= ../../tests/pictures_play.c
SRC      := main.c ui.c files.c anim.c strip.c wall.c wallasm.s pics.s sinks.s qc.s fb.s $(P)/picscale.c $(P)/picvars.c
# (V324) the work areas in VRAM: JPEG's MCU rows in sprite slots 2-7 and the
# save-under room ($17C00-$1EBFF, nothing over the picture while it opens),
# PNG's window and row over the canvas ($02800-$0FFFF: the picture hidden
# while it opens)
JW       := -D PIC_WORK=0x17C00UL -D PIC_WORKSZ=0x7000u
JWA      := --asm-define PIC_WORK=0x17C00 --asm-define PIC_WORKSZ=0x7000
PW       := -D PIC_WORK=0x02800UL -D PIC_WORKSZ=0xD800u
PWA      := --asm-define PIC_WORK=0x02800 --asm-define PIC_WORKSZ=0xD800
JD       := -D JPG_SCALED -D JPG_FASTHUF -D JPG_EXIF -D JPG_CROP -D JPG_PROG -D JPG_INFO
JDA      := --asm-define JPG_CROP --asm-define JPG_PROG --asm-define JPG_SCALED --asm-define JPG_FASTHUF --asm-define JPG_ZPU --asm-define PIC_SLICE
ND       := -D PNG_ZTAB -D PNG_ADAM7 -D PNG_BG
NDA      := --asm-define PNG_ZTAB --asm-define PNG_ADAM7 --asm-define PNG_BG --asm-define PNG_ZPU
VRF      := $(OUT)/vrchoose.o
# (V645) the SDK's saving routines (vrsave.h) in overlay 11 with files.c, their data in main RAM
SAVEO    := $(OUT)/vrask.o
SAVEA    := $(OUT)/vrcommit.o

all: $(OUT)/Pictures.cvt

$(VRF): $(SDK)/src/vrchoose.c $(SDK)/include/vrchoose.h
	$(CC65) --code-name OVERLAY1 --rodata-name OVL1RO -c -o $@ $<

$(SAVEO): $(OUT)/%.o: $(SDK)/src/%.c $(SDK)/include/vrsave.h
	$(CC65) --code-name OVERLAY11 -c -o $@ $<

$(SAVEA): $(SDK)/src/vrcommit.s
	ca65 --cpu 65C02 -I $(SDK)/include -D VRC_OVL=11 -o $@ $<

DEC      := $(P)/bmp.c $(P)/bmprow.s $(P)/gif.c $(P)/giflzw.s $(P)/picscale.s $(P)/jpghdr.c $(P)/jpegcore.s $(P)/jpeg.h \
	$(P)/png.c $(P)/pngcore.s $(P)/inflate.s $(P)/pixsink.h $(P)/pixsink.inc

$(OUT)/pictures.bin: $(SRC) quant.c qasm.s $(DEC) pictures.h picconf.h pictures.cfg bars.h app.hdr $(VRF) $(SAVEO) $(SAVEA)
	rm -rf $(OUT)/obj; mkdir -p $(OUT)/obj
	for f in $(SRC) $(EXTRA); do $(CC65) $(CFLAGS) -c -o $(OUT)/obj/$$(basename $$f).o $$f || exit 1; done
	$(CC65) $(CFLAGS) --code-name OVERLAY2 --rodata-name OVL2RO --bss-name OVL2BSS --data-name OVL2DATA \
		-c -o $(OUT)/obj/quant.c.o quant.c
	$(CC65) -c -o $(OUT)/obj/qasm.s.o qasm.s
	$(CC65) $(CFLAGS) --code-name OVERLAY3 --rodata-name OVL3RO --bss-name OVL3BSS --data-name OVL3DATA \
		-c -o $(OUT)/obj/bmp.c.o $(P)/bmp.c
	$(CC65) --asm-define BMP_OVL=3 --asm-define PIC_ZP2 -c -o $(OUT)/obj/bmprow.s.o $(P)/bmprow.s
	$(CC65) --asm-define PIC_ZPU -c -o $(OUT)/obj/picscale.s.o $(P)/picscale.s
	$(CC65) $(CFLAGS) -D GIF_ANIM --code-name OVERLAY4 --rodata-name OVL4RO --bss-name OVL4BSS \
		-c -o $(OUT)/obj/gif.c.o $(P)/gif.c
	$(CC65) --asm-define PIC_ZPU --asm-define PIC_LZWKEEP --asm-define GIF_ANIM -c -o $(OUT)/obj/giflzw.s.o $(P)/giflzw.s
	$(CC65) $(CFLAGS) $(JD) $(JW) --code-name OVERLAY5 --rodata-name OVL5RO --bss-name OVL5BSS \
		-c -o $(OUT)/obj/jpghdr.c.o $(P)/jpghdr.c
	$(CC65) $(JDA) $(JWA) --asm-define JPG_OVL=6 --asm-define JPG_ROVL=7 -c -o $(OUT)/obj/jpegcore.s.o $(P)/jpegcore.s
	$(CC65) $(CFLAGS) $(ND) $(PW) --code-name OVERLAY8 --rodata-name OVL8RO --bss-name OVL8BSS --data-name OVL8DATA \
		-c -o $(OUT)/obj/png.c.o $(P)/png.c
	$(CC65) $(NDA) $(PWA) --asm-define PNG_OVL=8 -c -o $(OUT)/obj/pngcore.s.o $(P)/pngcore.s
	$(CC65) $(PWA) --asm-define INFL_OVL=9 --asm-define INFL_ZPU --asm-define INFL_IOBSZ=256 \
		-c -o $(OUT)/obj/inflate.s.o $(P)/inflate.s
	$(CC65) -C pictures.cfg -Wl -D,__STACKSIZE__=0x300 -m $(OUT)/pictures.map -o $@ \
		$(OUT)/obj/*.o $(VRF) $(SAVEO) $(SAVEA) $(SDK)/lib/veranda.lib

$(OUT)/Pictures.cvt: $(OUT)/pictures.bin icon.pbm icon.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/pictures.bin $(OUT)/pictures.bin.1 \
		$(OUT)/pictures.bin.2 $(OUT)/pictures.bin.3 $(OUT)/pictures.bin.4 $(OUT)/pictures.bin.5 \
		$(OUT)/pictures.bin.6 $(OUT)/pictures.bin.7 $(OUT)/pictures.bin.8 $(OUT)/pictures.bin.9 \
		$(OUT)/pictures.bin.10 $(OUT)/pictures.bin.11 $(OUT)/pictures.bin.12

test:
	rm -rf $(OUT)/pictures.bin $(OUT)/obj
	$(MAKE) OUT=$(OUT) CFLAGS="-DPICS_TEST $(TESTFLAGS)" EXTRA="$(TEST_SRC)" all

clean:
	rm -rf obj pictures.bin pictures.bin.* pictures.map Pictures.cvt vrchoose.o

.PHONY: all test clean
