; Veranda resident core: the menus' keys (DECISIONS V520; here, as the
; menus' banks U and T and bank G have no room)
;
; MenuKey, from the main loop for a key no text input took (before
; keyVector): Ctrl + a letter, with no menu open, chooses the
; menu bar's item whose key column (the text after its TAB, as Look 3
; draws it) is "Ctrl X". Its routine is called as a click's would be (a
; the item), with no menu drawn (menuNumber 0: GotoFirstMenu does
; nothing), and the key is not passed to keyVector (c set). So what a
; menu shows is what the key does, in every program, without code of
; its own. Only in the Veranda look (uiLook LOOK_BAR) and not when the
; program keeps its keys (LOOK_OWNKEYS: a terminal, a game). The bar's
; own items and those of their lists (one level; a list a routine opens,
; DYN_SUB_MENU, is not looked into). Ctrl with an arrow (KEYM_ARROW)
; never is one; Shift + Ctrl (Save as...) and Alt's shortcuts stay the
; program's (the resident core's room).

.include "kernel.inc"

.export MenuKey

.ifdef SAVER_PERF                       ; (gate saver's test kernel: kernel/res/savperf.s
MenuKey:	clc                     ; takes the resident core's room; no menus there)
	rts
.else

.import AppJsr, kAppVec

.segment "BSS"

mi:	.res 1                  ; its item looked into
lt:	.res 2                  ; a list's table
li:	.res 1                  ; its item
it:	.res 1                  ; the item tried (its number)
ch:	.res 1                  ; the key's letter ('A' ..)

.segment "CODE"

Nx:	clc
	rts

MenuKey:
	bit uiLook
	bpl Nx
	bvs Nx                 ; (LOOK_OWNKEYS)
	bit mouseOn             ; (SET_MENUON: bit 6)
	bvc Nx
	lda menuNumber
	bne Nx
	lda keyDataMods
	and #KEYM_ARROW | 2 | 1
	cmp #2                  ; Ctrl, not an arrow, not Shift
	bne Nx
	lda keyData             ; (a code past Ctrl + Z: no letter matches)
	ora #$40                ; (1: 'A')
	sta ch
	lda menuMain+1
	beq Nx
	stz mi
@bar:	lda menuMain
	ldx menuMain+1
	ldy mi
	jsr Item
	bcs Nx
	ldy #2
	lda (kPtr2),y
	bpl @act
	asl
	bmi @next               ; (DYN_SUB_MENU)
	iny
	lda (kPtr2),y
	sta lt
	iny
	lda (kPtr2),y
	sta lt+1
	stz li
@sub:	lda lt
	ldx lt+1
	ldy li
	jsr Item
	bcs @next
	jsr Try
	bcs Rts1
	inc li
	bra @sub
@act:	jsr Try
	bcs Rts1
@next:	inc mi
	bra @bar

; kPtr2 = item y of the table at a/x (kPtr); c set when y is past its last
Item:	sta kPtr
	stx kPtr+1
	sty it
	ldy #6
	lda (kPtr),y
	and #%00011111
	clc
	sbc it                  ; (the count - 1 - the item)
	bmi Past
	lda (kPtr),y
	and #WIDE_MENU          ; ($20: items from 9, else 7)
	lsr
	lsr
	lsr
	lsr
	adc #7
	sta kPtr2
	lda it                  ; + 5 * the item
	asl
	asl
	adc it
	adc kPtr2
	adc kPtr
	sta kPtr2
	lda kPtr+1
	adc #0
	sta kPtr2+1
	clc
	rts
Past:	sec
Rts1:	rts

; the item at kPtr2 (it: its number) chosen when its key column names the
; key: c set (its routine called), else c clear
Try:	ldy #2
	lda (kPtr2),y
	and #SUB_MENU | DYN_SUB_MENU
	bne Nope
	lda (kPtr2)
	sta kPtr
	ldy #1
	lda (kPtr2),y
	beq Nope                 ; (no text)
	sta kPtr+1
	dey
@t:	lda (kPtr),y            ; to the TAB
	beq Nope
	iny
	cmp #9
	bne @t
	lda (kPtr),y            ; "Ctrl "
	cmp #'C'
	bne Nope
	iny
	lda (kPtr),y
	cmp #'t'
	bne Nope
	tya
	adc #3                  ; (c set: + 4)
	tay
	lda (kPtr),y
	cmp ch
	bne Nope
	iny
	lda (kPtr),y
	bne Nope
	; its routine, as bank U's Regs and AppCall give it
	ldy #3
	lda (kPtr2),y
	sta kAppVec
	iny
	lda (kPtr2),y
	sta kAppVec+1
	lda it
	jsr AppJsr
	sec
	rts
Nope:	clc
	rts

.endif
