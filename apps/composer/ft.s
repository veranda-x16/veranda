; ft.s -- Veranda Composer's fast text (DECISIONS V219): the kernel's own
; UI font (12 rows) and system font (9 rows), the same glyphs, drawn by our
; own blitter instead of the kernel's text. A string is composed in a
; buffer in main RAM, a byte column of 16 pixel rows after another, each
; glyph's rows shifted into place; then each column is put on the
; foreground's bitmap (VRAM 0, 80 bytes a pixel row) down its rows through
; VERA's two ports stepping by 80: port 0 reads a byte, port 1 writes it
; back with the text ORed in (or cut out of it: FT_CUT). The glyphs were
; taken from the kernel's own drawing at the start (init.c), into a RAM
; bank of their own:
;
;   font f at $A000 + f * $0C00 (0 the UI font, 1 the system font):
;     +$00  the widths of characters 32-127 (96 bytes)
;     +$60  the height; +$61 the baseline
;     +$80  each glyph's offset in this bank, low bytes (96); +$E0 high
;     +$140 the glyphs: each one h bytes (the left 8 pixels of its rows),
;           then h bytes (the next 8)
;
; As ui_text: x, y the top left of the text's band (the glyphs' top row at
; y + 2), the width back; bold (FT_BOLD) as the kernel's: each glyph ORed
; with itself a pixel to the right, a pixel wider.
;
; From the main loop, with no menu or box over the place (the program
; draws only then, grid.s); VERA's ports and CTRL kept.
;
; bk_put and bk_get: bytes between main RAM and a RAM bank.
;
; MIT licence (see LICENSE).

.include "x16hw.inc"
.export _ft_text, _ft_width, _ft_bank, _ft_h, _bk_put, _bk_get, _ft_colb
.importzp ptr1, ptr2, ptr3, ptr4, tmp1, tmp2, tmp3, tmp4, sreg, regsave
.import popa, popax

RAMB = $00
RW   = 48                       ; the buffer's byte columns (376 pixels)
FT_BOLD = 1
FT_SMALL = 2
FT_CUT = 4
INC80 = $C0                     ; ADDR_H: the address steps by 80 (increment 12)

p0  = ptr1                      ; the glyph's three byte columns in the buffer
p1  = ptr2
p2  = regsave
ghi = ptr3                      ; its rows' left bytes, right bytes
glo = regsave+2
gb  = sreg                      ; a row shifted: a, gb, gc
gc  = sreg+1

.segment "BSS"
_ft_bank:	.res 1
_ft_h:		.res 1          ; the last string's font's height
sbuf:		.res 64         ; the string (copied below $A000)
_ft_colb:
colb:		.res RW * 16    ; the buffer: byte column c's rows at 16 c (and the ZSM export's log: zsm.c)
mode:		.res 1
fx:		.res 2
fy:		.res 2
nb:		.res 1          ; byte columns to put
bank:		.res 1
fb:		.res 2          ; the font's base
keep:		.res 8
ci:		.res 1
px:		.res 2          ; the pen, in pixels from x & ~7
gw:		.res 1

.segment "CODE"

; s (ptr1) to sbuf
Copy:	ldy #0
@c:	lda (ptr1),y
	sta sbuf,y
	beq @e
	iny
	cpy #63
	bne @c
	lda #0
	sta sbuf,y
@e:	rts

