; Veranda Web: the PNG and JPEG decoders' sinks (stage W4, DECISIONS
; V392; pixsink.h's calls by their fixed names): each output pixel to
; quant's q_px (overlay 13) through main RAM's qpx, red, green and blue in
; qr, qg, qb (a grey JPEG: its red for all three); each output row's end
; to q_row through qrow, the row in a/x. Assembled twice: PSINK_PNG for
; overlay 16 (with png.c, pngcore.s), else overlay 15 (jpegcore.s).
;
; MIT licence (see LICENSE).

	.setcpu "65C02"
	.import _qpx, _qrow
	.importzp _qr, _qg, _qb

.ifdef PSINK_PNG
	.export _png_rowgo, _png_px, _png_row
	.import png_r, png_g, png_b, _oy

.segment "OVERLAY16"
_png_rowgo:
	rts
_png_px:
	lda png_r
	sta _qr
	lda png_g
	sta _qg
	lda png_b
	sta _qb
	jmp _qpx
_png_row:
	lda _oy
	ldx _oy+1
	jmp _qrow

.else
	.export _jpg_rowgo, _jpg_px, _jpg_row
	.importzp jpg_r, jpg_g, jpg_b
	.import _joy, _pmode

.segment "OVERLAY15"
_jpg_rowgo:
	rts
_jpg_px:
	lda jpg_r
	sta _qr
	ldx _pmode
	bne @c
	sta _qg
	sta _qb
	jmp _qpx
@c:	lda jpg_g
	sta _qg
	lda jpg_b
	sta _qb
	jmp _qpx
_jpg_row:
	lda _joy
	ldx _joy+1
	jmp _qrow
.endif
