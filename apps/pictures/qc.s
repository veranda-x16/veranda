; Veranda Pictures (DECISIONS V455): the canvas's rows for a Colour Paint
; document (a quick copy, a picture saved), in main RAM (they map the
; banks they need and put the one mapped back).
;
;   row_get(y)    canvas row y (320 bytes) into orow: rows 0-15 and 216-239
;                 from the canvas kept under the bars (banks lbank and
;                 lbank + 1: pics.s's bars_keep), the others from VRAM
;   row_put(y)    orow to canvas row y in VRAM
;   pack_row      orow's 320 bytes, PackBits (Colour Paint's: a run of 3 or
;                 more the same 257 - n and the byte, else literals up to
;                 the next such run, at most 128: n - 1 and the bytes), to
;                 pk in bank hbank; pk moves past them
;   unpack_row    320 bytes from up (bank hbank, up to uend) into orow: 1,
;                 or 0 when the data ends first
;
; MIT licence (see LICENSE).

.setcpu "65C02"

.export _row_get, _row_put, _pack_row, _unpack_row, _pk, _up, _uend
.import _orow, _lbank, _hbank

RAM_BANK  = $00
VERA_LO   = $9F20
VERA_MID  = $9F21
VERA_HI   = $9F22
VERA_D0   = $9F23
VERA_CTRL = $9F25
CANVAS    = $02800

.segment "ZEROPAGE2": zeropage
zs:	.res 2                  ; the bytes from
zd:	.res 2                  ; the bytes to

.segment "BSS"
_pk:	.res 2
_up:	.res 2
_uend:	.res 2
kb:	.res 1                  ; the bank mapped before
ad:	.res 3                  ; a row's VRAM address; y * 320
n:	.res 2
rv:	.res 1                  ; a run's byte, its length
rl:	.res 1
lim:	.res 1

.segment "CODE"

; ad = y * 320 (a = y)
mul320:	sta ad+1                ; 256 y
	stz ad
	stz ad+2
	stz n+1
	asl a                   ; + 64 y
	rol n+1
	asl a
	rol n+1
	asl a
	rol n+1
	asl a
	rol n+1
	asl a
	rol n+1
	asl a
	rol n+1
	clc
	adc ad
	sta ad
	lda n+1
	adc ad+1
	sta ad+1
	bcc @r
	inc ad+2
@r:	rts

; port 0 at the canvas's row (ad: y * 320), step 1
vrow:	clc
	lda ad
	adc #<CANVAS
	sta VERA_LO
	lda ad+1
	adc #>CANVAS
	sta VERA_MID
	lda ad+2
	adc #^CANVAS
	ora #$10
	stz VERA_CTRL
	sta VERA_HI
	rts

; zs, zd = orow; n = 320
orow2:	lda #<_orow
	sta zd
	lda #>_orow
	sta zd+1
	lda #<320
	sta n
	lda #>320
	sta n+1
	rts

_row_get:
	ldx RAM_BANK
	stx kb
	cmp #16
	bcc @k0
	cmp #216
	bcc @vram
	sbc #216                ; (rows 216-239: lbank + 1's)
	ldx _lbank
	inx
	bra @bank
@k0:	ldx _lbank
@bank:	stx RAM_BANK
	jsr mul320
	lda ad
	sta zs
	clc
	lda ad+1
	adc #$A0
	sta zs+1
	jsr orow2
	ldy #0
@b:	lda (zs),y
	sta (zd),y
	iny
	bne @b
	inc zs+1
	inc zd+1
@b2:	lda (zs),y              ; (the last 64)
	sta (zd),y
	iny
	cpy #64
	bne @b2
	lda kb
	sta RAM_BANK
	rts
@vram:	jsr mul320
	jsr vrow
	ldx #0
@v:	lda VERA_D0
	sta _orow,x
	inx
	bne @v
@v2:	lda VERA_D0
	sta _orow+256,x
	inx
	cpx #64
	bne @v2
	rts

_row_put:
	jsr mul320
	jsr vrow
	ldx #0
@v:	lda _orow,x
	sta VERA_D0
	inx
	bne @v
