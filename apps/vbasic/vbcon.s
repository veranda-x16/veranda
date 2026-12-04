; Veranda Console (DECISIONS V400-V409): the runtime's side of the console,
; included by vb.s in the console's build only (VB_CON, with VB_IDE: the
; console is VeraBASIC's runtime with apps/console as its front end, in the
; editor's place). Main RAM, in the interpreter's code's place: it runs
; while the interpreter's code is in (main.c, overlay 1, calls con_snap and
; con_rest; the interpreter's console calls con_sbrow).
;
;   con_sbrow   (vbio.s con_newline) the row that scrolls off the top into
;               the scrollback: a bank of 104 rows of CON_W bytes (_con_sb),
;               a ring (_con_sbh the next row, _con_sbp its address, _con_sbn
;               the rows kept); the front end's own lines go the same way
;   con_snap    at a run's end, before the program is freed: every plain
;               variable of record 0 (kind without array, CONST, SUB,
;               FUNCTION, label, built-in bits) with its value into the
;               variables' other bank (_con_sv[_con_si ^ 1]), strings copied;
;               that bank becomes the current one
;   con_rest    after the next program is loaded, before it runs: each of
;               its plain variables found there by name (case blind) and type
;               gets the value back; a string's cell points at its bytes in
;               that bank, which stays as it is until the next snapshot (the
;               runtime takes a string outside the heap's banks as a literal)
;   con_sync    the console's cursor row pointer again (the front end moved
;               the cursor)
;
; A snapshot bank: $A000 the count (2 bytes), then each entry: type (TY_*),
; the name's length, the name, the value (TY_F 5 bytes, TY_I 2, TY_S its
; length and bytes). Record 0 is read only when it is below 8 KB (one bank).
; MIT licence (LICENSE).

.export _con_snap, _con_rest, _con_sync, _con_sb, _con_sbh, _con_sbp, _con_sbn, _con_sv, _con_si

SBROWS  = 104

.segment "BSS"
_con_sb:  .res 1                ; the scrollback's bank (0: none)
_con_sbh: .res 1                ; its next row
_con_sbp: .res 2                ; that row's address
_con_sbn: .res 1                ; the rows it holds
_con_sv:  .res 2                ; the variables' two banks
_con_si:  .res 1                ; the current one (0, 1)
cs_rb:  .res 1                  ; record 0's bank
cs_db:  .res 1                  ; the snapshot's bank
cs_ty:  .res 1
cs_nl:  .res 1
cs_vl:  .res 1                  ; a value's bytes
cs_cnt: .res 2
cs_keep: .res 1                 ; ram_bank at the entry
cs_name: .res 34

.segment "CODE"

_con_sync:
	jmp con_rowp

; the top row (ctop) of cbank into the scrollback (a, x, y, bp1, bp2 kept)
con_sbrow:
	lda _con_sb
	bne @go
	rts
@go:	phx
	phy
	lda bp1
	pha
	lda bp1+1
	pha
	ldx _ctop
	lda rowl,x
	sta bp1
	lda rowh,x
	sta bp1+1
	lda _cbank
	sta ram_bank
	ldy #CON_W - 1
@c1:	lda (bp1),y
	sta cs_name,y           ; (cs_name and the bytes after it: 34 + 46 = 80)
	dey
	bpl @c1
	lda _con_sbp
	sta bp1
	lda _con_sbp+1
	sta bp1+1
	lda _con_sb
	sta ram_bank
	ldy #CON_W - 1
@c2:	lda cs_name,y
	sta (bp1),y
	dey
	bpl @c2
	MAPP
	lda _con_sbn
	cmp #SBROWS
	bcs @full
	inc _con_sbn
@full:	inc _con_sbh
	lda _con_sbh
	cmp #SBROWS
	bcc @adv
	stz _con_sbh
	stz _con_sbp
	lda #$A0
	sta _con_sbp+1
	bra @out
@adv:	lda _con_sbp
	clc
	adc #CON_W
	sta _con_sbp
	bcc @out
	inc _con_sbp+1
@out:	pla
	sta bp1+1
	pla
	sta bp1
	ply
	plx
	rts
; (the row passes through cs_name and the bytes after it)
.assert CON_W <= 80, error, "vbcon.s: a row is longer than its buffer"
.segment "BSS"
	.res 46
