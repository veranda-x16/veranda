; Veranda Maps (DECISIONS V441): the canvas's bytes, in main RAM.
;
;   vblit(src)    vn bytes (0: 256) of src (main RAM) through lut to the
;                 canvas at va (VERA's port 0, increment 1)
;   vfill()       vr: x (2), y, w (2), h, the byte: a rectangle filled
;   vshift(0)     a rectangle moved inside the canvas: vr's x (2), y the
;                 source, w (2), h its size, va's x (2), y the place it
;                 goes; overlapping is fine (rows from the far end, a row
;                 right to left when it moves right on itself)
;
;   unpack()      (V441) a row of 256 bytes from ufh's PackBits into row:
;                 1, or 0 when the file ends first (ln the stream's buffer:
;                 ui its next byte, un its bytes; 0 and 0 at a file's start)
;   pack()        row's 256 bytes PackBits into pkb (a run of 3 or more:
;                 257 - n and the byte; else literals up to the next such
;                 run, 128 at most: n - 1 and the bytes) -> its bytes
;
; MIT licence (see LICENSE).

.setcpu "65C02"

.export _vblit, _vfill, _vshift, _va, _vn, _vr
.export _unpack, _pack, _ui, _un, _ufh
.import _lut, _row, _pkb, _ln, _FRead, pusha, pushax
.importzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4

VAL   = $9F20
VAM   = $9F21
VAH   = $9F22
VD0   = $9F23
VD1   = $9F24
VCTRL = $9F25
CANV  = $02800

.segment "BSS"
_va:	.res 3
_vn:	.res 1
_vr:	.res 7
sa:	.res 3                  ; a row's source address
da:	.res 3                  ; its destination
rows:	.res 1
step:	.res 1                  ; rows: +1 or -1
dirx:	.res 1                  ; $08: right to left (VERA's DECR)
sy:	.res 1
dy:	.res 1
cnt:	.res 2
_ui:	.res 1
_un:	.res 1
_ufh:	.res 1
oi:	.res 1
uc:	.res 1
ii:	.res 1
done:	.res 1
bb:	.res 1
tt:	.res 1

.segment "CODE"

; (a: y) tmp1..tmp3 = CANV + 320 y + (x at ptr2: two bytes)
addr:	stz tmp3
	sta tmp2                ; 256 y
	stz tmp1
	stz tmp4
	asl a                   ; 64 y in tmp4:a
	rol tmp4
	asl a
	rol tmp4
	asl a
	rol tmp4
	asl a
	rol tmp4
	asl a
	rol tmp4
	asl a
	rol tmp4
	clc
	adc tmp1
	sta tmp1
	lda tmp4
	adc tmp2
	sta tmp2
	bcc :+
	inc tmp3
:	clc                     ; + x
	lda tmp1
	adc (ptr2)
	sta tmp1
	ldy #1
	lda tmp2
	adc (ptr2),y
	sta tmp2
	bcc :+
	inc tmp3
:	clc                     ; + CANV
	lda tmp2
	adc #>CANV
	sta tmp2
	bcc :+
	inc tmp3
:	rts

_vblit:	sta ptr1
	stx ptr1+1
	stz VCTRL
	lda _va
	sta VAL
	lda _va+1
	sta VAM
	lda _va+2
	and #1
	ora #$10
	sta VAH
	ldy #0
@l:	lda (ptr1),y
	tax
	lda _lut,x
	sta VD0
	iny
	cpy _vn
	bne @l
	rts

_vfill:	lda #<_vr
	sta ptr2
	lda #>_vr
	sta ptr2+1
	lda _vr+5
	beq @x
	sta rows
	lda _vr+3
	ora _vr+4
	beq @x
	lda _vr+2
	sta sy
	stz VCTRL
@row:	lda sy
	jsr addr
	lda tmp1
	sta VAL
	lda tmp2
	sta VAM
	lda tmp3
	ora #$10
	sta VAH
	lda _vr+3
	sta cnt
	lda _vr+4
	sta cnt+1
	ldx _vr+6
@px:	stx VD0
	lda cnt
	bne :+
	dec cnt+1
:	dec cnt
	lda cnt
	ora cnt+1
	bne @px
	inc sy
	dec rows
	bne @row
@x:	rts

_vshift:
	lda _vr+5
	bne :+
	rts
:	sta rows
	lda _vr+3
	ora _vr+4
	bne :+
	rts
:	lda _vr+2               ; down (the destination below): from the last row up
	sta sy
	lda _va+2
	sta dy
	lda #1
	sta step
	lda _va+2
	cmp _vr+2
	beq @same
	bcc @dirok
	lda sy                  ; the last rows first
	clc
	adc rows
	dec a
	sta sy
	lda dy
	clc
	adc rows
	dec a
	sta dy
	lda #$FF
	sta step
@dirok:	stz dirx
	bra @go
@same:	stz dirx                ; the same rows: right to left when it moves right
	lda _va+1
	cmp _vr+1
	bne :+
	lda _va
	cmp _vr
:	beq @dirok2
	bcc @dirok2
	lda #$08
	sta dirx
@dirok2:
@go:
@row:	lda #<_vr               ; the source's address
	sta ptr2
	lda #>_vr
	sta ptr2+1
	lda sy
	jsr addr
	lda tmp1
	sta sa
	lda tmp2
	sta sa+1
	lda tmp3
	sta sa+2
	lda #<_va
	sta ptr2
	lda #>_va
	sta ptr2+1
	lda dy
	jsr addr
	lda tmp1
	sta da
	lda tmp2
	sta da+1
	lda tmp3
	sta da+2
	lda dirx
	beq @ports
	; right to left: from x + w - 1
	sec
	lda _vr+3
	sbc #1
	sta tmp1
	lda _vr+4
	sbc #0
	sta tmp2
	clc
	lda sa
	adc tmp1
	sta sa
	lda sa+1
	adc tmp2
	sta sa+1
	bcc :+
	inc sa+2
:	clc
	lda da
	adc tmp1
	sta da
	lda da+1
	adc tmp2
	sta da+1
	bcc @ports
	inc da+2
@ports:	stz VCTRL               ; port 0: the source
	lda sa
	sta VAL
	lda sa+1
	sta VAM
	lda sa+2
	ora #$10
	ora dirx
	sta VAH
	lda #1                  ; port 1: the destination
	sta VCTRL
	lda da
	sta VAL
	lda da+1
	sta VAM
	lda da+2
	ora #$10
	ora dirx
	sta VAH
	stz VCTRL
	lda _vr+3
	sta cnt
	ldx _vr+4
	inx                     ; (x: the pages, cnt the bytes of the last)
	ldy cnt
	beq @pg
@b:	lda VD0
	sta VD1
	dey
	bne @b
@pg:	dex
	beq @rowend
@b2:	lda VD0                 ; 256 more
	sta VD1
	dey
	bne @b2
	bra @pg
@rowend:
	lda sy
	clc
	adc step
	sta sy
	lda dy
	clc
	adc step
	sta dy
	dec rows
	beq :+
	jmp @row
:	rts

;---------------------------------------------------------------- PackBits
; the stream's next byte -> a (carry set at the file's end); x changed
getb:	ldx _ui
	cpx _un
	beq @fill
	lda _ln,x
	inx
	stx _ui
	clc
	rts
@fill:	sty oi                  ; FRead(ufh, ln, 255)
	lda _ufh
	jsr pusha
	lda #<_ln
	ldx #>_ln
	jsr pushax
	lda #255
	ldx #0
	jsr _FRead
	ldy oi
	sta _un
	stz _ui
	cmp #0
	beq @eof
	ldx #1
	stx _ui
	lda _ln
	clc
	rts
@eof:	sec
	rts

_unpack:
	ldy #0
@loop:	jsr getb
	bcs @eof
	cmp #128
	beq @loop               ; (128: nothing)
	bcc @lit
	eor #$FF                ; a run: 257 - c of the next byte
	clc
	adc #2
	sta uc
	jsr getb
	bcs @eof
@run:	sta _row,y
	iny
	dec uc
	bne @run
	cpy #0
	bne @loop
	lda #1
	ldx #0
	rts
@lit:	inc a                   ; c + 1 bytes as they are
	sta uc
@l2:	jsr getb
	bcs @eof
	sta _row,y
	iny
	dec uc
	bne @l2
	cpy #0
	bne @loop
	lda #1
	ldx #0
	rts
@eof:	lda #0
	tax
	rts

; a byte to (ptr1)
put1:	sta (ptr1)
	inc ptr1
	bne :+
	inc ptr1+1
:	rts

_pack:	lda #<_pkb
	sta ptr1
	lda #>_pkb
	sta ptr1+1
	stz ii
	stz done
@top:	lda done
	beq :+
	jmp @end
:
	ldx ii                  ; a run of row[i] from i
	lda _row,x
	sta bb
	ldy #1
	inx
	beq @rdone
@r1:	cpy #128
	beq @rdone
	lda _row,x
	cmp bb
	bne @rdone
	iny
	inx
	bne @r1
@rdone:	cpy #3
	bcs :+
	jmp @lit
:
	tya                     ; 257 - n, the byte
	eor #$FF
	clc
	adc #2
	jsr put1
	lda bb
	jsr put1
	tya
	clc
	adc ii
	sta ii
	bcs :+
	jmp @top
:	inc done
	jmp @top
@lit:	ldx ii                  ; literals up to a run of 3 (128 at most)
	ldy #0
@l1:	cpy #128
	beq @ldone
	cpx #254
	bcs @lok
	lda _row,x
	cmp _row+1,x
	bne @lok
	cmp _row+2,x
	beq @ldone
@lok:	iny
	inx
	bne @l1
@ldone:	cpy #0
	bne :+
	iny
:	dey
	tya
	jsr put1
	iny
	sty tt
	ldx ii
@l2:	lda _row,x
	jsr put1
	inx
	dec tt
	bne @l2
	stx ii
	txa
	beq @end
	jmp @top
@end:	sec
	lda ptr1
	sbc #<_pkb
	pha
	lda ptr1+1
	sbc #>_pkb
	tax
	pla
	rts
