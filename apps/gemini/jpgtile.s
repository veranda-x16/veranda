; Veranda Gemini: the JPEG decoder's sink (overlay 7; DECISIONS V192,
; V300): the SDK's jpegcore.s (src/pic) hands each output pixel here;
; png.c's way into 16 colours (pngtile.s is the same for a PNG): the 4 x 4
; ordered dither (as compares with each threshold's levels) into outrow's
; 4 bpp, then outrow to the tiles (tile row oy & 7) once for each output
; row it is, the tiles' columns past the picture white. Its zero page
; jpegcore.s's (pixsink.h: jpg_zc, jpg_zv, jpg_zd, jpg_zt, jpg_zn) but zo.
; Also _jpg_step_v, pic.c's call (main.c's ov7).
;
; MIT licence (see LICENSE).

.setcpu "65C02"
.macpack longbranch

.export _jpg_rowgo, _jpg_px, _jpg_row
.importzp jpg_r, jpg_g, jpg_b, jpg_zc, jpg_zv, jpg_zd, jpg_zt, jpg_zn
.import _joy, _ptw, _pmode
.ifndef JPEG_BENCH
.import _jstep, _png_frames, _u_ret, _oy_done
.export _jpg_step_v
.endif

.include "pixsink.inc"

VAL   = $9F20
VAM   = $9F21
VAH   = $9F22
VD0   = $9F23
VCTRL = $9F25

cr   = jpg_r
cg   = jpg_g
cb   = jpg_b
zc   = jpg_zc
zv   = jpg_zv
zd   = jpg_zd
zt   = jpg_zt
znib = jpg_zn                   ; a pixel's colour, waiting for its pair

.ifndef JPG_ZP2
.segment "ZEROPAGE": zeropage
.else
.segment "ZEROPAGE2": zeropage
.endif
zo:	.res 2          ; outrow's byte

PIC_BSS JPG_OVL
oxm:	.res 1          ; the threshold: (oy & 3) * 4 + (ox & 3)
oxb:	.res 1          ; (oy & 3) * 4
zend:	.res 2          ; outrow's end
cntb:	.res 1
outrow:	.res 312

PIC_RO JPG_OVL
thr:	.byte 7, 135, 39, 167, 199, 71, 231, 103, 55, 183, 23, 151, 247, 119, 215, 87
; (dith) the levels' first values for each threshold t: red and blue
; 255 - t, green's 1, 2 and 3 ceil((255 k - t) / 3) (tools: Python)
rth:	.byte 248, 120, 216, 88, 56, 184, 24, 152, 200, 72, 232, 104, 8, 136, 40, 168
g1t:	.byte 83, 40, 72, 30, 19, 62, 8, 51, 67, 24, 78, 35, 3, 46, 14, 56
g2t:	.byte 168, 125, 157, 115, 104, 147, 93, 136, 152, 109, 163, 120, 88, 131, 99, 141
g3t:	.byte 253, 210, 242, 200, 189, 232, 178, 221, 237, 194, 248, 205, 173, 216, 184, 226

PIC_CODE JPG_OVL

; a shown row's start: the thresholds' row oy & 3, outrow's start and end
_jpg_rowgo:
	lda _joy                 ; the thresholds: thr's row oy & 3
	and #3
	asl a
	asl a
	sta oxb
	sta oxm
	lda #<outrow
	sta zo
	lda #>outrow
	sta zo+1
	lda _ptw                ; the row's end: outrow + 4 ptw
	asl a
	asl a
	sta zend
	lda #0
	rol a
	sta zend+1
	clc
	lda zend
	adc #<outrow
	sta zend
	lda zend+1
	adc #>outrow
	sta zend+1
	rts

; the row's end (once for each output row): the tiles' columns past the
; picture white, outrow to the tiles
_jpg_row:
	lda #$FF                ; the tiles' columns past the picture: white
	sta cr
	sta cg
	sta cb
