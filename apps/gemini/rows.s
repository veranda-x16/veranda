; Veranda Gemini: a scroll's colours (overlay 2 with box.c's u_move;
; DECISIONS V274). The page's rows move with ScrollRect (the pixels);
; the colour map does not, so its card rows of the page (BROW on, 2 a
; row: a heading's and a link's colours) move here, both bytes of each
; card (the map at VRAM_FREE + y * 256 + x * 2: in tile mode the tile
; too), through VERA's two data ports (port 1 reads, port 0 writes). No
; menu or box is open (no covered cards).
;
; void __fastcall__ cmap_move(signed char k): card rows moved up by k
; (k < 0: down), 0 < |k| < NR
;
; MIT licence (see LICENSE).
.include "x16hw.inc"

.importzp tmp1, tmp2, tmp3
.export _cmap_move

BROW    = 7                     ; the page's first card row (gemini.h)
NR      = 50                    ; its card rows (MROWS * 2)
SBX     = 78                    ; its cards (the scroll bar's from there)

.segment "OVL2BSS"
src:	.res 1
dst:	.res 1

.segment "OVERLAY2"

_cmap_move:
	ldy #1                  ; up: from the top, a row on
	tax
	bpl @up
	ldy #$FF                ; down: from the bottom, a row back
	eor #$FF
	ina
	sta tmp1
	lda #BROW + NR - 1
	sta dst
	sec
	sbc tmp1
	bra @go
@up:	sta tmp1
	lda #BROW
	sta dst
	clc
	adc tmp1
@go:	sta src
	sty tmp2
	lda #NR                 ; NR - |k| rows
	sec
	sbc tmp1
	sta tmp3
@row:	lda #1
	sta VERA_CTRL
	lda src
	jsr Seek
	stz VERA_CTRL
	lda dst
	jsr Seek
	ldx #SBX * 2
@c:	lda VERA_DATA1
	sta VERA_DATA0
	dex
	bne @c
	lda src
	clc
	adc tmp2
	sta src
	lda dst
	clc
	adc tmp2
	sta dst
	dec tmp3
	bne @row
	rts

; the selected port at card row a's first card
Seek:	clc
	adc #>VRAM_FREE
	sta VERA_ADDR_M
	lda #<VRAM_FREE
	sta VERA_ADDR_L
	lda #^VRAM_FREE | $10
	sta VERA_ADDR_H
	rts
