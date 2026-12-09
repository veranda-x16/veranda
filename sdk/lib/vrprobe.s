; vrser: which UART is the modem (vrser.h; DECISIONS V710-V712), apart
; from vrserc.s so that a program that opens a port it knows does not
; carry it. Assembly, and small: the network programs' main RAM is
; nearly full. MIT licence (see LICENSE), Veranda's own.
;
; A serial MIDI card has the same 16C550 as TexElec's network card, and
; its scratch register answers ser_at the same way, so the first UART
; found is not always the modem (V710: a user's MIDI card at a lower
; address than the modem was taken for it by every network program).
; ser_probe:
;
; 1. the address the user chose (MODEM.CFG, ser_saved), if a UART
;    answers there (ser_how SER_SAVED);
; 2. $9FE0, TexElec's factory address, if a UART answers there
;    (SER_FACTORY);
; 3. else the first UART at $9F60-$9FF0 by $10 (SER_SCAN); ser_next gives
;    the ones after it, in the same order. Nothing is sent here: vrnet
;    asks the modem ("AT", vrsync.c) and, when the port came from step 3
;    and nothing answers, moves on to the next UART, and saves the one
;    that answers (V711).

.include "veranda.inc"
.export _ser_probe, _ser_next, _ser_saved, _ser_save, _ser_how
.import _ser_at
.importzp ptr1

SER_NONE     = 0
SER_SAVED    = 1
SER_FACTORY  = 2
SER_SCAN     = 3

.segment "BSS"
_ser_how: .res 1
cbuf:   .res 5                  ; MODEM.CFG's line
fh:     .res 1
cur:    .res 1
tmp:    .res 1

.segment "RODATA"
; in the system's data folder, by a path: the program's own folder stays
; as it is (a card with no /VERANDA has none: nothing saved)
path:   .byte VR_DATAPATH, "MODEM.CFG", 0
hexd:   .byte "0123456789ABCDEF"

.segment "CODE"

;---------------------------------------------------------------- MODEM.CFG
; one line: the address in four hexadecimal digits ("9FE0"); one below
; $9F60 ("9F00", ser_save(0)), or anything else: none chosen

; open MODEM.CFG, a the mode: c clear, fh the handle, r0 = cbuf, r1 = 5
open:	ldx #<path
	stx r0
	ldx #>path
	stx r0+1
	jsr FOpen
	sta fh
	cpx #0                  ; (refused: TOO_MANY_FILES, no handle)
	bne @no
	cmp #2
	bcc @no
	cmp #10
	bcs @no
	ldx #<cbuf
	stx r0
	ldx #>cbuf
	stx r0+1
	ldx #5
	stx r1
	stz r1+1
	ldx dosStatus
	cpx #20
	bcc @ok
	jsr FClose
@no:	sec
@ok:	lda fh
	rts

; unsigned char ser_saved(void): the address chosen ($9F00 + it), 0 none
_ser_saved:
	stz cbuf
	lda #'r'
	jsr open
	bcs @none
	jsr FRead
	lda fh
	jsr FClose
	lda cbuf
	cmp #'9'
	bne @none
	lda cbuf+2
	jsr hexv
	asl a
	asl a
	asl a
	asl a
	sta tmp
	lda cbuf+3
	jsr hexv
	ora tmp
	cmp #$60                ; (below $9F60: VERA, the VIAs, the YM)
	bcs @r
@none:	lda #0
@r:	ldx #0
	rts

; a hexadecimal digit's value (another character: some value; ser_at
; then decides)
hexv:	cmp #'A'
	bcc @1
	sbc #7
@1:	and #15
	rts

; unsigned char __fastcall__ ser_save(unsigned char lo): lo saved as the
; modem's address ("9Fxx"; 0: "9F00", none chosen); 0 ok
_ser_save:
	tay
	lsr a
	lsr a
	lsr a
	lsr a
	tax
	lda hexd,x
	sta cbuf+2
	tya
	and #15
	tax
	lda hexd,x
	sta cbuf+3
	lda #'9'
	sta cbuf
	lda #'F'
	sta cbuf+1
	lda #10
	sta cbuf+4
	lda #'w'
	jsr open
	bcs @fail
	jsr FWrite
	stx tmp
	lda fh
	jsr FClose
	txa
	ora tmp
	.byte $2C               ; (bit abs: over the next lda)
@fail:	lda #1
	ldx #0
	rts

;---------------------------------------------------------------- the UARTs
; unsigned char __fastcall__ ser_next(unsigned char lo): the next UART
; after $9F00 + lo in the probe's order, $9FE0 first, then $9F60-$9FF0 by
; $10 without $9FE0 (0: the first); 0 none
_ser_next:
	and #$F0
	bne @from
	lda #$E0
	sta cur
	jsr _ser_at
	tax
	bne @found
	lda #$50
	bra @step
@from:	cmp #$E0
	bne @step
	lda #$50
@step:	clc
	adc #$10
	beq @end                ; (past $9FF0)
	cmp #$E0
	beq @step
	sta cur
	jsr _ser_at
	tax
	bne @found
	lda cur
	bra @step
@found:	lda cur
@end:	ldx #0
	rts

; unsigned char ser_probe(void): the modem's UART ($9F00 + it), 0 none
_ser_probe:
	jsr _ser_saved
	sta cur
	ldx #SER_SAVED
	stx _ser_how
	tax
	beq @scan
	jsr _ser_at
	tax
	beq @scan
	lda cur
	ldx #0
	rts
@scan:	lda #0
	jsr _ser_next
	ldx #SER_NONE
	tay
	beq @how
	ldx #SER_FACTORY
	cmp #$E0
	beq @how
	ldx #SER_SCAN
@how:	stx _ser_how
	ldx #0
	rts
