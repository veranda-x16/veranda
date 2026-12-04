; Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
; DECISIONS V310, V320): a BMP row's pixels in assembly, for bmp.c
; (BI_RGB: 24 and 32 bits, BGR and BGRx; 8, 4 and 1 bits through the
; palette).
;
; bmp_row: bmp_n pixels of the kind bmp_rf (24, 32, 8, 4, 1) from bmp.c's
; buffer (bmp_bp: bmp_buf or ln; bmp_ip, bmp_il; bmp_fill when it is used
; up: at the file's end the bytes are 0 and bmp_eof is set, as bmp.c's
; rawb), each into ps_r, ps_g, ps_b and to the scaler (ps_put). The row's
; padding is bmp.c's.
;
; (V320) 24 and 32 bits when the picture is made smaller (picscale.s's
; sums, not ps_fast): the pixels whole in the buffer go through a loop of
; their own, picscale.s's ps_put inline (the same sums, tables and
; columns), the buffer's bytes by x through three patched loads; a pixel
; across the buffer's end through ps_put.
;
; The segment: BMP_OVL's overlay when it is defined (as the other
; decoders' _OVL), else CODE; the zero page ZEROPAGE2 with PIC_ZP2, else
; ZEROPAGE.
;
; MIT licence (see LICENSE).

.setcpu "65C02"
.include "pixsink.inc"

.export _bmp_row
.import _bmp_ip, _bmp_il, _bmp_fill, _bmp_rf, _bmp_n, _bmp_pr, _bmp_pg, _bmp_pb, _bmp_bp
.import _ps_put, _ps_r, _ps_g, _ps_b, _ps_px, _ps_fast, _ps_accx, _ps_cbits, _pw, _pow_
.importzp ps_tl, ps_tm, ps_th, ps_sr, ps_sg, ps_sb
.import ps_select, ps_cidx, ps_cmask, _ps_b0

.ifdef PIC_ZP2
.segment "ZEROPAGE2": zeropage
.else
.segment "ZEROPAGE": zeropage
.endif
bp:	.res 2                  ; the buffer's next byte

PIC_BSS BMP_OVL
rleft:	.res 2                  ; the buffer's bytes left
n:	.res 2
byte:	.res 1
bits:	.res 1
k:	.res 2                  ; (the loop) the pixels whole in the buffer
xs:	.res 1
curt:	.res 1                  ; (the loop) the column's table: 0 n0's, 3 n0 + 1's
four:	.res 1                  ; 1: 32 bits
half:	.res 1                  ; 1: pw = 2 pow_ (every column two pixels)
hb:	.res 8                  ; (half) two pixels' bytes

PIC_CODE BMP_OVL

; a = the file's next byte (0 at its end); x kept
getb:	lda rleft
	ora rleft+1
	bne @have
	phx
	jsr _bmp_fill           ; (a/x its bytes; bmp_ip 0)
	sta rleft
	stx rleft+1
	plx
	lda _bmp_bp
	sta bp
	lda _bmp_bp+1
	sta bp+1
	lda rleft
	ora rleft+1
	bne @have
	rts                     ; (a = 0)
@have:	lda rleft
	bne @d
	dec rleft+1
@d:	dec rleft
	lda (bp)
	inc bp
	bne @r
	inc bp+1
@r:	rts

; n -= 1; Z set at 0
count:	lda n
	bne @d
	dec n+1
@d:	dec n
	lda n
	ora n+1
	rts

; palette entry a to the scaler
pal:	tax
	lda _bmp_pr,x
	sta _ps_r
	lda _bmp_pg,x
	sta _ps_g
	lda _bmp_pb,x
	sta _ps_b
	jmp _ps_put

_bmp_row:
	clc                     ; bp = the buffer + bmp_ip
	lda _bmp_bp
	adc _bmp_ip
	sta bp
	lda _bmp_bp+1
	adc _bmp_ip+1
	sta bp+1
	sec
	lda _bmp_il
	sbc _bmp_ip
	sta rleft
	lda _bmp_il+1
	sbc _bmp_ip+1
	sta rleft+1
	lda _bmp_n
	sta n
	lda _bmp_n+1
	sta n+1
	ora n
	beq out
	lda _bmp_rf
	cmp #24
	beq @rgb
	cmp #32
	beq @rgb
	cmp #8
	beq p8
	cmp #4
	beq p4
	bra p1
@rgb:	jmp rgb

; bmp_ip: where it got to (bmp_il: the buffer's bytes, bmp_fill's if it read)
out:	sec
	lda _bmp_il
	sbc rleft
	sta _bmp_ip
	lda _bmp_il+1
	sbc rleft+1
	sta _bmp_ip+1
	rts

	; 1 bit: 8 pixels a byte, the left one in bit 7
p1:	jsr getb
	sta byte
	lda #8
	sta bits
@px:	asl byte
	lda #0
	rol
	jsr pal
	jsr count
	beq out
	dec bits
	bne @px
	bra p1

p4:	jsr getb
	sta byte
	lsr
	lsr
	lsr
	lsr
	jsr pal
	jsr count
	beq out
	lda byte
	and #15
	jsr pal
	jsr count
	bne p4
	bra out

