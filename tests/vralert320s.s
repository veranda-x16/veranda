; gate boxes (V265): tests/vralert320.c's shot: 150 interrupts after
; shot_arm (intFirstVector, which a dialog box leaves alone) the emulator
; stops and writes its dump
.include "veranda.inc"
.include "macros.inc"
.include "x16hw.inc"

.export _shot_arm

.segment "CODE"
_shot_arm:
	stz ticks
	sei
	LoadW intFirstVector, Tick
	cli
	rts
Tick:	inc ticks
	lda ticks
	cmp #150
	bcc @r
	lda #1
	sta EMU_SAVE_ON_EXIT
	jmp $FFFF
@r:	clc
	rts

.segment "BSS"
ticks:	.res 1
