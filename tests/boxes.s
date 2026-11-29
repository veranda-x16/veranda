; gate boxes (DECISIONS V240): a dialog box at the default position that
; fits its texts, run as TEST.PRG. The case's table and texts come from
; tests/boxes.py (case.inc: CaseTab, StrA, StrB, CaseRegs, CaseName).
; The screen cleared, the dialog font the UI font (a native program's),
; the box opened (DoDlgBox); 150 interrupts later (intFirstVector, which
; the box leaves alone) the test logs its name and stops the emulator,
; which writes the VRAM dump with the box on the screen.

.include "veranda.inc"
.include "macros.inc"
.include "x16hw.inc"

.segment "CODE"

Start:	LoadB dispBufferOn, ST_WR_FORE | ST_WR_BACK
	LoadB uiFont, FONT_UI
	lda #0
	jsr SetPattern
	LoadW r3, 0
	LoadW r11, 0
	LoadW r4, 639
	LoadW r12, 479
	jsr WRectangle
	stz ticks
	sei
	LoadW intFirstVector, Tick
	cli
	jsr CaseRegs
.ifdef TYPEAHEAD
	; (V264) Return and Esc typed before the box opens: not its answer
	lda #13
	jsr k_kbdbuf_put
	lda #27
	jsr k_kbdbuf_put
	jsr CaseRegs
.endif
	jsr DoDlgBox
	LoadW r0, MsgBack       ; (closed: not as the test wants)
	jsr LogText
	lda #1
	sta EMU_SAVE_ON_EXIT
	jmp $FFFF

Tick:	inc ticks
	lda ticks
	cmp #150
	bcc @r
	LoadW r0, CaseName
	jsr LogText
	lda #1
	sta EMU_SAVE_ON_EXIT
	jmp $FFFF
@r:	clc
	rts

.include "case.inc"

.segment "RODATA"
MsgBack: .byte "BOXES the box closed", 0

.segment "BSS"
ticks:	.res 1
