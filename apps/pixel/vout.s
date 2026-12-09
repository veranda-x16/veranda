; Pixel Editor (DECISIONS V740): bytes to VERA's data port 0, whose
; address the caller has set (increment 1).
;   vput(p)   vn bytes from p
;   vfill(c)  vn bytes of c
;   vxy(x, y) the address: the canvas pixel (x, y), $02800 + 320 y + x
; MIT licence (see LICENSE).
.importzp ptr1, ptr2, tmp1, tmp2, tmp3
.import popax
.export _vput, _vfill, _vn, _vxy, _cells, _xlat, _ccw, _cgon, _cpar
.import _disp, _seethru
.import popptr1

C_CK1  = 18
C_CK2  = 20
C_GRID = 19

VDATA0 = $9F23

.segment "BSS"
_vn:	.res 2
_ccw:	.res 1
_cgon:	.res 1
_cpar:	.res 1
cnt:	.res 1

.segment "CODE"

_vput:
	sta ptr1
	stx ptr1+1
	ldx _vn+1
	ldy #0
	cpx #0
	beq @tail
@page:	lda (ptr1),y
	sta VDATA0
	iny
	bne @page
	inc ptr1+1
	dex
	bne @page
@tail:	ldx _vn
	beq @done
@byte:	lda (ptr1),y
	sta VDATA0
	iny
	dex
	bne @byte
@done:	rts

_vfill:
	ldy _vn
	beq @pages
@b:	sta VDATA0
	dey
	bne @b
@pages:	ldx _vn+1
	beq @end
@p:	ldy #0
@f:	sta VDATA0
	dey
	bne @f
	dex
	bne @p
@end:	rts

; vxy(x, y): y in A, x on the C stack
_vxy:
	sta tmp1
	jsr popax
	sta ptr1
	stx ptr1+1
	lda tmp1                ; y * 64: (y >> 2) : ((y & 3) << 6)
	lsr a
	lsr a
	sta ptr2+1
	lda tmp1
	asl a
	asl a
	asl a
	asl a
	asl a
	asl a
	sta ptr2
	stz $9F25
	clc
	lda ptr1                ; x + 64 y
	adc ptr2
	sta $9F20
	lda ptr1+1
	adc ptr2+1
	sta tmp2
	lda #0
	adc #0
	sta tmp3
	clc                     ; + 256 y
	lda tmp2
	adc tmp1
	sta tmp2
	bcc :+
	inc tmp3
:	clc                     ; + $02800
	lda tmp2
	adc #$28
	sta $9F21
	lda tmp3
	adc #0
	ora #$10
	sta $9F22
	rts

; cells(out, src, n): n in A, src then out on the C stack
_cells:
	sta cnt
	jsr popax
	sta ptr2
	stx ptr2+1
	jsr popptr1             ; out
	ldy #0
@cell:	sty tmp1
	lda (ptr2),y
	bne @map
	ldx _seethru
	bne @ck
@map:	tax
	lda _disp,x
	bne @have
@ck:	tya
	eor _cpar
	and #1
	beq @ck2
	lda #C_CK1
	bra @have
@ck2:	lda #C_CK2
@have:	ldy #0
	ldx _ccw
@w:	sta (ptr1),y
	iny
	dex
	bne @w
	lda _cgon
	beq @adv
	lda #C_GRID
	sta (ptr1),y
	iny
@adv:	tya
	clc
	adc ptr1
	sta ptr1
	bcc :+
	inc ptr1+1
:	ldy tmp1
	iny
	cpy cnt
	bne @cell
	rts

; xlat(out, src, n): out[i] = src[i] ? disp[src[i]] : 0
_xlat:
	sta cnt
	jsr popax
	sta ptr2
	stx ptr2+1
	jsr popptr1
	ldy cnt
	beq @done
	ldy #0
@b:	lda (ptr2),y
	beq @put
	tax
	lda _disp,x
@put:	sta (ptr1),y
	iny
	cpy cnt
	bne @b
@done:	rts
