; Veranda bank G: the start screen's bar (DECISIONS V620)

.include "kernel.inc"

.export SplTo

.segment "LATE"                 ; (after text.s's aligned rows)

;---------------------------------------------------------------
; (V620) the start screen's bar (kernel.inc's SPL_*; kernel/res/splash.s
; draws the screen): SplTo fills its columns up to a (SPL_N at most), on
; the foreground, 8 pixels at a time (bank F: SPL_REC + 5/8 y after a
; program's record y). Nothing unless the start screen shows (splash bit
; 7) at 640 x 480. a, x changed; y kept.
; In bank G for room (the resident core keeps what the speed bench's
; kernel needs)
;---------------------------------------------------------------
.export SplTo
SplTo:	bit splash
	bpl SplR
	ldx graphMode
	bne SplR
	sta kTmp
@l:	lda splash
	and #$7F
	cmp kTmp
	bcs SplR
	cmp #SPL_N
	bcs SplR
	adc #<(SPL_Y * 80 + SPL_X / 8)  ; (c clear)
	stz VERA_CTRL
	sta VERA_ADDR_L
	lda #>(SPL_Y * 80 + SPL_X / 8)
	adc #0
	sta VERA_ADDR_M
	lda #$C0                ; (increment 80: the next row)
	sta VERA_ADDR_H
	lda #$FF
	ldx #4
@r:	sta VERA_DATA0
	dex
	bne @r
	inc splash
	bra @l
SplR:	rts
