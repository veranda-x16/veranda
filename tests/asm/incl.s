; Veranda Assembler's gate: .include of a file on the card and .incbin
	.setcpu "65C02"
	.include "veranda.inc"
	.include "inc_part.s"
start:	jsr part
	lda #PART_VALUE
	jsr EnterDeskTop
	.incbin "inc_data.txt"
	.byte 0
	.incbin "inc_data.txt", 4, 3
	.byte 0
	.include "inc_part2.s"
	.word part2
