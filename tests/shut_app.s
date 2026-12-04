; gate shutdown (DECISIONS V384): a program with work not saved. It logs
; "SHUTAPP RAN", sets appUnsaved (V381) and puts itself aside (TaskCtl
; TASK_ASIDE), so the desktop comes with it in the dock. Brought back
; (the Shut down box's Yes), it logs "SHUTAPP BACK", says its work is
; saved (appUnsaved 0) and quits to the desktop.
; -D CLEAN: appUnsaved left 0 (nothing to ask about).
.include "veranda.inc"
.include "macros.inc"

.segment "CODE"
	LoadW r0, MsgRan
	jsr LogText
.ifndef CLEAN
	LoadB appUnsaved, $80
.endif
	stz passes
	LoadW appMain, Main
	lda #TASK_ASIDE
	ldx #0
	jsr TaskCtl
	rts

; the main loop: after it came back, its second pass ends it
Main:	lda passes
	cmp #2
	beq @r
	inc passes
	lda appUnsaved          ; (still set while it is aside: kept with it)
	beq @r
	lda passes
	cmp #2
	bne @r
	LoadW r0, MsgBack
	jsr LogText
	stz appUnsaved
	jmp EnterDeskTop
@r:	rts

.segment "RODATA"
MsgRan:	.byte 10, "SHUTAPP RAN", 0
MsgBack: .byte 10, "SHUTAPP BACK", 0

.segment "BSS"
passes:	.res 1
