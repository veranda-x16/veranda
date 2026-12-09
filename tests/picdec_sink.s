; gate picdec (DECISIONS V300): the assembly decoders' sink calls
; (pngcore.s's _png_*, jpegcore.s's _jpg_*: pixsink.h) handed to
; tests/picdec.c's C sink (ps_rowgo, ps_px with ps_r, ps_g, ps_b, ps_i,
; ps_row).
;
; MIT licence (see LICENSE).

.setcpu "65C02"
.import _ps_rowgo, _ps_px, _ps_row, _ps_r, _ps_g, _ps_b, _ps_i

.segment "CODE"

.ifdef PD_PNG
.export _png_rowgo, _png_px, _png_row, _png_put, _iobuf
.import png_r, png_g, png_b, png_i, _ps_put7, _ln
_png_rowgo = _ps_rowgo
_png_row = _ps_row
_iobuf = _ln                    ; (V323: inflate.s's output, 256 bytes)
_png_px:
	jsr pcopy
	jmp _ps_px
_png_put:                       ; (V323) an interlaced pass's pixel at its place
	jsr pcopy
	jmp _ps_put7
pcopy:	lda png_r
	sta _ps_r
	lda png_g
	sta _ps_g
	lda png_b
	sta _ps_b
	lda png_i
	sta _ps_i
	rts
.endif

.ifdef PD_JPG
.export _jpg_rowgo, _jpg_px, _jpg_row
.importzp jpg_r, jpg_g, jpg_b
_jpg_rowgo = _ps_rowgo
_jpg_row = _ps_row
_jpg_px:
	lda jpg_r
	sta _ps_r
	lda jpg_g
	sta _ps_g
	lda jpg_b
	sta _ps_b
	stz _ps_i
	jmp _ps_px
.endif