@pw:	lda zo
	cmp zend
	lda zo+1
	sbc zend+1
	bcs @out
	jsr _jpg_px
	bra @pw
@out:	jmp out_row

; the shown pixel cr, cg, cb into outrow (png.c's dither: 4 x 4 ordered,
; its thresholds by oxm = (oy & 3) * 4 + (ox & 3), as compares)
_jpg_px:
	ldx oxm
	lda _pmode              ; (jpg_open's: PM_GRAY for one component)
	beq @grey
	lda cr                  ; red: r + t >= 255
	cmp rth,x
	rol znib
	lda cg                  ; green: (3 g + t) / 255, 0-3
	cmp g2t,x
	bcs @hi
	rol znib
	cmp g1t,x
	bra @lo
@hi:	rol znib
	cmp g3t,x
@lo:	rol znib
	lda cb                  ; blue
	cmp rth,x
	rol znib
	lda znib
	and #15
	bra @st
@grey:	lda cr                  ; grey: (15 c + t) / 255
	sta zd
	stz zd+1
	asl zd
	rol zd+1
	asl zd
	rol zd+1
	asl zd
	rol zd+1
	asl zd
	rol zd+1
	sec
	lda zd
	sbc cr
	sta zd
	lda zd+1
	sbc #0
	sta zd+1
	lda thr,x
	sta zt
	jsr div255
@st:	tay                     ; the colour (0-15) into outrow's nibble
	txa
	inc a
	and #3
	ora oxb
	sta oxm
	txa
	lsr a
	tya
	bcs @second
	asl a
	asl a
	asl a
	asl a
	sta (zo)
	rts
@second:
	ora (zo)
	sta (zo)
	inc zo
	bne @r
	inc zo+1
@r:	rts

; (zd + t + 1 + ((zd + t) >> 8)) >> 8 -> a, the sum's colour level
div255:	clc
	lda zd
	adc zt
	sta zd
	bcc @1
	inc zd+1
@1:	sec
	lda zd
	adc zd+1
	lda zd+1
	adc #0
	rts

; outrow to the tiles' row oy & 7 (jpegcore.s counts oy after it)
out_row:
	lda _joy                 ; n = (oy >> 3) * ptw
	sta zd
	lda _joy+1
	sta zd+1
	lsr zd+1
	ror zd
	lsr zd+1
	ror zd
	lsr zd+1
	ror zd
	stz zv                  ; zv = zd * ptw
	stz zv+1
	ldx _ptw
@m:	clc
	lda zv
	adc zd
	sta zv
	lda zv+1
	adc #0
	sta zv+1
	dex
	bne @m
	lda #<outrow
	sta zo
	lda #>outrow
	sta zo+1
	lda _ptw
	sta cntb
	stz VCTRL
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
	sta zc
	lda zv+1
	adc #0
	sta zc+1
	asl zc                  ; * 32
	rol zc+1
	asl zc
	rol zc+1
	asl zc
	rol zc+1
	asl zc
	rol zc+1
	asl zc
	rol zc+1
	lda _joy                 ; + (oy & 7) * 4
	and #7
	asl a
	asl a
	ora zc
	sta VAL
	lda zc+1
	clc
	adc #$30
	sta VAM
	lda #$11
	sta VAH
	ldy #0
	lda (zo),y
	sta VD0
	iny
	lda (zo),y
	sta VD0
	iny
	lda (zo),y
	sta VD0
	iny
	lda (zo),y
	sta VD0
	clc
	lda zo
	adc #4
	sta zo
	bcc @nq
	inc zo+1
@nq:	inc zv
	bne @nv
	inc zv+1
@nv:	dec cntb
	bne @t
	rts

.ifndef JPEG_BENCH
; (pic.c's call, through main.c's ov7) u_ret = jstep(png_frames), oy_done
_jpg_step_v:
	lda _png_frames
	jsr _jstep
	sta _u_ret
	lda _joy
	sta _oy_done
	lda _joy+1
	sta _oy_done+1
	rts
.endif
