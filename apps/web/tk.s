; Veranda Web: typekit's door (main RAM; DECISIONS V361). tk(op) maps
; overlay 7 (typekit.s), runs the operation with tkp's parameters (main
; RAM: every overlay sets them) and maps the bank it found back; a and x
; come back as typekit left them.
;
; MIT licence (see LICENSE).

	.setcpu "65C02"
	.export _tk, _tkp
	.import _tk_o, _bOv7

.segment "BSS"
_tkp:	.res 18

.segment "CODE"
_tk:	ldy $00
	phy
	ldy _bOv7
	sty $00
	jsr _tk_o
	ply
	sty $00
	rts
