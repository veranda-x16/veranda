; Veranda Web: a GIF's pixels made smaller (overlay 14 with picgif.c; stage
; W4, DECISIONS V393): in place of the SDK's picscale.c and picscale.s
; (their box filter's tables are 1.7 KB) the nearest pixel, gif.c's calls
; as picscale's (pixsink.h): an input row's pixels pass by a running sum,
; pixel x shown when floor((x + 1) pow_ / pw) > floor(x pow_ / pw) (never
; larger: pow_ <= pw), to quant's q_px through main RAM's qpx; the row's
; end to q_row (ps_oy: pic.c's ps_at, the rows' same rule).
; tests/web_look.py's near() is the same.
;
; MIT licence (see LICENSE).

	.setcpu "65C02"
	.export _ps_in, _ps_put, _ps_fill, _ps_end, _ps_r, _ps_g, _ps_b, _ps_i, _ps_oy
	.import _pw, _pow_, _qpx, _qrow
	.importzp _qr, _qg, _qb

.segment "OVL14BSS"
_ps_r:	.res 1
_ps_g:	.res 1
_ps_b:	.res 1
_ps_i:	.res 1
_ps_oy:	.res 2
acc:	.res 2
shown:	.res 1
cnt:	.res 2

.segment "OVERLAY14"

; an input row starts: shown (a) or not
_ps_in:	sta shown
	stz acc
	stz acc+1
	rts

; an input pixel (ps_r, ps_g, ps_b)
_ps_put:
	lda shown
	beq @r
	clc
	lda acc
	adc _pow_
	sta acc
	lda acc+1
	adc _pow_+1
	sta acc+1
	sec
	lda acc
	sbc _pw
	tax
	lda acc+1
	sbc _pw+1
	bcc @r
	sta acc+1
	stx acc
	lda _ps_r
	sta _qr
	lda _ps_g
	sta _qg
	lda _ps_b
	sta _qb
	jmp _qpx
@r:	rts

; n input pixels of ps_r, ps_g, ps_b (a/x)
_ps_fill:
	sta cnt
	stx cnt+1
@l:	lda cnt
	ora cnt+1
	beq @r
	jsr _ps_put
	lda cnt
	bne @d
	dec cnt+1
@d:	dec cnt
	bra @l
@r:	rts

; the input row's end
_ps_end:
	lda shown
	beq @r
	lda _ps_oy
	ldx _ps_oy+1
	jmp _qrow
@r:	rts
