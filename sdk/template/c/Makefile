# A Veranda program in C (the SDK's template)
#
#   make             the program: "<name>.cvt" (the name from app.hdr), checked
#   make run         in the emulator (the SDK's tools/vrun; EMU, ROM name x16emu and its ROM)
#   make test        headless: passes if the program logs "TEMPLATE C RUNNING"
#   make clean
#
# Needs cc65 (cl65 on the PATH) and Python 3. VSDK is the Veranda SDK's
# folder (what "make sdk" makes in a Veranda checkout: build/sdk):
#   make VSDK=/path/to/sdk
# Without it: this folder's SDK when it is <sdk>/template/c, else a
# checkout's build/sdk when it is the checkout's sdk/template/c.
ifndef VSDK
  ifdef SDK
    VSDK := $(SDK)
  else ifneq ($(wildcard ../../include/veranda.h),)
    VSDK := ../..
  else
    VSDK := ../../../build/sdk
  endif
endif
ifeq ($(wildcard $(VSDK)/include/veranda.h),)
  $(error No Veranda SDK in "$(VSDK)": run "make sdk" in Veranda, then "make VSDK=<its build/sdk>")
endif

NAME  := $(shell sed -n 's/^name *= *//p' app.hdr)
SRC   := main.c alerticon.c
CC65  := cl65 -t none --cpu 65C02 -O -I $(VSDK)/include --asm-include-dir $(VSDK)/include
PY    := python3 -I -B

all: cvt

# the program: raw bytes for $0801 (cfg/app-c.cfg), with the SDK's library
app.bin: $(SRC) app.hdr
	$(CC65) $(CFLAGS) -C $(VSDK)/cfg/app-c.cfg -m app.map -o app.bin $(SRC) $(EXTRA) $(VSDK)/lib/veranda.lib

# the alerts' icon: icon.txt in black and white
alerticon.c: icon.txt
	$(PY) $(VSDK)/tools/vicon.py --alert icon.txt alerticon.c

# the GEOS file: the header, the program and the icons; then checked
# (V786: only "$(NAME).cvt", no second copy; packed again at each make: a
# name with spaces cannot be a make target)
cvt: app.bin app.hdr icon.pbm icon.txt small.txt tile.txt
	$(PY) $(VSDK)/tools/vpack.py --load 0x0801 -o "$(NAME).cvt" app.hdr app.bin
	$(PY) $(VSDK)/tools/vpack.py --check "$(NAME).cvt"

run: cvt
	$(VSDK)/tools/vrun "$(NAME).cvt"

test: cvt
	$(VSDK)/tools/vrun --test "TEMPLATE C RUNNING" "$(NAME).cvt"

clean:
	rm -f *.o app.bin app.map alerticon.c "$(NAME).cvt"

.PHONY: all cvt run test clean
