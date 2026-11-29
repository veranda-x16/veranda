; Veranda bank C: a dialog box at the default position fits its texts
; (DECISIONS V240): bank U's DoDlgBox asks here for the box (Geometry),
; for each item's place (XY, Add: DlgY, DlgX) and draws its texts here
; (DBTXTSTR, DBVARSTR: DlgStr). Bank U had no room (V166: 1 byte free).
;
; A table at the default position (DEF_DB_POS) whose items are only the
; system icons, DBTXTSTR, DBVARSTR, DBGETSTRING, DBSYSOPV, DBOPVEC,
; DBUSRICON and (with DB_WIDTH only: a routine that knows the box from r0-
; r3) DB_USR_ROUT, below $A000, its texts without the codes that move the pen
; (only CR, the styles, underline and reverse), is laid out here ("on"):
; - its width: the widest line of a text (at its x, with the 16 pixels
;   of the left on the right too), or DB_WIDTH's byte (cards), from
;   GEOS's 192 pixels up to 560 (the screen less 16), in 16 pixels (so
;   the box stays card aligned and centred);
; - each text wrapped at its spaces (a word wider than the line at any
;   character; CR a line of its own) to the box's right less 16 pixels;
;   a line curHeight + 1 below the one before;
; - an item below a text that took more lines moves down by them; one
;   below every text by the box's growth (the icons at the bottom stay
;   at the bottom); the box grows by its texts' new lines (rounded up to
;   16 pixels) up to 240 lines (the screen less 16), centred where the
;   default box was (at the top 8 at least);
; - the icons in the right half of GEOS's box (DBI_X_2) move right with
;   the box's growth, those in the middle (DBI_X_1) half as much;
; - only when the texts need more lines than the box's most: the last
;   one that fits ends with "...".
; A box that needs no more than GEOS's room is the same, pixel for pixel.
; Any other box (its own position, a file list, a GraphicsString, a
; routine of its own, a table in a bank) is GEOS's ("off").
;
; The strings are read in main RAM; a line is drawn by WPutString with a
; 0 put into its text after it for that time (then the byte back).

.include "kernel.inc"

.export DlgFit, DlgY, DlgX, DlgStr, k_TextWrap
.import kCrashing
.global S_k_GetNextChar

NT      = 8                     ; the texts a box may have
DEFW    = 192                   ; GEOS's box
DEFH    = 96
MAXW    = 560                   ; 70 cards
MAXH    = 240

.segment "BSS"

on:	.res 1                  ; $80: the layout is this one's
b0:	.res 1                  ; the table's first byte
first:	.res 1                  ; its first item
nT:	.res 1                  ; its texts
ti:	.res 1                  ; the next text drawn
bad:	.res 1                  ; $80: a text this cannot lay out
dX:	.res 1                  ; the box's growth: cards
grow:	.res 1                  ; lines
lh:	.res 1                  ; a line's height
lmode:	.res 1                  ; (V268) the style at the line's start
rows:	.res 1                  ; the text lines still allowed
tY:	.res NT                 ; each text: its y, x in the table
tX:	.res NT
tN:	.res NT                 ; the lines it may have
tP:	.res NT                 ; the lines it takes more than one, in pixels
tSL:	.res NT                 ; its string
tSH:	.res NT
dTop:	.res 2                  ; GEOS's box: top, left
dLeft:	.res 2
tot:	.res 1                  ; Layout: the texts' new lines (pixels)
bw:	.res 2                  ; the box's width
need:	.res 2
wq:	.res 2                  ; DB_WIDTH's width (pixels)
lim:	.res 2                  ; the texts' right end (absolute, past it)
mw:	.res 2                  ; the widest a box may be
; the scanner
sp:	.res 2                  ; the line's start
q:	.res 2                  ; the character
avail:	.res 2                  ; the pixels a line has
sw:	.res 2                  ; the line's width so far
eol:	.res 2                  ; the line's end
eolW:	.res 2                  ; its width
lsp:	.res 2                  ; the last space (high 0: none)
lspW:	.res 2
lspM:	.res 1
t:	.res 2
kind:	.res 1                  ; 0 the text ends, 1 a CR, 2 more follows
mode:	.res 1                  ; the style
cw:	.res 1                  ; $80: a break at any character
n:	.res 1                  ; lines
nmax:	.res 1
lw:	.res 2                  ; the widest line
sx:	.res 2                  ; DlgStr: the left, the baseline
sy:	.res 2
sv:	.res 1                  ; the byte put back
it:	.res 1                  ; the table's offset

