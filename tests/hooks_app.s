; gate hooks (DECISIONS V261): a program's own key hook, interrupt and BRK
; vectors go with it. -D KIND=
;   1  (AUTOSTART) chains the ROM's key number hook ($032E), the interrupt
;      vector ($0314) and the BRK vector ($0316) onto routines of its own,
;      sees its interrupt routine run, and quits (EnterDeskTop) without
;      putting them back: the next program is loaded over them
;   2  (SHELL, the desktop EnterDeskTop starts) the three vectors in the
;      kernel's resident core ($8800-$9EFF), the interrupt still running
;      (intTopVector counts 30 frames); the first time it writes HOOKS.TXT,
;      puts Return into the ROM's keyboard queue and runs into a BRK: the
;      panic box, whose OK takes the Return, starts it again; the second
;      time (HOOKS.TXT there) the same checks, then it stops the emulator
.include "veranda.inc"
.include "macros.inc"
.include "x16hw.inc"

KEYHDL  = $032E

.segment "CODE"
Start:
.if KIND = 1
	LoadW r0, MsgA
	jsr LogText
	stz cnt
	sei
	MoveW KEYHDL, oldK
	LoadW KEYHDL, MyKey
	MoveW irqvec, oldI
	LoadW irqvec, MyIrq
	MoveW brkvec, oldB
	LoadW brkvec, MyBrk
	cli
@w:	lda cnt                 ; its interrupt routine runs
	cmp #10
	bcc @w
	LoadW r0, MsgChained
	jsr LogText
	jsr Sound               ; (V267) PSG voices 0 and 13 left sounding
	jmp EnterDeskTop        ; (the vectors left as they are)
MyKey:	jmp (oldK)
MyIrq:	inc cnt
	jmp (oldI)
MyBrk:	jmp (oldB)
.else
	LoadW r0, MsgB
	jsr LogText
	; (V267) the PSG's voices 0-13 silent (the last program's notes, or
	; the crash's)
	stz VERA_CTRL
	LoadB VERA_ADDR_L, <(VRAM_PSG + 2)
	LoadB VERA_ADDR_M, >(VRAM_PSG + 2)
	LoadB VERA_ADDR_H, ^VRAM_PSG | $30
	ldx #14
@ps:	lda VERA_DATA0
	and #$3F
	bne @loud
	dex
	bne @ps
	LoadW r0, MsgPsg
	jsr LogText
	bra @vec
@loud:	LoadW r0, MsgLoud
	jsr LogText
@vec:
	ldx #4                  ; the vectors: in the resident core
@v:	lda KEYHDL+1
	cpx #4
	beq @c
	lda irqvec+1
	cpx #2
	beq @c
	lda brkvec+1
@c:	cmp #$88
	bcc @bad0
	cmp #$9F
	bcs @bad0
	dex
	dex
	bpl @v
	bra @good
@bad0:	jmp @bad
@good:	LoadW r0, MsgVec
	jsr LogText
	stz cnt
	sei
	LoadW intTopVector, Tick
	cli
@w:	lda cnt
	cmp #30
	bcc @w
	sei
	stz intTopVector
	stz intTopVector+1
	cli
	LoadW r0, MsgIrq
	jsr LogText
	LoadW r0, FName         ; the second time: done
	lda #'r'
	jsr FOpen
	cpx #0
	bne @first
	jsr FClose
	LoadW r0, MsgDone
	jsr LogText
	jmp $FFFF               ; (the emulator stops)
@first:	LoadW r0, FName
	lda #'w'
	jsr FOpen
	jsr FClose
	LoadW r0, MsgCrash
	jsr LogText
	jsr Sound
	lda #13
	jsr k_kbdbuf_put
	brk
	.byte 0
@bad:	LoadW r0, MsgBad
	jsr LogText
	jmp $FFFF
Tick:	inc cnt
	rts
.endif

; PSG voices 0 and 13: 440 Hz, both sides, volume 63, a pulse
Sound:	stz VERA_CTRL
	ldy #0
	jsr @v
	ldy #13 * 4
@v:	tya
	clc
	adc #<VRAM_PSG
	sta VERA_ADDR_L
	LoadB VERA_ADDR_M, >VRAM_PSG
	LoadB VERA_ADDR_H, ^VRAM_PSG | $10
	LoadB VERA_DATA0, $26
	LoadB VERA_DATA0, $04
	LoadB VERA_DATA0, $FF
	LoadB VERA_DATA0, $3F
	rts

.segment "RODATA"
.if KIND = 1
MsgA:	.byte 10, "HOOKS A START", 0
MsgChained: .byte 10, "HOOKS A CHAINED", 0
.else
MsgB:	.byte 10, "HOOKS B START", 0
MsgPsg:	.byte 10, "HOOKS B PSG SILENT", 0
MsgLoud: .byte 10, "HOOKS B PSG SOUNDING", 0
MsgVec:	.byte 10, "HOOKS B VECTORS THE KERNEL'S", 0
MsgIrq:	.byte 10, "HOOKS B INTERRUPT RUNS", 0
MsgCrash: .byte 10, "HOOKS B CRASHES", 0
MsgDone: .byte 10, "HOOKS B DONE", 0
MsgBad:	.byte 10, "HOOKS B VECTOR NOT THE KERNEL'S", 0
FName:	.byte "HOOKS.TXT", 0
.endif

.segment "BSS"
cnt:	.res 1
oldK:	.res 2
oldI:	.res 2
oldB:	.res 2
