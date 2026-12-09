; Veranda shell: Shut down (DECISIONS V380-V384): Veranda > Shut down...
; (Alt+F4 on the desktop). In the room the overlays had: the box's code
; in overlay 7 (wops.c's), the programs put aside gone through in overlay
; 9 (bars.c's), the boxes' tables, pictures and texts in overlays 8 and 9
; (OVL8RO, OVL9RO), copied into buf with bget (the kernel reads them below
; $A000), the variables at the end of buf.
;
; The box "Shut down Veranda", as Windows 95's: the power symbol, "Are
; you sure you want to:" and three choices, each with its round button
; (Shut down the computer?, the first; Restart the computer?; Exit to
; BASIC?), OK and Cancel. A click on a choice's line picks it, as do the
; keys S, R and B; Return is OK, Esc Cancel.
; Before any of them the programs put aside (the switcher, V83) are gone
; through: one that holds work not saved (appUnsaved, V381: TaskCtl's
; TASK_INFO gives it in y) gets a box of its own: "<its name> has work
; that is not saved. Save it first? Yes brings it back.": Yes (the
; default) brings it back, so that its work can be saved there, and the
; shut down stops; No drops it; Cancel stops the shut down. Then every
; program aside is dropped (TASK_END: in Roomy mode its file on the card
; deleted), the desktop's folder and desk file kept (shell_keep), a box
; says "Shutting down..." for a moment, and ToBASIC with r1 = TOBASIC_OFF,
; TOBASIC_RESET or TOBASIC_HINT (V382: Veranda gone, every file closed;
; then bank S's ShutLow: the SMC's power off or reset, or how to start
; Veranda again; "It's now safe to turn off your computer." when the SMC
; does not answer).
;
; While a gate plays the steps are logged: SHUT BOX, SHUT ASK and the
; program's name, SHUT CANCEL, SHUT SAVE, SHUT DONT SAVE, SHUT OFF, SHUT
; RESTART, SHUT BASIC; SHUT QUIT (V682: Quit Veranda's box).
.include "veranda.inc"
.include "macros.inc"
.include "x16hw.inc"

.export _shut_box, _shut_aside
.import _buf, _str, _testing, _shell_keep, _boxBand, _dlg, _bget
.import _bChrome, _bBars, _bOps, _ovl_go, _ovl_bk, _ovl_fn
.import pusha, pushax

BH      = 128                   ; the boxes: 38 cards by 16 card rows
CHOICEY = 56                    ; the first choice's baseline (14 a line)
B_A     = 0                     ; buf: block A (overlay 8), block B (overlay 9)
B_B     = 448
B_SUM   = 900                   ; a task's record, the summary
VARS    = _buf + 880            ; the variables
kind    = VARS                  ; 0 the choice, 1 a program's work, 2 shutting down
sel     = VARS + 1              ; 0 Shut down, 1 Restart, 2 Exit to BASIC
ti      = VARS + 2              ; the task
tmp     = VARS + 3
oldKey  = VARS + 4              ; the box's own keyVector (Return, Esc)
pos     = VARS + 6              ; the boxes' top, bottom, left, right
T       = pos
L       = pos + 4
.define IN_A(s) _buf + B_A + (s - DataA)
.define IN_B(s) _buf + B_B + (s - DataB)

.segment "OVERLAY7"

;---------------------------------------------------------------
; Veranda > Shut down...
;---------------------------------------------------------------
_shut_box:
	jsr Setup
	lda #0                  ; SHUT BOX
	jsr Log
	stz sel
	lda #0
	jsr Box
	cmp #CANCEL
	beq Cancel
	jsr Aside7
	bcs Ret
	lda sel                 ; SHUT OFF, RESTART, BASIC
	clc
	adc #5
	jsr Log
	jsr _shell_keep         ; (the desktop's folder, the desk file)
	lda sel
	cmp #2
	beq Finish
	lda #2                  ; "Shutting down...": its routine goes on to
	bra Box                 ; the end (Finish)
Cancel:	lda #2                  ; SHUT CANCEL
	bra Log

; overlay a's routine x/y (through the shell's trampoline)
Go:	stx _ovl_fn
	sty _ovl_fn+1
	sta _ovl_bk
	jmp _ovl_go

; the end: a moment for the box (about 50 frames: VERA's line counter's
; low byte wraps three times a frame), then ToBASIC
Finish:	lda kind
	cmp #2
	bne @go
	ldx #150
@w:	lda VERA_IRQ_LINE_L     ; (read: the line)
	cmp tmp
	sta tmp
	bcs @w
	dex
	bne @w
@go:	LoadW r0, 0
	LoadB r1H, >TOBASIC_OFF
	lda sel
	clc
	adc #<TOBASIC_OFF
	sta r1L
	jmp ToBASIC

; log line a (SHUT ...; 1: and the program's name) while a gate plays
Log:	ldx _testing
	beq Ret
	pha
	asl
	tax
	lda IN_B(LogA),x	; ovl-ok (buf's copy)
	sta r0L
	lda IN_B(LogA)+1,x	; ovl-ok (buf's copy)
	sta r0H
	jsr LogText
	pla
	dea
	bne Ret
	LoadW r0, _str + 1
	jmp LogText
Ret:	rts

;---------------------------------------------------------------
; box a (its kind) at pos; a = its result
;---------------------------------------------------------------
Box:	sta kind
	asl
	tax
	lda IN_B(TabA),x	; ovl-ok (buf's copy)
	sta r0L
	lda IN_B(TabA)+1,x	; ovl-ok (buf's copy)
	sta r0H
	ldy #8
@p:	lda pos - 1,y
	sta (r0),y
	dey
	bne @p
	lda r0L
	ldx r0H
	jmp _dlg

; the routine: the chrome, the picture; the choices' buttons and keys,
; or (shutting down) the end
Rout:	jsr _boxBand
	LoadW r0, IN_B(Icon)	; ovl-ok (buf's copy)
	jsr Card
	adc #2
	sta r1L
	LoadB r2L, 4
	lda #32
	jsr Down
	LoadW r12, $8000 | 32
	jsr WBitmapUp
	lda kind
	beq @c
	cmp #2
	bne Ret
	jmp Finish
@c:	MoveW keyVector, oldKey
	LoadW keyVector, Key
; the round buttons, the chosen one filled
Radios:	ldx #2
@r:	phx
	LoadW r0, IN_B(Ring)	; ovl-ok (buf's copy)
	cpx sel
	bne @1
	LoadW r0, IN_B(Dot)	; ovl-ok (buf's copy)
@1:	jsr Card
	adc #8
	sta r1L
	LoadB r2L, 1
	pla
	pha
	tax
	lda IN_B(ChoiceY),x	; ovl-ok (buf's copy)
	jsr Down
	LoadW r12, $8000 | 8
	jsr WBitmapUp
	plx
	dex
	bpl @r
	rts

; a = the box's left card (c clear)
Card:	lda L+1
	lsr
	lda L
	ror
	lsr
	lsr
	clc
	rts

; r11 = T + a
Down:	clc
	adc T
	sta r11L
	lda T+1
	adc #0
	sta r11H
	rts

; keys S, R and B pick a choice; the others are the box's own
Key:	lda keyData
	ora #$20
	ldx #2
@k:	cmp IN_B(Letter),x	; ovl-ok (buf's copy)
	beq Pick
	dex
	bpl @k
	jmp (oldKey)
Pick:	stx sel
	bra Radios

; a press on a choice's line picks it
Press:	bit mouseData
	bmi @r
	lda mouseYPosW          ; the line: (y - T - CHOICEY + 11) / 14
	sec
	sbc T
	tay
	lda mouseYPosW+1
	sbc T+1
	bne @r
	tya
	sec
	sbc #CHOICEY - 11
	bcc @r
	ldx #0
@q:	sbc #14
	bcc Pick
	inx
	cpx #3
	bne @q
@r:	rts

; (V644) the desktop's Quit Veranda and BASIC (keep Veranda), a BASIC
; program run from the desktop: the programs put aside gone through first
; as for the shut down (one with work not saved asked about; then all
; dropped): a = 1, x = 0: stop (Yes brought one back, or Cancel). (V682)
; With a = 1 (Quit Veranda, Ctrl+Q) the box "Quit Veranda" first: "Quit
; Veranda to BASIC?", OK and Cancel (logged SHUT QUIT; Cancel SHUT CANCEL)
_shut_aside:
	pha
	jsr Setup
	pla
	beq @a
	lda #8                  ; SHUT QUIT
	jsr Log
	lda #3
	jsr Box
	cmp #OK
	beq @a
	jsr Cancel
	lda #1
	ldx #0
	rts
@a:	jsr Aside7
	lda #0
	tax
	rol
	rts

; overlay 9's Aside: c set, stop
Aside7:	ldx #<Aside
	ldy #>Aside
	lda _bBars
	jmp Go

; the tables, the pictures, the texts into buf; the boxes' place; the
; tasks' summary
Setup:	lda _bChrome
	jsr pusha
	lda #<(DataA - $A000)	; ovl-ok (buf's copy)
	ldx #>(DataA - $A000)	; ovl-ok (buf's copy)
	jsr pushax
	lda #<(_buf + B_A)
	ldx #>(_buf + B_A)
	jsr pushax
	lda #<(DataAEnd - DataA)	; ovl-ok (buf's copy)
	ldx #>(DataAEnd - DataA)	; ovl-ok (buf's copy)
	jsr _bget
	lda _bBars
	jsr pusha
	lda #<(DataB - $A000)	; ovl-ok (buf's copy)
	ldx #>(DataB - $A000)	; ovl-ok (buf's copy)
	jsr pushax
	lda #<(_buf + B_B)
	ldx #>(_buf + B_B)
	jsr pushax
	lda #<(DataBEnd - DataB)	; ovl-ok (buf's copy)
	ldx #>(DataBEnd - DataB)	; ovl-ok (buf's copy)
	jsr _bget
	ldx #0                  ; the boxes' place: 640 x 480, 640 x 240, 320 x 240
	lda screenHeight+1
	bne @h
	ldx #8
@h:	lda screenWidth+1
	cmp #2
	bcs @w
	ldx #16
@w:	ldy #0
@p:	lda IN_A(Pos),x	; ovl-ok (buf's copy)
	sta pos,y
	inx
	iny
	cpy #8
	bne @p
	LoadW r0, _buf + B_SUM
	lda #TASK_INFO
	ldx #$FF
	jmp TaskCtl

;---------------------------------------------------------------
; the programs put aside (overlay 9): each with work not saved asked
; about; c set: the shut down stops (Cancel, Yes); else all of them
; dropped
;---------------------------------------------------------------
.segment "OVERLAY9"

Aside:	stz ti
@t:	LoadW r0, _buf + B_SUM
	lda #TASK_INFO
	ldx ti
	jsr TaskCtl
	txa
	bne @n
	tya                     ; (appUnsaved: y)
	bpl @n
	lda _buf + B_SUM + TR_STATE
	beq @n
	lda #BOLDON             ; its name, the box's first line
	sta _str
	ldx #16
@nm:	lda _buf + B_SUM + TR_NAME,x
	sta _str + 1,x
	dex
	bpl @nm
	stz _str + 18
	lda #1                  ; SHUT ASK and the name
	ldx #<Log
	ldy #>Log
	jsr In7
	lda #1
	ldx #<Box
	ldy #>Box
	jsr In7
	cmp #NO
	beq @drop
	cmp #CANCEL
	beq @cn
	lda #3                  ; Yes: it comes back
	ldx #<Log
	ldy #>Log
	jsr In7
	jsr _shell_keep
	lda #TASK_RESUME
	ldx ti
	jsr TaskCtl
	sec                     ; (only on an error)
	rts
@cn:	ldx #<Cancel
	ldy #>Cancel
	jsr In7
	sec
	rts
@drop:	lda #4                  ; SHUT DONT SAVE
	ldx #<Log
	ldy #>Log
	jsr In7
@n:	inc ti
	lda ti
	cmp #TASK_MAX
	bne @t
@e:	dec ti                  ; every one dropped
	lda #TASK_END
	ldx ti
	jsr TaskCtl
	lda ti
	bne @e
	clc
	rts

; overlay 7's routine x/y, a for it
In7:	stx _ovl_fn
	sty _ovl_fn+1
	ldx _bOps
	stx _ovl_bk
	jmp _ovl_go

;---------------------------------------------------------------
; block A (overlay 8): the boxes' tables (their place filled in), the
; places, the texts
;---------------------------------------------------------------
.segment "OVL8RO"
DataA:
Tab0:	.byte SET_DB_POS | WIDE_DB | 1
	.word 0, 0, 0, 0
	.byte DBTXTSTR, TXT_LN_X, TXT_LN_1_Y
	.word IN_A(tTitle)	; ovl-ok (buf's copy)
	.byte DBTXTSTR, 56, 40
	.word IN_A(tSure)	; ovl-ok (buf's copy)
	.byte DBTXTSTR, 80, CHOICEY
	.word IN_A(tOff)	; ovl-ok (buf's copy)
	.byte DBTXTSTR, 80, CHOICEY + 14
	.word IN_A(tReset)	; ovl-ok (buf's copy)
	.byte DBTXTSTR, 80, CHOICEY + 28
	.word IN_A(tBasic)	; ovl-ok (buf's copy)
	.byte OK, 22, 104
	.byte CANCEL, 30, 104
	.byte DB_USR_ROUT
	.word Rout
	.byte DBOPVEC
	.word Press
	.byte 0
Tab1:	.byte SET_DB_POS | WIDE_DB | 1
	.word 0, 0, 0, 0
	.byte DBTXTSTR, TXT_LN_X, TXT_LN_1_Y
	.word IN_A(tTitle)	; ovl-ok (buf's copy)
	.byte DBTXTSTR, 56, 44
	.word _str
	.byte DBTXTSTR, 56, 58
	.word IN_A(tHas)	; ovl-ok (buf's copy)
	.byte DBTXTSTR, 56, 72
	.word IN_A(tFirst)	; ovl-ok (buf's copy)
	.byte NO, 2, 104
	.byte CANCEL, 22, 104
	.byte YES, 30, 104
	.byte DB_USR_ROUT
	.word Rout
	.byte 0
Tab2:	.byte SET_DB_POS | WIDE_DB | 1
	.word 0, 0, 0, 0
	.byte DBTXTSTR, TXT_LN_X, TXT_LN_1_Y
	.word IN_A(tDown)	; ovl-ok (buf's copy)
	.byte DBTXTSTR, 56, 52
	.word IN_A(tKeep)	; ovl-ok (buf's copy)
	.byte DB_USR_ROUT
	.word Rout
	.byte 0
Tab3:	.byte SET_DB_POS | WIDE_DB | 1      ; (V682) Quit Veranda
	.word 0, 0, 0, 0
	.byte DBTXTSTR, TXT_LN_X, TXT_LN_1_Y
	.word IN_A(tQuit)	; ovl-ok (buf's copy)
	.byte DBTXTSTR, 56, 52
	.word IN_A(tQuitQ)	; ovl-ok (buf's copy)
	.byte OK, 22, 104
	.byte CANCEL, 30, 104
	.byte DB_USR_ROUT
	.word Rout
	.byte 0
; the boxes' place (top, bottom, left, right) at 640 x 480, 640 x 240,
; 320 x 240: centred, card aligned
Pos:	.word 176, 176 + BH - 1, 168, 168 + 303
	.word 56, 56 + BH - 1, 168, 168 + 303
	.word 56, 56 + BH - 1, 8, 8 + 303
tTitle:	.byte BOLDON, "Shut down Veranda", PLAINTEXT, 0
tSure:	.byte "Are you sure you want to:", 0
tOff:	.byte "Shut down the computer?", 0
tReset:	.byte "Restart the computer?", 0
tBasic:	.byte "Exit to BASIC?", 0
tHas:	.byte "has work that is not saved.", 0
tFirst:	.byte "Save it first? Yes brings it back.", 0
tDown:	.byte BOLDON, "Shutting down...", PLAINTEXT, 0
tKeep:	.byte "Keeping the desktop, closing the files.", 0
tQuit:	.byte BOLDON, "Quit Veranda", PLAINTEXT, 0
tQuitQ:	.byte "Quit Veranda to BASIC?", 0
DataAEnd:

;---------------------------------------------------------------
; block B (overlay 9): the pictures, the tables' and log lines'
; addresses, the keys, the log lines
;---------------------------------------------------------------
.segment "OVL9RO"
DataB:
; the power symbol, 32 x 32, raw rows
Icon:	.byte $00, $00, $00, $00, $00, $00, $00, $00, $00, $03, $C0, $00, $00, $03, $C0, $00
	.byte $00, $03, $C0, $00, $00, $03, $C0, $00, $00, $03, $C0, $00, $01, $83, $C1, $80
	.byte $03, $C3, $C3, $C0, $03, $C3, $C3, $C0, $07, $83, $C1, $E0, $0F, $03, $C0, $F0
	.byte $0E, $03, $C0, $70, $1E, $03, $C0, $78, $1C, $03, $C0, $38, $1C, $03, $C0, $38
	.byte $1C, $03, $C0, $38, $1C, $00, $00, $38, $1C, $00, $00, $38, $1C, $00, $00, $38
	.byte $1C, $00, $00, $38, $1E, $00, $00, $78, $0E, $00, $00, $70, $0F, $00, $00, $F0
	.byte $07, $80, $01, $E0, $03, $C0, $03, $C0, $03, $F0, $0F, $C0, $01, $FF, $FF, $80
	.byte $00, $7F, $FE, $00, $00, $1F, $F8, $00, $00, $03, $C0, $00, $00, $00, $00, $00
; a choice's round button, and the chosen one's (8 x 8)
Ring:	.byte $3C, $42, $81, $81, $81, $81, $42, $3C
Dot:	.byte $3C, $42, $99, $BD, $BD, $99, $42, $3C
TabA:	.word IN_A(Tab0), IN_A(Tab1), IN_A(Tab2), IN_A(Tab3)	; ovl-ok (buf's copy)
LogA:	.word IN_B(Log0), IN_B(Log1), IN_B(Log2), IN_B(Log3)	; ovl-ok (buf's copy)
	.word IN_B(Log4), IN_B(Log5), IN_B(Log6), IN_B(Log7)	; ovl-ok (buf's copy)
	.word IN_B(Log8)	; ovl-ok (buf's copy)
Letter:	.byte 's', 'r', 'b'
ChoiceY: .byte CHOICEY - 8, CHOICEY + 14 - 8, CHOICEY + 28 - 8
Log0:	.byte "SHUT BOX", 0
Log1:	.byte "SHUT ASK", 0
Log2:	.byte "SHUT CANCEL", 0
Log3:	.byte "SHUT SAVE", 0
Log4:	.byte "SHUT DONT SAVE", 0
Log5:	.byte "SHUT OFF", 0
Log6:	.byte "SHUT RESTART", 0
Log7:	.byte "SHUT BASIC", 0
Log8:	.byte "SHUT QUIT", 0
DataBEnd:

.assert DataAEnd - DataA <= B_B, error, "shut.s: block A"
.assert B_B + DataBEnd - DataB <= 880, error, "shut.s: block B"
