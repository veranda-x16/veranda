; gate saver (DECISIONS V350): the screen saver over a program that keeps
; running, and everything as it was after the wake.
;
; Built once per kind (-D KIND=1 pipes, 2 stars, 3 the clock). The
; program draws a screen of its own (patterns, a frame, the colour map
; on with coloured cards, palette rows 11-15 its own colours, a sprite of
; its own: sprite 2, palette row 1), then each frame in its interrupt
; (intBotVector) counts frames and the largest gap between two of them
; (the emulator's cycle counter), and in its main loop counts passes.
;
;   1. "SUMS B ..." the sums of VRAM's parts and of the display's
;      registers (Sums, below); PREFS_SAVER = KIND, blankDelay 1 s
;      (SysPrefs PREFS_SET): the saver starts by itself;
;   2. "ON f": screenSaver says it shows (frame f); 120 frames later the
;      program draws into its screen and colour map (a rectangle, a
;      card's colour): "DRAWN"; 240 frames later a key ("KEY": the
;      kbdbuf, as a typed key; it must not reach keyVector);
;   3. "OFF f": screenSaver 0; 20 frames later "SUMS A ...";
;   4. the drawing undone (redrawn as before), "SUMS U ..." (= B);
;   5. the same drawing without the saver, "SUMS D ..." (= A: what was
;      drawn under the saver is what the program would have drawn);
;   6. "EXTRA ON", 60 frames, "EXTRA OFF", 20 frames, "SUMS E ..." (= D):
;      (KIND 1) a preview: SysPrefs PREFS_PREVIEW with blankDelay 0,
;      ended by a key; (KIND 2) blankDelay 1, then 0 while it shows: it
;      ends by itself; (KIND 3) blankDelay 1, then the program turns layer
;      0 on while it shows (its layers as it has them, screenSaver ORed
;      in, as the API says): it ends by itself, the program's layers as
;      they were;
;   7. "TICKS frames gapmax passes" (the program's interrupt and main
;      loop over the whole session) and "SAVER DONE", the dump.
; keyVector logs "K code". The kernel built with -D SAVER_PERF logs the
; saver's cycles ("SAVER CYC", "S" lines: kernel/res/savperf.s) and
; records the GIF (-gif ...,wait) while it shows.

.include "veranda.inc"
.include "macros.inc"
.include "x16hw.inc"

.ifndef KIND
KIND = 1
.endif
WAIT_DRAW = 120
.ifndef WAIT_KEY
WAIT_KEY  = 240                 ; (frames after the drawing; the gate's pipes: longer)
.endif

.segment "CODE"

Start:
	LoadW r0, MsgStart
	jsr LogText
	LoadW keyVector, OnKey
	LoadW appMain, Main
	LoadW intBotVector, Tick
	jsr Screen
	jmp MainLoop

;---------------------------------------------------------------- the program's own screen
Screen:	lda #ST_WR_FORE
	sta dispBufferOn
	lda #2
	jsr SetPattern
	jsr i_Rectangle
	.byte 40, 199
	.word 40, 599
	lda #$FF
	jsr FrameRectangle_I
	LoadW r0, Hello
	LoadW r11, 64
	LoadB r1H, 70
	jsr PutString
	; the colour map: cards 10-19 of rows 10-14 in entry 11, 30-39 in 13
	LoadB r3L, 10
	LoadB r3H, 10
	LoadB r11L, 10
	LoadB r11H, 5
	lda #11
	jsr ColorRect
	LoadB r3L, 30
	lda #13
	jsr ColorRect
	; palette rows 11-15 the program's own (entries 176-255)
	stz VERA_CTRL
	LoadB VERA_ADDR_L, <(VRAM_PALETTE + 2 * 176)
	LoadB VERA_ADDR_M, >(VRAM_PALETTE + 2 * 176)
	LoadB VERA_ADDR_H, ^VRAM_PALETTE | VERA_INC1
	ldx #0
@p:	txa
	sta VERA_DATA0
	eor #$0F
	and #$0F
	sta VERA_DATA0
	inx
	cpx #80
	bne @p
	; sprite 2: a picture of its own, row 1
	LoadB r3L, 2
	LoadW r4, SprPic
	jsr DrawSprite
	LoadB r3L, 2
	LoadW r4, 500
	LoadB r5L, 220
	jsr PosSprite
	LoadB r3L, 2
	jmp EnablSprite
FrameRectangle_I:
	LoadB r2L, 30
	LoadB r2H, 209
	LoadW r3, 30
	LoadW r4, 609
	jmp FrameRectangle

; the drawing done under the saver (and undone)
Draw:	lda #ST_WR_FORE
	sta dispBufferOn
	lda #1
	jsr SetPattern
	jsr i_Rectangle
	.byte 100, 139
	.word 200, 439
	LoadB r3L, 50
	LoadB r3H, 8
	LoadB r11L, 30
	LoadB r11H, 4
	lda #12
	jmp ColorRect
Undo:	lda #2
	jsr SetPattern
	jsr i_Rectangle
	.byte 100, 139
	.word 200, 439
	LoadB r3L, 50
	LoadB r3H, 8
	LoadB r11L, 30
	LoadB r11H, 4
	lda #0
	jmp ColorRect

;---------------------------------------------------------------- the program running
; intBotVector: frames, the largest gap between two (cycles)
Tick:	ldx $9FB8               ; (the first read latches the four bytes)
	ldy $9FB9
	lda $9FBA
	pha
	txa
	sec
	sbc last
	sta gap
	tya
	sbc last+1
	sta gap+1
	pla
	pha
	sbc last+2
	sta gap+2
	stx last
	sty last+1
	pla
	sta last+2
	IncW frame
	lda frame+1             ; (from the 4th frame)
	bne @c
	lda frame
	cmp #4
	bcc @r
@c:
	lda gap
	cmp gapMax
	lda gap+1
	sbc gapMax+1
	lda gap+2
	sbc gapMax+2
	bcc @r
	MoveB gap, gapMax
	MoveB gap+1, gapMax+1
	MoveB gap+2, gapMax+2
@r:	rts

;---------------------------------------------------------------- the steps
Main:	IncW passes             ; (24 bits, V565: pipes' run has over 65,535)
	bne @np
	inc passes+2
@np:
	bit sumOn               ; a sum going on: its next part, one a pass
	bpl @ph                 ; (the main loop never held 20 frames: the
	jmp SumStep             ; kernel's busy pointer stays away)
@ph:	lda ph
	asl
	tax
	jmp (Ph,x)
Ph:	.word P0, P0S, P1, P2, P3, P4, P5, P5U, P5D, P6, P7, P8, P9, PE, PEnd

P0:	lda frame               ; settle, then the sums and the saver set
	cmp #30
	bcc @r
	lda #'B'
	jsr SumGo
	inc ph
@r:	rts
P0S:	jsr PrefsGet            ; (after the sums)
	lda #KIND * 2
	sta prefs + PREFS_SAVER
	LoadB prefs + 4, 1      ; blankDelay 1 s
	stz prefs + 5
	jsr PrefsSet
	inc ph
	rts
P1:	bit screenSaver         ; it shows
	bpl @r
	LoadW r0, MsgOn
	jsr LogFrame
	lda #WAIT_DRAW
	jsr After
	inc ph
@r:	rts
P2:	jsr Due
	bcc @r
	jsr Draw
	LoadW r0, MsgDrawn
	jsr LogFrame
	lda #<WAIT_KEY
	ldx #>WAIT_KEY
	jsr AfterX
	inc ph
@r:	rts
P3:	jsr Due
	bcc @r
	LoadW r0, MsgKey
	jsr LogText
	lda #'x'
	jsr k_kbdbuf_put
	inc ph
@r:	rts
P4:	bit screenSaver         ; it no longer shows
	bmi @r
	LoadW r0, MsgOff
	jsr LogFrame
	stz blankDelay          ; (no saver again while the sums are taken)
	stz blankDelay+1
	lda #20
	jsr After
	inc ph
@r:	rts
P5:	jsr Due
	bcc @r
	lda #'A'
	jsr SumGo
	inc ph
@r:	rts
P5U:	jsr PrefsGet            ; (no saver while the rest is drawn)
	stz prefs + 4
	stz prefs + 5
	jsr PrefsSet
	jsr Undo
	lda #'U'
	jsr SumGo
	inc ph
	rts
P5D:	jsr Draw
	lda #'D'
	jsr SumGo
	inc ph
	rts
; 6: KIND 1 a preview, 2 blankDelay 0 ends it, 3 a layer on ends it
P6:
.if KIND = 1
	jsr PrefsGet
	LoadW r0, prefs
	lda #PREFS_PREVIEW
	jsr SysPrefs
.else
	LoadB prefs + 4, 1      ; (the saver again, after 1 s)
	jsr PrefsSet
.endif
	inc ph
	rts
P7:	bit screenSaver
	bpl @r
	LoadW r0, MsgExtra
	jsr LogFrame
	lda #60
	jsr After
	inc ph
@r:	rts
P8:	jsr Due
	bcc @r
.if KIND = 1
	lda #'y'                ; a key ends the preview
	jsr k_kbdbuf_put
.elseif KIND = 2
	stz blankDelay          ; blankDelay 0: it ends by itself
	stz blankDelay+1
.else
	stz VERA_CTRL           ; layer 0 on, as a program sets a layer
	lda VERA_DC_VIDEO       ; (its layers as it has them: screenSaver's;
	ora screenSaver         ; on in its own view already)
	ora #$10
	and #$7F
	sta VERA_DC_VIDEO
.endif
	inc ph
@r:	rts
P9:	bit screenSaver
	bmi @r
	LoadW r0, MsgExtraOff
	jsr LogFrame
	stz blankDelay          ; (no saver again while the sums are taken)
	stz blankDelay+1
	lda #20
	jsr After
	inc ph
@r:	rts
PE:	jsr Due
	bcc @r
	lda #'E'
	jsr SumGo
	inc ph
@r:	rts
PEnd:	jsr PrefsGet            ; (blankDelay 0: no saver while it ends)
	stz prefs + 4
	stz prefs + 5
	jsr PrefsSet
	lda #'T'                ; "TICKS frames gapmax passes"
	jsr PutC
	lda #'I'
	jsr PutC
	lda #'C'
	jsr PutC
	lda #'K'
	jsr PutC
	lda #'S'
	jsr PutC
	jsr Space
	lda frame+1
	jsr PutHex
	lda frame
	jsr PutHex
	jsr Space
	lda gapMax+2
	jsr PutHex
	lda gapMax+1
	jsr PutHex
	lda gapMax
	jsr PutHex
	jsr Space
	lda passes+2
	jsr PutHex
	lda passes+1
	jsr PutHex
	lda passes
	jsr PutHex
	jsr NL
	LoadW r0, MsgDone
	jsr LogText
	lda #1
	sta EMU_SAVE_ON_EXIT
	jmp $FFFF
@r:	rts

; the next step a frames from now (Due: c set when it has come)
After:	ldx #0
AfterX:	clc                     ; (x: the high byte)
	adc frame
	sta due
	txa
	adc frame+1
	sta due+1
	rts
Due:	lda frame
	cmp due
	lda frame+1
	sbc due+1
	rts

PrefsGet:
	LoadW r0, prefs
	lda #PREFS_GET
	jmp SysPrefs
PrefsSet:
	LoadW r0, prefs
	lda #PREFS_SET
	jmp SysPrefs

;---------------------------------------------------------------- the sums
; "SUMS x" and, for each part, a 32-bit sum (Fletcher's, s2 and s1 of 16
; bits): VRAM $00000-$095FF and $09600-$12BFF (the screen, the back
; screen), $12C00-$16BFF (the save-under), $16C00-$1ABFF (the sprites'
; pictures), $1AC00-$1EFFF (the colour map), $1F000-$1F9FF (the
; character set, the saver's pictures' room, the PSG), $1FA00-$1FBFF (the
; palette), $1FC00-$1FFFF (the sprites' attributes); then the display's
; registers: DC_VIDEO (but the current field), HSCALE, VSCALE, BORDER,
; HSTART, HSTOP, VSTART, VSTOP, the layers' 14. One part a pass of the
; main loop (SumStep), the line printed after the last.
SumGo:	sta sumL
	stz sumP
	LoadB sumOn, $80
	rts
SumStep:
	lda sumP
	cmp #NPART
	bcc @go
	jmp SumOut
@go:	tax
	stz VERA_CTRL
	stz VERA_ADDR_L
	lda PartM,x
	sta VERA_ADDR_M
	lda PartH,x
	ora #VERA_INC1
	sta VERA_ADDR_H
	txa
	asl
	tay
	lda PartN,y             ; 16-byte runs
	sta n
	lda PartN+1,y
	sta n+1
	stz s1
	stz s1+1
	stz s2
	stz s2+1
@run:	ldy #16
@b:	lda VERA_DATA0
	clc
	adc s1
	sta s1
	bcc @1
	inc s1+1
@1:	clc
	adc s2
	sta s2
	lda s1+1
	adc s2+1
	sta s2+1
	dey
	bne @b
	lda n
	bne @d
	dec n+1
@d:	dec n
	lda n
	ora n+1
	bne @run
	lda sumP                ; (4 bytes a part: s2, s1, high first)
	asl
	asl
	tax
	lda s2+1
	sta sumTab,x
	lda s2
	sta sumTab+1,x
	lda s1+1
	sta sumTab+2,x
	lda s1
	sta sumTab+3,x
	inc sumP
	rts
SumOut:	stz sumOn
	lda #10
	jsr PutC
	lda #'S'
	jsr PutC
	lda #'U'
	jsr PutC
	lda #'M'
	jsr PutC
	lda #'S'
	jsr PutC
	jsr Space
	lda sumL
	jsr PutC
	ldx #0
@o:	txa
	and #3
	bne @h
	jsr Space
@h:	lda sumTab,x
	jsr PutHex
	inx
	cpx #NPART * 4
	bne @o
	; the registers
	jsr Space
	stz VERA_CTRL
	lda VERA_DC_VIDEO
	and #$7F
	jsr PutHex
	lda VERA_DC_HSCALE
	jsr PutHex
	lda VERA_DC_VSCALE
	jsr PutHex
	lda VERA_DC_BORDER
	jsr PutHex
	LoadB VERA_CTRL, 2
	lda VERA_DC_HSTART
	jsr PutHex
	lda VERA_DC_HSTOP
	jsr PutHex
	lda VERA_DC_VSTART
	jsr PutHex
	lda VERA_DC_VSTOP
	jsr PutHex
	stz VERA_CTRL
	jsr Space
	ldx #0
@l:	lda VERA_L0_CONFIG,x
	jsr PutHex
	inx
	cpx #14
	bne @l
	jmp NL

; the parts: start (address bits 8-16), length in 16-byte runs
NPART = 8
PartM:	.byte $00, $96, $2C, $6C, $AC, $F0, $FA, $FC
PartH:	.byte 0, 0, 1, 1, 1, 1, 1, 1
PartN:	.word $9600 / 16, $9600 / 16, $4000 / 16, $4000 / 16, $4400 / 16, $A00 / 16, $200 / 16, $400 / 16

;---------------------------------------------------------------- the console
LogFrame:
	ldy #0                  ; (the text and the frame on one line)
@t:	lda (r0),y
	beq @f
	jsr PutC
	iny
	bne @t
@f:	lda frame+1
	jsr PutHex
	lda frame
	jsr PutHex
	jmp NL
OnKey:	lda #'K'
	jsr PutC
	jsr Space
	lda keyData
	jsr PutHex
	jmp NL
PutC:	sta EMU_STDOUT
	rts
Space:	lda #' '
	bra PutC
NL:	lda #10
	bra PutC
PutHex:	pha
	lsr
	lsr
	lsr
	lsr
	jsr @d
	pla
	and #$0F
@d:	cmp #10
	bcc @1
	adc #'A' - '0' - 10 - 1
@1:	adc #'0'
	bra PutC

.segment "DATA"
frame:	.word 0
passes:	.res 3, 0
ph:	.byte 0
due:	.word 0
last:	.res 3, 0
gap:	.res 3, 0
gapMax:	.res 3, 0
n:	.word 0
s1:	.word 0
s2:	.word 0
sumOn:	.byte 0
sumL:	.byte 0
sumP:	.byte 0
sumTab:	.res 4 * 8
prefs:	.res PREFS_SIZE, 0

.segment "RODATA"
MsgStart:	.byte "SAVER START", 0
MsgOn:		.byte "ON ", 0
MsgDrawn:	.byte "DRAWN ", 0
MsgKey:		.byte "KEY", 0
MsgOff:		.byte "OFF ", 0
MsgExtra:	.byte "EXTRA ON ", 0
MsgExtraOff:	.byte "EXTRA OFF ", 0
MsgDone:	.byte "SAVER DONE", 0
Hello:		.byte "A program of its own, running under the screen saver", 0
; a GEOS sprite picture (24 x 21, 1 bpp): a filled diamond
SprPic:
	.byte $00, $18, $00,  $00, $3C, $00,  $00, $7E, $00,  $00, $FF, $00
	.byte $01, $FF, $80,  $03, $FF, $C0,  $07, $FF, $E0,  $0F, $FF, $F0
	.byte $1F, $FF, $F8,  $3F, $FF, $FC,  $7F, $FF, $FE,  $3F, $FF, $FC
	.byte $1F, $FF, $F8,  $0F, $FF, $F0,  $07, $FF, $E0,  $03, $FF, $C0
	.byte $01, $FF, $80,  $00, $FF, $00,  $00, $7E, $00,  $00, $3C, $00
	.byte $00, $18, $00