; the font for mode: fb, ptr4 its base; its bank mapped (the caller's in bank)
Font:	lda RAMB
	sta bank
	lda _ft_bank
	sta RAMB
	stz fb
	stz ptr4
	lda mode
	and #FT_SMALL
	beq @u
	lda #$AC
	bra @s
@u:	lda #$A0
@s:	sta fb+1
	sta ptr4+1
	ldy #$60
	lda (ptr4),y
	sta _ft_h
	rts

; px on by sbuf's width (the font mapped)
Width:	ldx #0
@l:	lda sbuf,x
	beq @e
	jsr Glyph
	tay
	lda (ptr4),y
	clc
	adc px
	sta px
	bcc @b
	inc px+1
@b:	lda mode
	and #FT_BOLD
	beq @n
	inc px
	bne @n
	inc px+1
@n:	inx
	bne @l
@e:	rts

; a: a character -> a: its index 0-95 ('?' for others)
Glyph:	sec
	sbc #32
	bcc @q
	cmp #96
	bcc @r
@q:	lda #'?' - 32
@r:	rts

; unsigned int ft_width(const char *s, unsigned char mode)
_ft_width:
	sta mode
	jsr popax
	sta ptr1
	stx ptr1+1
	jsr Copy
	jsr Font
	stz px
	stz px+1
	jsr Width
	lda bank
	sta RAMB
	lda px
	ldx px+1
	rts

; unsigned int ft_text(unsigned int x, unsigned int y, const char *s, unsigned char mode)
_ft_text:
	sta mode
	jsr popax
	sta ptr1
	stx ptr1+1
	jsr popax
	sta fy
	stx fy+1
	jsr popax
	sta fx
	stx fx+1
	jsr Copy
	jsr Font
	; the byte columns: (x & 7 + width + 1 + 7) / 8, at most RW - 2
	lda fx
	and #7
	sta px
	stz px+1
	jsr Width
	lda px
	clc
	adc #8
	sta tmp1
	lda px+1
	adc #0
	lsr a
	ror tmp1
	lsr a
	ror tmp1
	lsr a
	ror tmp1
	lda tmp1
	cmp #RW - 1
	bcc @nb
	lda #RW - 2
@nb:	sta nb
	; the columns cleared: 16 nb bytes
	lda #<colb
	sta p0
	lda #>colb
	sta p0+1
	ldx nb
@cr:	ldy #15
	lda #0
@cb:	sta (p0),y
	dey
	bpl @cb
	clc
	lda p0
	adc #16
	sta p0
	bcc @cn
	inc p0+1
@cn:	dex
	bne @cr
	; each glyph into the columns
	lda fx
	and #7
	sta px
	stz px+1
	stz ci
@g:	ldx ci
	lda sbuf,x
	bne @g1
	jmp @put
@g1:	jsr Glyph
	tay
	lda px+1                ; col = px / 8 (px < 512)
	lsr a
	lda px
	ror a
	lsr a
	lsr a
	cmp #RW - 2
	bcc @g2
	jmp @put                ; (past the buffer: the rest left out)
@g2:	stz p0+1                ; p0 = colb + 16 col, p1 = p0 + 16, p2 = p0 + 32
	asl a
	asl a
	asl a
	rol p0+1
	asl a
	rol p0+1
	clc
	adc #<colb
	sta p0
	lda p0+1
	adc #>colb
	sta p0+1
	clc
	lda p0
	adc #16
	sta p1
	lda p0+1
	adc #0
	sta p1+1
	clc
	lda p0
	adc #32
	sta p2
	lda p0+1
	adc #0
	sta p2+1
	stz ptr4                ; the width
	lda (ptr4),y
	sta gw
	lda #$80                ; ghi = fb + goff, glo = ghi + h
	sta ptr4
	lda (ptr4),y
	clc
	adc fb
	sta ghi
	lda #$E0
	sta ptr4
	lda (ptr4),y
	adc fb+1
	sta ghi+1
	clc
	lda ghi
	adc _ft_h
	sta glo
	lda ghi+1
	adc #0
	sta glo+1
	lda px                  ; the shift: px & 7, as an entry into the unrolled shifts
	and #7
	tax
	lda #<@sh0
	sec
	sbc shoff,x
	sta @jmp+1
	lda #>@sh0
	sbc #0
	sta @jmp+2
	lda mode
	and #FT_BOLD
	sta tmp2
	ldy _ft_h
	dey
@row:	lda (glo),y
	sta gb
	ora (ghi),y
	beq @skip               ; (a blank row)
	stz gc
	lda tmp2
	beq @nob
	lda (ghi),y             ; (bold: ORed with itself a pixel to the right)
	lsr a
	lda gb
	ror a
	ora gb
	sta gb
	lda (ghi),y
	lsr a
	ora (ghi),y
	bra @jmp
@nob:	lda (ghi),y
@jmp:	jmp $FFFF
@sh7:	lsr a
	ror gb
	ror gc
@sh6:	lsr a
	ror gb
	ror gc
@sh5:	lsr a
	ror gb
	ror gc
@sh4:	lsr a
	ror gb
	ror gc
@sh3:	lsr a
	ror gb
	ror gc
@sh2:	lsr a
	ror gb
	ror gc
@sh1:	lsr a
	ror gb
	ror gc
@sh0:	ora (p0),y
	sta (p0),y
	lda gb
	ora (p1),y
	sta (p1),y
	lda gc
	beq @skip
	ora (p2),y
	sta (p2),y
@skip:	dey
	bpl @row
	lda gw                  ; the pen on by the width (+ 1 bold)
	clc
	adc px
	sta px
	bcc @p1
	inc px+1
@p1:	lda tmp2
	beq @p2
	inc px
	bne @p2
	inc px+1
@p2:	inc ci
	jmp @g

@put:	lda bank
	sta RAMB
	; the address: (y + 2) * 80 + x / 8
	clc
	lda fy
	adc #2
	sta ptr4
	lda fy+1
	adc #0
	sta ptr4+1
	asl ptr4                ; * 16
	rol ptr4+1
	asl ptr4
	rol ptr4+1
	asl ptr4
	rol ptr4+1
	asl ptr4
	rol ptr4+1
	lda ptr4
	sta tmp1
	lda ptr4+1
	sta tmp2
	asl ptr4                ; * 64
	rol ptr4+1
	asl ptr4
	rol ptr4+1
	clc
	lda ptr4
	adc tmp1
	sta ptr4
	lda ptr4+1
	adc tmp2
	sta ptr4+1
	lda fx+1                ; + x / 8 (x < 640)
	sta tmp2
	lda fx
	lsr tmp2
	ror a
	lsr tmp2
	ror a
	lsr a
	sta tmp1                ; (V247) the columns cut at the screen's right edge:
	lda #80                 ; a long status line no longer wraps to the left
	sec
	sbc tmp1
	cmp nb
	bcs @fit
	sta nb
@fit:	lda tmp1
	clc
	adc ptr4
	sta ptr4
	bcc @a1
	inc ptr4+1
@a1:	lda #<colb
	sta p0
	lda #>colb
	sta p0+1
	lda nb
	sta tmp3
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
	lda #1
	sta VERA_CTRL
	lda VERA_ADDR_L
	sta keep+4
	lda VERA_ADDR_M
	sta keep+5
	lda VERA_ADDR_H
	sta keep+6
	plp
	lda mode
	and #FT_CUT
	sta tmp4
@pc:	php                     ; a byte column down its rows
	sei
	stz VERA_CTRL
	lda ptr4
	sta VERA_ADDR_L
	lda ptr4+1
	sta VERA_ADDR_M
	lda #INC80
	sta VERA_ADDR_H
	lda #1
	sta VERA_CTRL
	lda ptr4
	sta VERA_ADDR_L
	lda ptr4+1
	sta VERA_ADDR_M
	lda #INC80
	sta VERA_ADDR_H
	ldy #0
	lda tmp4
	bne @cut
@or:	lda (p0),y
	ora VERA_DATA0
	sta VERA_DATA1
	iny
	cpy _ft_h
	bne @or
	bra @pn
@cut:	lda (p0),y
	eor #$FF
	and VERA_DATA0
	sta VERA_DATA1
	iny
	cpy _ft_h
	bne @cut
@pn:	plp
	clc
	lda p0
	adc #16
	sta p0
	bcc @p3
	inc p0+1
@p3:	inc ptr4
	bne @p4
	inc ptr4+1
@p4:	dec tmp3
	bne @pc
	php
	sei
	lda #1
	sta VERA_CTRL
	lda keep+4
	sta VERA_ADDR_L
	lda keep+5
	sta VERA_ADDR_M
	lda keep+6
	sta VERA_ADDR_H
	stz VERA_CTRL
	lda keep+1
	sta VERA_ADDR_L
	lda keep+2
	sta VERA_ADDR_M
	lda keep+3
	sta VERA_ADDR_H
	lda keep
	sta VERA_CTRL
	plp
	sec                     ; the width: px - (x & 7)
	lda fx
	and #7
	sta tmp1
	lda px
	sbc tmp1
	pha
	lda px+1
	sbc #0
	tax
	pla
	rts

.segment "RODATA"
shoff:	.byte 0, 5, 10, 15, 20, 25, 30, 35   ; (lsr a, ror zp, ror zp: 5 bytes a shift)

.segment "CODE"
; void bk_put(unsigned char bank, void *dst, const void *src, unsigned char n):
; n bytes (0 is 256) from src to dst, the bank mapped meanwhile (one of the
; two in the bank, the other below $A000); bk_get is the same call
_bk_put:
_bk_get:
	sta tmp1
	jsr popax
	sta ptr1
	stx ptr1+1
	jsr popax
	sta ptr2
	stx ptr2+1
	jsr popa
	ldx RAMB
	sta RAMB
	ldy #0
@l:	lda (ptr1),y
	sta (ptr2),y
	iny
	cpy tmp1
	bne @l
	stx RAMB
	rts
