; Veranda SDK: vr_busy (vrprog.h, DECISIONS V522): the busy pointer on
; while a program waits with its main loop running (the network), and the
; shape it had before back
;
;   void __fastcall__ vr_busy(unsigned char on);
;
; MIT licence (see LICENSE).

.include "veranda.inc"
.export _vr_busy

.segment "BSS"
old:	.res 1

.segment "CODE"

_vr_busy:
	tax
	beq @off
	lda pointerShape
	cmp #PTR_BUSY
	beq @r                  ; (on already: the shape before kept)
	sta old
	lda #PTR_BUSY
	jmp SetPointer
@off:	lda pointerShape
	cmp #PTR_BUSY
	bne @r                  ; (off already)
	lda old
	jmp SetPointer
@r:	rts