@v2:	lda _orow+256,x
	sta VERA_D0
	inx
	cpx #64
	bne @v2
	rts

; (zs) the next byte of orow; n the bytes left
_pack_row:
	lda RAM_BANK
	sta kb
	lda _hbank
	sta RAM_BANK
	lda #<_orow
	sta zs
	lda #>_orow
	sta zs+1
	lda #<320
	sta n
	lda #>320
	sta n+1
	lda _pk
	sta zd
	lda _pk+1
	sta zd+1
@tok:	lda n                   ; lim = min(n, 128)
	ora n+1
	beq @done
	lda n+1
	bne @l128
	lda n
	cmp #128
	bcc @l
@l128:	lda #128
@l:	sta lim
	jsr runlen              ; a run of 3 or more here?
	cmp #3
	bcc @lit
	sta rl                  ; 257 - n, the byte
	lda #1
	sec
	sbc rl
	sta (zd)
	ldy #1
	lda rv
	sta (zd),y
	lda #2
	jsr addd
	lda rl
	jsr adds
	bra @tok
@lit:	ldy #1                  ; literals: up to lim, or the next run of 3
@lc:	cpy lim
	beq @le
	phy
	tya
	jsr runat
	ply
	cmp #3
	bcs @le
	iny
	bra @lc
@le:	sty rl                  ; n - 1, then the bytes
	dey
	tya
	sta (zd)
	inc zd
	bne @c0
	inc zd+1
@c0:	ldy #0
@lb:	lda (zs),y
	sta (zd),y
	iny
	cpy rl
	bne @lb
	lda rl
	jsr addd
	lda rl
	jsr adds
	bra @tok
@done:	lda zd
	sta _pk
	lda zd+1
	sta _pk+1
	lda kb
	sta RAM_BANK
	rts

; a = the run's length at zs (at most lim), rv its byte
runlen:	lda #0
runat:	tay                     ; (runat: the run at zs + a, its length capped by lim - a)
	sty rl
	lda (zs),y
	sta rv
@r:	iny
	cpy lim
	beq @e
	lda (zs),y
	cmp rv
	beq @r
@e:	tya
	sec
	sbc rl
	rts

; zd += a; zs += a, n -= a
addd:	clc
	adc zd
	sta zd
	bcc @r
	inc zd+1
@r:	rts
adds:	pha
	clc
	adc zs
	sta zs
	bcc @1
	inc zs+1
@1:	pla
	sta rl
	sec
	lda n
	sbc rl
	sta n
	bcs @2
	dec n+1
@2:	rts

; (zs: up) the next byte, carry set at uend
upb:	lda zs
	cmp _uend
	lda zs+1
	sbc _uend+1
	bcs @r
	lda (zs)
	inc zs
	bne @c
	inc zs+1
@c:	clc
@r:	rts

_unpack_row:
	lda RAM_BANK
	sta kb
	lda _hbank
	sta RAM_BANK
	lda _up
	sta zs
	lda _up+1
	sta zs+1
	jsr orow2               ; (zd: orow; n: 320 to come)
@tok:	lda n
	ora n+1
	beq @ok
	jsr upb
	bcs @bad
	cmp #128
	beq @tok                ; (128: nothing)
	bcs @run
	inc a                   ; n + 1 literals
	sta rl
@lit:	jsr upb
	bcs @bad
	jsr put
	bcs @bad
	dec rl
	bne @lit
	bra @tok
@run:	eor #$FF                ; 257 - n
	clc
	adc #2
	sta rl
	jsr upb
	bcs @bad
	sta rv
@rp:	lda rv
	jsr put
	bcs @bad
	dec rl
	bne @rp
	bra @tok
@ok:	lda zs
	sta _up
	lda zs+1
	sta _up+1
	lda #1
	bra @out
@bad:	lda #0
@out:	ldx kb
	stx RAM_BANK
	ldx #0
	rts

; a to (zd), n - 1; carry set: the row is full already
put:	ldx n
	bne @1
	ldx n+1
	beq @full
	dec n+1
@1:	dec n
	sta (zd)
	inc zd
	bne @c
	inc zd+1
@c:	clc
	rts
@full:	sec
	rts
