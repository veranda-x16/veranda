; Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
; DECISIONS V300, V310): the C decoders' pixels across, picscale.c's
; ps_put in assembly.
;
; An output pixel is the mean of the input pixels that end in it,
; (sum + n / 2) / n, as pngcore.s and jpegcore.s make it. Here without a
; division: each input channel c adds T[c] = ceil(c * 65536 / n) to a sum
; of 24 bits that started at T[n / 2], so the sum's top byte is the mean
; (exact for n up to 255: picscale.c's ps_start refuses more). An output
; column has n0 or n0 + 1 input pixels (ps_cbits: a bit a column, set for
; n0 + 1), each with its table (ps_t0, ps_t1: pages lo, mid, hi). A
; picture shown at its size or larger (ps_fast) has no sums: each input
; pixel is shown once or twice as it is.
;
;   ps_put       an input pixel: ps_r, ps_g, ps_b (changed: the output
;                pixel when one ends here)
;   ps_fill(n)   n input pixels of ps_r, ps_g, ps_b
;   ps_col0      a shown row's start (picscale.c's ps_in)
;
; The zero page: ZEROPAGE (or ZEROPAGE2 with --asm-define PIC_ZP2), 15
; bytes. A, X, Y are not kept; the sink (_ps_px) is called with the
; output pixel in ps_r, ps_g, ps_b.
;
; MIT licence (see LICENSE).

.setcpu "65C02"
.include "pixsink.inc"

.export _ps_put, _ps_fill, _ps_col0
.export _ps_fast, _ps_shown, _ps_n0, _ps_accx, _ps_cbits, _ps_t0, _ps_t1, _ps_b0, _ps_b1
.import _ps_r, _ps_g, _ps_b, _ps_px, _pw, _pow_
; (V320) for a decoder's own loop of input pixels (bmprow.s): the sums,
; the column's table and its bit, select
.exportzp ps_tl := tl, ps_tm := tm, ps_th := th, ps_sr := sr, ps_sg := sg, ps_sb := sb
.export ps_select := select, ps_cidx := cidx, ps_cmask := cmask

PS_COLMAX = 1024                ; (pixsink.h's)

; (V324) PIC_ZPU: the zero page in a segment of its own, GIFZP (Veranda
; Pictures' linker configuration puts it where the other decoders' is)
.ifdef PIC_ZPU
.segment "GIFZP": zeropage
.elseif .defined(PIC_ZP2)
.segment "ZEROPAGE2": zeropage
.else
.segment "ZEROPAGE"
.endif
tl:	.res 2                  ; the column's table: its lo, mid and hi pages
tm:	.res 2
th:	.res 2
sr:	.res 3                  ; the sums
sg:	.res 3
sb:	.res 3

.segment "BSS"
_ps_fast:	.res 1
_ps_shown:	.res 1
_ps_n0:	.res 1
_ps_accx:	.res 2
_ps_cbits:	.res PS_COLMAX / 8
_ps_t0:	.res 768
_ps_t1:	.res 768
_ps_b0:	.res 3
_ps_b1:	.res 3
cidx:	.res 1                  ; the column's bit: its byte, its mask
cmask:	.res 1
fn:	.res 2
fr:	.res 1
fg:	.res 1
fb:	.res 1

.segment "CODE"

; a = 0: the table of n0, else of n0 + 1; the sums its bias
select:
	bne @one
	lda #<_ps_t0
	sta tl
	lda #>_ps_t0
	sta tl+1
	lda #<(_ps_t0 + 256)
	sta tm
	lda #>(_ps_t0 + 256)
	sta tm+1
	lda #<(_ps_t0 + 512)
	sta th
	lda #>(_ps_t0 + 512)
	sta th+1
	ldx #0
	bra @bias
@one:	lda #<_ps_t1
	sta tl
	lda #>_ps_t1
	sta tl+1
	lda #<(_ps_t1 + 256)
	sta tm
	lda #>(_ps_t1 + 256)
	sta tm+1
	lda #<(_ps_t1 + 512)
	sta th
	lda #>(_ps_t1 + 512)
	sta th+1
	ldx #_ps_b1 - _ps_b0
@bias:	lda _ps_b0,x
	sta sr
	sta sg
	sta sb
	lda _ps_b0+1,x
	sta sr+1
	sta sg+1
	sta sb+1
	lda _ps_b0+2,x
	sta sr+2
	sta sg+2
	sta sb+2
	rts

; a shown row's first column
_ps_col0:
	lda _ps_fast
	bne @r
	stz cidx
	lda #1
	sta cmask
	lda _ps_cbits
	and #1
	jmp select
@r:	rts

; n (a/x) pixels of ps_r, ps_g, ps_b
_ps_fill:
	sta fn
	stx fn+1
	lda _ps_r
	sta fr
	lda _ps_g
	sta fg
	lda _ps_b
	sta fb
@l:	lda fn
	ora fn+1
	beq @r
	lda fr
	sta _ps_r
	lda fg
	sta _ps_g
	lda fb
	sta _ps_b
	jsr _ps_put
	lda fn
	bne @d
	dec fn+1
@d:	dec fn
	bra @l
@r:	rts

; an input pixel
_ps_put:
	lda _ps_shown
	bne @go
	rts
@go:	lda _ps_fast
	beq @slow
	jmp fast
@slow:	ldy _ps_r
	clc
	lda (tl),y
	adc sr
	sta sr
	lda (tm),y
	adc sr+1
	sta sr+1
	lda (th),y
	adc sr+2
	sta sr+2
	ldy _ps_g
	clc
	lda (tl),y
	adc sg
	sta sg
	lda (tm),y
	adc sg+1
	sta sg+1
	lda (th),y
	adc sg+2
	sta sg+2
	ldy _ps_b
	clc
	lda (tl),y
	adc sb
	sta sb
	lda (tm),y
	adc sb+1
	sta sb+1
	lda (th),y
	adc sb+2
	sta sb+2
	clc
	lda _ps_accx
	adc _pow_
	sta _ps_accx
	lda _ps_accx+1
	adc _pow_+1
	sta _ps_accx+1
	cmp _pw+1               ; (accx >= pw: the column ends)
	bcc rts1
	bne @emit
	lda _ps_accx
	cmp _pw
	bcc rts1
@emit:	sec
	lda _ps_accx
	sbc _pw
	sta _ps_accx
	lda _ps_accx+1
	sbc _pw+1
	sta _ps_accx+1
	lda sr+2
	sta _ps_r
	lda sg+2
	sta _ps_g
	lda sb+2
	sta _ps_b
	asl cmask               ; the next column's table
	bne @t
	rol cmask
	inc cidx
@t:	ldx cidx
	lda _ps_cbits,x
	and cmask
	jsr select
	jmp _ps_px
rts1:	rts

; (at its size or larger) the pixel once for each column that ends here
fast:	clc
	lda _ps_accx
	adc _pow_
	sta _ps_accx
	lda _ps_accx+1
	adc _pow_+1
	sta _ps_accx+1
@l:	lda _ps_accx+1
	cmp _pw+1
	bcc rts1
	bne @e
	lda _ps_accx
	cmp _pw
	bcc rts1
@e:	sec
	lda _ps_accx
	sbc _pw
	sta _ps_accx
	lda _ps_accx+1
	sbc _pw+1
	sta _ps_accx+1
	jsr _ps_px
	bra @l
