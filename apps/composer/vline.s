; vline.s -- Veranda Composer (overlay 18, with regd.c; DECISIONS V237): a
; short horizontal line of ink straight into VERA's 1 bpp bitmap (VRAM 0,
; 80 bytes a row, bit 7 the left pixel), for the regions' small notes: the
; kernel's WHorizontalLine draws any pattern, clips and keeps a back
; screen; these lines are ink only, inside a region already cleared.
; Port 0 reads, port 1 writes the same bytes (each advancing by one).
;
; void __fastcall__ vhl(unsigned int x0): vh_x1, vh_y set first
;
; MIT licence (see LICENSE).
.include "x16hw.inc"
.export _vhl, _vh_x1, _vh_y
.segment "OVL18BSS"
_vh_x1:	.res 2
_vh_y:	.res 2
x0:	.res 2
hi:	.res 1                  ; (Div8's)
ad:	.res 2
fm:	.res 1                  ; the first byte's mask
lm:	.res 1                  ; the last's
nb:	.res 1                  ; the bytes between them

.segment "OVERLAY18"
_vhl:	sta x0
	stx x0 + 1
	lda _vh_y               ; y * 80 = y * 64 + y * 16
	sta ad
	lda _vh_y + 1
	sta ad + 1
	ldx #4
@m16:	asl ad
	rol ad + 1
	dex
	bne @m16
	lda ad                  ; (y * 16 kept in fm/lm for a moment)
	sta fm
	lda ad + 1
	sta lm
	asl ad
	rol ad + 1
	asl ad
	rol ad + 1
	clc
	lda ad
	adc fm
	sta ad
	lda ad + 1
	adc lm
	sta ad + 1
	ldx x0 + 1              ; + x0 / 8
	lda x0
	jsr Div8
	clc
	adc ad
	sta ad
	bcc @a
	inc ad + 1
@a:	; the bytes: x1 / 8 - x0 / 8
	ldx _vh_x1 + 1
	lda _vh_x1
	jsr Div8
	sta nb
	ldx x0 + 1
	lda x0
	jsr Div8
	eor #$FF
	sec
	adc nb
	sta nb                  ; (x1 / 8 - x0 / 8)
	lda x0
	and #7
	tax
	lda Rmask,x
	sta fm
	lda _vh_x1
	and #7
	tax
	lda Lmask,x
	sta lm
	lda VERA_CTRL
	and #$FE
	sta VERA_CTRL
	jsr Addr
	inc VERA_CTRL
	jsr Addr
	dec VERA_CTRL
	ldx nb
	bne @many
	lda fm                  ; one byte: both masks
	and lm
	ora VERA_DATA0
	sta VERA_DATA1
	rts
@many:	lda fm
	ora VERA_DATA0
	sta VERA_DATA1
	dex
	beq @last
@mid:	lda VERA_DATA0          ; (to move port 0 on)
	lda #$FF
	sta VERA_DATA1
	dex
	bne @mid
@last:	lda lm
	ora VERA_DATA0
	sta VERA_DATA1
	rts
Addr:	lda ad
	sta VERA_ADDR_L
	lda ad + 1
	sta VERA_ADDR_M
	lda #$10                ; (bank 0, one by one)
	sta VERA_ADDR_H
	rts
; (V330) A = (X:A) / 8, for x up to 2047: x / 8 had taken x's bit 8 only,
; so a note or a bar line at x 512-639 (bit 9) was drawn 512 pixels to the
; left, in the track's header, and a line from under 512 to past it ran
; on for about 200 bytes (black lines across the lanes)
Div8:	stx hi
	lsr hi
	ror a
	lsr hi
	ror a
	lsr hi
	ror a
	rts

Rmask:	.byte $FF, $7F, $3F, $1F, $0F, $07, $03, $01
Lmask:	.byte $80, $C0, $E0, $F0, $F8, $FC, $FE, $FF

; void __fastcall__ vvl(unsigned int x): a dotted vertical line (every
; other pixel, from vh_y, vh_x1 rows: the lanes' bar lines), port 0 reading
; and port 1 writing down the column (80 bytes a step)
.export _vvl
_vvl:	sta x0
	stx x0 + 1
	and #7
	tax
	lda BitT,x
	sta fm
	lda _vh_y               ; y * 80 + x / 8 (as _vhl)
	sta ad
	lda _vh_y + 1
	sta ad + 1
	ldx #4
@m16:	asl ad
	rol ad + 1
	dex
	bne @m16
	lda ad
	sta lm
	lda ad + 1
	sta nb
	asl ad
	rol ad + 1
	asl ad
	rol ad + 1
	clc
	lda ad
	adc lm
	sta ad
	lda ad + 1
	adc nb
	sta ad + 1
	ldx x0 + 1
	lda x0
	jsr Div8
	clc
	adc ad
	sta ad
	bcc @a
	inc ad + 1
@a:	lda VERA_CTRL
	and #$FE
	sta VERA_CTRL
	jsr Addr80
	inc VERA_CTRL
	jsr Addr80
	dec VERA_CTRL
	ldx _vh_x1
@r:	lda fm                  ; (a dot, then a gap)
	ora VERA_DATA0
	sta VERA_DATA1
	dex
	beq @x
	lda VERA_DATA0
	sta VERA_DATA1
	dex
	bne @r
@x:	rts
Addr80:	lda ad
	sta VERA_ADDR_L
	lda ad + 1
	sta VERA_ADDR_M
	lda #$C0                ; (bank 0, 80 a step)
	sta VERA_ADDR_H
	rts
BitT:	.byte $80, $40, $20, $10, $08, $04, $02, $01
