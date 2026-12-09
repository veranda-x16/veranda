; Veranda Assembler's gate: segments (CODE, RODATA, DATA, BSS placed as
; the SDK's cfg/app.cfg places them), labels across them, .org and .reloc
	.setcpu "65C02"
	.code
start:	lda msg
	ldx #<msg
	ldy #>msg
	sta buffer
	sta buffer + 255, x
	lda counter
	jsr sub
	jmp (vector)
	.segment "RODATA"
msg:	.byte "in RODATA", 0
	.word start, sub, buffer, last
	.segment "CODE"
sub:	inc counter
	lda #<(bufend - buffer)
	ldx #>(bufend - buffer)
	rts
	.data
counter: .byte 0
vector:	.word start
	.bss
buffer:	.res 300
bufend:
flags:	.res 2
	.code
	.byte msgend - msg, sub - start
	.word bufend - buffer, * - start
	.org $9000
fixed:	lda fixed
	jmp fixed
	bne fixed
	.reloc
after:	jmp after
last:	rts
	.rodata
msgend:	.word fixed, after