.segment "CODE"

;---------------------------------------------------------------
; DlgFit: a = the table's first byte, kPtr = the table, r5-r10 the
; caller's -> c clear: its own position (x = the first byte); c set: the
; default position, r0 top, r1 bottom, r2 left, r3 right, a = the first
; item's offset, x = the first byte. The texts in the dialog's font.
;---------------------------------------------------------------
DlgFit:
	pha
	bit kCrashing           ; (V264) keys typed before the box opened are
	bmi @k                  ; not its answer (Return, Esc): the ROM's
@g:	jsr k_getin             ; keyboard queue and the kernel's emptied (not
	bne @g                  ; for the panic box: its OK is all it has)
@q:	FARCALL k_GetNextChar
	bne @q
@k:	pla
	sta b0
	stz on
	stz nT
	stz ti
	stz bad
	tax
	bmi @def
	clc
	rts
@def:	; GEOS's box: (64-255, 32-127) at 320 wide, else centred
	lda screenWidth+1
	cmp #>320
	bne @c
	lda screenWidth
	cmp #<320
	bne @c
	LoadW dLeft, 64
	LoadW dTop, 32
	bra @d
@c:	lda screenWidth
	sec
	sbc #DEFW
	sta dLeft
	lda screenWidth+1
	sbc #0
	lsr
	sta dLeft+1
	ror dLeft
	lda screenHeight
	sec
	sbc #DEFH
	sta dTop
	lda screenHeight+1
	sbc #0
	lsr
	sta dTop+1
	ror dTop
@d:	LoadW bw, DEFW
	stz grow
	stz dX
	LoadB first, 1
	MoveW kPtr, r13
	lda r13+1               ; a table in a bank: GEOS's
	cmp #$A0
	bcs @box
	bit b0                  ; DB_WIDTH: the width follows
	bvc @scan
	ldy #1
	lda (r13),y
	sta wq
	stz wq+1
	asl wq
	rol wq+1
	asl wq
	rol wq+1
	asl wq
	rol wq+1
	inc first
@scan:	jsr Items
	bcs @box
	jsr Layout
@box:	; left = GEOS's - the growth / 2, top = GEOS's - grow / 2 (8 at least)
	lda bw
	sec
	sbc #<DEFW
	sta t
	lda bw+1
	sbc #>DEFW
	lsr
	ror t
	sta t+1                 ; (the growth / 2)
	lda dLeft
	sec
	sbc t
	sta r2
	lda dLeft+1
	sbc t+1
	sta r2+1
	lda r2
	clc
	adc bw
	sta r3
	lda r2+1
	adc bw+1
	sta r3+1
	lda r3
	bne @r3
	dec r3+1
@r3:	dec r3
	lda r2                  ; the texts end 16 pixels before the right
	clc
	adc bw
	sta lim
	lda r2+1
	adc bw+1
	sta lim+1
	lda lim
	sec
	sbc #16
	sta lim
	bcs @t
	dec lim+1
@t:	lda grow
	lsr
	sta t
	lda dTop
	sec
	sbc t
	sta r0
	lda dTop+1
	sbc #0
	sta r0+1
	bmi @t8
	bne @t1
	lda r0
	cmp #8
	bcs @t1
@t8:	LoadW r0, 8
@t1:	lda r0
	clc
	adc #DEFH - 1
	sta r1
	lda r0+1
	adc #0
	sta r1+1
	lda r1
	clc
	adc grow
	sta r1
	bcc @t2
	inc r1+1
@t2:	lda first
	ldx b0
	sec
	rts

; the items from first (r13 the table): the texts kept; c set: an item
; this does not lay out
Items:	lda first
	sta it
@i:	ldy it
	lda (r13),y
	beq @ok
	iny
	cmp #DBTXTSTR
	beq @txt
	cmp #DBVARSTR
	beq @var
	ldx #2
	cmp #DISK + 1           ; (1-6: the system icons)
	bcc @sk
	ldx #4
	cmp #DBGETSTRING
	beq @sk
	cmp #DBUSRICON
	beq @sk
	ldx #0
	cmp #DBSYSOPV
	beq @sk
	ldx #2
	cmp #DBOPVEC
	beq @sk
	cmp #DB_USR_ROUT        ; (a routine: only with DB_WIDTH, which says it
	bne @gs                 ; draws where the box is: r0-r3)
	bit b0
	bvs @sk
