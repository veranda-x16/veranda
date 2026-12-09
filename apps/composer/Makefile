# Veranda Composer, a Veranda application in C and assembly (DECISIONS V217, V218)
#   make        "Veranda Composer.cvt" (Composer.cvt), against the installed SDK (SDK, default ../../build/sdk)
#   make test   the test build: tests/composer_play.c (its overlay 7) and tests/term_play.s linked in
#   make run    in the emulator (tools/vrun)
# OUT: where the results go (default here)
#
# main RAM: main.c, mdl.c (the notes in RAM banks), eng.s (the engine),
# ph.s (the playhead's sprites), sysui; overlay 1 (appBank): ui.c;
# with the SDK's scroll bars; overlay 2: roll.c (the piano roll); 3: drums.c
# (the drum grid); 4: tracks.c (Arrange, the instruments, the GM names);
# 5: dlg.c and the SDK's file dialog; 6: file.c (.VCS) and the SDK's progress box
# (the SDK's sources compiled into the overlays, their BSS in main RAM).
SDK      ?= ../../build/sdk
OUT      ?= .
CC65     := cl65 -t none --cpu 65C02 -O -I $(SDK)/include --asm-include-dir $(SDK)/include --asm-include-dir .
# NOVL: the program's overlays; the test build's driver is the next one
NOVL     := 19
SRC      := main.c mdl.c eng.s ph.s grid.s ft.s pcm.s pics.s ui.c roll.c drums.c tracks.c dlg.c file.c init.c start.c undo.c roll2.c disp.c alert.c ruler.c vel.c tone.c snd.c smp.c drow.c fwrite.c imp.c cor.c reg.c regd.c vline.s zsm.c rec.c recu.c mix.c mid.c ../sysui/sysui.c
HDRS     := co.h rec.inc psg.inc pics.h ../musickit/digits.h ../musickit/notes.h ../musickit/gmnames.h ../sysui/sysui.h app.hdr
TOVL     := $(shell echo $$(($(NOVL) + 1)))
TOVL2    := $(shell echo $$(($(NOVL) + 2)))
TOVL3    := $(shell echo $$(($(NOVL) + 3)))
TEST_SRC ?= $(OUT)/composer_play.o $(OUT)/composer_test2.o $(OUT)/composer_test3.o $(OUT)/composer_test5.o $(OUT)/composer_test4.o ../../tests/sysui_test.c ../../tests/term_play.s
RECS     := $(foreach n,$(shell seq 1 $(NOVL)),$(OUT)/composer.bin.$(n))
OVF      := $(OUT)/vrchoose.o $(OUT)/vralert.o $(OUT)/vrscroll.o $(OUT)/vrprog.o $(OUT)/vrcommit.o

all: $(OUT)/Composer.cvt

$(OUT)/vrchoose.o: $(SDK)/src/vrchoose.c $(SDK)/include/vrchoose.h
	$(CC65) --code-name OVERLAY5 --rodata-name OVL5RO -c -o $@ $<

$(OUT)/vralert.o: $(SDK)/src/vralert.c $(SDK)/include/vralert.h
	$(CC65) --code-name OVERLAY14 --rodata-name OVL14RO -c -o $@ $<

# (V640) the SDK's vr_commit (V660: in main RAM, overlay 6 full with the PSG's sounds read)
$(OUT)/vrcommit.o: $(SDK)/src/vrcommit.s
	ca65 --cpu 65C02 -I $(SDK)/include -o $@ $<

# (V522) the progress box (vrprog.h) in overlay 6 with file.c, its caller
$(OUT)/vrprog.o: $(SDK)/src/vrprog.s $(SDK)/include/vrprog.h
	ca65 --cpu 65C02 -I $(SDK)/include -D VRPROG_OVL=6 -o $@ $<

$(OUT)/vrscroll.o: $(SDK)/src/vrscroll.c $(SDK)/include/vrwin.h
	$(CC65) --code-name OVERLAY1 --rodata-name OVL1RO -c -o $@ $<

