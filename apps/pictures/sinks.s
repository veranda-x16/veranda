; Veranda Pictures (DECISIONS V324): JPEG's and PNG's sinks (the SDK's
; pixsink.h) and what the decoders take from the program, in main RAM.
;
;   JPEG    _jpg_rowgo, _jpg_px (jpg_r, jpg_g, jpg_b), _jpg_row (_joy):
;           each pixel as RGB565 into orow, each row into the store by the
;           picture's EXIF orientation (porient 1-8; the decoded frame's
;           pixel x of row y, pow_ x poh, to the store's place: 2 mirrored,
;           3 turned half round, 4 upside down, 5 transposed, 6 turned a
;           quarter right, 7 transposed the other way, 8 a quarter left)
;   PNG     _png_rowgo, _png_px (png_r, png_g, png_b), _png_row (_oy); and
;           an interlaced pass's pixel at its place: _png_put (rows _oy to
;           _oy + png_show - 1, columns png_ox to png_ox + png_nx - 1)
;   _ser_frames (jpegcore.s's slices) is the frame counter, _iobuf
;   (inflate.s's output, 256 bytes) ln
;
; The sinks use their decoder's zero page (pixsink.h: jpg_zc, which the
; rows leave alone, and jpg_zv; png_zv, and a pointer of their own beside
; inflate.s's: a PNG row's bytes come over several reads), leave VERA
; alone and put the RAM bank back.
;
; MIT licence (see LICENSE).

.setcpu "65C02"

.export _jpg_rowgo, _jpg_px, _jpg_row, _png_rowgo, _png_px, _png_row, _png_put
.export _ser_frames, _iobuf, _porient
.importzp jpg_r, jpg_g, jpg_b, jpg_zc, jpg_zv, png_zv
.import png_r, png_g, png_b, _png_ox, _png_nx, _png_show
.import _orow, _rowbank, _rowlo, _rowhi, _joy, _oy, _pow_, _poh
.import _frames, _ln
.import _pc_on, _pc_x, _pc_w, _pc_y, _pc_y1, _pc_h
.export clip_go, clip_px, inrow

RAM_BANK = $00
_ser_frames = _frames
_iobuf = _ln

.segment "INFZP": zeropage      ; (pictures.cfg: beside inflate.s's, kept over the card's reads, which
pp:	.res 2                  ; come within a row; pngcore.s's changes between pixels) the PNG row's next pixel

.segment "BSS"
_porient: .res 1                ; the orientation (1-8)
lo:	.res 1
hi:	.res 1
n:	.res 2
col:	.res 2                  ; (5-8) the column (bytes), the row, its step
row:	.res 2
stp:	.res 1
pr:	.res 1                  ; (png_put) its rows and columns left, its columns
pc:	.res 1
nx:	.res 1
skx:	.res 2                  ; (V451) a zoomed row's pixels to pass over, then to keep
nk:	.res 2
c0:	.res 2                  ; (png_put, zoomed) the columns kept, from c0 to c1
c1:	.res 2
ilo:	.res 1                  ; (inrow's)
ihi:	.res 1

; n pixels from (src) to (dst), as they are
.macro COPY src, dst
	.local pg, l, tail, t, d
	asl n
	rol n+1
	ldy #0
pg:	lda n+1
	beq tail
l:	lda (src),y
	sta (dst),y
	iny
	bne l
	inc src+1
	inc dst+1
	dec n+1
	bra pg
tail:	ldx n
	beq d
t:	lda (src),y
	sta (dst),y
	iny
	dex
	bne t
d:
.endmacro

.segment "CODE"

;---------------------------------------------------------------- the window
; (V451) a zoomed picture (pc_on): of each row's pixels the first pc_x
; passed over, the next pc_w kept (clip_px: carry set, not this one)
clip_go:
	lda _pc_x
	sta skx
	lda _pc_x+1
	sta skx+1
	lda _pc_w
	sta nk
	lda _pc_w+1
	sta nk+1
	rts

clip_px:
	lda skx
	ora skx+1
	beq @k
	lda skx
	bne @d
	dec skx+1
@d:	dec skx
	sec
	rts
@k:	lda nk
	ora nk+1
	beq @no
	lda nk
	bne @e
	dec nk+1
@e:	dec nk
	clc
	rts
@no:	sec
	rts

; the row r (a, x: lo, hi) outside the window: carry set; else its row in
; the window, r - pc_y, in a, x (pc_on 0: r itself)
inrow:	sta ilo
	stx ihi
	lda _pc_on
	beq @in
	lda ilo
	cmp _pc_y
	lda ihi
	sbc _pc_y+1
	bcc @out
	lda ilo
	cmp _pc_y1
	lda ihi
	sbc _pc_y1+1
	bcs @out
@in:	sec
	lda ihi
	sbc _pc_y+1
	tax
	lda ilo
	sec
	sbc _pc_y
	bcs @c
	dex
@c:	clc
	rts
@out:	sec
	rts

;---------------------------------------------------------------- JPEG
_jpg_rowgo:
	lda #<_orow
	sta jpg_zc
	lda #>_orow
	sta jpg_zc+1
	jmp clip_go

_jpg_px:
	lda _pc_on
	beq @all
	jsr clip_px
	bcc @all
	rts
@all:
	lda jpg_g               ; the low byte: ggg bbbbb
	and #$1C
	asl
	asl
	asl
	sta lo
	lda jpg_b
	lsr
	lsr
	lsr
	ora lo
	sta (jpg_zc)
	lda jpg_r               ; the high byte: rrrrr ggg
	and #$F8
	sta hi
	lda jpg_g
	lsr
	lsr
	lsr
	lsr
	lsr
	ora hi
	ldy #1
	sta (jpg_zc),y
	clc
	lda jpg_zc
	adc #2
	sta jpg_zc
	bcc @r
	inc jpg_zc+1
@r:	rts

; the row _joy of the decoded frame into the store by porient
_jpg_row:
	lda _joy                ; (V451: the window's rows alone)
	ldx _joy+1
	jsr inrow
	bcc @in
	rts
@in:	sta row
	stx row+1
	lda RAM_BANK
	pha
	lda _pc_w               ; n: the row's pixels (pow_, or the window's)
	sta n
	lda _pc_w+1
	sta n+1
	lda #<_orow
	sta jpg_zc
	lda #>_orow
	sta jpg_zc+1
	lda _porient
	cmp #5
	bcs jr_tr
	cmp #3                  ; 3, 4: from the bottom
	bcc jr_y
	sec
	lda _pc_h
	sbc #1
	sbc row
	sta row
jr_y:	ldx row                 ; (the store's rows: 240 at most)
	lda _rowlo,x
	sta jpg_zv
	lda _rowhi,x
	sta jpg_zv+1
	lda _rowbank,x
	sta RAM_BANK
	lda _porient
	cmp #2                  ; 2, 3: mirrored
	beq jr_rev
	cmp #3
	beq jr_rev
	COPY jpg_zc, jpg_zv
	bra jr_out
jr_rev:	jsr rcopy
	bra jr_out
jr_tr:	jsr trow
jr_out:	pla
	sta RAM_BANK
	rts

; orow's n pixels to (jpg_zv), the last first
rcopy:	lda n                   ; jpg_zc = orow + 2 (n - 1)
	sta jpg_zc
	lda n+1
	sta jpg_zc+1
	asl jpg_zc
	rol jpg_zc+1
	clc
	lda jpg_zc
	adc #<(_orow - 2)
	sta jpg_zc
	lda jpg_zc+1
	adc #>(_orow - 2)
	sta jpg_zc+1
@l:	lda (jpg_zc)
	sta (jpg_zv)
	ldy #1
	lda (jpg_zc),y
	sta (jpg_zv),y
	sec
	lda jpg_zc
	sbc #2
	sta jpg_zc
	bcs @1
	dec jpg_zc+1
@1:	clc
	lda jpg_zv
	adc #2
	sta jpg_zv
	bcc @2
	inc jpg_zv+1
@2:	lda n
	bne @3
	dec n+1
@3:	dec n
	lda n
	ora n+1
	bne @l
	rts

; (5-8) orow's pixel x to the store's row x (5, 6) or n - 1 - x (7, 8), at
; the column y (5, 8) or poh - 1 - y (6, 7)
trow:	lda _porient
	cmp #6
	beq @c2
	cmp #7
	beq @c2
	lda row
	sta col
	lda row+1
	sta col+1
	bra @c
@c2:	sec
	lda _pc_h
	sbc #1
	sbc row
	sta col
	lda _pc_h+1
	sbc #0
	sbc row+1
	sta col+1
@c:	asl col                 ; (2 bytes a pixel)
	rol col+1
	lda #1                  ; the first row, the step
	sta stp
	stz row
	lda _porient
	cmp #7
	bcc @l
	lda #$FF
	sta stp
	lda n
	dec a
	sta row
@l:	ldx row
	lda _rowbank,x
	sta RAM_BANK
	clc
	lda _rowlo,x
	adc col
	sta jpg_zv
	lda _rowhi,x
	adc col+1
	sta jpg_zv+1
	lda (jpg_zc)
	sta (jpg_zv)
	ldy #1
	lda (jpg_zc),y
	sta (jpg_zv),y
	clc
	lda jpg_zc
	adc #2
	sta jpg_zc
	bcc @1
	inc jpg_zc+1
@1:	clc
	lda row
	adc stp
	sta row
	lda n
	bne @2
	dec n+1
@2:	dec n
	lda n
	ora n+1
	bne @l
	rts

;---------------------------------------------------------------- PNG
_png_rowgo:
	lda #<_orow
	sta pp
	lda #>_orow
	sta pp+1
	jmp clip_go

; png_r, png_g, png_b -> a the low byte, x the high
pngrgb:	lda png_r
	and #$F8
	sta hi
	lda png_g
	lsr
	lsr
	lsr
	lsr
	lsr
	ora hi
	tax
	lda png_g
	and #$1C
	asl
	asl
	asl
	sta lo
	lda png_b
	lsr
	lsr
	lsr
	ora lo
	rts

_png_px:
	lda _pc_on
	beq @all
	jsr clip_px
	bcc @all
	rts
@all:	jsr pngrgb
	sta (pp)
	ldy #1
	txa
	sta (pp),y
	clc
	lda pp
	adc #2
	sta pp
	bcc @r
	inc pp+1
@r:	rts

; orow to the store's row _oy
_png_row:
	lda _oy                 ; (V451: the window's rows alone)
	ldx _oy+1
	jsr inrow
	bcc @in
	rts
@in:	tax
	lda RAM_BANK
	pha
	lda _rowlo,x
	sta png_zv
	lda _rowhi,x
	sta png_zv+1
	lda _rowbank,x
	sta RAM_BANK
	lda _pc_w
	sta n
	lda _pc_w+1
	sta n+1
	lda #<_orow
	sta pp
	lda #>_orow
	sta pp+1
	COPY pp, png_zv
	pla
	sta RAM_BANK
	rts

; (Adam7) the pixel at its place: rows _oy to _oy + png_show - 1,
; columns png_ox to png_ox + png_nx - 1; (V451) those in the window
_png_put:
	lda RAM_BANK
	pha
	jsr pngrgb
	sta lo
	stx hi
	lda _png_ox             ; c0 = ox, c1 = ox + nx (pngcore.s's, in its overlay: read
	sta c0                  ; before the store's banks)
	lda _png_ox+1
	sta c0+1
	clc
	lda _png_nx
	adc c0
	sta c1
	lda c0+1
	adc #0
	sta c1+1
	lda _png_show
	sta pr
	lda _oy
	sta row
	lda _oy+1
	sta row+1
	lda _pc_on              ; (the window: c0, c1 within pc_x .. pc_x + pc_w, less pc_x)
	beq @w
	sec
	lda c0
	sbc _pc_x
	sta c0
	lda c0+1
	sbc _pc_x+1
	sta c0+1
	bcs @a
	stz c0
	stz c0+1
@a:	sec
	lda c1
	sbc _pc_x
	sta c1
	lda c1+1
	sbc _pc_x+1
	sta c1+1
	bcs @a2
	jmp @out                ; (all left of it)
@a2:
	lda _pc_w
	cmp c1
	lda _pc_w+1
	sbc c1+1
	bcs @b
	lda _pc_w
	sta c1
	lda _pc_w+1
	sta c1+1
@b:	lda c0
	cmp c1
	lda c0+1
	sbc c1+1
	bcc @w
	jmp @out                ; (none)
@w:	sec                     ; nx = c1 - c0 (at most 2)
	lda c1
	sbc c0
	sta nx
	asl c0                  ; the column's offset: 2 c0
	rol c0+1
@r:	lda row
	ldx row+1
	jsr inrow
	bcs @nr
	tax
	lda _rowbank,x
	sta RAM_BANK
	clc
	lda _rowlo,x
	adc c0
	sta png_zv
	lda _rowhi,x
	adc c0+1
	sta png_zv+1
	lda nx
	sta pc
	ldy #0
@c:	lda lo
	sta (png_zv),y
	iny
	lda hi
	sta (png_zv),y
	iny
	dec pc
	bne @c
@nr:	inc row
	bne @d
	inc row+1
@d:	dec pr
	bne @r
@out:	pla
	sta RAM_BANK
	rts
