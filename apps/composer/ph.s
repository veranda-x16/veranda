; ph.s -- Veranda Composer: the playhead, a line 2 pixels wide drawn by
; VERA sprites 2-7 stacked (8 x 64 pixels each, 4 bpp, one 256-byte
; picture at $17C00 they share: sprite slot 2's room, free while a program
; runs, DECISIONS V193). A move is a few attribute writes, nothing of the
; bitmap is touched (DECISIONS V217: the spike). Z-depth 2: between the
; colour map (layer 0) and the bitmap (layer 1), so the grid's and the
; notes' ink stays over it. Menus and dialog boxes are drawn in the bitmap
; too, so the program hides it while one is open (ui.c).
;
; From the main loop; VERA's port 0 and CTRL kept.
;
; MIT licence (see LICENSE).

.include "x16hw.inc"
.export _ph_show, _ph_hide, _ph_colour
.importzp ptr1, tmp1, tmp2
.import popa

PIC   = $17C00
ATTR  = $1FC00 + 2 * 8          ; sprite 2's attributes

.segment "BSS"
shown:	.res 1                  ; the sprites in use (0: hidden)
col:	.res 1                  ; the line's palette entry
keep:	.res 4

.segment "CODE"

Save:	php
	sei
	pla
	sta tmp2                ; (the flags, for Back)
	lda VERA_CTRL
	sta keep
	stz VERA_CTRL
	lda VERA_ADDR_L
	sta keep+1
	lda VERA_ADDR_M
	sta keep+2
	lda VERA_ADDR_H
	sta keep+3
	rts
Back:	lda keep+1
	sta VERA_ADDR_L
	lda keep+2
	sta VERA_ADDR_M
	lda keep+3
	sta VERA_ADDR_H
	lda keep
	sta VERA_CTRL
	lda tmp2
	pha
	plp
	rts

; void ph_colour(unsigned char c): the line in palette entry c (the
; picture written: each row's first byte two pixels of c)
_ph_colour:
	sta col
	jsr Save
	lda #<PIC
	sta VERA_ADDR_L
	lda #>PIC
	sta VERA_ADDR_M
	lda #^PIC | $10
	sta VERA_ADDR_H
	lda col
	asl
	asl
	asl
	asl
	ora col
	tax
	ldy #64
@r:	stx VERA_DATA0
	stz VERA_DATA0
	stz VERA_DATA0
	stz VERA_DATA0
	dey
	bne @r
	jmp Back

; void ph_show(unsigned int x, unsigned char top, unsigned char rows): the
; line at pixel column x from card row top, rows card rows down (64-pixel
; sprites, the last one 8, 16 or 32 pixels: rows*8 in at most 6 sprites)
_ph_show:
	sta tmp1                ; rows
	jsr popa
	sta top
	jsr popa
	sta xl
	jsr popa
	sta xh
	jsr Save
	lda top                 ; y = top * 8
	stz yh
	asl
	rol yh
	asl
	rol yh
	asl
	rol yh
	sta yl
	lda #<ATTR
	sta VERA_ADDR_L
	lda #>ATTR
	sta VERA_ADDR_M
	lda #^ATTR | $10
	sta VERA_ADDR_H
	stz n
@s:	lda tmp1                ; rows left: a sprite of 64, 32, 16 or 8
	beq @off
	ldx #3                  ; (height code 3: 64)
	ldy #8
	cmp #8
	bcs @h
	ldx #2
	ldy #4
	cmp #4
	bcs @h
	ldx #1
	ldy #2
	cmp #2
	bcs @h
	ldx #0
	ldy #1
@h:	sty ptr1                ; its card rows
	txa
	lsr
	ror
	ror                     ; (code into bits 7-6)
	sta ptr1+1
	lda #<(PIC >> 5)
	sta VERA_DATA0
	lda #>(PIC >> 5)        ; (4 bpp)
	sta VERA_DATA0
	lda xl
	sta VERA_DATA0
	lda xh
	sta VERA_DATA0
	lda yl
	sta VERA_DATA0
	lda yh
	sta VERA_DATA0
	lda #$08                ; Z-depth 2
	sta VERA_DATA0
	lda ptr1+1              ; height, width 8, palette offset 0
	sta VERA_DATA0
	lda ptr1                ; y += rows * 8
	asl
	asl
	asl
	clc
	adc yl
	sta yl
	bcc @y
	inc yh
@y:	sec
	lda tmp1
	sbc ptr1
	sta tmp1
	inc n
	lda n
	cmp #6
	bcc @s
@off:	lda n                   ; the rest of 2-7 off
	sta shown
@o:	lda n
	cmp #6
	bcs @x
	ldx #6
@z:	stz VERA_DATA0
	dex
	bne @z
	stz VERA_DATA0          ; (Z-depth 0: off)
	stz VERA_DATA0
	inc n
	bra @o
@x:	jmp Back

; void ph_hide(void)
_ph_hide:
	jsr Save
	lda #<(ATTR + 6)
	sta VERA_ADDR_L
	lda #>(ATTR + 6)
	sta VERA_ADDR_M
	lda #^ATTR | $40        ; (step 8: each sprite's byte 6)
	sta VERA_ADDR_H
	ldx #6
@l:	stz VERA_DATA0
	dex
	bne @l
	stz shown
	jmp Back

.segment "BSS"
top:	.res 1
xl:	.res 1
xh:	.res 1
yl:	.res 1
yh:	.res 1
n:	.res 1
