; Veranda Pictures (DECISIONS V454): an animated GIF's frames, composed at
; the picture's own size in the store's banks (a byte a pixel: the canvas
; entry, through amap: each GIF index's entry by the picture's map), in
; main RAM (they map the banks they need and put the one mapped back).
;
;   the frame     fb_bank (its first bank), pw x ph bytes, row y at offset
;                 y pw (rows may cross from one bank into the next)
;   fb_seg(op)    a row's part: fb_y, fb_x, fb_n (fb_v: a byte)
;                   0  orow's indices into it (fb_tr: the transparent
;                      index, 256 none: left as it is), each amap's entry
;                   1  fb_v into it (disposal 2: the background)
;                   2  it into orow
;                   3  orow into it, as it is
;   fb_blit       the frame onto the canvas (pq_addr: its top left; pq_w x
;                 pq_h, the size shown), the nearest pixel: output pixel
;                 (ox, oy) is (ox pw / pq_w, oy ph / pq_h) of the frame;
;                 fb_clip: the canvas's rows under the bars left alone
;
; MIT licence (see LICENSE).

.setcpu "65C02"

.export _fb_seg, _fb_blit, _fb_bank, _fb_y, _fb_x, _fb_n, _fb_v, _fb_tr, _amap, _fb_clip
.import _orow, _pw, _ph, _pq_w, _pq_h, _pq_addr, _top

RAM_BANK  = $00
VERA_LO   = $9F20
VERA_MID  = $9F21
VERA_HI   = $9F22
VERA_D0   = $9F23
VERA_CTRL = $9F25

.segment "ZEROPAGE2": zeropage
fp:	.res 2                  ; the frame's byte (in its bank)
op:	.res 2                  ; orow's

.segment "BSS"
_amap:	.res 256
_fb_bank: .res 1
_fb_y:	.res 2
_fb_x:	.res 2
_fb_n:	.res 2
_fb_v:	.res 1
_fb_tr:	.res 2
_fb_clip: .res 1                ; (fb_blit) the bars' rows left alone
kb:	.res 1                  ; the bank mapped before
bk:	.res 1                  ; the frame's bank now
off:	.res 3                  ; y pw + x
m:	.res 2
cnt:	.res 2
mode:	.res 1
oy:	.res 1                  ; (fb_blit) the output row, the frame's row
sy:	.res 2
lasty:	.res 2
accy:	.res 2
accx:	.res 2
ox:	.res 2
adr:	.res 3

.segment "CODE"

; off = fb_y * pw + fb_x; fp, bk its place
place:	stz off
	stz off+1
	stz off+2
	lda _fb_y
	sta m
	lda _fb_y+1
	sta m+1
	ldx #16
@b:	asl off                 ; off = off * 2 (+ pw when the bit is set)
	rol off+1
	rol off+2
	asl m
	rol m+1
	bcc @n
	clc
	lda off
	adc _pw
	sta off
	lda off+1
	adc _pw+1
	sta off+1
	bcc @n
	inc off+2
@n:	dex
	bne @b
	clc
	lda off
	adc _fb_x
	sta off
	sta fp
	lda off+1
	adc _fb_x+1
	sta off+1
	bcc @c
	inc off+2
@c:	and #$1F                ; fp = $A000 + (off & $1FFF)
	ora #$A0
	sta fp+1
	lda off+1               ; bk = fb_bank + off >> 13
	ldx #5
@s:	lsr off+2
	ror a
	dex
	bne @s
	clc
	adc _fb_bank
	sta bk
	sta RAM_BANK
	rts

; fp to the next byte (the next bank at $C000)
.macro NEXT
	inc fp
	bne :+
	inc fp+1
	lda fp+1
	cmp #$C0
	bne :+
	lda #$A0
	sta fp+1
	inc bk
	lda bk
	sta RAM_BANK
:
.endmacro

