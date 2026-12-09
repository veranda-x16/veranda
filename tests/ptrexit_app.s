; gate hooks part 3 (DECISIONS V667): what a program leaves in the
; pointer's sprite does not show after it quits. -D KIND=
;   1  (AUTOSTART, PtrA) spoils it all: sprite 0's slot (the pointer's
;      pictures) filled with $11, sprite 0 an 8 bpp 64 x 64 sprite of that,
;      palette entries 16-20 black, sprites 1-7 on (the same, 64 x 64,
;      across the screen); with -D CLEAN none of it (the reference run).
;      Then, at a frame's start, the emulator's GIF recorder on ($9FB5 = 2)
;      and EnterDeskTop
;   2  (SHELL, PtrB, the desktop EnterDeskTop starts) 60 frames, then the
;      emulator stops (its VRAM dump: tools/gate_hooks.sh reads the
;      pointer's sprite, pictures and palette there; the GIF's frames from
;      the quit on: no dark blob at any of them)
.include "veranda.inc"
.include "macros.inc"
.include "x16hw.inc"

.segment "CODE"
Start:
	stz cnt
	sei
	LoadW intTopVector, Tick
	cli
.if KIND = 1
	LoadW r0, MsgA
	jsr LogText
	jsr Wait
.ifndef CLEAN
	; the slot: 2 KB of $11
	stz VERA_CTRL
	LoadB VERA_ADDR_L, <VRAM_SPRITES
	LoadB VERA_ADDR_M, >VRAM_SPRITES
	LoadB VERA_ADDR_H, ^VRAM_SPRITES | VERA_INC1
	ldy #8
	ldx #0
	lda #$11
@f:	sta VERA_DATA0
	dex
	bne @f
	dey
	bne @f
	; palette entries 16-20 black
	LoadB VERA_ADDR_L, <(VRAM_PALETTE + 32)
	LoadB VERA_ADDR_M, >(VRAM_PALETTE + 32)
	LoadB VERA_ADDR_H, ^VRAM_PALETTE | VERA_INC1
	ldx #10
@p:	stz VERA_DATA0
	dex
	bne @p
	; sprites 0-7: 8 bpp, 64 x 64, the slot's $11; 1-7 at x 64 n, y 100, on
	LoadB VERA_ADDR_L, <VRAM_SPRATTR
	LoadB VERA_ADDR_M, >VRAM_SPRATTR
	LoadB VERA_ADDR_H, ^VRAM_SPRATTR | VERA_INC1
	ldx #0
@s:	lda #<(VRAM_SPRITES >> 5)
	sta VERA_DATA0
	lda #>(VRAM_SPRITES >> 5) | $80
	sta VERA_DATA0
	txa                     ; x: 64 n (sprite 0's place: the interrupt's)
	asl
	asl
	asl
	asl
	asl
	asl
	sta VERA_DATA0
	txa
	lsr
	lsr
	sta VERA_DATA0
	lda #100
	sta VERA_DATA0
	stz VERA_DATA0
	lda #$0C                ; in front
	sta VERA_DATA0
	lda #$F0                ; 64 x 64, palette offset 0
	sta VERA_DATA0
	inx
	cpx #8
	bne @s
	jsr Wait
	LoadW r0, MsgSpoilt
	jsr LogText
.endif
	stz cnt                 ; a frame's start
@v:	lda cnt
	beq @v
	LoadB $9FB5, 2          ; (the GIF recorder on)
	jmp EnterDeskTop
.else
	LoadW r0, MsgB
	jsr LogText
	ldy #6
@w:	jsr Wait
	dey
	bne @w
	LoadW r0, MsgDone
	jsr LogText
	jmp $FFFF               ; (the emulator stops: its dumps)
.endif

; 10 frames
Wait:	stz cnt
@w:	lda cnt
	cmp #10
	bcc @w
	rts
Tick:	inc cnt
	rts

.segment "RODATA"
.if KIND = 1
MsgA:	.byte 10, "PTR A START", 0
MsgSpoilt: .byte 10, "PTR A SPOILT", 0
.else
MsgB:	.byte 10, "PTR B START", 0
MsgDone: .byte 10, "PTR B DONE", 0
.endif

.segment "BSS"
cnt:	.res 1
