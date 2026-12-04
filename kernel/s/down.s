; Veranda bank S: ToBASIC's last step for TOBASIC_OFF, TOBASIC_RESET and
; TOBASIC_HINT (DECISIONS V382): bank W's ToBasic calls it once Veranda is
; gone (every file closed, the interrupt, keyboard and mouse the ROM's,
; MEMTOP back, the X16's own screen from cint, BASIC's zero page back),
; before the warm start. a = 1 off, 2 reset, 3 the hint.
;
; Off: the SMC's register 1 written with 0 (BASIC's POWEROFF); the power
; goes within a moment. An SMC that does not answer (a board or emulator
; without one), or one that keeps the power on, leaves the X16 running:
; then (at once, or after a second) the screen says "It's now safe to
; turn off your computer." in orange on black, in the middle, and the
; X16 waits there (a nod to Windows 95). Reset: register 2 written with
; 0 (BASIC's RESET, as the reset button; register 1 with 1, a hard
; reboot, left the PS/2 mouse off on the user's X16); without an answer,
; the ROM's reset vector. The
; hint: how to start Veranda again, then BASIC's READY.
;
; -D SHUT_TEST (gate shutdown's test kernel): the SMC asked at an address
; nothing answers ($41), and the safe screen and the hint end the
; emulator with a dump (EMU_SAVE_ON_EXIT, $FFFF).

.include "kernel.inc"

.export ShutLow

I2CWRITE = $FEC9                ; the KERNAL's i2c_write_byte: x device, y register, a value
PLOT     = $FFF0
SCREEN   = $FFED
CHROUT   = $FFD2
.ifdef SHUT_TEST
SMC      = $41
.else
SMC      = $42
.endif

.segment "CODE"

ShutLow:
	cmp #3
	bne @smc
	ldx #Hint - Txt         ; the hint: how to start Veranda again
.ifdef SHUT_TEST
	jsr Print
	bra End
.else
	jmp Print
.endif
@smc:	pha
	LOGCHAR 10
	LOGCHAR 'S'
	LOGCHAR 'M'
	LOGCHAR 'C'
	pla
	pha
	ora #'0'
	sta EMU_STDOUT
	LOGCHAR 10
	pla
	pha
	tay                     ; the register: 1 the power off (BASIC's POWEROFF), 2 a reset
	lda #0                  ; as the reset button (BASIC's RESET), both with 0 (register 1
	ldx #SMC                ; with 1, a hard reboot, left the mouse off on the user's X16)
	jsr I2CWRITE
	bcs @no                 ; (no answer: at once)
	ldx #24                 ; the power goes now; else a second later
@w1:	ldy #0
@w2:	lda #0
@w3:	dea
	bne @w3
	dey
	bne @w2
	dex
	bne @w1
@no:	pla
	cmp #2
	bne @safe
	jmp ($FFFC)             ; a reset without the SMC: the ROM's
@safe:	ldx #Black - Txt        ; black, orange, cleared, lower case
	jsr Print
	jsr SCREEN              ; the middle: x columns, y rows
	tya
	lsr
	pha
	txa
	sec
	sbc #40
	bcs @c
	lda #0                  ; (fewer than 40 columns: from the left)
@c:	lsr
	tay
	plx
	clc
	jsr PLOT
	ldx #Safe - Txt
	jsr Print
	LOGCHAR 'S'
	LOGCHAR 'A'
	LOGCHAR 'F'
	LOGCHAR 'E'
	LOGCHAR 10
.ifdef SHUT_TEST
End:	lda #1
	sta EMU_SAVE_ON_EXIT
	jmp $FFFF
.endif
	cli
@wait:	bra @wait

; the text at Txt + x (0 ended) to the screen
Print:	lda Txt,x
	beq @r
	phx
	jsr CHROUT
	plx
	inx
	bne Print
@r:	rts

.segment "RODATA"

Txt:
Hint:	.byte 13, "VERANDA IS CLOSED. TO START IT AGAIN, TYPE", 13
	.byte "DOS", $22, "CD:/VERANDA", $22, 13, "BOOT", 13, 0
Black:	.byte $90, $01, $81, $93, $0E, 0
; "It's now safe to turn off your computer." in PETSCII's lower case set
Safe:	.byte $C9, "T'S NOW SAFE TO TURN OFF YOUR COMPUTER.", 0
.assert * - Txt < 256, error, "down.s: the texts"
