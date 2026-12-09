; Veranda resident core: the screen saver's cost, measured (gate saver's
; test kernel only, -D SAVER_PERF; DECISIONS V350)
;
; irq.s calls SvPerf0 before bank C's SavIrq and SvPerf1 after it: the
; cycles of each interrupt's saver work by the emulator's counter ($9FB8:
; the first read latches all four bytes). Each step of the start and of
; the end (kSaver bit 6 or 5 before the call) gives a line
;   S <kSaver> <cycles>
; and when the saver has stopped (kSaver 0 after the call)
;   SAVER CYC <first> <most> <sum> <frames> <last>
; in hexadecimal: the frames while it showed: the first, the most any
; other took, the sum and count of them; and the last step's. The
; emulator's GIF recording (-gif <file>,wait) runs while the first run
; shows.

.ifdef SAVER_PERF

.include "kernel.inc"

.export SvPerf0, SvPerf1
.import kSaver

.segment "DATA"

c0:	.res 3, 0
cyc:	.res 3, 0
cFirst:	.res 3, 0
cMax:	.res 3, 0
cSum:	.res 4, 0
cN:	.res 2, 0
k0:	.res 1, 0               ; kSaver before the call
gifs:	.byte 0                 ; $80: the GIF recorded (the first run's)

.segment "CODE"

Cyc:	ldx $9FB8
	ldy $9FB9
	lda $9FBA
	rts

SvPerf0:
	lda kSaver
	sta k0
	jsr Cyc
	stx c0
	sty c0+1
	sta c0+2
	rts

SvPerf1:
	jsr Cyc
	pha
	txa
	sec
	sbc c0
	sta cyc
	tya
	sbc c0+1
	sta cyc+1
	pla
	sbc c0+2
	sta cyc+2
	lda k0                  ; a step of the start or of the end: its own line
	and #$60                ; "SAVER STEP <kSaver> <cycles>", not in the figures
	beq @nst
	lda #'S'
	sta $9FBB
	jsr Sp
	lda k0
	jsr Hex
	jsr Sp
	ldx #cyc - c0 + 2
	jsr Hex3
	lda #10
	sta $9FBB
	lda kSaver
	beq @stop
	rts
@nst:	lda kSaver
	beq @stop
	lda cN
	ora cN+1
	ora cFirst
	ora cFirst+1
	ora cFirst+2
	bne @add
	ldx #2                  ; the first: the start
@f:	lda cyc,x
	sta cFirst,x
	dex
	bpl @f
	bit gifs                ; (and the emulator's GIF recording on, -gif
	bmi @g                  ; ...,wait: the first run only)
	LoadB $9FB5, 2
@g:	rts
@add:	clc
	lda cyc
	adc cSum
	sta cSum
	lda cyc+1
	adc cSum+1
	sta cSum+1
	lda cyc+2
	adc cSum+2
	sta cSum+2
	bcc @c
	inc cSum+3
@c:	inc cN
	bne @m
	inc cN+1
@m:	lda cyc
	cmp cMax
	lda cyc+1
	sbc cMax+1
	lda cyc+2
	sbc cMax+2
	bcc @r
	ldx #2
@x:	lda cyc,x
	sta cMax,x
	dex
	bpl @x
@r:	rts
@stop:	stz $9FB5               ; (the recording paused)
	LoadB gifs, $80
	ldx #0
@t:	lda Txt,x
	beq @1
	sta $9FBB
	inx
	bra @t
@1:	ldx #cFirst - c0 + 2
	jsr Hex3
	ldx #cMax - c0 + 2
	jsr Hex3
	lda cSum+3
	jsr Hex
	ldx #cSum - c0 + 2
	jsr Hex3
	lda cN+1
	jsr Hex
	lda cN
	jsr Hex
	jsr Sp
	ldx #cyc - c0 + 2
	jsr Hex3
	lda #10
	sta $9FBB
	ldx #cN - c0 + 1        ; (all of it zero again)
@z:	stz c0,x
	dex
	bpl @z
	rts
; the 3 bytes c0 + x - 2 .. x, and a space
Hex3:	lda c0,x
	jsr Hex
	lda c0-1,x
	jsr Hex
	lda c0-2,x
	jsr Hex
Sp:	lda #' '
	sta $9FBB
	rts
Hex:	pha
	lsr
	lsr
	lsr
	lsr
	jsr @d
	pla
	and #15
@d:	cmp #10
	bcc @n
	adc #6
@n:	adc #'0'
	sta $9FBB
	rts

.segment "RODATA"

Txt:	.byte "SAVER CYC ", 0

.endif
