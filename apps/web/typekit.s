; Veranda Web: typekit, the page's renderer (overlay 7; DECISIONS V361).
;
; Everything the page and the chrome draw, straight into VERA: text in the
; UI font and the system font with their glyphs of $A0-$FF (mktk.py's
; tables, below: a glyph's rows with ink, a byte a row, two when it is
; wider than 8), plain, bold (a pixel more: v | v >> 1, as the kernel and
; mock.py draw it) and at double size (h1: each pixel 2 x 2, bold 3
; wide); the ROM's 8 x 8 cells (pre: bank 6's ISO-8859-15 set, its lower
; half, and ISO-8859-16's upper half, found by their glyphs); 16 x 16
; pictures; lines, dotted lines and filled rectangles; card papers (the
; tile map: tile c is solid colour c, V101); bitmap and map rows moved
; (a scroll). Ink is OR-ed into the bitmap through VERA's two data ports:
; port 1 reads a byte, port 0 writes it back with the glyph's bits, down
; a glyph's column (increment 80) so one seek serves its rows. Rows outside
; tkp's clip (ctop .. cbot - 1) and byte columns from cx on are left alone.
;
; A glyph of 8 pixels or less, not at double size: one pass down its
; first byte column (b >> s), a second down the next (b << 8 - s) only if
; that has ink; the shifts are chains of LSR and ASL entered by patched
; branches. Wider glyphs and double size: a row at a time, 5 bytes.
;
; The caller (main.c's tk door) maps this bank; the parameters are in
; main RAM (tkp, tk.s), the text too.
;
; MIT licence (see LICENSE).

	.setcpu "65C02"
	.export _tk_o
	.import _tkp
	.importzp ptr1, ptr2, ptr3, tmp1, tmp2, tmp3, tmp4

VAL   = $9F20
VAM   = $9F21
VAH   = $9F22
VD0   = $9F23
VD1   = $9F24
VCTRL = $9F25

TX   = _tkp + 0
TY   = _tkp + 2
TX1  = _tkp + 4
TY1  = _tkp + 6
TS   = _tkp + 8
TN   = _tkp + 10
TF   = _tkp + 11
TCT  = _tkp + 12
TCB  = _tkp + 14
TCX  = _tkp + 16
TC   = _tkp + 17

F_BOLD = 1
F_X2   = 2
F_SYS  = 4
F_DOT  = 8
F_MEAS = 16             ; (TK_TEXT: the pen moved, nothing drawn)

.segment "OVL7BSS"
adr:	.res 2          ; a VRAM address (bank 0: the foreground)
hreg:	.res 1
cnt:	.res 1          ; rows
col:	.res 1
sh:	.res 1          ; x & 7
top:	.res 1
nr:	.res 1
wd:	.res 1          ; the glyph's width
bpr:	.res 1          ; its bytes a row
yr:	.res 2
lor:	.res 1
lob:	.res 16
g16:	.res 32
base:	.res 2
noclip:	.res 1
v:	.res 6
nb:	.res 1
ci:	.res 1          ; the text's index
xx:	.res 2          ; the pen
yy:	.res 2
t16:	.res 2
lo15:	.res 2          ; the ROM's sets (bank 6)
hi16:	.res 2
g8:	.res 8
m0:	.res 1
m1:	.res 1
mpat:	.res 1
reps:	.res 1
fW:	.res 2          ; the font's tables
fTN:	.res 2
fLO:	.res 2
fHI:	.res 2

.segment "OVERLAY7"

; a = the operation
_tk_o:
	asl a
	tax
	jmp (ops,x)

ops:	.word Init, Text, HLine, Fill, Clear, Cells, Icon, Map, Move, Widths, Tiles, Row15

;---------------------------------------------------------------- VERA
; both ports at adr, a: ADDR_H (increment << 4 | decrement | bank)
Ports:	sta hreg
	lda #1
	sta VCTRL
	lda adr
	sta VAL
	lda adr+1
	sta VAM
	lda hreg
	sta VAH
	stz VCTRL
	lda adr
	sta VAL
	lda adr+1
	sta VAM
	lda hreg
	sta VAH
	rts

; adr = (t16) * 80 + col
Adr:	lda t16
	sta adr
	lda t16+1
	asl adr
	rol a
	asl adr
	rol a
	asl adr
	rol a
	asl adr
	rol a                   ; * 16
	sta adr+1
	pha
	lda adr
	pha
	asl adr
	rol adr+1
	asl adr
	rol adr+1               ; * 64
	clc
	pla
	adc adr
	sta adr
	pla
	adc adr+1
	sta adr+1               ; * 80
	lda col
	clc
	adc adr
	sta adr
	bcc :+
	inc adr+1
:	rts

; c = 1 if row t16 is in the clip (TCT <= t16 < TCB)
InClip:	lda t16
	cmp TCT
	lda t16+1
	sbc TCT+1
	bcc @no
	lda t16
	cmp TCB
	lda t16+1
	sbc TCB+1
	bcs @no
	sec
	rts
@no:	clc
	rts

;---------------------------------------------------------------- columns
; a/x = a pixel's x -> a = its byte column (x >> 3)
Col:	stx tmp3
	lsr tmp3
	ror a
	lsr tmp3
	ror a
	lsr tmp3
	ror a
	rts

;---------------------------------------------------------------- fonts
; the font (TF's F_SYS): its tables patched into Glyph's loads
Font:	lda TF
	and #F_SYS
	bne @s
	lda #<ui_w
	ldx #>ui_w
	sta gW+1
	stx gW+2
	lda #<ui_tn
	ldx #>ui_tn
	sta gTN+1
	stx gTN+2
	lda #<ui_lo
	ldx #>ui_lo
	sta gLO+1
	stx gLO+2
	lda #<ui_hi
	ldx #>ui_hi
	bra @e
@s:	lda #<sy_w
	ldx #>sy_w
	sta gW+1
	stx gW+2
	lda #<sy_tn
	ldx #>sy_tn
	sta gTN+1
	stx gTN+2
	lda #<sy_lo
	ldx #>sy_lo
	sta gLO+1
	stx gLO+2
	lda #<sy_hi
	ldx #>sy_hi
@e:	sta gHI+1
	stx gHI+2
	rts

; a = a character -> y = its glyph's index ($20-$7F, then $A0-$FF; else '?')
Index:	cmp #$20
	bcc @q
	cmp #$80
	bcc @lo
	cmp #$A0
	bcc @q
	sbc #$40                ; (c set) $A0 -> $60
	tay
	rts
@lo:	sbc #$1F                ; (c clear) $20 -> 0
	tay
	rts
@q:	ldy #'?' - $20
	rts

; y = the index: wd, top, nr, bpr, ptr1 = its rows (the font's tables: Font)
Glyph:
gW:	lda ui_w,y
	sta wd
gTN:	lda ui_tn,y
	tax
	and #15
	sta nr
	txa
	lsr a
	lsr a
	lsr a
	lsr a
	sta top
gLO:	lda ui_lo,y
	sta ptr1
gHI:	lda ui_hi,y
	sta ptr1+1
	ldx #1
	lda wd
	cmp #9
	bcc :+
	inx
:	stx bpr
	rts

;---------------------------------------------------------------- TK_WIDTHS
; TS (256 bytes, main RAM) = each character's width in the font (TF)
Widths:	jsr Font
	lda TS
	sta ptr3
	lda TS+1
	sta ptr3+1
	stz ci
@c:	lda ci
	jsr Index
	jsr Glyph
	lda wd
	ldy ci
	sta (ptr3),y
	inc ci
	bne @c
	rts

;---------------------------------------------------------------- TK_TEXT
; TN characters at TS from TX, the font's top row at TY; TF: F_BOLD,
; F_X2, F_SYS. TX = the pen after.
Text:	jsr Font
	lda TX
	sta xx
	lda TX+1
	sta xx+1
	; the bold slot: "sta tmp1" (bold) or "bra +3"
	lda TF
	and #F_BOLD
	beq @nb
	lda #$85                ; sta zp
	ldx #tmp1
	bra @b
@nb:	lda #$80                ; bra
	ldx #3
@b:	sta bslot
	stx bslot+1
	lda TS
	sta ptr3
	lda TS+1
	sta ptr3+1
	; the line's row address (TY * 80), and whether its 16 rows are all in the clip
	lda TY
	sta t16
	lda TY+1
	sta t16+1
	stz col
	jsr Adr
	lda adr
	sta base
	lda adr+1
	sta base+1
	stz noclip
	jsr InClip
	bcc :+
	lda TY
	clc
	adc #15
	sta t16
	lda TY+1
	adc #0
	sta t16+1
	jsr InClip
	bcc :+
	inc noclip
:	stz ci
@ch:	lda ci
	cmp TN
	bcc :+
	lda xx
	sta TX
	lda xx+1
	sta TX+1
	rts
:	tay
	lda (ptr3),y
	jsr Char
	inc ci
	bra @ch

; a = a character: drawn at xx, yy; xx advanced
Char:	jsr Index
	jsr Glyph
	; the advance: (wd + bold) << x2
	lda TF
	and #F_BOLD
	clc
	adc wd
	sta tmp2
	lda TF
	and #F_X2
	beq :+
	asl tmp2
:	lda TF
	and #F_MEAS
	bne @adv
	lda nr
	beq @adv                ; (a space)
	; the byte column, the shift
	lda xx
	ldx xx+1
	jsr Col
	sta col
	cmp TCX
	bcs @adv
	lda xx
	and #7
	sta sh
	lda TF
	and #F_X2
	bne @gen
	lda bpr
	cmp #2
	beq @gen
	lda TF
	and #F_BOLD
	beq :+
	lda wd
	cmp #8
	bcs @gen                ; (bold: 9 wide)
:	jsr Fast
	bra @adv
@gen:	jsr General
@adv:	lda tmp2
	clc
	adc xx
	sta xx
	bcc :+
	inc xx+1
:	rts

; the glyph's rows clipped: yr = TY + top (x2: 2 top), cnt = rows, ptr1
; past the rows above the clip; c clear: nothing to draw (one row a
; source row: the fast path)
Clip1:	lda TY
	clc
	adc top
	sta yr
	lda TY+1
	adc #0
	sta yr+1
	lda nr
	sta cnt
	; above the clip: skip rows
@a:	lda yr
	cmp TCT
	lda yr+1
	sbc TCT+1
	bcs @b
	lda ptr1
	clc
	adc bpr
	sta ptr1
	bcc :+
	inc ptr1+1
:	inc yr
	bne :+
	inc yr+1
:	dec cnt
	bne @a
	clc
	rts
@b:	; below: cnt = min(cnt, TCB - yr)
	lda TCB
	sec
	sbc yr
	tax
	lda TCB+1
	sbc yr+1
	bcc @no                 ; (yr past the clip)
	bne @ok
	cpx #0
	beq @no
	cpx cnt
	bcs @ok
	stx cnt
@ok:	sec
	rts
@no:	clc
	rts

Fast:	lda noclip
	beq @cl
	lda nr                  ; (all in the clip: adr = base + 80 top + col)
	sta cnt
	ldx top
	lda T80L,x
	clc
	adc col
	php
	clc
	adc base
	sta adr
	lda T80H,x
	adc base+1
	plp
	adc #0
	sta adr+1
	bra @go
@cl:	jsr Clip1
	bcs :+
	rts
:	lda yr
	sta t16
	lda yr+1
	sta t16+1
	jsr Adr
@go:
	; the shift chains
	lda #7
	sec
	sbc sh
	sta sh1+1
	lda sh
	beq :+
	dec a
:	sta sh2+1
	lda #$C0                ; increment 80
	jsr Ports
	stz lor
	ldy #0
FastR:	lda (ptr1),y
bslot:	sta tmp1                ; (patched: "bra +3" when not bold)
	lsr a
	ora tmp1
	tax
sh1:	bra *+2
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	ora VD1
	sta VD0
	txa
sh2:	bra *+2
	asl a
	asl a
	asl a
	asl a
	asl a
	asl a
	asl a
	sta lob,y
	tsb lor
	iny
	cpy cnt
	bne FastR
	lda sh
	beq FastE
	lda lor
	beq FastE
	lda col
	inc a
	cmp TCX
	bcs FastE
	inc adr
	bne :+
	inc adr+1
:	lda #$C0
	jsr Ports
	ldy #0
FastR2:	lda lob,y
	ora VD1
	sta VD0
	iny
	cpy cnt
	bne FastR2
FastE:	rts

T80L:	.lobytes 0, 80, 160, 240, 320, 400, 480, 560, 640, 720, 800, 880, 960, 1040, 1120, 1200
T80H:	.hibytes 0, 80, 160, 240, 320, 400, 480, 560, 640, 720, 800, 880, 960, 1040, 1120, 1200

; doubling: a nibble's 4 bits, each twice
Dbl:	.byte $00, $03, $0C, $0F, $30, $33, $3C, $3F, $C0, $C3, $CC, $CF, $F0, $F3, $FC, $FF

; a glyph a row at a time: wide, bold and wide, double size; pictures
General:
	; the bytes written a row: (sh + width * scale + bold + 7) / 8
	lda wd
	ldx TF
	pha
	txa
	and #F_X2
	beq :+
	pla
	asl a
	pha
:	pla
	clc
	adc sh
	sta tmp3
	lda TF
	and #F_BOLD
	clc
	adc tmp3
	adc #7
	lsr a
	lsr a
	lsr a
	sta nb
	; the rows: from TY + top (x2: 2 top)
	lda top
	ldx TF
	pha
	txa
	and #F_X2
	beq :+
	pla
	asl a
	pha
:	pla
	clc
	adc TY
	sta yr
	lda TY+1
	adc #0
	sta yr+1
	lda nr
	sta cnt
	ldy #0
@row:	; v = the row (v0 v1), then doubled (v0 .. v3)
	lda (ptr1),y
	sta v
	stz v+1
	stz v+2
	stz v+3
	stz v+4
	lda bpr
	cmp #2
	bcc :+
	iny
	lda (ptr1),y
	sta v+1
:	iny
	phy
	lda TF
	and #F_X2
	beq @nx
	lda v+1
	pha
	lsr a
	lsr a
	lsr a
	lsr a
	tax
	lda Dbl,x
	sta v+2
	pla
	and #15
	tax
	lda Dbl,x
	sta v+3
	lda v
	pha
	and #15
	tax
	lda Dbl,x
	sta v+1
	pla
	lsr a
	lsr a
	lsr a
	lsr a
	tax
	lda Dbl,x
	sta v
@nx:	lda TF
	and #F_BOLD
	beq @nb
	ldx #4                  ; v |= v >> 1 (g8: v >> 1)
:	lda v,x
	sta g8,x
	dex
	bpl :-
	lsr g8
	ror g8+1
	ror g8+2
	ror g8+3
	ror g8+4
	ldx #4
:	lda v,x
	ora g8,x
	sta v,x
	dex
	bpl :-
@nb:	ldx sh
	beq @put
@sh:	lsr v
	ror v+1
	ror v+2
	ror v+3
	ror v+4
	dex
	bne @sh
@put:	lda TF
	and #F_X2
	beq :+
	jsr Out
	inc yr
	bne :+
	inc yr+1
:	jsr Out
	inc yr
	bne :+
	inc yr+1
:	ply
	dec cnt
	beq :+
	jmp @row
:	rts

; v's nb bytes OR-ed in at row yr, from column col (the clip's rows and columns)
Out:	lda yr
	sta t16
	lda yr+1
	sta t16+1
	jsr InClip
	bcc @e
	jsr Adr
	lda #$10                ; increment 1
	jsr Ports
	ldx #0
	lda col
	sta tmp4
@b:	lda tmp4
	cmp TCX
	bcs @e
	lda VD1
	ora v,x
	sta VD0
	inc tmp4
	inx
	cpx nb
	bne @b
@e:	rts

;---------------------------------------------------------------- TK_ICON
; picture TN (tests/web_look.py's S16: 16 rows of 16 pixels) at TX, TY;
; F_DIM: a pixel left out where x + y is odd (a button with nowhere to go)
F_DIM = 32
Icon:	lda TN                  ; ptr1 = Pics + 32 n (n 128 and more: TS's 32 bytes, V374)
	bpl @t
	lda TS
	sta ptr1
	lda TS+1
	sta ptr1+1
	bra @p
@t:	stz ptr1+1
	asl a
	asl a
	asl a
	rol ptr1+1
	asl a
	rol ptr1+1
	asl a
	rol ptr1+1
	clc
	adc #<Pics
	sta ptr1
	lda ptr1+1
	adc #>Pics
	sta ptr1+1
@p:	ldy #31                 ; its rows into g16, dimmed
@c:	lda (ptr1),y
	sta g16,y
	dey
	bpl @c
	lda TF
	and #F_DIM
	beq @nd
	lda TX                  ; row r: (x + y + r) odd: $5555, else $AAAA
	clc
	adc TY
	and #1
	tax
	ldy #0
@d:	lda Dim,x
	and g16,y
	sta g16,y
	iny
	lda Dim,x
	and g16,y
	sta g16,y
	iny
	txa
	eor #1
	tax
	cpy #32
	bne @d
@nd:	lda #<g16
	sta ptr1
	lda #>g16
	sta ptr1+1
	lda TX
	sta xx
	lda TX+1
	sta xx+1
	lda #16
	sta wd
	sta nr
	stz top
	lda #2
	sta bpr
	lda TF
	pha
	stz TF
	lda xx
	ldx xx+1
	jsr Col
	sta col
	lda xx
	and #7
	sta sh
	jsr General
	pla
	sta TF
	rts

Dim:	.byte $AA, $55
Pics:
	.byte $00, $00, $00, $00, $00, $00, $02, $00, $06, $00, $0E, $00, $1F, $F0, $3F, $F0, $1F, $F0, $0E, $00, $06, $00, $02, $00, $00, $00, $00, $00, $00, $00, $00, $00   ; back
	.byte $00, $00, $00, $00, $00, $00, $01, $00, $01, $80, $01, $C0, $1F, $F0, $1F, $F8, $1F, $F0, $01, $C0, $01, $80, $01, $00, $00, $00, $00, $00, $00, $00, $00, $00   ; fwd
	.byte $00, $00, $07, $C0, $0C, $68, $18, $38, $10, $78, $30, $00, $20, $00, $20, $00, $30, $30, $10, $20, $18, $60, $0C, $C0, $07, $80, $00, $00, $00, $00, $00, $00   ; reload
	.byte $00, $00, $0F, $E0, $10, $10, $2C, $68, $26, $C8, $23, $88, $23, $88, $26, $C8, $2C, $68, $10, $10, $0F, $E0, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00   ; stop
	.byte $00, $00, $01, $80, $03, $C0, $06, $60, $0C, $30, $18, $18, $30, $0C, $10, $08, $13, $88, $12, $88, $12, $88, $12, $88, $1F, $F8, $00, $00, $00, $00, $00, $00   ; home
	.byte $00, $00, $01, $00, $01, $00, $02, $80, $F8, $3E, $40, $04, $20, $08, $10, $10, $11, $10, $26, $C8, $58, $34, $60, $0C, $00, $00, $00, $00, $00, $00, $00, $00   ; star
	.byte $00, $00, $00, $00, $07, $00, $08, $80, $08, $80, $1F, $C0, $1F, $C0, $1D, $C0, $1D, $C0, $1F, $C0, $1F, $C0, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00   ; lock
	.byte $00, $00, $00, $00, $07, $00, $08, $80, $00, $80, $1F, $C0, $10, $40, $12, $40, $12, $40, $10, $40, $1F, $C0, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00   ; open
	.byte $00, $00, $1E, $00, $21, $00, $40, $80, $40, $80, $40, $80, $40, $80, $21, $80, $1F, $40, $00, $40, $00, $20, $00, $10, $00, $00, $00, $00, $00, $00, $00, $00   ; find
	.byte $00, $00, $00, $3C, $00, $C8, $01, $08, $02, $10, $04, $20, $04, $40, $04, $80, $03, $00, $04, $00, $08, $00, $10, $00, $00, $00, $00, $00, $00, $00, $00, $00   ; leaf
	.byte $FF, $C0, $80, $40, $A1, $40, $92, $40, $8C, $40, $8C, $40, $92, $40, $A1, $40, $80, $40, $FF, $C0, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00   ; close
	.byte $00, $00, $7F, $FE, $40, $02, $40, $06, $4C, $0A, $4C, $12, $40, $62, $44, $82, $4B, $02, $50, $02, $7F, $FE, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00   ; picture
	.byte $1E, $00, $21, $00, $40, $80, $80, $40, $80, $40, $80, $40, $80, $40, $40, $80, $21, $00, $1E, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00   ; radio
	.byte $FF, $C0, $80, $40, $80, $40, $80, $40, $80, $40, $80, $40, $80, $40, $80, $40, $80, $40, $FF, $C0, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00   ; check

;---------------------------------------------------------------- TK_HLINE, TK_FILL
; TX .. TX1 at TY (HLine), or by TY .. TY1 (Fill); F_DOT: every other pixel from TX
HLine:	lda TY                  ; (one row: along it, increment 1)
	sta t16
	lda TY+1
	sta t16+1
	jsr InClip
	bcs :+
	rts
:	lda TX
	ldx TX+1
	jsr Col
	sta m1                  ; the first column
	sta col
	cmp TCX
	bcc :+
	rts
:	lda TX1
	ldx TX1+1
	jsr Col
	sta tmp2                ; the last
	jsr Adr
	lda #$10
	jsr Ports
	lda TX
	and #1
	beq :+
	lda #$55
	bra :++
:	lda #$AA
:	sta mpat
@c:	lda #$FF
	sta m0
	lda col
	cmp tmp2
	bne :+
	lda TX1
	and #7
	tax
	lda Rmask,x
	sta m0
:	lda col
	cmp m1
	bne :+
	lda TX
	and #7
	tax
	lda Lmask,x
	and m0
	sta m0
:	lda TF
	and #F_DOT
	beq :+
	lda m0
	and mpat
	sta m0
:	lda VD1
	ora m0
	sta VD0
	lda col
	cmp tmp2
	bcs @e
	inc col
	lda col
	cmp TCX
	bcc @c
@e:	rts

Fill:	; the rows: yr = max(TY, TCT) .. t16 = min(TY1 + 1, TCB), reps = t16 - yr
	lda TY
	sta yr
	lda TY+1
	sta yr+1
	lda yr
	cmp TCT
	lda yr+1
	sbc TCT+1
	bcs :+
	lda TCT
	sta yr
	lda TCT+1
	sta yr+1
:	lda TY1
	clc
	adc #1
	sta t16
	lda TY1+1
	adc #0
	sta t16+1
	lda t16
	cmp TCB
	lda t16+1
	sbc TCB+1
	bcc :+
	lda TCB
	sta t16
	lda TCB+1
	sta t16+1
:	lda t16
	sec
	sbc yr
	sta reps
	lda t16+1
	sbc yr+1
	bcs :+
	jmp @e                  ; (none)
:	sta nb                  ; (the rows' high byte)
	ora reps
	bne :+
	jmp @e
:
	; the columns: m1 the first, tmp2 the last
	lda TX
	ldx TX+1
	jsr Col
	sta m1
	sta col
	lda TX1
	ldx TX1+1
	jsr Col
	sta tmp2
	lda TX
	and #1
	beq :+
	lda #$55
	bra :++
:	lda #$AA
:	sta mpat
@c:	lda col
	cmp TCX
	bcs @e
	cmp tmp2
	beq :+
	bcs @e
:	lda #$FF
	sta m0
	lda col
	cmp tmp2
	bne :+
	lda TX1                 ; the last column: up to TX1's bit
	and #7
	tax
	lda Rmask,x
	sta m0
:	lda col
	cmp m1
	bne :+
	lda TX                  ; the first: from TX's bit
	and #7
	tax
	lda Lmask,x
	and m0
	sta m0
:	lda TF
	and #F_DOT
	beq :+
	lda m0
	and mpat
	sta m0
:	lda yr
	sta t16
	lda yr+1
	sta t16+1
	jsr Adr
	lda #$C0
	jsr Ports
	ldx reps
	ldy nb
	iny
	txa
	bne @r
	dey
@r:	lda VD1
	ora m0
	sta VD0
	dex
	bne @r
	dey
	bne @r
	inc col
	bra @c
@e:	rts

Lmask:	.byte $FF, $7F, $3F, $1F, $0F, $07, $03, $01
Rmask:	.byte $80, $C0, $E0, $F0, $F8, $FC, $FE, $FF

;---------------------------------------------------------------- TK_CLEAR
; byte columns TX .. TX1 - 1, rows TY .. TY1 - 1 (clipped): no ink
Clear:	; the rows: yr = max(TY, TCT) .. min(TY1, TCB): reps (and nb its high byte)
	lda TY
	sta yr
	lda TY+1
	sta yr+1
	lda yr
	cmp TCT
	lda yr+1
	sbc TCT+1
	bcs :+
	lda TCT
	sta yr
	lda TCT+1
	sta yr+1
:	lda TY1
	sta t16
	lda TY1+1
	sta t16+1
	lda t16
	cmp TCB
	lda t16+1
	sbc TCB+1
	bcc :+
	lda TCB
	sta t16
	lda TCB+1
	sta t16+1
:	lda t16
	sec
	sbc yr
	sta reps
	lda t16+1
	sbc yr+1
	bcc @e
	sta nb
	ora reps
	beq @e
	lda reps                ; m0: the rows & 7, m1: the rows / 8
	and #7
	sta m0
	lda reps
	lsr nb
	ror a
	lsr nb
	ror a
	lsr nb
	ror a
	sta m1
	lda TX                  ; a byte column at a time, down it
	sta col
@c:	lda col
	cmp TX1
	bcs @e
	lda yr
	sta t16
	lda yr+1
	sta t16+1
	jsr Adr
	lda #$C0
	jsr Ports
	ldx m0                  ; rows & 7 first, then 8 a loop
	beq @r8
@r1:	stz VD0
	dex
	bne @r1
@r8:	ldx m1
	beq @n
@r:	stz VD0
	stz VD0
	stz VD0
	stz VD0
	stz VD0
	stz VD0
	stz VD0
	stz VD0
	dex
	bne @r
@n:	inc col
	jmp @c
@e:	rts

;---------------------------------------------------------------- TK_CELLS
; TN characters at TS in the ROM's 8 x 8 cells, from card column TX, pixel row TY
Cells:	lda TY
	sta t16
	lda TY+1
	sta t16+1
	jsr InClip
	bcc @e
	lda TY
	clc
	adc #7
	sta t16
	lda TY+1
	adc #0
	sta t16+1
	jsr InClip
	bcc @e
	lda TY
	sta t16
	lda TY+1
	sta t16+1
	lda TX
	sta col
	stz ci
@ch:	lda ci
	cmp TN
	bcs @e
	lda col
	cmp TCX
	bcs @e
	ldy ci
	lda TS
	sta ptr1
	lda TS+1
	sta ptr1+1
	lda (ptr1),y
	jsr Rom
	jsr Adr
	lda #$C0
	jsr Ports
	ldx #0
@r:	lda VD1
	ora g8,x
	sta VD0
	inx
	cpx #8
	bne @r
	inc col
	inc ci
	bra @ch
@e:	rts

; a = a character -> g8 = its 8 rows from the ROM's bank 6
Rom:	cmp #$80
	bcc @lo
	cmp #$A0
	bcs @hi
	lda #'?'
@lo:	ldx lo15
	ldy lo15+1
	bra @g
@hi:	sbc #$A0
	ldx hi16
	ldy hi16+1
@g:	stx ptr2
	sty ptr2+1
	stz tmp3                ; ptr2 += a * 8
	asl a
	rol tmp3
	asl a
	rol tmp3
	asl a
	rol tmp3
	clc
	adc ptr2
	sta ptr2
	lda tmp3
	adc ptr2+1
	sta ptr2+1
	php
	sei                     ; (ROM bank 6 has no vectors)
	lda $01
	pha
	lda #6
	sta $01
	ldy #7
@c:	lda (ptr2),y
	sta g8,y
	dey
	bpl @c
	pla
	sta $01
	plp
	rts

;---------------------------------------------------------------- TK_MAP
; the papers: TN cards from column TX, card rows TY .. TY1 - 1 (the clip's), tile TC
Map:	lda TY
	sta t16
@r:	lda t16
	cmp TY1
	bcs @e
	asl a                   ; (the clip in card rows: TCT / 8 <= row < TCB / 8)
	asl a
	asl a
	sta tmp3
	lda t16
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	sta tmp4                ; (row * 8: tmp4 tmp3)
	lda tmp3
	cmp TCT
	lda tmp4
	sbc TCT+1
	bcc @n
	lda tmp3
	cmp TCB
	lda tmp4
	sbc TCB+1
	bcs @n
	lda TX
	asl a
	sta adr
	lda t16
	clc
	adc #$AC
	sta adr+1
	lda #$11                ; (increment 1, bank 1: $1AC00 + 256 row + 2 col)
	jsr Ports
	ldx TN
	beq @n
	lda TC
@c:	sta VD0
	stz VD0
	dex
	bne @c
@n:	inc t16
	bra @r
@e:	rts

;---------------------------------------------------------------- TK_MOVE
; card rows TY .. TY + TN - 1 to TY1 ..: the bitmap's byte columns TX ..
; TX1 - 1, the map's TF cards from column TC
Move:	lda TY1
	cmp TY
	beq @e
	bcc @up
	; down: from the last pixel row back (decrement)
	lda TX
	sta col
@cd:	lda col
	cmp TX1
	bcs @md
	lda TY
	clc
	adc TN
	jsr Last
	lda #1
	jsr PortX
	lda TY1
	clc
	adc TN
	jsr Last
	stz VCTRL
	jsr Set0
	jsr Copy
	inc col
	bra @cd
@md:	; the map: the last row first
	lda TN
	sta tmp4
@mr:	dec tmp4
	lda TY
	clc
	adc tmp4
	ldx TY1
	jsr MapRow
	lda tmp4
	bne @mr
@e:	rts
@up:	lda TX
	sta col
@cu:	lda col
	cmp TX1
	bcs @mu
	lda TY
	jsr First
	lda #1
	jsr PortX
	lda TY1
	jsr First
	stz VCTRL
	jsr Set0
	jsr Copy
	inc col
	bra @cu
@mu:	stz tmp4
@mr2:	lda TY
	clc
	adc tmp4
	jsr MapRow
	inc tmp4
	lda tmp4
	cmp TN
	bne @mr2
	rts

; map row (a) to row (a - TY + TY1): TF cards from column TC
MapRow:	sec
	sbc TY
	pha
	clc
	adc TY
	clc
	adc #$AC
	sta adr+1
	lda TC
	asl a
	sta adr
	lda #1
	sta VCTRL
	lda adr
	sta VAL
	lda adr+1
	sta VAM
	lda #$11
	sta VAH
	pla
	clc
	adc TY1
	clc
	adc #$AC
	stz VCTRL
	sta VAM
	lda adr
	sta VAL
	lda #$11
	sta VAH
	lda TF
	asl a
	tax
@c:	lda VD1
	sta VD0
	dex
	bne @c
	rts

; adr = card row a's first pixel row, column col; hreg increment 80
First:	sta t16
	stz t16+1
	asl t16
	rol t16+1
	asl t16
	rol t16+1
	asl t16
	rol t16+1
	jsr Adr
	lda #$C0
	sta hreg
	rts

; adr = the pixel row before card row a, column col; hreg increment 80, decrement
Last:	jsr First
	lda adr
	sec
	sbc #80
	sta adr
	bcs :+
	dec adr+1
:	lda #$C8
	sta hreg
	rts

; port a (VCTRL) at adr, hreg
PortX:	sta VCTRL
Set0:	lda adr
	sta VAL
	lda adr+1
	sta VAM
	lda hreg
	sta VAH
	rts

; TN card rows of a byte column through the ports (8 a card row)
Copy:	ldx TN
@c:	lda VD1
	sta VD0
	lda VD1
	sta VD0
	lda VD1
	sta VD0
	lda VD1
	sta VD0
	lda VD1
	sta VD0
	lda VD1
	sta VD0
	lda VD1
	sta VD0
	lda VD1
	sta VD0
	dex
	bne @c
	rts

;---------------------------------------------------------------- TK_TILES, TK_ROW15
; tile mode's room (V105, as Gemini's pic.c): palette entries 32-255 kept
; at $12C00 (the kernel puts them back when tile mode ends), tiles 0-15
; solid (tile c every pixel c)
Tiles:	lda #$40
	sta adr
	lda #$FA
	sta adr+1
	lda #1
	sta VCTRL
	lda adr
	sta VAL
	lda adr+1
	sta VAM
	lda #$11
	sta VAH
	stz VCTRL
	stz VAL
	lda #$2C
	sta VAM
	lda #$11
	sta VAH
	ldx #224
@p:	lda VD1
	sta VD0
	lda VD1
	sta VD0
	dex
	bne @p
	stz VAL                 ; $13000: the tiles
	lda #$30
	sta VAM
	lda #$11
	sta VAH
	lda #0
	ldy #16
@t:	ldx #32
@tb:	sta VD0
	dex
	bne @tb
	clc
	adc #$11
	dey
	bne @t
	rts

; palette row 15 (a covered card, V101) every entry palette entry 0's colour
Row15:	stz VCTRL
	stz VAL
	lda #$FA
	sta VAM
	lda #$11
	sta VAH
	lda VD0
	sta tmp3
	lda VD0
	sta tmp4
	lda #$E0
	sta VAL
	lda #$FB
	sta VAM
	lda #$11
	sta VAH
	ldx #16
@c:	lda tmp3
	sta VD0
	lda tmp4
	sta VD0
	dex
	bne @c
	rts

;---------------------------------------------------------------- TK_INIT
; the ROM's 8 x 8 sets in bank 6: ISO-8859-15's (its euro, $A4) and
; ISO-8859-16's upper half (its A ogonek, $A1); R49's places if not found
Sig15:	.byte $3C, $66, $F8, $60, $F8, $66, $3C, $00
Sig16:	.byte $18, $3C, $24, $66, $7E, $66, $0C, $06

Init:	lda #<($C800 + 8 * $A4)
	ldx #>($C800 + 8 * $A4)
	ldy #0
	jsr Find
	sec
	sbc #<(8 * $A4)
	sta lo15
	txa
	sbc #>(8 * $A4)
	sta lo15+1
	lda #<($EE00 + 8)
	ldx #>($EE00 + 8)
	ldy #8
	jsr Find
	sec
	sbc #8
	sta hi16
	txa
	sbc #0
	sta hi16+1
	rts

; a/x the default, y the signature (Sig15 + y): a/x where it is in bank 6
Find:	sta t16
	stx t16+1
	sty tmp4
	stz ptr2
	lda #$C0
	sta ptr2+1
	php
	sei
	lda $01
	pha
	lda #6
	sta $01
@s:	ldy #0
	ldx tmp4
@c:	lda (ptr2),y
	cmp Sig15,x
	bne @n
	inx
	iny
	cpy #8
	bne @c
	lda ptr2
	sta t16
	lda ptr2+1
	sta t16+1
	bra @e
@n:	inc ptr2
	bne @s
	inc ptr2+1
	lda ptr2+1
	cmp #$FF
	bne @s
@e:	pla
	sta $01
	plp
	lda t16
	ldx t16+1
	rts

	.include "tkfont.s"
