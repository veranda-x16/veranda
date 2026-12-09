; gate edit: the player of Veranda Edit's scripted sessions (the test
; build: apps/edit with EDIT_TEST, tests/edit_test.c reads the script,
; EDIT.PLY, into a RAM bank: _play_bank, from _play_cur).
;
; Veranda calls mouseSource from its interrupt every frame: this gives
; it the script's pointer (absolute, carry set) and puts the script's
; keys into the ROM's key queue, as a mouse and a keyboard would. Paced
; by the program, not the clock (as Veranda Calc's player): a frame
; counts only when the program is idle (its main loop found nothing to
; do: edit_idle, which its appMain, its dialog boxes' and the file
; chooser's set; or appMain is 0, a kernel dialog box's loop), and each
; record waits for both key queues to be empty, then GAP idle frames.
;
;   'P' xl xh yl yh   the pointer to (x, y)
;   'D' / 'U'         the button down / up
;   'K' k             a key (the ROM's ISO code) into its queue
;   'T' n k1 .. kn    n keys (up to 8) at once
;   'M' m             the ROM's modifier keys held from now (shflag: 1
;                     Shift, 2 Alt, 4 Ctrl), as the keyboard driver keeps them
;   'W' n             n idle frames more
;   'H' n             the wheel: n notches (signed)
;   'L' n             test_log = n: the program logs its state
;   'Z'               the next record timed (V215): the clock (8 MHz
;                     cycles) when it is played, and again (play_mark) when
;                     the program has drawn it: tests/tk_hash.s's test_idle
;                     in the program's idle pass (the pass where only the
;                     status bar waits too) with nothing waiting (no key in
;                     either queue, no press, no wheel, no repeat)
;   'Y' c             "TIME c <cycles, hex>": that time
;   'R' k n           key k n times, every 2 frames (busy or not: held, as
;                     the keyboard repeats it); records wait meanwhile
;   'B' m n           the blink probe (DECISIONS V160): n changes of
;                     textkit's cursor_on, each logged "BLINK m s frames"
;                     (s the new state, frames since the probe began, hex)
;                     as this routine sees them, a frame at a time; m: the
;                     main loop slowed meanwhile, about m * 1,300 cycles
;                     a pass (play_slow(cursor_on), which the program calls
;                     in its idle pass after view_blink; 0: as fast as it
;                     runs); no record meanwhile
;   'S' / 'E'         the end: VRAM dumped, the emulator stops
;
; A program busy for HUNG frames on end is hung: "HUNG", the dump, the end.
;
; MIT licence (see LICENSE).

.include "veranda.inc"
.include "x16hw.inc"

.export _play_bank, _play_go, _play_slow, _play_mark, _play_armed, _play_repn, _play_cur
.import _edit_idle, _test_log

GAP     = 6
HUNG    = 36000                 ; frames (600 s; V677: was 200 s, which a long answer streamed through Veranda Ask, the editor aside, outlasts)
SHFLAG  = $A80C                 ; the ROM's modifiers, RAM bank 0 (tools/gate.sh checks it)
KBDBUF_PEEK = $FEBD

.segment "DATA"

