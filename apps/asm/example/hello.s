; Hello: a Veranda program in 65C02 assembly (Veranda Asm's example).
;
; A window with a title band, a line of text and a menu: Hello > About
; Hello... opens a dialog box, Hello > Quit goes back to the desktop.
; Veranda Asm assembles it on the X16 (Build > Assemble and run); the same
; file builds on a PC with ca65 and ld65 (the SDK's cfg/app.cfg) and
; tools/vpack.py with hello.hdr. Veranda's API (veranda.inc: the calls,
; r0-r15, the constants) and the SDK's macros (macros.inc: LoadW,
; LoadB ...) are built into Veranda Asm; the .include lines are for ca65.
;
; The program starts at its first byte ($0801), draws, starts the menu
; and returns: Veranda's main loop does the rest and calls the menu's
; routines. It looks as Veranda's programs do (V791): the menu bar
; (uiLook LOOK_BAR: the full width, the program's name in bold, the
; clock), a quiet background in the chrome's colour, a white window with
; its title band in the theme's title colour.

.include "veranda.inc"
.include "macros.inc"

LEFT    = 160                   ; the window, in pixels (on 8 x 8 cards)
TOP     = 120
RIGHT   = 479
BOTTOM  = 343
PAPER   = 0                     ; the palette entries of Veranda's look (theme.h)
CHROME  = 2
TITLE   = 5
VERA_ADDR_L = $9F20             ; the VERA's registers (x16hw.inc)
VERA_ADDR_M = $9F21
VERA_ADDR_H = $9F22
VERA_DATA0  = $9F23
VERA_CTRL   = $9F25

.segment "CODE"

Start:
	stz VERA_CTRL                   ; Veranda's palette, entries 2-15 (0 and 1,
	LoadB VERA_ADDR_L, $04          ; the paper and the ink, are the kernel's):
	LoadB VERA_ADDR_M, $FA          ; $1FA04 on, a step of 1
	LoadB VERA_ADDR_H, $11
	ldx #0
@pal:	lda Palette, x
	sta VERA_DATA0
	inx
	cpx #28
	bne @pal

	LoadB dispBufferOn, ST_WR_FORE
	lda #0                          ; the screen below the menu bar: paper,
	jsr SetPattern                  ; its cards in the chrome's colour
	LoadW r3, 0
	LoadW r11, 16
	LoadW r4, 639
	LoadW r12, 479
	jsr WRectangle
	LoadB r3L, 0
	LoadB r3H, 80
	LoadB r11L, 2
	LoadB r11H, 58
	lda #CHROME
	jsr ColorRect

	jsr Frame                       ; the window: paper, a frame
	jsr WRectangle
	jsr Frame
	lda #$FF
	jsr WFrameRectangle
	LoadW r11, TOP + 16             ; the line under the title band
	LoadW r12, TOP + 16
	lda #$FF
	jsr WFrameRectangle

	; colours are per card (8 x 8 pixels): the window white, its title
	; band (two card rows: the title's whole height) in the title colour
	LoadB r3L, LEFT / 8
	LoadB r3H, (RIGHT - LEFT + 1) / 8
	LoadB r11L, TOP / 8
	LoadB r11H, (BOTTOM - TOP + 1) / 8
	lda #PAPER
	jsr ColorRect
	LoadB r3L, LEFT / 8
	LoadB r3H, (RIGHT - LEFT + 1) / 8
	LoadB r11L, TOP / 8
	LoadB r11H, 2
	lda #TITLE
	jsr ColorRect

	LoadB currentMode, SET_BOLD
	LoadW r0, Title
	LoadW r11, LEFT + 112
	LoadW r12, TOP + 11
	jsr WPutString
	LoadB currentMode, 0

	; the text, a line at a time (r0 left after the 0 by WPutString)
	ldx #0
@line:	lda Lines, x
	sta r0L
	lda Lines + 1, x
	sta r0H
	ora r0L
	beq @done
	phx
	LoadW r11, LEFT + 24
	txa
	asl a                           ; 8 rows a word of the table: 16
	asl a
	asl a
	clc
	adc #<(TOP + 48)
	sta r12L
	lda #>(TOP + 48)
	adc #0
	sta r12H
	jsr WPutString
	plx
	inx
	inx
	bra @line
@done:
	LoadB uiLook, LOOK_BAR          ; Veranda's menu bar
	LoadW r0, Menu
	lda #0
	jsr DoMenu
	LoadW r0, Running
	jsr LogText
	rts                             ; to the main loop

Frame:	LoadW r3, LEFT
	LoadW r11, TOP
	LoadW r4, RIGHT
	LoadW r12, BOTTOM
	rts

About:	jsr GotoFirstMenu
	LoadW r0, Box
	jsr DoDlgBox
	rts

Quit:	jsr GotoFirstMenu
	jmp EnterDeskTop

.segment "RODATA"

Menu:	.byte 0, 14                     ; the menu bar: top, bottom
	.word 0, 39                     ; left, right
	.byte HORIZONTAL | UN_CONSTRAINED | 1
	.word THello
	.byte SUB_MENU
	.word Sub

Sub:	.byte 14, 14 + 2 * 14
	.word 0, 99
	.byte VERTICAL | 2
	.word TAbout
	.byte MENU_ACTION
	.word About
	.word TQuit
	.byte MENU_ACTION
	.word Quit

Box:	.byte DEF_DB_POS | 1
	.byte DBTXTSTR, TXT_LN_X, TXT_LN_1_Y
	.word Box1
	.byte DBTXTSTR, TXT_LN_X, TXT_LN_2_Y
	.word Box2
	.byte OK, DBI_X_0, DBI_Y_2
	.byte 0

Lines:	.addr L1, L2, L3, L4, L5, 0

; Veranda's light palette, entries 2-15 ($0RGB words: the low byte green
; and blue, then red, as the VERA takes them): chrome, sidebar, select,
; title ...
Palette: .word $0DDE, $0EEF, $09CF, $0ACE, $0FD5, $0F87, $08D9
	.word $0B9F, $0FA5, $06CE, $036A, $08BE, $07A8, $0DAC

Title:	.asciiz "Hello"
L1:	.asciiz "Hello from assembly on the X16!"
L2:	.asciiz "This program was assembled by Veranda Asm,"
L3:	.asciiz "on the X16 itself, from hello.s."
L4:	.asciiz "Hello > About Hello... opens a box;"
L5:	.asciiz "Hello > Quit goes back to the desktop."
THello:	.asciiz "Hello"
TAbout:	.asciiz "About Hello..."
TQuit:	.asciiz "Quit"
Box1:	.asciiz "Hello 1.0"
Box2:	.asciiz "A Veranda program in 65C02 assembly."
Running: .asciiz "HELLO RUNNING"
