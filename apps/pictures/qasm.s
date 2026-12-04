; Veranda Pictures (DECISIONS V310, V320): the median cut's sums in
; assembly, for quant.c (overlay 2 with it; they map no bank). The
; counts are 24 bits (a picture has at most 76,800 pixels).
;
;   q_post     a box scanned (pics.s's box_scan: mlo, mmid, mhi, 16 a
;              channel): qlo, qhi, its first and last planes in use
;              (16 and 0 when none)
;   q_best(nb) the box to cut: the most pixels of those not done (the
;              first of equals), 0xFF when none
;   q_cut      box qi on axis qa (qlo, qhi set): the first plane t where
;              the pixels so far are half the box's or more (the last
;              plane in use: the one before), t2 the next in use, the cut
;              qcut = (t + t2) / 2; bc[qnb] the pixels past it, bc[qi]
;              those up to it
;   q_mean     box qi's colour qc[3]: (sum t m[t] + n / 2) / n a channel
;              (n = bc[qi])
;
; MIT licence (see LICENSE).

.setcpu "65C02"
.macpack longbranch

.export _q_post, _q_best, _q_cut, _q_mean
.import _mlo, _mmid, _mhi
.import _bdone, _bc0, _bc1, _bc2, _qlo, _qhi, _qi, _qa, _qnb, _qcut, _qc

.segment "OVL2BSS"
nb:	.res 1
best:	.res 3
bi:	.res 1
acc:	.res 3
tw:	.res 3                  ; 2 acc
t:	.res 1
lim:	.res 1                  ; qa * 16 + qhi
run:	.res 3
sum:	.res 3
k:	.res 1

.segment "OVERLAY2"

_q_post:
	ldy #0                  ; y: the axis, x: its marginals
@a:	tya
	asl
	asl
	asl
	asl
	tax
	lda #16
	sta _qlo,y
	lda #0
	sta _qhi,y
	stz k
@t:	lda _mlo,x
	ora _mmid,x
	ora _mhi,x
	beq @n
	lda k
	sta _qhi,y
	lda _qlo,y
	cmp #16
	bne @n
	lda k
	sta _qlo,y
@n:	inx
	inc k
	lda k
	cmp #16
	bne @t
	iny
	cpy #3
	bne @a
	rts

_q_best:
	sta nb
	lda #$FF
	sta bi
	ldx #0
@j:	cpx nb
	beq @r
	lda _bdone,x
	bne @n
	lda bi                  ; the first not done
	cmp #$FF
	beq @take
	lda best+2              ; bc[x] > best
	cmp _bc2,x
	bcc @take
	bne @n
	lda best+1
	cmp _bc1,x
	bcc @take
	bne @n
	lda best
	cmp _bc0,x
	bcs @n
@take:	stx bi
	lda _bc0,x
	sta best
	lda _bc1,x
	sta best+1
	lda _bc2,x
	sta best+2
@n:	inx
	bra @j
@r:	lda bi
	ldx #0
	rts

; acc += m[x]
addm:	clc
	lda acc
	adc _mlo,x
	sta acc
	lda acc+1
	adc _mmid,x
	sta acc+1
	lda acc+2
	adc _mhi,x
	sta acc+2
	rts

_q_cut:
	lda _qa                 ; x: m[qa * 16 + qlo]
	asl
	asl
	asl
	asl
	sta k
	ldy _qa
	clc
	adc _qhi,y
	sta lim
	lda k
	clc
	adc _qlo,y
	tax
	stz acc
	stz acc+1
	stz acc+2
	ldy _qi
@t:	jsr addm                ; until 2 acc >= bc[qi]
	lda acc
	asl
	sta tw
	lda acc+1
	rol
	sta tw+1
	lda acc+2
	rol
	sta tw+2
	bcs @half               ; (past 24 bits: more)
	cmp _bc2,y
	bcc @more
	bne @half
	lda tw+1
	cmp _bc1,y
	bcc @more
	bne @half
	lda tw
	cmp _bc0,y
	bcs @half
@more:	inx
	bra @t
@half:	cpx lim                 ; t >= the last plane: the one before
	bcc @t2
	ldx lim
	dex
@t2:	stx t                   ; t2: the next plane in use
@n:	inx
	lda _mlo,x
	ora _mmid,x
	ora _mhi,x
	beq @n
	txa                     ; the cut (t + t2) / 2, on the axis
	clc
	adc t
	lsr
	sta t
	sec
	sbc k
	sta _qcut
	stz acc                 ; the pixels up to it
	stz acc+1
	stz acc+2
	ldy _qa
	lda k
	clc
	adc _qlo,y
	tax
@s:	jsr addm
	cpx t
	beq @done
	inx
	bra @s
@done:	ldy _qi                 ; bc[qnb] = bc[qi] - acc, bc[qi] = acc
	ldx _qnb
	sec
	lda _bc0,y
	sbc acc
	sta _bc0,x
	lda _bc1,y
	sbc acc+1
	sta _bc1,x
	lda _bc2,y
	sbc acc+2
	sta _bc2,x
	lda acc
	sta _bc0,y
	lda acc+1
	sta _bc1,y
	lda acc+2
	sta _bc2,y
	rts

_q_mean:
	ldy #0
@a:	tya                     ; x: m[a * 16 + 15]
	asl
	asl
	asl
	asl
	ora #15
	tax
	stz run
	stz run+1
	stz run+2
	stz sum
	stz sum+1
	stz sum+2
	lda #15
	sta k
@t:	clc                     ; run += m[t], sum += run (t 15 .. 1)
	lda run
	adc _mlo,x
	sta run
	lda run+1
	adc _mmid,x
	sta run+1
	lda run+2
	adc _mhi,x
	sta run+2
	clc
	lda sum
	adc run
	sta sum
	lda sum+1
	adc run+1
	sta sum+1
	lda sum+2
	adc run+2
	sta sum+2
	dex
	dec k
	bne @t
	phy                     ; sum += n / 2
	ldy _qi
	lda _bc2,y
	lsr
	sta run+2
	lda _bc1,y
	ror
	sta run+1
	lda _bc0,y
	ror
	clc
	adc sum
	sta sum
	lda run+1
	adc sum+1
	sta sum+1
	lda run+2
	adc sum+2
	sta sum+2
	ldx #0                  ; the quotient: n taken away while it fits
@q:	sec
	lda sum
	sbc _bc0,y
	sta run
	lda sum+1
	sbc _bc1,y
	sta run+1
	lda sum+2
	sbc _bc2,y
	bcc @qd
	sta sum+2
	lda run
	sta sum
	lda run+1
	sta sum+1
	inx
	bra @q
@qd:	ply
	txa
	sta _qc,y
	iny
	cpy #3
	jne @a
	rts
