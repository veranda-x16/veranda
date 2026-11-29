; grid.s -- Veranda Composer: a card row's 8 pixel rows put on the
; foreground in one call (V218: the piano roll's rows and keys, the
; plan's "a row in one call"; textkit's putrow.s does the same for text):
; VRAM 0, 80 bytes a pixel row, port 0 stepping by 1 along a row. From the
; main loop; VERA's port 0 and CTRL kept; nothing else of the kernel's
; drawing is in progress then (the interrupt saves VERA's ports itself).
;
; MIT licence (see LICENSE).

.include "x16hw.inc"
.export _co_rows, _co_cmap, _gr_x, _gr_w, _gr_y
.importzp ptr1, ptr2, tmp1, tmp2

.segment "BSS"
_gr_x:	.res 1                  ; the first byte's column (cards)
_gr_w:	.res 1                  ; bytes a row
_gr_y:	.res 2                  ; the first pixel row
keep:	.res 4

.segment "CODE"

; void __fastcall__ co_rows(const unsigned char *src): 8 rows of gr_w bytes
; from src (one after the other) to the foreground at gr_x, gr_y
_co_rows:
	sta ptr1
	stx ptr1+1
	php
	sei
	lda VERA_CTRL
	sta keep
	stz VERA_CTRL
	lda VERA_ADDR_L
	sta keep+1
	lda VERA_ADDR_M
	sta keep+2
	lda VERA_ADDR_H
	sta keep+3
	plp
	; ptr2 = gr_y * 80 + gr_x
	lda _gr_y
	sta ptr2
	lda _gr_y+1
	sta ptr2+1
	asl ptr2                ; * 16
	rol ptr2+1
	asl ptr2
	rol ptr2+1
	asl ptr2
	rol ptr2+1
	asl ptr2
	rol ptr2+1
	lda ptr2                ; tmp = y * 16
	sta tmp1
	lda ptr2+1
	sta tmp2
	asl ptr2                ; * 64
	rol ptr2+1
	asl ptr2
	rol ptr2+1
	clc
	lda ptr2
	adc tmp1
	sta ptr2
	lda ptr2+1
	adc tmp2
	sta ptr2+1
	clc
	lda ptr2
	adc _gr_x
	sta ptr2
	bcc @a
	inc ptr2+1
@a:	ldx #8
@r:	php
	sei
	stz VERA_CTRL
	lda ptr2
	sta VERA_ADDR_L
	lda ptr2+1
	sta VERA_ADDR_M
	lda #VERA_INC1
	sta VERA_ADDR_H
	ldy #0
@b:	lda (ptr1),y
	sta VERA_DATA0
	iny
	cpy _gr_w
	bne @b
	plp
	clc                     ; the next row: src + w, address + 80
	lda ptr1
	adc _gr_w
	sta ptr1
	bcc @s
	inc ptr1+1
@s:	clc
	lda ptr2
	adc #80
	sta ptr2
	bcc @n
	inc ptr2+1
@n:	dex
	bne @r
	php
	sei
	lda keep+1
	sta VERA_ADDR_L
	lda keep+2
	sta VERA_ADDR_M
	lda keep+3
	sta VERA_ADDR_H
	lda keep
	sta VERA_CTRL
	plp
	rts

; void __fastcall__ co_cmap(const unsigned char *src): gr_w cards' paper
; colours (a byte each, its low nibble) into the colour map's card row
; gr_y / 8 from card gr_x: what ColorRect(COLOR_BUF) does when no menu or
; box covers a card (the program draws only then): the map at $1AC00, 256
; bytes a row, 2 a card (the tile, 0; the attribute, the colour in its high
; nibble; kernel/s/color.s)
MAP = $1AC00
_co_cmap:
	sta ptr1
	stx ptr1+1
	php
	sei
	lda VERA_CTRL
	sta keep
	stz VERA_CTRL
	lda VERA_ADDR_L
	sta keep+1
	lda VERA_ADDR_M
	sta keep+2
	lda VERA_ADDR_H
	sta keep+3
	lda _gr_x               ; MAP + 256 * (y / 8) + 2 * x
	asl
	sta VERA_ADDR_L
	lda _gr_y+1             ; (y / 8: y < 480)
	lsr
	lda _gr_y
	ror
	lsr
	lsr
	clc
	adc #>MAP
	sta VERA_ADDR_M
	lda #^MAP | VERA_INC1
	sta VERA_ADDR_H
	ldy #0
@c:	stz VERA_DATA0
	lda (ptr1),y
	asl
	asl
	asl
	asl
	sta VERA_DATA0
	iny
	cpy _gr_w
	bne @c
	lda keep+1
	sta VERA_ADDR_L
	lda keep+2
	sta VERA_ADDR_M
	lda keep+3
	sta VERA_ADDR_H
	lda keep
	sta VERA_CTRL
	plp
	rts

;---------------------------------------------------------------- pictures (V219)
; void pic_put(unsigned char mode): a picture from a RAM bank (pics.h: the
; data overlays 9 and 10) to the foreground, card-aligned: pk_h card rows
; of pk_w bytes from pk_src in bank pk_bank, at card pk_x, card row pk_y.
; mode: PIC_COPY; PIC_INV (inverted); PIC_2X (each pixel 2 x 2: a 32 x 32
; picture as 64 x 64). The papers are the caller's (theme_rect).
.export _pic_put, _pk_bank, _pk_src, _pk_x, _pk_y, _pk_w, _pk_h
.segment "BSS"
_pk_bank:	.res 1
_pk_src:	.res 2
_pk_x:		.res 1
_pk_y:		.res 1
_pk_w:		.res 1
_pk_h:		.res 1
pmode:		.res 1
prows:		.res 1
pbank:		.res 1
dbuf:		.res 16
.segment "RODATA"
dbl:	.byte $00, $03, $0C, $0F, $30, $33, $3C, $3F, $C0, $C3, $CC, $CF, $F0, $F3, $FC, $FF
.segment "CODE"
_pic_put:
	sta pmode
	lda _pk_src
	sta ptr1
	lda _pk_src+1
	sta ptr1+1
	; ptr2 = pk_y * 640 + pk_x = (pk_y * 5) << 7 + pk_x
	lda _pk_y
	sta ptr2
	stz ptr2+1
	asl ptr2
	rol ptr2+1
	asl ptr2
	rol ptr2+1
	clc
	lda ptr2
	adc _pk_y
	sta ptr2
	lda ptr2+1
	adc #0
	sta ptr2+1
	ldx #7
@m:	asl ptr2
	rol ptr2+1
	dex
	bne @m
	clc
	lda ptr2
	adc _pk_x
	sta ptr2
	bcc @a
	inc ptr2+1
@a:	lda _pk_h               ; the source's pixel rows
	asl a
	asl a
	asl a
	sta prows
	php
	sei
	lda VERA_CTRL
	sta keep
	stz VERA_CTRL
	lda VERA_ADDR_L
	sta keep+1
	lda VERA_ADDR_M
	sta keep+2
	lda VERA_ADDR_H
	sta keep+3
	plp
	lda $00
	sta pbank
@row:	php
	sei
	lda _pk_bank
	sta $00
	lda pmode
	cmp #2
	beq @dbl
	stz VERA_CTRL
	lda ptr2
	sta VERA_ADDR_L
	lda ptr2+1
	sta VERA_ADDR_M
	lda #VERA_INC1
	sta VERA_ADDR_H
	ldy #0
@b:	lda (ptr1),y
	ldx pmode
	beq @c
	eor #$FF
@c:	sta VERA_DATA0
	iny
	cpy _pk_w
	bne @b
	lda pbank
	sta $00
	plp
	jsr @next
	bra @nr
@dbl:	ldy #0                  ; (2x: the row's bytes doubled, written twice)
	ldx #0
@d:	lda (ptr1),y
	lsr a
	lsr a
	lsr a
	lsr a
	phy
	tay
	lda dbl,y
	sta dbuf,x
	inx
	ply
	lda (ptr1),y
	and #15
	phy
	tay
	lda dbl,y
	sta dbuf,x
	inx
	ply
	iny
	cpy _pk_w
	bne @d
	lda pbank
	sta $00
	plp
	jsr @two
	jsr @two
@nr:	clc                     ; the source's next row
	lda ptr1
	adc _pk_w
	sta ptr1
	bcc @s
	inc ptr1+1
@s:	dec prows
	beq @end
	jmp @row
@end:	php
	sei
	lda keep+1
	sta VERA_ADDR_L
	lda keep+2
	sta VERA_ADDR_M
	lda keep+3
	sta VERA_ADDR_H
	lda keep
	sta VERA_CTRL
	plp
	rts
@two:	php                     ; dbuf (2 pk_w bytes) to the row at ptr2, then the next
	sei
	stz VERA_CTRL
	lda ptr2
	sta VERA_ADDR_L
	lda ptr2+1
	sta VERA_ADDR_M
	lda #VERA_INC1
	sta VERA_ADDR_H
	lda _pk_w
	asl a
	sta tmp1
	ldx #0
@t:	lda dbuf,x
	sta VERA_DATA0
	inx
	cpx tmp1
	bne @t
	plp
@next:	clc                     ; the next row on the screen
	lda ptr2
	adc #80
	sta ptr2
	bcc @n
	inc ptr2+1
@n:	rts