_fb_seg:
	sta mode
	lda RAM_BANK
	sta kb
	jsr place
	lda #<_orow
	sta op
	lda #>_orow
	sta op+1
	lda _fb_n
	sta cnt
	lda _fb_n+1
	sta cnt+1
@l:	lda cnt
	ora cnt+1
	beq @out
	lda mode
	beq @idx
	cmp #2
	beq @get
	bcs @put
	lda _fb_v               ; 1: a byte
	sta (fp)
	bra @nx
@idx:	lda (op)                ; 0: an index, unless transparent
	ldx _fb_tr+1
	bne @t
	cmp _fb_tr
	beq @nx
@t:	tay
	lda _amap,y
	sta (fp)
	bra @nx
@get:	lda (fp)                ; 2: into orow
	sta (op)
	bra @nx
@put:	lda (op)                ; 3: from orow
	sta (fp)
@nx:	inc op
	bne @o
	inc op+1
@o:	NEXT
	lda cnt
	bne @c
	dec cnt+1
@c:	dec cnt
	bra @l
@out:	lda kb
	sta RAM_BANK
	rts

; the frame onto the canvas, the nearest pixel
_fb_blit:
	lda _pq_addr
	sta adr
	lda _pq_addr+1
	sta adr+1
	lda _pq_addr+2
	sta adr+2
	lda #$FF
	sta lasty
	sta lasty+1
	stz sy
	stz sy+1
	stz accy
	stz accy+1
	stz oy
@row:	lda oy
	cmp _pq_h
	bne @go
	rts
@go:	lda sy                  ; the frame's row into orow (when it changed)
	cmp lasty
	bne @rd
	lda sy+1
	cmp lasty+1
	beq @w
@rd:	lda sy
	sta lasty
	sta _fb_y
	lda sy+1
	sta lasty+1
	sta _fb_y+1
	stz _fb_x
	stz _fb_x+1
	lda _pw
	sta _fb_n
	lda _pw+1
	sta _fb_n+1
	lda #2
	jsr _fb_seg
@w:	lda _fb_clip            ; (the bars shown: the canvas's rows 0-15, 216-239 left alone)
	beq @w2
	clc
	lda oy
	adc _top
	cmp #16
	bcc @sk
	cmp #216
	bcc @w2
@sk:	jmp @skip
@w2:	stz VERA_CTRL           ; the canvas's row: pq_w pixels
	lda adr
	sta VERA_LO
	lda adr+1
	sta VERA_MID
	lda adr+2
	ora #$10
	sta VERA_HI
	lda #<_orow
	sta op
	lda #>_orow
	sta op+1
	stz accx
	stz accx+1
	lda _pq_w
	sta ox
	lda _pq_w+1
	sta ox+1
@px:	lda (op)
	sta VERA_D0
	clc                     ; accx += pw; while accx >= pq_w: accx -= pq_w, the next pixel
	lda accx
	adc _pw
	sta accx
	lda accx+1
	adc _pw+1
	sta accx+1
@dx:	lda accx
	cmp _pq_w
	lda accx+1
	sbc _pq_w+1
	bcc @nd
	sta accx+1
	lda accx
	sbc _pq_w
	sta accx
	inc op
	bne @dx
	inc op+1
	bra @dx
@nd:	lda ox
	bne @o1
	dec ox+1
@o1:	dec ox
	lda ox
	ora ox+1
	bne @px
@skip:	clc                     ; the next row: 320 on; accy += ph, sy on
	lda adr
	adc #<320
	sta adr
	lda adr+1
	adc #>320
	sta adr+1
	bcc @a
	inc adr+2
@a:	clc
	lda accy
	adc _ph
	sta accy
	lda accy+1
	adc _ph+1
	sta accy+1
@dy:	lda accy
	cmp _pq_h
	lda accy+1
	sbc #0
	bcc @ny
	sta accy+1
	lda accy
	sbc _pq_h
	sta accy
	inc sy
	bne @dy
	inc sy+1
	bra @dy
@ny:	inc oy
	jmp @row