$(OUT)/composer_play.o: ../../tests/composer_play.c $(HDRS)
	$(CC65) -DCO_TEST $(TESTFLAGS) -DTEST_OVL=$(TOVL) --code-name OVERLAY$(TOVL) --rodata-name OVL$(TOVL)RO --data-name OVL$(TOVL)DATA \
		--bss-name OVL$(TOVL)BSS -c -o $@ $<

$(OUT)/composer_test2.o: ../../tests/composer_test2.c $(HDRS)
	$(CC65) -DCO_TEST $(TESTFLAGS) -DTEST_OVL=$(TOVL) --code-name OVERLAY$(TOVL2) --rodata-name OVL$(TOVL2)RO --data-name OVL$(TOVL2)DATA \
		--bss-name OVL$(TOVL2)BSS -c -o $@ $<

$(OUT)/composer_test3.o: ../../tests/composer_test3.c $(HDRS)
	$(CC65) -DCO_TEST $(TESTFLAGS) -DTEST_OVL=$(TOVL) --code-name OVERLAY$(TOVL2) --rodata-name OVL$(TOVL2)RO --data-name OVL$(TOVL2)DATA \
		--bss-name OVL$(TOVL2)BSS -c -o $@ $<

$(OUT)/composer_test5.o: ../../tests/composer_test5.c $(HDRS)
	$(CC65) -DCO_TEST $(TESTFLAGS) -DTEST_OVL=$(TOVL) --code-name OVERLAY$(TOVL3) --rodata-name OVL$(TOVL3)RO --data-name OVL$(TOVL3)DATA \
		--bss-name OVL$(TOVL3)BSS -c -o $@ $<

$(OUT)/composer_test4.o: ../../tests/composer_test4.c $(HDRS)
	$(CC65) -DCO_TEST $(TESTFLAGS) -DTEST_OVL=$(TOVL) --code-name OVERLAY$(TOVL3) --rodata-name OVL$(TOVL3)RO --data-name OVL$(TOVL3)DATA \
		--bss-name OVL$(TOVL3)BSS -c -o $@ $<

$(OUT)/composer.bin: $(SRC) $(HDRS) $(OVF) $(EXTRA)
	$(CC65) -DSYSUI_LEAN -DTEST_OVL=$(TOVL) $(CFLAGS) $(AFLAGS) -C $(SDK)/cfg/app-c-ovl.cfg -m $(OUT)/composer.map -o $@ $(SRC) $(EXTRA) $(OVF) $(SDK)/lib/veranda.lib

$(OUT)/Composer.cvt: $(OUT)/composer.bin icon.pbm tile.txt icon.txt
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $@ app.hdr $(OUT)/composer.bin $(RECS) $(TESTREC)

test:
	rm -f $(OUT)/composer.bin $(OUT)/composer_play.o $(OUT)/composer_test2.o $(OUT)/composer_test3.o $(OUT)/composer_test5.o $(OUT)/composer_test4.o
	$(MAKE) OUT=$(OUT) $(OUT)/composer_play.o $(OUT)/composer_test2.o $(OUT)/composer_test3.o $(OUT)/composer_test5.o $(OUT)/composer_test4.o
	$(MAKE) OUT=$(OUT) CFLAGS="-DCO_TEST -DSYSUI_TEST $(TESTFLAGS)" AFLAGS="--asm-define CO_TEST $(if $(findstring CO_SPIKE,$(TESTFLAGS)),--asm-define CO_SPIKE)" EXTRA="$(TEST_SRC)" \
		TESTREC="$(OUT)/composer.bin.$(TOVL) $(OUT)/composer.bin.$(TOVL2) $(OUT)/composer.bin.$(TOVL3)" all
	# (V661) ComposerM.cvt: the first driver's record alone, for the gate's main session (Alt+Tab
	# at 512 KB: every record takes a bank at the start; the other drivers are loaded by no code there)
	python3 -I -B $(SDK)/tools/vpack.py --load 0x0801 -o $(OUT)/ComposerM.cvt app.hdr $(OUT)/composer.bin $(RECS) \
		$(OUT)/composer.bin.$(TOVL) > /dev/null

run: $(OUT)/Composer.cvt
	$(SDK)/tools/vrun $(OUT)/Composer.cvt

clean:
	rm -f *.o ../sysui/*.o composer.bin composer.bin.* composer.map Composer.cvt

.PHONY: all test run clean