p8:	lda _ps_fast
	bne p8s
	lda #<px8               ; (V320) the loop's 8-bit body
	sta jl+1
	lda #>px8
	sta jl+2
	lda #<p8one
	sta jf+1
	lda #>p8one
	sta jf+2
	jmp loop8
p8s:	jsr getb
	jsr pal
	jsr count
	bne p8s
	jmp out

; a pixel through getb and ps_put, then the loop again
p8one:	jsr getb
	jsr pal
	jsr count
	bne loop8
	jmp out

; the pixels in the buffer, k = min(n, rleft), through the loop
loop8:	lda rleft
	sta k
	lda rleft+1
	sta k+1
	ora k
	beq p8one
	jmp kmin

rgb:	lda #<px
	sta jl+1
	lda #>px
	sta jl+2
	lda #<one
	sta jf+1
	lda #>one
	sta jf+2
	stz four
	lda _bmp_rf
	cmp #32
	bne @1
	inc four
@1:	stz half                ; pw = 2 pow_?
	lda _pow_
	asl
	tax
	lda _pow_+1
	rol
	cmp _pw+1
	bne @2
	cpx _pw
	bne @2
	inc half
@2:	lda _ps_fast
	bne one                 ; (at its size or larger: ps_put's own way)
	jmp loop

; a pixel through getb and ps_put
one:	jsr getb
	sta _ps_b
	jsr getb
	sta _ps_g
	jsr getb
	sta _ps_r
	lda four
	beq @put
	jsr getb                ; (x)
@put:	jsr _ps_put
	jsr count
	bne @more
	jmp out
@more:	lda _ps_fast
	bne one
	; (fall into loop)

; the pixels whole in the buffer, k = min(n, rleft / 3 or 4), through
; the loop; else one through ps_put
loop:	lda half
	beq gen
	jmp hloop
gen:	lda rleft               ; k = rleft / (3 + four)
	sta k
	lda rleft+1
	sta k+1
	lda four
	beq @three
	lsr k+1
	ror k
	lsr k+1
	ror k
	bra @min
@three:	jsr div3
@min:	lda k
	ora k+1
	bne kmin
	jmp one
kmin:	lda k+1                 ; k = min(k, n)
	cmp n+1
	bcc @go
	bne @n
	lda k
	cmp n
	bcc @go
@n:	lda n
	sta k
	lda n+1
	sta k+1
@go:	sec                     ; n -= k
	lda n
	sbc k
	sta n
	lda n+1
	sbc k+1
	sta n+1
	jsr subk                ; rleft -= k * (3 + four), or k (8 bits)
	lda jl+1
	cmp #<px8
	bne @rgb
	lda jl+2
	cmp #>px8
	beq @pg
@rgb:	jsr subk
	jsr subk
	lda four
	beq @pg
	jsr subk
@pg:	lda bp+1                ; the loads' page, x the place
	sta lb+2
	sta lg+2
	sta lr+2
	sta l8+2
	ldx bp
	lda k                   ; (k's high byte + 1 when its low byte is not 0)
	cmp #1
	lda k+1
	adc #0
	sta k+1
	lda #$FF                ; (the table: not known yet)
	sta curt
	jmp jl
px:
lb:	ldy $FF00,x             ; blue
	inx
	bne @b
	jsr page
@b:	clc
	lda (ps_tl),y
	adc ps_sb
	sta ps_sb
	lda (ps_tm),y
	adc ps_sb+1
	sta ps_sb+1
	lda (ps_th),y
	adc ps_sb+2
	sta ps_sb+2
lg:	ldy $FF00,x             ; green
	inx
	bne @g
	jsr page
@g:	clc
	lda (ps_tl),y
	adc ps_sg
	sta ps_sg
	lda (ps_tm),y
	adc ps_sg+1
	sta ps_sg+1
	lda (ps_th),y
	adc ps_sg+2
	sta ps_sg+2
lr:	ldy $FF00,x             ; red
	inx
	bne @r
	jsr page
@r:	clc
	lda (ps_tl),y
	adc ps_sr
	sta ps_sr
	lda (ps_tm),y
	adc ps_sr+1
	sta ps_sr+1
	lda (ps_th),y
	adc ps_sr+2
	sta ps_sr+2
	lda four
	beq col
	inx                     ; (x)
	bne col
	jsr page
col:	clc                     ; the column: accx += pow_; past pw: it ends
	lda _ps_accx
	adc _pow_
	sta _ps_accx
	lda _ps_accx+1
	adc _pow_+1
	sta _ps_accx+1
	cmp _pw+1
	bcc next
	bne emit
	lda _ps_accx
	cmp _pw
	bcc next
emit:	sec
	lda _ps_accx
	sbc _pw
	sta _ps_accx
	lda _ps_accx+1
	sbc _pw+1
	sta _ps_accx+1
	lda ps_sr+2
	sta _ps_r
	lda ps_sg+2
	sta _ps_g
	lda ps_sb+2
	sta _ps_b
	stx xs
	asl ps_cmask            ; the next column's table
	bne @t
	rol ps_cmask
	inc ps_cidx
@t:	ldx ps_cidx             ; its table: picscale.s's select when it changes, else
	lda _ps_cbits,x         ; the sums its bias
	and ps_cmask
	beq @t0
	lda #3                  ; (ps_b1 - ps_b0)
@t0:	cmp curt
	beq @bias
	sta curt
	tay                     ; (select reads z: 0 n0's table)
	jsr ps_select
	bra @px
@bias:	tax
	lda _ps_b0,x
	sta ps_sr
	sta ps_sg
	sta ps_sb
	lda _ps_b0+1,x
	sta ps_sr+1
	sta ps_sg+1
	sta ps_sb+1
	lda _ps_b0+2,x
	sta ps_sr+2
	sta ps_sg+2
	sta ps_sb+2
@px:	jsr _ps_px
	ldx xs
next:	dec k
	beq nk
jl:	jmp px                  ; (patched: px or px8)
nk:	dec k+1
	beq nend
	bra jl
nend:	stx bp                  ; bp at x
	lda lb+2
	sta bp+1
	lda n
	ora n+1
	beq nout
jf:	jmp one                 ; (the next pixel across the buffer's end; patched: one or p8one)
nout:	jmp out

; (8 bits) an index, its palette colour into the sums
px8:
l8:	ldy $FF00,x
	inx
	bne @1
	jsr page
@1:	sty byte
	lda _bmp_pb,y
	tay
	clc
	lda (ps_tl),y
	adc ps_sb
	sta ps_sb
	lda (ps_tm),y
	adc ps_sb+1
	sta ps_sb+1
	lda (ps_th),y
	adc ps_sb+2
	sta ps_sb+2
	ldy byte
	lda _bmp_pg,y
	tay
	clc
	lda (ps_tl),y
	adc ps_sg
	sta ps_sg
	lda (ps_tm),y
	adc ps_sg+1
	sta ps_sg+1
	lda (ps_th),y
	adc ps_sg+2
	sta ps_sg+2
	ldy byte
	lda _bmp_pr,y
	tay
	clc
	lda (ps_tl),y
	adc ps_sr
	sta ps_sr
	lda (ps_tm),y
	adc ps_sr+1
	sta ps_sr+1
	lda (ps_th),y
	adc ps_sr+2
	sta ps_sr+2
	jmp col

; (half) two pixels' mean each, (a + b + 1) / 2 (picscale's sums for
; n = 2), straight to the sink: the pairs whole in the buffer, from a
; pair's start (accx 0)
.macro HPAIR nb
	.local l
l:
	.repeat nb, i
	lda (bp),y
	sta hb + i
	iny
	bne :+
	inc bp+1
:
	.endrepeat
	lda hb
	sec
	adc hb + nb / 2
	ror
	sta _ps_b
	lda hb + 1
	sec
	adc hb + nb / 2 + 1
	ror
	sta _ps_g
	lda hb + 2
	sec
	adc hb + nb / 2 + 2
	ror
	sta _ps_r
	sty xs
	jsr _ps_px
	ldy xs
	dec k
	beq :+
	jmp l
:	dec k+1
	beq :+
	jmp l
:
.endmacro

hloop:	lda _ps_accx
	ora _ps_accx+1
	beq @p
@one:	jmp one
@p:	lda rleft               ; k = the pixels in whole pairs: 2 (rleft / (6 + 2 four))
	sta k
	lda rleft+1
	sta k+1
	lda four
	beq @3
	lsr k+1
	ror k
	lsr k+1
	ror k
	bra @h
@3:	jsr div3
@h:	lsr k+1                 ; (pairs, then pixels)
	ror k
	asl k
	rol k+1
	lda k
	ora k+1
	beq @one
	lda k+1                 ; k = min(k, n)
	cmp n+1
	bcc @go
	bne @n
	lda k
	cmp n
	bcc @go
@n:	lda n
	sta k
	lda n+1
	sta k+1
@go:	sec                     ; n -= k
	lda n
	sbc k
	sta n
	lda n+1
	sbc k+1
	sta n+1
	jsr subk                ; rleft -= k * (3 + four)
	jsr subk
	jsr subk
	lda four
	beq @k
	jsr subk
@k:	lsr k+1                 ; k: the pairs (+ 256 when its low byte is not 0)
	ror k
	lda k
	cmp #1
	lda k+1
	adc #0
	sta k+1
	ldy bp                  ; (bp),y: bp its page
	stz bp
	lda four
	bne h32
h24:	HPAIR 6
	jmp hend
h32:	HPAIR 8
hend:	sty bp
	lda n
	ora n+1
	beq @o
	jmp one
@o:	jmp out

; rleft -= k
subk:	sec
	lda rleft
	sbc k
	sta rleft
	lda rleft+1
	sbc k+1
	sta rleft+1
	rts

; x has wrapped: the loads' page on
page:	inc lb+2
	inc lg+2
	inc lr+2
	inc l8+2
	rts

; k /= 3 (16 bits)
div3:	ldx #16
	lda #0
@l:	asl k
	rol k+1
	rol
	cmp #3
	bcc @n
	sbc #3
	inc k
@n:	dex
	bne @l
	rts
