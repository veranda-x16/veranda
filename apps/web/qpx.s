; Veranda Web: a picture's pixels into 15 colours and its tiles (overlay
; 13 with quant.c; stage W4, DECISIONS V392). The decoders' sinks hand
; each output pixel here through main RAM's qpx (pdoor.s: red, green, blue
; in qr, qg, qb) and each output row's end through qrow (the row in a/x).
;
;   pass 1 (qmode 0)  the histogram of 512 cells (3 bits a channel: cell
;                     64 r3 + 8 g3 + b3, 16-bit counts in hlo, hhi) and the
;                     picture's 12-bit colours (v >> 4 a channel) while
;                     there are 15 or fewer (qlo, qhi; ncol 16: more)
;   pass 2, exact     (qmode 1) each pixel its colour's entry (1-15)
;   pass 2, diffused  (qmode 2) Floyd-Steinberg, left to right: the pixel
;                     plus the error carried from the left and the row
;                     above's (er, eg, eb: signed bytes, column x at x + 1)
;                     clamped to 0-255, its cell's entry (qmap), the error
;                     v - the entry's colour (p8r, p8g, p8b: c * 17)
;                     clamped to -120..120 and spread as (w e + 8) >> 4 for
;                     w 7 (right), 3, 5, 1 (below left, below, below right;
;                     the tables w7 ... w1, quant.c's)
;   each row's end    (pass 2) orow (4 bpp, the first pixel in the high
;                     nibble) to its tiles: tile row y / 8's first tile
;                     trow[y / 8] (quant.c's), its rows' bytes 4 (y & 7)
;                     .. + 3, through VERA's port 0 by steps of 32
;
; tests/web_look.py's quant() and diffuse() are the same steps.
;
; MIT licence (see LICENSE).

	.setcpu "65C02"
	.export _q_px, _q_row
	.export _hlo, _hhi, _er, _eg, _eb, _qmap, _qlo, _qhi, _p8r, _p8g, _p8b, _orow
	.export _qmode, _ncol, _qx, _qw, _trow, _w7, _w3, _w5, _w1, _qnew
	.importzp _qr, _qg, _qb

VAL   = $9F20
VAM   = $9F21
VAH   = $9F22
VD0   = $9F23
VCTRL = $9F25

.segment "QZP": zeropage
zt:	.res 2          ; (scratch: a call's only)
zk:	.res 1
zv:	.res 3          ; the pixel's channels, diffused
ze:	.res 1
ep:	.res 2

.segment "OVL13BSS"
; pass 1's histogram and pass 2's errors share their room
_hlo:
_er:	.res 372
_eg = _er + 372
_eb = _er + 744
	.res 1116 - 372
_hhi = _hlo + 512
_qmap:	.res 512        ; a cell's entry (1-15), for the diffusion
_qlo:	.res 16         ; the colours (12 bits) of an exact picture
_qhi:	.res 16
_p8r:	.res 16         ; the entries' colours (8 bits: c * 17), 1-15
_p8g:	.res 16
_p8b:	.res 16
_orow:	.res 184        ; a row of 4 bpp
_trow:	.res 128        ; a tile row's first tile (64 tile rows)
_w7:	.res 241        ; (w e + 8) >> 4 for e -120 .. 120 (quant.c's)
_w3:	.res 241
_w5:	.res 241
_w1:	.res 241
_qmode:	.res 1
_ncol:	.res 1          ; pass 1: the colours seen (16: more than 15)
_qx:	.res 2          ; the pixel's x
_qw:	.res 2          ; the row's pixels
_qnew:	.res 1          ; a row starts (the carries 0)
lastlo:	.res 1          ; the colour found last, its entry
lasthi:	.res 1
lastix:	.res 1
car:	.res 3          ; the error carried right
pa:	.res 3          ; the row below: column x - 1's, x's so far
pb:	.res 3

.segment "OVERLAY13"

; an output pixel (qr, qg, qb)
_q_px:	lda _qnew
	beq @go
	stz _qnew
	ldx #2
@z:	stz car,x
	stz pa,x
	stz pb,x
	dex
	bpl @z
	stz _qx
	stz _qx+1
	lda #$FF                ; (no colour found last)
	sta lasthi
@go:	lda _qmode
	beq pass1
	cmp #1
	bne @d
	jmp exact
@d:	jmp diffuse

; pass 1: the histogram, the colours
pass1:	lda _qg                 ; the cell's low byte: (r & $60) << 1 | (g >> 5) << 3 | b >> 5
	lsr a
	lsr a
	and #$38
	sta zk
	lda _qb
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	ora zk
	sta zk
	lda _qr
	and #$60
	asl a
	ora zk
	tax
	bit _qr                 ; (r's bit 7: the second page)
	bmi @p1
	inc _hlo,x
	bne @c
	inc _hhi,x
	bra @c
@p1:	inc _hlo+256,x
	bne @c
	inc _hhi+256,x
@c:	lda _ncol
	cmp #16
	bcs @done
	jsr c12
	bcs @done               ; (found)
	ldx _ncol
	cpx #15
	bcs @over
	lda zt
	sta _qlo,x
	lda zt+1
	sta _qhi,x
	stx lastix
	sta lasthi
	lda zt
	sta lastlo
	inc _ncol
@done:	rts
@over:	lda #16
	sta _ncol
	rts

; the pixel's 12-bit colour (zt: g and b, zt+1: r) found among the ncol
; (qlo, qhi): C set, x its index; else C clear
c12:	lda _qr
	lsr a
	lsr a
	lsr a
	lsr a
	sta zt+1
	lda _qb
	lsr a
	lsr a
	lsr a
	lsr a
	sta zt
	lda _qg
	and #$F0
	ora zt
	sta zt
	cmp lastlo
	bne @s
	lda zt+1
	cmp lasthi
	bne @s
	ldx lastix
	sec
	rts
@s:	ldx #0
@l:	cpx _ncol
	bcs @no
	lda _qlo,x
	cmp zt
	bne @n
	lda _qhi,x
	cmp zt+1
	beq @yes
@n:	inx
	bra @l
@yes:	stx lastix
	sta lasthi
	lda zt
	sta lastlo
	sec
	rts
@no:	clc
	rts

; pass 2, exact: the colour's entry
exact:	jsr c12
	txa
	inc a
	jmp put

; pass 2, diffused
diffuse:
	ldx #0                  ; red, green, blue: v = clamp(c + the row above's + the carry)
	lda _qr
	jsr chan
	ldx #1
	lda _qg
	jsr chan
	ldx #2
	lda _qb
	jsr chan
	lda zv+1                ; the cell: (r & $60) << 1 | (g >> 5) << 3 | b >> 5
	lsr a
	lsr a
	and #$38
	sta zk
	lda zv+2
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	ora zk
	sta zk
	lda zv
	and #$60
	asl a
	ora zk
	tax
	bit zv
	bmi @p1
	lda _qmap,x
	bra @e
@p1:	lda _qmap+256,x
@e:	sta zk                  ; the entry
	tay
	ldx #0                  ; the errors
	lda _p8r,y
	jsr err
	ldx #1
	ldy zk
	lda _p8g,y
	jsr err
	ldx #2
	ldy zk
	lda _p8b,y
	jsr err
	lda zk
	jmp put

; channel x: zv,x = clamp(a + e?[qx + 1] + car,x, 0, 255)
chan:	sta zt
	stz zt+1
	jsr eptr                ; (zt: c; the row above's at y)
	lda (ep),y
	jsr addsg
	lda car,x
	jsr addsg
	lda zt+1
	beq @ok
	bmi @lo
	lda #255
	bra @st
@lo:	lda #0
	bra @st
@ok:	lda zt
@st:	sta zv,x
	rts

; zt += a (signed)
addsg:	cmp #$80
	bcc @p
	clc
	adc zt
	sta zt
	lda zt+1
	adc #$FF
	sta zt+1
	rts
@p:	clc
	adc zt
	sta zt
	bcc @r
	inc zt+1
@r:	rts

; ep = channel x's errors + qx (y = 1: column qx's)
eptr:	clc
	lda elo,x
	adc _qx
	sta ep
	lda ehi,x
	adc _qx+1
	sta ep+1
	ldy #1
	rts

; channel x's error: e = clamp(zv,x - a, -120, 120); the carry, the row
; below (column qx - 1 written: pa + w3; pa = pb + w5; pb = w1)
err:	sta zt
	sec
	lda zv,x
	sbc zt
	sta zt
	lda #0
	sbc #0
	sta zt+1                ; (zt: v - c, 16 bits)
	bmi @neg
	bne @hi
	lda zt
	cmp #121
	bcc @ok
@hi:	lda #120
	bra @ok
@neg:	cmp #$FF
	bne @lo
	lda zt
	cmp #$88                ; (-120)
	bcs @ok
@lo:	lda #$88
@ok:	clc                     ; y = e + 120
	adc #120
	tay
	lda _w7,y
	sta car,x
	sty ze
	jsr eptr
	dey                     ; (column qx - 1: y 0)
	lda pa,x
	ldy ze
	clc
	adc _w3,y
	sta (ep)
	lda pb,x
	clc
	adc _w5,y
	sta pa,x
	lda _w1,y
	sta pb,x
	rts

; entry a (1-15) at column qx of orow; qx + 1
put:	sta zk
	lda _qx+1
	lsr a
	lda _qx
	ror a
	tax
	lda _qx
	and #1
	bne @odd
	lda zk
	asl a
	asl a
	asl a
	asl a
	sta _orow,x
	bra @n
@odd:	lda _orow,x
	ora zk
	sta _orow,x
@n:	inc _qx
	bne @r
	inc _qx+1
@r:	rts

; the row's end: a/x the output row
_q_row:	sta zt
	stx zt+1
	lda #1
	sta _qnew
	lda _qmode
	bne @p2
	rts
@p2:	cmp #2
	bne @t
	ldx #2                  ; (diffused: column qw - 1's below)
@f:	lda _qw
	sta _qx
	lda _qw+1
	sta _qx+1
	jsr eptr
	lda pa,x
	sta (ep)
	dex
	bpl @f
@t:	lda zt                  ; the tile row's first tile: trow[y >> 3]
	and #7
	asl a
	asl a
	sta zk                  ; (the row's bytes in a tile: 4 (y & 7))
	lda zt+1
	lsr a
	ror zt
	lsr a
	ror zt
	lsr a
	ror zt
	lda zt
	asl a
	tax
	lda _trow,x             ; its VRAM address: $13000 + 32 t + 4 (y & 7)
	sta zt
	lda _trow+1,x
	sta zt+1
	lda #0
	ldx #5
@m:	asl zt
	rol zt+1
	rol a
	dex
	bne @m
	sta zv                  ; (bit 16)
	lda zt
	ora zk
	sta zt
	clc
	lda zt+1
	adc #$30
	sta zt+1
	lda zv
	adc #1
	ora #$60                ; (increment 32)
	sta zv
	lda VCTRL
	and #$FE
	sta VCTRL
	lda _qw                 ; the tiles across: (qw + 7) / 8
	clc
	adc #7
	sta zv+1
	lda _qw+1
	adc #0
	lsr a
	ror zv+1
	lsr a
	ror zv+1
	lsr a
	ror zv+1
	stz zv+2                ; the byte of the 4
@b:	lda zt
	ora zv+2
	sta VAL
	lda zt+1
	sta VAM
	lda zv
	sta VAH
	lda zv+2
	tax
	ldy zv+1
@w:	lda _orow,x
	sta VD0
	inx
	inx
	inx
	inx
	dey
	bne @w
	inc zv+2
	lda zv+2
	cmp #4
	bne @b
	rts

.segment "OVL13RO"
elo:	.byte <_er, <_eg, <_eb
ehi:	.byte >_er, >_eg, >_eb