.segment "CODE"

; ---- the variables ----
; record 0 (bank cs_rb) at p0, the cell at p1, the snapshot at p2 (cs_db)

; record 0 usable? carry clear: cs_rb, n0 the symbols, p0 the first, p1 the
; first cell
cs_rec0:	lda _vt_recb
	beq @no
	sta cs_rb
	lda _vt_size+1
	cmp #$20
	bcs @no
	lda cs_rb
	sta ram_bank
	lda $A004
	sta n0
	lda $A005
	sta n0+1
	lda #<($A000 + 24)
	sta p0
	lda #>($A000 + 24)
	sta p0+1
	lda _cellbase
	sta p1
	lda _cellbase+1
	sta p1+1
	clc
	rts
@no:	sec
	rts

; the symbol at p0 (record 0 mapped): carry clear if a plain variable,
; cs_ty its type, cs_nl and cs_name its name (letters made capitals)
cs_sym:	lda (p0)
	and #$7E
	bne @no
	ldy #1
	lda (p0),y
	sta cs_ty
	ldy #7
	lda (p0),y
	cmp #33
	bcs @no
	sta cs_nl
	ldx #0
	ldy #8
@n:	cpx cs_nl
	beq @ok
	lda (p0),y
	cmp #'a'
	bcc @s
	cmp #'z' + 1
	bcs @s
	and #$DF
@s:	sta cs_name,x
	inx
	iny
	bra @n
@ok:	clc
	rts
@no:	sec
	rts

; past the symbol at p0, its cell
cs_next:	ldy #7
	lda (p0),y
	clc
	adc #8
	adc p0
	sta p0
	bcc @1
	inc p0+1
@1:	lda p1
	clc
	adc #8
	sta p1
	bcc @2
	inc p1+1
@2:	lda n0
	bne @3
	dec n0+1
@3:	dec n0
	rts

; a value's bytes (type cs_ty) after its name: cs_vl (a string: its length
; byte, then the length in a)
cs_vsize:	lda cs_ty
	beq @f
	cmp #TY_I
	beq @i
	lda #1
	sta cs_vl
	rts
@f:	lda #5
	sta cs_vl
	rts
@i:	lda #2
	sta cs_vl
	rts

con_snap:
_con_snap:
	lda ram_bank
	sta cs_keep
	stz cs_cnt
	stz cs_cnt+1
	lda _con_si
	eor #1
	tax
	lda _con_sv,x
	sta cs_db
	bne @1
	jmp @r                  ; (no banks: nothing kept)
@1:	lda #<($A000 + 2)
	sta p2
	lda #>($A000 + 2)
	sta p2+1
	jsr cs_rec0
	jcs @end
