; Veranda Gemini: the PNG decoder's sink (overlay 5; DECISIONS V125,
; V300): the SDK's pngcore.s (src/pic) hands each output pixel here: its
; 16 colours (a palette of up to 16 as it is; grey 16 greys; any other 2
; reds x 4 greens x 2 blues), the 4 x 4 ordered dither into outrow's 4
; bpp; at the row's end the tiles' columns past the picture white and
; outrow to the tiles (tile row oy & 7), once for each output row it is.
; Its zero page and two helpers pngcore.s's (pixsink.h: png_zq, png_zt,
; png_zv; png_mul8, png_div255). jpgtile.s is the same for a JPEG.
;
; MIT licence (see LICENSE).

.setcpu "65C02"

.export _png_rowgo, _png_px, _png_row
.import png_r, png_g, png_b, png_i, _oy, _ptw, _pmode
.importzp png_zq, png_zt, png_zv
.import png_mul8, png_div255

.include "pixsink.inc"

VAL   = $9F20
VAM   = $9F21
VAH   = $9F22
VD0   = $9F23
VCTRL = $9F25

cr = png_r
cg = png_g
cb = png_b
ci = png_i
zq = png_zq                     ; a pointer
zt = png_zt                     ; (2 bytes)
zv = png_zv                     ; (2 bytes: mul8's product)
mul8 = png_mul8                 ; a * x -> zv
div255 = png_div255             ; zt / 255 -> a

PIC_BSS PNG_OVL
ox:	.res 2          ; the output pixel
zs:	.res 1          ; (px, out_row)
zb:	.res 1
zc:	.res 1          ; the threshold
outrow:	.res 312

PIC_RO PNG_OVL
; the ordered dither's thresholds (tests/png_model.c's thr)
thr:	.byte 7, 135, 39, 167, 199, 71, 231, 103, 55, 183, 23, 151, 247, 119, 215, 87

PIC_CODE PNG_OVL

; a shown row's start
_png_rowgo:
	stz ox
	stz ox+1
	rts

; the row's end (once for each output row): the tiles' columns past the
; picture white, outrow to the tiles
_png_row:
@pad:	lda ox                  ; ox < ptw * 8?
	sta zt
	lda ox+1
	sta zt+1
	ldx #3
@sh:	lsr zt+1
	ror zt
	dex
	bne @sh
	lda zt
	cmp _ptw
	bcs @o
	lda #15
	sta ci
	lda #255
	sta cr
	sta cg
	sta cb
	jsr _png_px
	bra @pad
@o:	jmp out_row

; an output pixel (cr, cg, cb; ci) at ox: dithered into outrow
_png_px:
	lda _oy                 ; the threshold
	and #3
	asl a
	asl a
	sta zt
	lda ox
	and #3
	ora zt
	tax
	lda thr,x
	sta zc
	lda _pmode
	cmp #PM_DIRECT
	bne @g
	lda ci
	bra @st
@g:	cmp #PM_GRAY
	bne @col
	lda cr                  ; (cr * 15 + t) / 255
	sta zt
	stz zt+1
	ldx #4
@x16:	asl zt
	rol zt+1
	dex
	bne @x16
	sec
	lda zt
	sbc cr
	sta zt
	lda zt+1
	sbc #0
	sta zt+1
	jsr addt
	jsr div255
	bra @st
@col:	lda cr                  ; red: (r + t) / 255 << 3
	jsr one
	asl a
	asl a
	asl a
	sta zb
	lda cb                  ; blue: (b + t) / 255
	jsr one
	ora zb
	sta zb
	lda cg                  ; green: (g * 3 + t) / 255 << 1
	sta zt
	stz zt+1
	asl a
	rol zt+1
	clc
	adc zt
	sta zt
	bcc @g3
	inc zt+1
@g3:	jsr addt
	jsr div255
	asl a
	ora zb
@st:	sta zs                  ; the nibble into outrow[ox >> 1]
	lda ox+1
	lsr a
	sta zq+1
	lda ox
	ror a
	clc
	adc #<outrow
	sta zq
	lda zq+1
	adc #>outrow
	sta zq+1
	lda ox
	lsr a
	lda (zq)
	bcs @odd
	and #$0F
	sta zt
	lda zs
	asl a
	asl a
	asl a
	asl a
	ora zt
	bra @w
@odd:	and #$F0
	ora zs
@w:	sta (zq)
	inc ox
	bne @r
	inc ox+1
@r:	rts

; (a + t) / 255 (a, t bytes)
one:	clc
	adc zc
	sta zt
	lda #0
	adc #0
	sta zt+1
	jmp div255

; zt += t
addt:	clc
	lda zt
	adc zc
	sta zt
	bcc @r
	inc zt+1
@r:	rts

; outrow to the tiles' row oy & 7 (pngcore.s counts oy after it)
out_row:
	lda _oy                 ; n = (oy >> 3) * ptw
	sta zt
	lda _oy+1
	sta zt+1
	ldx #3
@sh:	lsr zt+1
	ror zt
	dex
	bne @sh
	lda zt
	ldx _ptw
	jsr mul8                ; -> zv
	lda #<outrow
	sta zq
	lda #>outrow
	sta zq+1
	lda _ptw
	sta zs
@t:	lda zv+1                ; idx = n < 464 ? n + 16 : n + 80
	cmp #>464
	bcc @lo
	bne @hi
	lda zv
	cmp #<464
	bcc @lo
@hi:	lda #80
	bra @ix
@lo:	lda #16
@ix:	clc
	adc zv
	sta zt
	lda zv+1
	adc #0
	sta zt+1
	ldx #5                  ; * 32
@x32:	asl zt
	rol zt+1
	dex
	bne @x32
	stz VCTRL
	lda _oy                 ; + (oy & 7) * 4
	and #7
	asl a
	asl a
	ora zt
	sta VAL
	lda zt+1
	clc
	adc #$30
	sta VAM
	lda #$11
	sta VAH
	ldy #0
@w:	lda (zq),y
	sta VD0
	iny
	cpy #4
	bne @w
	clc
	lda zq
	adc #4
	sta zq
	bcc @nq
	inc zq+1
@nq:	inc zv
	bne @nv
	inc zv+1
@nv:	dec zs
	bne @t
	rts
