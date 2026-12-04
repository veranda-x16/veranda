; Paint: VERA's port loops for Undo and Redo (undo.c, overlay 5; DECISIONS
; V523): cc65's loops took some 40 cycles a byte, these 14 and 10.
;
;   void __fastcall__ vread(unsigned char n);   n bytes of port 0 to vptr; vptr moves past them
;   void __fastcall__ vcopy(unsigned char n);   n bytes of port 0 to port 1
;
; MIT licence (see LICENSE).

.export _vread, _vcopy, _vptr
.importzp ptr1

VERA_DATA0 = $9F23
VERA_DATA1 = $9F24

.segment "OVL5BSS"
_vptr:	.res 2

.segment "OVERLAY5"

_vread:	tax
	lda _vptr
	sta ptr1
	lda _vptr+1
	sta ptr1+1
	ldy #0
@l:	lda VERA_DATA0
	sta (ptr1),y
	iny
	dex
	bne @l
	tya
	clc
	adc _vptr
	sta _vptr
	bcc @r
	inc _vptr+1
@r:	rts

_vcopy:	tax
@c:	lda VERA_DATA0
	sta VERA_DATA1
	dex
	bne @c
	rts
