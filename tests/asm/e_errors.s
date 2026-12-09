; Veranda Assembler's gate: error reporting. Each line marked as an ERROR must
; give an error (and only those lines); the assembler goes on after each.
	.setcpu "65C02"
	lda #256		; ERROR range
	lda undefined_sym	; ERROR undefined symbol
	bne far_away		; ERROR branch out of range
	ldx $1234,x		; ERROR illegal addressing mode
	foo bar			; ERROR unknown instruction
	.byte 1 +		; ERROR expression expected
dup:	nop
dup:	nop			; ERROR already defined
	.byte 300		; ERROR range
	.word $10000		; ERROR range
	lda ($1234)		; ERROR not zero page
	.bogus			; ERROR unknown directive
	.include "missing.s"	; ERROR file not found
	.res undefined2		; ERROR constant expected
	jmp (			; ERROR syntax
	.byte 1 / 0		; ERROR division by zero
	.error "a message"	; ERROR .error
	.segment "WEIRD"	; ERROR unknown segment
	sta #1			; ERROR illegal addressing mode
	.endif			; ERROR .endif without .if
	lda			; ERROR no operand
	tax			; (fine)
	.byte $12 $34		; ERROR comma expected
	lda #1 +* 2)		; ERROR syntax
	.byte "unterminated	; ERROR string
	.res 200
far_away: nop
	rts