@gs:	sec                     ; (the others: GEOS's)
	rts
@ok:	clc
	rts
@sk:	txa
	clc
	adc it
	inc a
	sta it
	bra @i
@txt:	jsr Keep
	bcs @no
	iny
	lda (r13),y
	sta tSL,x
	iny
	lda (r13),y
	sta tSH,x
	lda #5
	bra @nx
@var:	jsr Keep
	bcs @no
	iny
	lda (r13),y             ; a zero page pointer
	tay
	lda a:0,y
	sta tSL,x
	lda a:1,y
	sta tSH,x
	lda #4
@nx:	clc
	adc it
	sta it
	lda tSH,x               ; (a string in a bank: GEOS's)
	cmp #$A0
	bcs @no
	inc nT
	jmp @i
@no:	sec
	rts

; a text's x and y (at y) into the next entry: x = it; c set: no room
Keep:	ldx nT
	cpx #NT
	bcs @r
	lda (r13),y
	sta tX,x
	iny
	lda (r13),y
	sta tY,x
	clc
@r:	rts

; the width, the lines (t: DB_WIDTH's width or 0)
Layout:	lda curHeight
	inc a
	sta lh
	lda screenWidth         ; mw = min(560, the screen - 16), in 16s
	sec
	sbc #16
	and #$F0
	sta mw
	lda screenWidth+1
	sbc #0
	sta mw+1
	CmpWI mw, MAXW
	bcc @m
	LoadW mw, MAXW
@m:	; the widest line: x + its width + 16 (and a text this cannot lay out)
	stz need
	stz need+1
	ldx #0
@n:	cpx nT
	beq @nd
	phx
	jsr Item
	LoadW avail, $7FFF
	jsr Lay
	plx
	lda lw                  ; (V268: lw + 16 + x, the carries kept)
	clc
	adc #16
	sta t
	lda lw+1
	adc #0
	sta t+1
	lda tX,x
	clc
	adc t
	sta t
	bcc @tc
	inc t+1
@tc:
	CmpW t, need
	bcc @nn
	MoveW t, need
@nn:	inx
	bra @n
@nd:	lda bad
	bpl @w0
	rts
@w0:	MoveW need, t
	bit b0                  ; DB_WIDTH: the width asked for
	bvc @w1
	lda wq                  ; (0: from the texts)
	ora wq+1
	beq @w1
	MoveW wq, t
@w1:	lda t                   ; up to 16s, from 192 to mw
	clc
	adc #15
	and #$F0
	sta t
	bcc @w2
	inc t+1
@w2:	CmpWI t, DEFW
	bcs @w3
	LoadW t, DEFW
@w3:	CmpW mw, t
	bcs @w4
	MoveW mw, t
@w4:	MoveW t, bw
	sec                     ; dX = (bw - 192) / 8
	lda bw
	sbc #<DEFW
	sta t
	lda bw+1
	sbc #>DEFW
	lsr
	ror t
	lsr
	ror t
	lsr
	ror t
	lda t
	sta dX
	; the lines each text may have more: (min(240, the screen - 16) - 96) / lh
	lda screenHeight
	sec
	sbc #16
	sta t
	lda screenHeight+1
	sbc #0
	bne @h
	lda t
	cmp #MAXH
	bcc @h1
@h:	lda #MAXH
@h1:	sec
	sbc #DEFH
	ldx #0
@hd:	cmp lh
	bcc @hr
	sbc lh
	inx
	bra @hd
@hr:	stx rows
	LoadB on, $80
	stz tot                 ; the new lines, in pixels
	ldx #0
@l:	cpx nT
	beq @g
	phx
	jsr Item
	lda bw                  ; avail = bw - 16 - x (8 at least)
	sec
	sbc #16
	sta avail
	lda bw+1
	sbc #0
	sta avail+1
	lda avail
	sec
	sbc tX,x
	sta avail
	bcs @a
	dec avail+1
@a:	lda avail+1
	bpl @a1
	LoadW avail, 8
@a1:	jsr Lay
	plx
	ldy n                   ; the lines more than one, at most rows
	dey
	cpy rows
	bcc @l1
	ldy rows
@l1:	tya
	iny
	pha
	tya
	sta tN,x
	pla
	tay
	eor #$FF
	sec
	adc rows
	sta rows
	lda #0                  ; tP = the lines more * lh
@lp:	cpy #0
	beq @l2
	clc
	adc lh
	dey
	bra @lp
@l2:	sta tP,x
	clc
	adc tot
	sta tot
	inx
	bra @l
@g:	lda tot                 ; grow: up to 16s
	clc
	adc #15
	and #$F0
	sta grow
	rts

; sp = text x's string
Item:	lda tSL,x
	sta sp
	lda tSH,x
	sta sp+1
	rts

;---------------------------------------------------------------
; DlgY: a = an item's y in the table -> a = its y in the box; DlgX: a =
; an icon's x (cards) -> its x in the box; x and y kept
;---------------------------------------------------------------
DlgY:	bit on
	bpl @r
	phx
	phy
	sta t
	stz t+1                 ; the texts' growth above it
	ldy #$80                ; bit 7: below every text
	ldx nT
@l:	dex
	bmi @e
	lda tY,x
	cmp t
	bcs @nb
	lda tP,x
	clc
	adc t+1
	sta t+1
	bra @l
@nb:	ldy #0
	bra @l
@e:	tya
	bpl @a
	lda grow
	sta t+1
@a:	lda t
	clc
	adc t+1
	ply
	plx
@r:	rts

DlgX:	bit on
	bpl @r
	cmp #6
	bcc @r
	pha
	lda dX
	lsr
	sta t
	pla
	cmp #12
	bcc @h
	clc
	adc t
@h:	clc
	adc t
@r:	rts

;---------------------------------------------------------------
; DlgStr: r0 a text at r11, baseline r12 (DBTXTSTR, DBVARSTR)
;---------------------------------------------------------------
DlgStr:	bit on
	bmi @on
	FARCALL k_WPutString
	rts
@on:	ldx ti
	inc ti
	lda tN,x
	sta nmax
	MoveW r0, sp
	MoveW r11, sx
	MoveW r12, sy
	jmp Wrap

;---------------------------------------------------------------
; TextWrap (the API's, V240): r0 a text below $A000 from x r11, baseline
; r12 (0: only counted), its lines up to r13 (past it), a = the lines at
; most (0: 255) -> a = its lines, r14 the widest's width, r12 the next
; baseline (curHeight + 1 a line); the current font, currentMode at the
; start; r0, r11, r13 changed
;---------------------------------------------------------------
k_TextWrap:
	ldx r0H                 ; (V268) a text at $A000 or above (this bank's
	cpx #$A0                ; there now): none, 0 lines
	bcc @t
	lda #0
	rts
@t:	dec a                   ; (0: 255)
	inc a
	bne @n
	dec a
@n:	sta nmax
	lda lim                 ; (a box's, kept)
	pha
	lda lim+1
	pha
	MoveW r13, lim
	MoveW r0, sp
	MoveW r11, sx
	MoveW r12, sy
	jsr Wrap
	MoveW lw, r14
	MoveW sy, r12
	pla
	sta lim+1
	pla
	sta lim
	lda n
	rts

; Wrap: the text at sp from sx in lines up to lim (past it), nmax at most
; (the last ends with "..." when more is left), at baseline sy (0: only
; counted) curHeight + 1 apart -> n its lines, lw the widest's width, sy
; the next baseline
Wrap:	lda curHeight
	inc a
	sta lh
	stz n
	stz lw
	stz lw+1
	MoveB currentMode, mode ; (V268: once: each line goes on in the style
				; the last one ended in, as when it is drawn)
@line:	inc n
	lda lim                 ; avail = lim - x
	sec
	sbc sx
	sta avail
	lda lim+1
	sbc sx+1
	sta avail+1
	bcs @av                 ; (V268: x past lim: no room, not 64 K)
	stz avail
	stz avail+1
@av:	stz cw
	MoveB mode, lmode
	jsr Scan
	CmpW eolW, lw
	bcc @w
	MoveW eolW, lw
@w:	lda kind
	beq @draw
	lda n
	cmp nmax
	bcc @draw
	; the last line there is room for, and more text: "..."
	lda #'.'
	jsr Width
	sta t
	asl
	adc t
	sta t
	lda avail
	sec
	sbc t
	sta avail
	bcs @e1
	dec avail+1
@e1:	LoadB cw, $80
	MoveB lmode, mode       ; (the line's own style again)
	jsr Scan
	jsr Seg
	bcc Down
	ldx #3
@dot:	phx
	lda #'.'
	FARCALL k_WPutChar
	plx
	dex
	bne @dot
	bra Down
@draw:	jsr Seg
	lda kind
	beq Down
	jsr Next
	jsr Down
	jmp @line

; sy one line down (if it is drawn)
Down:	lda sy
	ora sy+1
	beq @r
	lda sy
	clc
	adc lh
	sta sy
	bcc @r
	inc sy+1
@r:	rts

; the line sp .. eol at sx, sy (sy 0: not drawn, c clear; else c set)
Seg:	lda sy
	ora sy+1
	bne @d
	clc
	rts
@d:	MoveW eol, r13
	lda (r13)
	sta sv
	lda #0
	sta (r13)
	MoveW sp, r0
	MoveW sx, r11
	MoveW sy, r12
	FARCALL k_WPutString
	MoveW eol, r13
	lda sv
	sta (r13)
	sec
	rts

;---------------------------------------------------------------
; the scanner
;---------------------------------------------------------------
; Lay: the text at sp in lines of avail pixels -> n its lines (at most
; 255), lw its widest (sp moved)
Lay:	stz mode
	stz n
	stz lw
	stz lw+1
	stz cw
@l:	lda n
	inc a
	beq @r
	sta n
	jsr Scan
	CmpW eolW, lw
	bcc @w
	MoveW eolW, lw
@w:	lda kind
	beq @r
	jsr Next
	bra @l
@r:	rts

; sp = the next line's start after Scan's eol
Next:	MoveW eol, sp
	lda kind
	cmp #1
	beq @in
@s:	MoveW sp, r13
	lda (r13)
	cmp #' '
	bne @r
@in:	IncW sp
	lda kind
	cmp #1
	bne @s
@r:	rts

; Scan: a line from sp of at most avail pixels in the style mode (cw bit
; 7: broken at any character, else at the last space, a word wider than
; the line at any character; one character at least) -> eol its end,
; eolW its width, kind; mode the style at eol
Scan:	MoveW sp, q
	stz sw
	stz sw+1
	stz lsp+1
@c:	MoveW q, r13
	lda (r13)
	bne @c1
	jmp @end
@c1:	cmp #CR
	bne @c2
	jmp @cr
@c2:	cmp #32
	bcs @ch
	jsr Style
	jmp @nx
@ch:	cmp #' '
	bne @w
	bit cw
	bmi @w
	MoveW q, lsp
	MoveW sw, lspW
	ldx mode
	stx lspM
	lda #' '
@w:	jsr Width
	clc
	adc sw
	sta t
	lda sw+1
	adc #0
	sta t+1
	CmpW avail, t
	bcs @fit
	lda lsp+1               ; past the line: at the last space
	beq @nos
	MoveW lsp, eol
	MoveW lspW, eolW
	MoveB lspM, mode
	bra @ov
@nos:	lda sw                  ; nothing yet: the character anyway
	ora sw+1
	bne @cut
	MoveW t, sw
	IncW q
@cut:	MoveW q, eol
	MoveW sw, eolW
@ov:	LoadB kind, 2
	rts
@fit:	MoveW t, sw
@nx:	IncW q
	jmp @c
@end:	lda #0
	bra @k
@cr:	lda #1
@k:	sta kind
	MoveW q, eol
	MoveW sw, eolW
	rts

; a = a code below 32: the style (mode); a code that moves the pen: bad
Style:	ldx #SET_BOLD
	cmp #BOLDON
	beq @or
	ldx #SET_ITALIC
	cmp #ITALICON
	beq @or
	ldx #SET_OUTLINE
	cmp #OUTLINEON
	beq @or
	cmp #PLAINTEXT
	beq @pl
	cmp #ULINEON
	beq @r
	cmp #ULINEOFF
	beq @r
	cmp #REV_ON
	beq @r
	cmp #REV_OFF
	beq @r
	LoadB bad, $80
@r:	rts
@pl:	stz mode
	rts
@or:	txa
	tsb mode
	rts

; a = a character -> a = its width in the style mode (bold + 1,
; outline + 2)
Width:	FARCALL k_GetCharWidth
	bit mode
	bvc @1
	inc a
@1:	pha
	lda mode
	and #SET_OUTLINE
	beq @2
	pla
	inc a
	inc a
	rts
@2:	pla
	rts
