; gate keys (DECISIONS V520): the kernel chooses a menu item by its key,
; run as TEST.PRG. A menu bar in the Veranda look (uiLook LOOK_BAR) with a
; list whose items show "Save\tCtrl S", "Save as...\tShift Ctrl S",
; "Quit\tCtrl Q" and "Undo" (no key); each action and keyVector log a line
; ("MK SAVE", "MK SAVEAS", "MK QUIT", "MK KEY cc mm": keyData and
; keyDataMods in hex). appMain types one key a pass through the ROM's
; queue (kbdbuf_put) with the ROM's modifiers (shflag) held, then lets
; them go: Ctrl S, Ctrl Q, Shift Ctrl S, Ctrl Z, Ctrl + Down (the ROM's
; key number hook called with the Down key's number, $54: the kernel's
; KeyHook gives it $8E), a plain s; then LOOK_OWNKEYS and Ctrl S again;
; a dialog box's moment is not tried here (DoDlgBox clears mouseOn:
; gate boxes). "MK END", and the emulator stops.

.include "veranda.inc"
.include "macros.inc"
.include "x16hw.inc"

SHFLAG = $A80C                  ; the ROM's modifiers, RAM bank 0 (as tests/input.s)
M_CTRL = 4                      ; (shflag's bits: 1 Shift, 2 Alt, 4 Ctrl)
M_SHIFT = 1

.segment "CODE"

Start:	LoadB dispBufferOn, ST_WR_FORE | ST_WR_BACK
	LoadB uiFont, FONT_UI
	LoadB uiLook, LOOK_BAR
	lda #0
	jsr SetPattern
	LoadW r3, 0
	LoadW r11, 0
	LoadW r4, 639
	LoadW r12, 479
	jsr WRectangle
	LoadW r0, Bar
	lda #0
	jsr DoMenu
	LoadW keyVector, OnKey
	LoadW appMain, Step
	stz step
	stz wait
	jmp MainLoop

; a pass of the main loop: the modifiers let go after a key, the next key
Step:	lda wait
	beq @k
	dec wait
	bne @r
	lda #0
	jmp Shflag
@k:	ldx step
	inc step
	lda Keys,x              ; the modifiers ($FF: the end, $FE: LOOK_OWNKEYS)
	cmp #$FF
	beq @end
	cmp #$FE
	bne @1
	lda uiLook
	ora #LOOK_OWNKEYS
	sta uiLook
	rts
@1:	jsr Shflag
	ldx step
	inc step
	lda Keys,x
	cmp #$54                ; (the Down key's number: the ROM's hook)
	beq @hook
	jsr k_kbdbuf_put
	bra @w
@hook:	jsr Hook
@w:	LoadB wait, 3
@r:	rts
@end:	LoadW r0, MsgEnd
	jsr LogText
	lda #1
	sta EMU_SAVE_ON_EXIT
	jmp $FFFF

Hook:	jmp ($032E)

Shflag:	ldx ram_bank
	stz ram_bank
	sta SHFLAG
	stx ram_bank
	rts

OnKey:	LoadW r0, MsgKey
	lda keyData
	ldx #7
	jsr Hex
	lda keyDataMods
	ldx #10
	jsr Hex
	jmp LogText

; a in hex into MsgKey + x
Hex:	pha
	lsr
	lsr
	lsr
	lsr
	jsr @d
	pla
	and #$0F
@d:	cmp #10
	bcc @n
	adc #6
@n:	adc #'0'
	sta MsgKey,x
	inx
	rts

ASave:	LoadW r0, MsgSave
	jmp Log
ASaveAs: LoadW r0, MsgSaveAs
	jmp Log
AQuit:	LoadW r0, MsgQuit
	jmp Log
AUndo:	LoadW r0, MsgUndo
Log:	jsr LogText
	jmp GotoFirstMenu

.segment "RODATA"
; (the modifiers, the key) a step
Keys:	.byte M_CTRL, $13               ; Ctrl S: the menu's Save
	.byte M_CTRL, $11               ; Ctrl Q: the menu's Quit
	.byte M_CTRL | M_SHIFT, $13     ; Shift Ctrl S: the program's (keyVector)
	.byte M_CTRL, $1A               ; Ctrl Z: no item shows it (keyVector)
	.byte M_CTRL, $54               ; Ctrl + Down: KEY_DOWN with KEYM_ARROW (keyVector)
	.byte 0, 's'                    ; s: keyVector
	.byte $FE                       ; LOOK_OWNKEYS
	.byte M_CTRL, $13               ; Ctrl S: now the program's
	.byte $FF
MsgEnd:	.byte "MK END", 0
MsgSave: .byte "MK SAVE", 0
MsgSaveAs: .byte "MK SAVEAS", 0
MsgQuit: .byte "MK QUIT", 0
MsgUndo: .byte "MK UNDO", 0
TFile:	.byte "File", 0
TSave:	.byte "Save", 9, "Ctrl S", 0
TSaveAs: .byte $1F, "Save as...", 9, "Shift Ctrl S", 0
TUndo:	.byte "Undo", 0
TQuit:	.byte $1F, "Quit", 9, "Ctrl Q", 0
TApp:	.byte "Keys", 0
TAbout:	.byte "About", 9, "F1", 0

.segment "DATA"
MsgKey:	.byte "MK KEY xx xx", 0
Bar:	.byte 0, 14
	.word 0, 0
	.byte HORIZONTAL | UN_CONSTRAINED | 2
	.word TApp
	.byte SUB_MENU
	.word AppList
	.word TFile
	.byte SUB_MENU
	.word FileList
AppList: .byte 15, 15 + 14
	.word 0, 120
	.byte VERTICAL | UN_CONSTRAINED | 1
	.word TAbout
	.byte MENU_ACTION
	.word AUndo
FileList: .byte 15, 15 + 4 * 14
	.word 0, 160
	.byte VERTICAL | UN_CONSTRAINED | 4
	.word TSave
	.byte MENU_ACTION
	.word ASave
	.word TSaveAs
	.byte MENU_ACTION
	.word ASaveAs
	.word TUndo
	.byte MENU_ACTION
	.word AUndo
	.word TQuit
	.byte MENU_ACTION
	.word AQuit

.segment "BSS"
step:	.res 1
wait:	.res 1
