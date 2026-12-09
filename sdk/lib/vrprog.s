; Veranda SDK: the progress box (vrprog.h; DECISIONS V522), in assembly
; for its size (429 bytes; its C was 560)
;
;   unsigned char __fastcall__ vr_progress(const char *head, unsigned char (*work)(void));
;   void __fastcall__ vr_progress_set(unsigned int done, unsigned int total);
;
; A DoDlgBox table made here: a box 34 cards wide and 8 card rows high,
; centred, card aligned (a solid shadow, none in dark mode: as vr_alert);
; its DB_USR_ROUT (through vr_tramp's slot 0: the caller's bank mapped)
; draws the headline in the UI font, bold, and the bar's frame, calls the
; work and closes the box (RstrFrmDialogue; vr_dlgbox puts the C stack
; back). The kernel keeps and gives back what the box covers and shows
; the busy pointer while the work keeps the main loop from running. When
; it returns, PlaySound(SND_DONE) (V533: heard in the Robot sound scheme).
;
; In veranda.lib its code is in main RAM; the SDK's src/vrprog.s puts it
; in overlay n of a program's own with
;     ca65 --cpu 65C02 -I $(SDK)/include -D VRPROG_OVL=n src/vrprog.s
; (its 19 bytes of BSS stay in main RAM: the kernel reads the table; the
; headline text must be below $A000 too). Call it from that overlay or
; main RAM, as vr_tramp maps the bank mapped at the call.
;
; MIT licence (see LICENSE).

.include "veranda.inc"
.import popax, pusha, _vr_tramp, _vr_dlgbox, _theme
.export _vr_progress, _vr_progress_set

PW   = 34 * 8                   ; the box: pixels across,
PH   = 64                       ; down
BX   = 24                       ; the bar's inside: from the box's left,
BW   = 224                      ; its width (28 cards),
BT   = 38                       ; its top and bottom from the box's top
BB   = 47

.segment "BSS"
tab:	.res 13                 ; pos, top, bot, left, right (words), DB_USR_ROUT, rout, 0
ph:	.res 2
pw:	.res 2
pres:	.res 1
pdone:	.res 1
pl = tab + 5                    ; (the box's left and top: the table's)
pt = tab + 1

.ifdef VRPROG_OVL
.segment .sprintf("OVERLAY%d", VRPROG_OVL)
.else
.segment "CODE"
.endif

_vr_progress:
	sta pw
	stx pw+1
	jsr popax
	sta ph
	stx ph+1
	stz pres
	; left = (screenWidth - PW) / 2 & ~7, top = (screenHeight - PH) / 2 & ~7
	lda screenWidth
	sec
	sbc #<PW
	tay
	lda screenWidth+1
	sbc #>PW
	jsr Half
	sta pl
	stx pl+1
	lda screenHeight
	sec
	sbc #PH
	tay
	lda screenHeight+1
	sbc #0
	jsr Half
	sta pt
	stx pt+1
	clc                             ; bottom = top + PH - 1
	adc #PH - 1
	sta tab + 3
	txa
	adc #0
	sta tab + 4
	lda pl                          ; right = left + PW - 1
	clc
	adc #<(PW - 1)
	sta tab + 7
	lda pl+1
	adc #>(PW - 1)
	sta tab + 8
	ldx #SET_DB_POS | WIDE_DB | 1   ; (a solid shadow; theme.dark: none)
	lda _theme + 4
	beq @l
	dex
@l:	stx tab
	lda #DB_USR_ROUT
	sta tab + 9
	stz tab + 12
	lda #0
	jsr pusha
	lda #<Rout
	ldx #>Rout
	jsr _vr_tramp
	sta tab + 10
	stx tab + 11
	lda #<tab
	ldx #>tab
	jsr _vr_dlgbox
	lda #SND_DONE                   ; (V533) the work done: the Robot
	jsr PlaySound                   ; scheme's sound (the standard: none)
	lda pres
	ldx #0
	rts

; (y = the low byte, a = the high byte) / 2, & ~7 -> a (low), x (high)
Half:	lsr
	tax
	tya
	ror
	and #$F8
	rts

; r3 = pl + a, r4 = pl + y
Xs:	clc
	adc pl
	sta r3L
	lda pl+1
	adc #0
	sta r3H
	tya
	clc
	adc pl
	sta r4L
	lda pl+1
	adc #0
	sta r4H
	rts

; r11 = pt + a, r12 = pt + y
Ys:	clc
	adc pt
	sta r11L
	lda pt+1
	adc #0
	sta r11H
	tya
	clc
	adc pt
	sta r12L
	lda pt+1
	adc #0
	sta r12H
	rts

Rout:	lda #FONT_UI
	jsr UseFont
	lda #SET_BOLD
	sta currentMode
	lda #24                         ; the headline: x BX, baseline 24
	ldy #24
	jsr Ys                          ; (r12)
	lda #BX
	ldy #BX
	jsr Xs                          ; (r3)
	lda r3L
	sta r11L
	lda r3H
	sta r11H
	lda ph
	sta r0L
	lda ph+1
	sta r0H
	jsr WPutString
	stz currentMode
	jsr UseSystemFont
	lda #BX - 2                     ; the frame round the bar
	ldy #BX + BW + 1
	jsr Xs
	lda #BT - 2
	ldy #BB + 2
	jsr Ys
	lda #$FF
	jsr WFrameRectangle
	stz pdone
	jsr @go
	sta pres
	jmp RstrFrmDialogue
@go:	jmp (pw)

_vr_progress_set:
	sta r1L                         ; total
	stx r1H
	jsr popax
	sta r0L                         ; done
	stx r0H
@s:	lda r1H                         ; both halved until total < 256
	beq @t
	lsr r1H
	ror r1L
	lsr r0H
	ror r0L
	bra @s
@t:	lda r1L
	beq @r                          ; (no total)
	lda r0H
	bne @full
	lda r0L
	cmp r1L
	bcc @m
@full:	lda #BW
	bra @w
@m:	; w = BW * done / total: r2 = BW * done (8 x 8 bits), then / total
	stz r2L
	stz r2H
	ldx #8
	lda #BW
	sta r3L
@ml:	asl r2L
	rol r2H
	asl r3L
	bcc @mn
	lda r2L
	clc
	adc r0L
	sta r2L
	bcc @mn
	inc r2H
@mn:	dex
	bne @ml
	lda #0                          ; r2 / total (the quotient < 256: done < total)
	ldx #16
@dl:	asl r2L
	rol r2H
	rol a
	bcs @ds
	cmp r1L
	bcc @dn
@ds:	sbc r1L
	inc r2L
@dn:	dex
	bne @dl
	lda r2L
@w:	cmp pdone
	beq @r
	bcc @r
	ldx pdone                       ; from the bar's left + pdone to + w - 1
	sta pdone
	clc
	adc #BX - 1
	tay
	txa
	clc
	adc #BX
	jsr Xs
	lda #BT
	ldy #BB
	jsr Ys
	lda #1
	jsr SetPattern
	jmp WRectangle
@r:	rts
