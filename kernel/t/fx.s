; Veranda bank T: VERA's FX (DECISIONS V620: from bank S, for the start
; screen's room there)

.include "kernel.inc"

.import kFx
.export FxCheck

.segment "LATE"

;---------------------------------------------------------------
; FxCheck: kFx bit 7 if VERA has FX cache writes (firmware 0.3.1 or later:
; DCSEL 63 reads "V", major, minor, patch); never with -D NOFX
;---------------------------------------------------------------
FxCheck:
	stz kFx
.ifndef NOFX
	lda #63 << 1
	sta VERA_CTRL
	lda VERA_VERSION
	cmp #'V'
	bne @no
	lda VERA_VERSION+1      ; major
	bne @yes
	lda VERA_VERSION+2      ; minor
	cmp #3
	bcc @no
	bne @yes
	lda VERA_VERSION+3      ; patch
	beq @no
@yes:	lda #2 << 1             ; FX off, the multiplier off
	sta VERA_CTRL
	stz VERA_FX_CTRL
	stz VERA_FX_MULT
	LoadB kFx, $80
@no:	stz VERA_CTRL
.endif
	rts
