; Veranda Pictures (DECISIONS V457): the wallpaper's two loops in
; assembly, in overlay 12 with wall.c (what they read in main RAM: orow,
; pics.s's tables).
;
;   wall_row    orow (a store row, RGB565) at the 320 sample columns
;               (wsxl, wsxh: each one's byte in the row) into the 80
;               cards' sums, a channel's low and high bytes in arrays of
;               their own (wsrl ... wsbh), 4 samples a card
;   wall_near   the nearest of the colours wr, wg, wb from wn0 (wnn of
;               them) to wm0-wm2: the distance a channel's square / 4
;               (wsql, wsqh by the difference), the first of equals; its
;               index in a
;
; MIT licence (see LICENSE).

.setcpu "65C02"
.macpack longbranch

.export _wall_row, _wall_near
.export _wsxl, _wsxh, _wsrl, _wsrh, _wsgl, _wsgh, _wsbl, _wsbh, _wsql, _wsqh
.export _wm0, _wm1, _wm2, _wn0, _wnn
.import _orow, _t_r8, _t_gh, _t_gl, _t_b8, _wr, _wg, _wb

.segment "ZEROPAGE2": zeropage
wp:	.res 2

.segment "OVL12BSS"
_wsxl:	.res 320
_wsxh:	.res 320
_wsrl:	.res 80
_wsrh:	.res 80
_wsgl:	.res 80
_wsgh:	.res 80
_wsbl:	.res 80
_wsbh:	.res 80
_wsql:	.res 256
_wsqh:	.res 256
_wm0:	.res 1
_wm1:	.res 1
_wm2:	.res 1
_wn0:	.res 1
_wnn:	.res 1
xi:	.res 1
xh:	.res 1
ci:	.res 1
cc:	.res 1
lo:	.res 1
hi:	.res 1
dl:	.res 1
dh:	.res 1
bl:	.res 1
bh:	.res 1
best:	.res 1
k:	.res 1
n:	.res 1

.segment "OVERLAY12"

_wall_row:
	stz xi
	stz xh
	stz ci
	stz cc
@l:	ldx xi
	lda xh
	bne @h
	lda _wsxl,x
	clc
	adc #<_orow
	sta wp
	lda _wsxh,x
	bra @w
@h:	lda _wsxl+256,x
	clc
	adc #<_orow
	sta wp
	lda _wsxh+256,x
@w:	adc #>_orow
	sta wp+1
	lda (wp)
	sta lo
	ldy #1
	lda (wp),y
	tay                     ; (the high byte)
	ldx ci
	lda _t_r8,y
	clc
	adc _wsrl,x
	sta _wsrl,x
	bcc @1
	inc _wsrh,x
@1:	lda _t_gh,y
	ldy lo
	ora _t_gl,y
	clc
	adc _wsgl,x
	sta _wsgl,x
	bcc @2
	inc _wsgh,x
@2:	lda _t_b8,y
	clc
	adc _wsbl,x
	sta _wsbl,x
	bcc @3
	inc _wsbh,x
@3:	inc cc                  ; the next sample (the next card every 4)
	lda cc
	cmp #4
	bne @4
	stz cc
	inc ci
@4:	inc xi
	bne @5
	inc xh
@5:	lda xh
	jeq @l
	lda xi
	cmp #64                 ; (320: 256 + 64)
	jne @l
	rts

; the square / 4 of |a - y's colour| (x: the channel's table offset) added
; to dl, dh
.macro DIST m, t
	lda m
	sec
	sbc t,x
	bcs :+
	eor #$FF
	inc a
:	tay
	clc
	lda _wsql,y
	adc dl
	sta dl
	lda _wsqh,y
	adc dh
	sta dh
.endmacro

_wall_near:
	lda _wn0
	sta best
	sta k
	lda _wnn
	sta n
	lda #$FF
	sta bl
	sta bh
wn_c:	lda n
	jeq wn_r
	stz dl
	stz dh
	ldx k
	DIST _wm0, _wr
	DIST _wm1, _wg
	DIST _wm2, _wb
	lda dl                  ; d < best's: this one
	cmp bl
	lda dh
	sbc bh
	bcs wn_n
	lda dl
	sta bl
	lda dh
	sta bh
	lda k
	sta best
wn_n:	inc k
	dec n
	jmp wn_c
wn_r:	lda best
	ldx #0
	rts
