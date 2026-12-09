# Veranda Console (DECISIONS V400-V409), a Veranda application: VeraBASIC's
# runtime (apps/vbasic's main.c and vb.s built with VB_IDE and VB_CON, its
# C overlays) with this front end in the editor's place (con.cfg).
#   make        "Veranda Console.cvt" (SDK, default ../../build/sdk)
#   make test   the test build (IDE_TEST: tests/edit_play.s plays CON.PLY;
#               the console's lines and states to the emulator's log)
# OUT: where the results go (default build here)
SDK      ?= ../../build/sdk
OUT      ?= build
VB       := ../vbasic
GEN      ?= ../../vbasic/gen
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include --asm-include-dir $(SDK)/include --asm-include-dir $(GEN)
RTF      := -DVB_IDE --asm-define VB_IDE=1 -DVB_CON --asm-define VB_CON=1 -DCON_NBANKS=3 $(TFLAGS)
LOWF     := -DVB_CON -DCON_NBANKS=3 $(TFLAGS)
CONCC    := $(CC65) -I . -I $(VB)/ide
VBDEPS   := $(VB)/main.c $(VB)/vb.s $(VB)/vb.inc $(VB)/vbcon.s $(VB)/vbdbg.s $(VB)/vbdbg.inc $(VB)/vbexpr.s $(VB)/vbstr.s \
            $(VB)/vbio.s $(VB)/vbload.s $(VB)/vbtok.s $(VB)/vbprep.s $(VB)/vbphelp.s $(VB)/vbfloat.s $(VB)/vbx.s \
            $(VB)/vbev.s $(VB)/vbui.s $(VB)/vbgfx.s $(VB)/vbdlg.s $(VB)/vbwz.s $(VB)/vbfile.s $(VB)/ide/ideshare.h $(GEN)/tokens.inc
LOWC     := scr edit bas util
LOWO     := $(foreach f,$(LOWC),$(OUT)/c_$(f).o) $(OUT)/c_low.o $(OUT)/c_help.o $(OUT)/c_bas2.o $(OUT)/c_cmd.o $(OUT)/c_run.o $(OUT)/c_dos.o
HDRS     := con.h $(VB)/ide/ideshare.h

all: $(OUT)/Console.cvt

# the runtime: the main link (overlays 1-12), its C overlays (records 10, 11)
$(OUT)/conrt.bin: $(VBDEPS) $(PLAYER)
	mkdir -p $(OUT)
	$(CC65) --code-name OVERLAY7 -c -o $(OUT)/vrwin.o $(SDK)/src/vrwin.c
	$(CC65) $(RTF) -c -o $(OUT)/main.o $(VB)/main.c
	$(CC65) $(RTF) -c -o $(OUT)/vb.o $(VB)/vb.s
	$(if $(PLAYER),$(CC65) -c -o $(OUT)/play.o $(PLAYER))
	$(CC65) -C $(SDK)/cfg/app-c-ovl.cfg -Wl -D,__STACKSIZE__=0x200 -Wl -Ln,$(OUT)/conrt.lbl -m $(OUT)/conrt.map -o $@ \
		$(OUT)/main.o $(OUT)/vb.o $(if $(PLAYER),$(OUT)/play.o) $(OUT)/vrwin.o $(SDK)/lib/veranda.lib
	$(MAKE) -C $(VB) SDK=$(abspath $(SDK)) OUT=$(abspath $(OUT)) BIN=conrt $(abspath $(OUT))/vbc.a
	python3 -I -B ../../tools/vbceq.py $(OUT)/conrt.lbl $(OUT)/conrt.map $(OUT)/conrteq.s --lc
	$(CC65) -c -o $(OUT)/conrteq.o $(OUT)/conrteq.s

# the front end
$(OUT)/c_%.o: %.c bas.h $(HDRS)
	$(CONCC) $(LOWF) -c -o $@ $<
$(OUT)/c_help.o $(OUT)/c_bas2.o: $(OUT)/c_%.o: %.c kwrap.h bas.h $(HDRS)
	$(CONCC) $(LOWF) --code-name B1CODE --rodata-name B1RO --bss-name B1BSS -c -o $@ $<
$(OUT)/c_cmd.o $(OUT)/c_run.o: $(OUT)/c_%.o: %.c kwrap.h $(HDRS)
	$(CONCC) $(LOWF) --code-name B2CODE --rodata-name B2RO --bss-name B2BSS -c -o $@ $<
$(OUT)/c_dos.o: dos.c kwrap.h $(HDRS)
	$(CONCC) $(LOWF) --code-name B3CODE --rodata-name B3RO --bss-name B3BSS -c -o $@ $<
$(OUT)/c_low.o: low.s
	$(CONCC) -c -o $@ $<

$(OUT)/con.low: $(OUT)/conrt.bin $(LOWO) con.cfg
	$(CC65) -C con.cfg $$(python3 -I -B ../../tools/vbceq.py --ide $(OUT)/conrt.lbl) -m $(OUT)/con.map -o $(OUT)/con $(LOWO) \
		$(OUT)/conrteq.o $(SDK)/lib/veranda.lib
	python3 -I -B -c "import sys; d=open(sys.argv[1],'rb').read(); [open(sys.argv[1]+'.%d' % i,'wb').write(d[i*8191:(i+1)*8191] or b'\0') for i in range(3)]" $(OUT)/con.low
	for n in 1 2 3; do [ -s $(OUT)/con.$$n ] || printf '\140' > $(OUT)/con.$$n; done

# the records: 0-4 the runtime, 5 B_HELP, 6-11 the runtime, 12-14 LOW,
# 15 B_CMD, 16 B_DOS, 17 the debugger's runtime side (overlay 12: the
# interpreter calls it)
RECS     = $(OUT)/conrt.bin $(foreach n,1 2 3 4,$(OUT)/conrt.bin.$(n)) $(OUT)/con.1 \
           $(foreach n,6 7 8 9,$(OUT)/conrt.bin.$(n)) $(OUT)/vbc.a $(OUT)/vbc.b \
           $(OUT)/con.low.0 $(OUT)/con.low.1 $(OUT)/con.low.2 $(OUT)/con.2 $(OUT)/con.3 $(OUT)/conrt.bin.12
$(OUT)/Console.cvt: $(OUT)/con.low app.hdr icon.pbm icon.txt tile.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(RECS)
	cp $@ "$(OUT)/Veranda Console.cvt"

test:
	$(MAKE) OUT=$(OUT) TFLAGS="-DIDE_TEST --asm-define IDE_TEST=1" PLAYER=../../tests/edit_play.s all

clean:
	rm -rf build

.PHONY: all test clean
