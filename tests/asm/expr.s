; Veranda Assembler's gate: expressions and data, byte for byte as ca65
	.setcpu "65C02"
three	= 3
big	= $12345678
neg	= -5
ch	= 'A'
	.byte 1 + 2 * 3, (1 + 2) * 3, 10 - 4 - 3, 100 / 7, 100 .mod 7
	.byte 1 << 4, $80 >> 3, $F0 & $3C, $F0 | $0F, $FF ^ $0F, ~$0F & $FF
	.byte 1 ^ 3 & 2, 1 | 2 ^ 3, 2 + 3 << 1, 2 * 3 + 4 << 1
	.byte 1 = 1, 1 <> 1, 2 < 3, 2 > 3, 2 <= 2, 3 >= 4, 1 && 0, 1 || 0, !0, !5, !0 + 1
	.byte 1 .and 1, 0 .or 0, 1 .xor 1, .not 0, 5 .bitand 3, 5 .bitor 3, 5 .bitxor 3, .bitnot 0 & 1
	.byte 1 .shl 3, 64 .shr 2
	.byte <$1234, >$1234, ^$123456, <-1, >-1, .lobyte($ABCD), .hibyte($ABCD), .bankbyte($ABCDEF)
	.word .loword(big), .hiword(big), -neg, neg + 10, ch, ch + 1, 'z'
	.byte <$12FE+1, -$FF+$1FF - 1, %1010, %00001111, $ff, $Ab
	.byte three * three, (three + 1) * (three - 1), big >> 24, (big >> 16) & $FF
	.word $FFFF, 0, 1234, three * 1000
	.dbyt $1234, three
	.dword big, $DEADBEEF, 7
	.lobytes $1234, $5678, three
	.hibytes $1234, $5678, three
	.byte "Hello, world", 0, "x", '"'
	.asciiz "zero-terminated"
	.asciiz "a", "b"
	.byt 9
	.addr tbl, tbl + 2
	.res 5
	.res 3, $EA
	.res three * 2, 'z'
	.byte .defined(three), .defined(nothere), .defined(later), .const(three)
	.byte .min(3, 7), .max(3, 7), .strlen("abcd")
	.byte (((1))), +3, -(-4)
tbl:	.word *, * + 4
later	= 9
	.byte later, three .mod 2
	lda #<tbl
	ldx #>tbl
	ldy #^tbl
	lda #<(tbl + $100)
	lda #ch
	lda #'"'
	lda #(1 + 2) * 3
	lda #three * 2 + 1
	cmp #$FF
	.byte 7 / 2 * 2, 255 / 16, 15 .mod 4