_play_bank: .byte 0
_play_cur:
cur:	.word $A000                ; (the script's place: Veranda Edit's test build sets it)
wait:	.byte 60
px:	.word 320
py:	.word 240
pb:	.byte 0
busy:	.word 0
t0:	.res 4
tl:	.res 4
rec:	.res 10
ended:	.byte 0
bn:	.byte 0                 ; the probe: changes still to log (0: off)
bm:	.byte 0                 ; its slowing
bslow:	.byte 0                 ; (play_slow's: bm while the probe runs)
bcur:	.byte 0                 ; cursor_on as play_slow was given it
bs:	.byte 0                 ; cursor_on as last seen
bf:	.word 0                 ; frames since it began
moved:	.byte 1
tnext:	.byte 0                 ; 'Z': the next record timed
_play_armed: .byte 0            ; its time taken; test_idle not yet
_play_repn: .byte 0             ; 'R': the keys still to come,
repk:	.byte 0                 ; the key, the frames to the next
repc:	.byte 0

.segment "CODE"

_play_go:
	lda #<Player
	sta mouseSource
	lda #>Player
	sta mouseSource+1
	rts

Player:	lda bn
	beq @np
	jsr probe
	bra @to0
@np:	lda _play_repn          ; a key held: the next repeat
	beq @ns
	dec repc
	bne @to0
	jsr opR1
	bra @to0
@ns:	jsr step
@to0:
	lda moved               ; a new place: there; else where the pointer is,
	bne @to                 ; which Veranda may have moved itself (a menu
	lda mouseXPos           ; opened puts it on its first item)
	sta px
	lda mouseXPos+1
	sta px+1
	lda mouseYPosW
	sta py
	lda mouseYPosW+1
	sta py+1
@to:	stz moved
	lda px
	sta r0L
	lda px+1
	sta r0H
	lda py
	sta r1L
	lda py+1
	sta r1H
	lda pb
	sec
	rts

; the blink probe, every frame while bn > 0
probe:	inc bf
	bne @1
	inc bf+1
@1:	lda bcur
	cmp bs
	beq @r
	sta bs
	ldx #0
@t:	lda blink,x
	beq @m
	sta EMU_STDOUT
	inx
	bra @t
@m:	lda bm
	jsr hex2
	lda #' '
	sta EMU_STDOUT
	lda bs
	jsr hex2
	lda #' '
	sta EMU_STDOUT
	lda bf+1
	jsr hex2
	lda bf
	jsr hex2
	lda #10
	sta EMU_STDOUT
	dec bn
	bne @r
	stz bslow
	lda #GAP
	sta wait
@r:	rts
opB:	lda rec+1
	sta bm
	sta bslow
	lda bcur
	sta bs
	stz bf
	stz bf+1
	lda rec+2
	sta bn
	rts

; the program's idle pass, a = textkit's cursor_on: the main loop slowed
; while the probe runs, about bslow * 1,300 cycles (256 x 5 a step)
_play_slow:
	sta bcur
	ldy bslow
	beq @r
@o:	ldx #0
@i:	dex
	bne @i
	dey
	bne @o
@r:	rts

; the clock now into tl
_play_mark:
mark:	lda EMU_CLOCK
	sta tl
	lda EMU_CLOCK+1
	sta tl+1
	lda EMU_CLOCK+2
	sta tl+2
	lda EMU_CLOCK+3
	sta tl+3
	rts

step:	lda ended
	bne @r
	lda appMain
	ora appMain+1
	beq @idle
	lda _edit_idle
	beq @busy
	stz _edit_idle
@idle:	stz busy
	stz busy+1
	lda wait
	beq @q
	dec wait
@r:	rts
@busy:	inc busy
	bne @r
	inc busy+1
	lda busy+1
	cmp #>HUNG
	bcc @r
	ldx #0
@h:	lda hung,x
	beq @hd
	sta EMU_STDOUT
	inx
	bra @h
@hd:	lda appMain+1           ; (and where appMain is)
	jsr hex2
	lda appMain
	jsr hex2
	jmp stop
@q:	lda pressFlag           ; a key in Veranda's queue
	bmi @r
	jsr KBDBUF_PEEK         ; x: keys in the ROM's
	cpx #0
	bne @r
	; the record at cur, from the script's bank
	lda $00
	pha
	lda _play_bank
	sta $00
	lda cur
	sta @a+1
	lda cur+1
	sta @a+2
	ldx #0
@a:	lda $FFFF,x
	sta rec,x
	inx
	cpx #10
	bne @a
	pla
	sta $00
	lda #GAP
	sta wait
	lda tnext               ; 'Z' before: the clock now
	beq @nt
	stz tnext
	jsr Arm
@nt:	lda rec
	ldx #0
@d:	cmp ops,x
	beq @go
	inx
	inx
	inx
	inx
	ldy ops,x
	bne @d
	jmp stop                ; not an op: the end
@go:	lda ops+1,x             ; its length
	clc
	adc cur
	sta cur
	bcc @j
	inc cur+1
@j:	lda ops+3,x
	pha
	lda ops+2,x
	pha
	rts                     ; (the address - 1)

ops:	.byte 'P', 5
	.addr opP - 1
	.byte 'D', 1
	.addr opD - 1
	.byte 'U', 1
	.addr opU - 1
	.byte 'K', 2
	.addr opK - 1
	.byte 'T', 0
	.addr opT - 1
	.byte 'M', 2
	.addr opM - 1
	.byte 'W', 2
	.addr opW - 1
	.byte 'H', 2
	.addr opH - 1
	.byte 'L', 2
	.addr opL - 1
	.byte 'Z', 1
	.addr opZ - 1
	.byte 'Y', 2
	.addr opY - 1
	.byte 'B', 3
	.addr opB - 1
	.byte 'R', 3
	.addr opR - 1
	.byte 'S', 1
	.addr stop - 1
	.byte 'E', 1
	.addr stop - 1
	.byte 0

opP:	lda #1
	sta moved
	lda rec+1
	sta px
	lda rec+2
	sta px+1
	lda rec+3
	sta py
	lda rec+4
	sta py+1
	rts
opD:	lda #1
	sta pb
	rts
opU:	stz pb
	rts
opK:	lda rec+1
	jmp k_kbdbuf_put
opT:	lda rec+1               ; n keys: the record is 2 + n bytes
	clc
	adc #2
	clc
	adc cur
	sta cur
	bcc @1
	inc cur+1
@1:	ldx #0
@k:	cpx rec+1
	beq @r
	phx
	lda rec+2,x
	jsr k_kbdbuf_put
	plx
	inx
	bra @k
@r:	rts
opM:	ldx $00
	stz $00
	lda rec+1
	sta SHFLAG
	stx $00
	rts
opW:	lda rec+1
	sta wait
	rts
opH:	lda rec+1
	clc
	adc mouseWheel
	sta mouseWheel
	rts
opL:	lda rec+1
	sta _test_log
	rts
opZ:	inc tnext
	rts
Arm:	jsr mark
	ldx #3
@z:	lda tl,x
	sta t0,x
	dex
	bpl @z
	inc _play_armed
	rts
opR:	lda rec+1
	sta repk
	lda rec+2
	sta _play_repn
opR1:	lda #2
	sta repc
	dec _play_repn
	lda repk
	jmp k_kbdbuf_put
opY:	ldx #0
@t:	lda time,x
	beq @c
	sta EMU_STDOUT
	inx
	bra @t
@c:	lda rec+1
	sta EMU_STDOUT
	lda #' '
	sta EMU_STDOUT
	sec
	lda tl
	sbc t0
	sta t0
	lda tl+1
	sbc t0+1
	sta t0+1
	lda tl+2
	sbc t0+2
	sta t0+2
	lda tl+3
	sbc t0+3
	sta t0+3
	ldx #3
@h:	lda t0,x
	lsr
	lsr
	lsr
	lsr
	jsr hex
	lda t0,x
	and #15
	jsr hex
	dex
	bpl @h
	lda #10
	sta EMU_STDOUT
	rts
hex2:	pha
	lsr
	lsr
	lsr
	lsr
	jsr hex
	pla
	and #15
hex:	cmp #10
	bcc @1
	adc #6
@1:	adc #'0'
	sta EMU_STDOUT
	rts

stop:	lda #1
	sta ended
	sta EMU_SAVE_ON_EXIT
	jmp $FFFF

.segment "RODATA"
hung:	.byte 10, "HUNG", 10, 0
time:	.byte 10, "TIME ", 0
blink:	.byte 10, "BLINK ", 0