@l:	lda n0
	ora n0+1
	jeq @end
	lda cs_rb
	sta ram_bank
	jsr cs_sym
	jcs @nx
	jsr cs_vsize
	; the room: 2 + name + value (+ a string's length)
	lda cs_ty
	cmp #TY_S
	bne @sz
	lda (p1)                ; the string's length (the cell, main RAM)
	clc
	adc cs_vl
	bra @sz2
@sz:	lda cs_vl
@sz2:	clc
	adc cs_nl
	adc #2
	clc
	adc p2
	tax
	lda p2+1
	adc #0
	cmp #$C0
	bcc @fit
	bne @end                ; full: the rest is not kept
	cpx #0
	bne @end
@fit:	lda cs_db
	sta ram_bank
	lda cs_ty
	sta (p2)
	ldy #1
	lda cs_nl
	sta (p2),y
	ldx #0
@w:	cpx cs_nl
	beq @wv
	lda cs_name,x
	iny
	sta (p2),y
	inx
	bra @w
@wv:	tya                     ; p2 past the name
	sec
	adc p2
	sta p2
	bcc @v
	inc p2+1
@v:	lda cs_ty
	cmp #TY_S
	beq @str
	ldy #0
@vn:	lda (p1),y
	sta (p2),y
	iny
	cpy cs_vl
	bne @vn
	bra @adv
@str:	jsr cs_scopy
@adv:	lda cs_vl               ; (a string's: its length + 1)
	clc
	adc p2
	sta p2
	bcc @c
	inc p2+1
@c:	inc cs_cnt
	bne @nx
	inc cs_cnt+1
@nx:	lda cs_rb
	sta ram_bank
	jsr cs_next
	jmp @l
@end:	lda cs_db
	sta ram_bank
	lda cs_cnt
	sta $A000
	lda cs_cnt+1
	sta $A001
	lda _con_si
	eor #1
	sta _con_si
@r:	lda cs_keep
	sta ram_bank
	rts

; the string of the cell at p1 to p2 (bank cs_db): its length, its bytes
; (through inbuf); cs_vl = 1 + the length
cs_scopy:	lda (p1)
	sta cs_vl
	ldy #1
	lda (p1),y
	sta n1
	iny
	lda (p1),y
	sta n1+1
	iny
	lda (p1),y
	sta ram_bank
	ldy #0
@i:	cpy cs_vl
	beq @o
	lda (n1),y
	sta inbuf,y
	iny
	bra @i
@o:	lda cs_db
	sta ram_bank
	lda cs_vl
	sta (p2)
	ldy #0
@o2:	cpy cs_vl
	beq @d
	lda inbuf,y
	iny
	sta (p2),y
	bra @o2
@d:	inc cs_vl
	rts

con_rest:
_con_rest:
	lda ram_bank
	sta cs_keep
	ldx _con_si
	lda _con_sv,x
	sta cs_db
	beq @r
	sta ram_bank
	lda $A000
	ora $A001
	beq @r
	jsr cs_rec0
	bcs @r
@l:	lda n0
	ora n0+1
	beq @r
	lda cs_rb
	sta ram_bank
	jsr cs_sym
	bcs @nx
	jsr cs_find
	bcs @nx
	; p2: the value; the cell at p1 (main RAM) gets it
	lda cs_ty
	cmp #TY_S
	beq @s
	jsr cs_vsize
	ldy #0
@v:	lda (p2),y
	sta (p1),y
	iny
	cpy cs_vl
	bne @v
	bra @nx
@s:	lda (p2)                ; length, the bytes' address, this bank
	sta (p1)
	lda p2
	clc
	adc #1
	ldy #1
	sta (p1),y
	lda p2+1
	adc #0
	iny
	sta (p1),y
	lda cs_db
	iny
	sta (p1),y
@nx:	lda cs_rb
	sta ram_bank
	jsr cs_next
	bra @l
@r:	lda cs_keep
	sta ram_bank
	rts

; the entry of name cs_name (cs_nl) and type cs_ty in bank cs_db: carry
; clear, p2 its value
cs_find:	lda cs_db
	sta ram_bank
	lda $A000
	sta n1
	lda $A001
	sta n1+1
	lda #<($A000 + 2)
	sta p2
	lda #>($A000 + 2)
	sta p2+1
@e:	lda n1
	ora n1+1
	beq @no
	lda (p2)
	cmp cs_ty
	bne @sk
	ldy #1
	lda (p2),y
	cmp cs_nl
	bne @sk
	ldx #0
@c:	cpx cs_nl
	beq @hit
	iny
	lda (p2),y
	cmp cs_name,x
	bne @sk
	inx
	bra @c
@hit:	tya                     ; p2 past the name: the value
	sec
	adc p2
	sta p2
	bcc @h2
	inc p2+1
@h2:	clc
	rts
@sk:	; past this entry: its type, 2 + its name, its value
	lda (p2)
	sta cs_etype
	ldy #1
	lda (p2),y
	clc
	adc #2
	adc p2
	sta p2
	bcc @k1
	inc p2+1
@k1:	jsr cs_skipv
	lda n1
	bne @d1
	dec n1+1
@d1:	dec n1
	bra @e
@no:	sec
	rts

; p2 at an entry's value (its type cs_etype): past the value
cs_skipv:	lda cs_etype
	beq @f
	cmp #TY_I
	beq @i
	lda (p2)                ; a string: its length + 1
	inc a
	bra @a
@f:	lda #5
	bra @a
@i:	lda #2
@a:	clc
	adc p2
	sta p2
	bcc @r
	inc p2+1
@r:	rts

.segment "BSS"
cs_etype:	.res 1
.segment "CODE"
