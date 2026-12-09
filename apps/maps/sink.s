; Veranda Maps (DECISIONS V443): the PNG decoder's sink (the SDK's
; pixsink.h), in main RAM: a tile decoded by the X16 (no modem firmware)
; becomes a row of indices into the tile's own colours (tpal), made as
; they come: each pixel's colour rounded to VERA's 12 bits (a channel
; (15 v + 127) / 255), the cell's index from the table in bank cbank
; ($A000 + the colour: index + 1, 0 none yet), a new colour the next index
; (255 at most; after them the nearest by 3 |R| + 4 |G| + 2 |B|); at the
; row's end view.c's prow packs it into the tile's file.
;
;   _png_rowgo, _png_px (png_r, png_g, png_b), _png_row
;   _sk_ncol    the colours so far (sink_reset: 0, the table cleared)
;
; MIT licence (see LICENSE).

.setcpu "65C02"

.export _png_rowgo, _png_px, _png_row, _sk_ncol, _sink_reset
.import png_r, png_g, png_b
.importzp png_zq
.import _row, _tpal, _cbank, _prow

RAMBANK = $00
TQ      = $B000                 ; (bank cbank) a channel's 4 bits: (15 v + 127) / 255
TQ16    = $B100                 ;   the same << 4

.segment "RODATA"
w3:	.byte 0, 3, 6, 9, 12, 15, 18, 21, 24, 27, 30, 33, 36, 39, 42, 45
w4:	.byte 0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60
w2:	.byte 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30

.segment "BSS"
_sk_ncol: .res 1
px:	.res 1
chi:	.res 1
clo:	.res 1
kb:	.res 1
bi:	.res 1
bd:	.res 1
k:	.res 1
d:	.res 1
t1:	.res 1
t2:	.res 1
tq0:	.res 1
tqs:	.res 2

.segment "CODE"

; the table cleared, no colours
_sink_reset:
	stz _sk_ncol
	lda RAMBANK
	sta kb
	lda _cbank
	sta RAMBANK
	lda #$A0
	sta png_zq+1
	stz png_zq
	ldx #16
	lda #0
	tay
@c:	sta (png_zq),y
	iny
	bne @c
	inc png_zq+1
	dex
	bne @c
	ldx #0                  ; the tables: v * 15 + 127 / 255, a running sum
	stx tq0
	lda #127
	sta tqs
	stz tqs+1
@t:	lda tq0
	sta TQ,x
	asl a
	asl a
	asl a
	asl a
	sta TQ16,x
	clc                     ; sum += 15; while sum >= 255: q++, sum -= 255
	lda tqs
	adc #15
	sta tqs
	bcc :+
	inc tqs+1
:	lda tqs+1
	bne @s
	lda tqs
	cmp #255
	bcc @n
@s:	sec
	lda tqs
	sbc #255
	sta tqs
	lda tqs+1
	sbc #0
	sta tqs+1
	inc tq0
@n:	inx
	bne @t
	lda kb
	sta RAMBANK
	rts

_png_rowgo:
	stz px
	rts

_png_row:
	jmp _prow

_png_px:
	ldx png_r               ; (the decoder's bytes: its overlay's bank, mapped now)
	ldy png_g
	lda png_b
	sta t2
	lda RAMBANK
	sta kb
	lda _cbank
	sta RAMBANK
	lda TQ,x
	sta chi
	lda TQ16,y
	ldx t2
	ora TQ,x
	sta clo
	sta png_zq
	lda chi
	clc
	adc #$A0
	sta png_zq+1
	lda (png_zq)
	beq @new
	dec a
@put:	ldx kb
	stx RAMBANK
	ldx px
	sta _row,x
	inc px
	rts
@new:	lda _sk_ncol
	cmp #255
	beq @near
	inc a                   ; (index + 1 in the cell)
	sta (png_zq)
	dec a
	sta _sk_ncol
	inc _sk_ncol
	asl a                   ; tpal[index] = the colour
	tax
	bcs @hi
	lda clo
	sta _tpal,x
	lda chi
	sta _tpal+1,x
	txa
	lsr a
	bra @put
@hi:	lda clo
	sta _tpal+256,x
	lda chi
	sta _tpal+257,x
	txa
	lsr a
	ora #$80
	bra @put
; (255 colours already) the nearest, 3 |R| + 4 |G| + 2 |B|, kept in the cell
@near:	lda #$FF
	sta bd
	stz bi
	stz k
@n:	lda k
	asl a
	tax
	bcs @nh
	lda _tpal+1,x
	sta t1
	lda _tpal,x
	bra @c
@nh:	lda _tpal+257,x
	sta t1
	lda _tpal+256,x
@c:	sta t2
	lda t1                  ; 3 |R - r|
	sec
	sbc chi
	bcs :+
	eor #$FF
	inc a
:	tay
	lda w3,y
	sta d
	lda t2                  ; 4 |G - g|
	lsr a
	lsr a
	lsr a
	lsr a
	sta t1
	lda clo
	lsr a
	lsr a
	lsr a
	lsr a
	sec
	sbc t1
	bcs :+
	eor #$FF
	inc a
:	tay
	lda w4,y
	clc
	adc d
	sta d
	lda t2                  ; 2 |B - b|
	and #15
	sta t1
	lda clo
	and #15
	sec
	sbc t1
	bcs :+
	eor #$FF
	inc a
:	tay
	lda w2,y
	clc
	adc d
	cmp bd
	bcs @nx
	sta bd
	lda k
	sta bi
@nx:	inc k
	lda k
	cmp #255
	beq :+
	jmp @n
:
	lda bi
	inc a
	sta (png_zq)
	lda bi
	jmp @put
