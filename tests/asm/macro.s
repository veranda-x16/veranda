; Veranda Assembler's gate: macros (the SDK's macros.inc and our own),
; conditionals, .repeat, .set, cheap locals and anonymous labels
	.setcpu "65C02"
	.include "macros.inc"

r0	= $02
r1	= $04
DEBUG	= 1

.macro	PokeB addr, val
	lda #val
	sta addr
.endmacro

.macro	Copy src, dst, n
	.if n > 0
	ldx #n - 1
:	lda src, x
	sta dst, x
	dex
	bpl :-
	.endif
.endmacro

.macro	Twice what
	what
	what
.endmacro

.macro	Count p1, b, c
	.byte .paramcount
	.ifblank b
	.byte $BB
	.else
	.byte b
	.endif
.endmacro

.macro	Early v
	.if v = 0
	.exitmacro
	.endif
	.byte v
.endmacro

main:	LoadW r0, $1234
	LoadB r1, 7
	MoveW r0, r1
	AddVW 300, r0
	IncW r0
	CmpWI r0, $1300
	PushW r0
	PopW r1
	PokeB $9F20, 3
	Copy table, $0400, 4
	Copy table, $0400, 0
	Twice nop
	Twice {inx}
	Count 1
	Count 1, 2
	Count 1, 2, 3
	Early 0
	Early 5
	.if DEBUG
	.byte "debug"
	.elseif DEBUG = 2
	.byte "two"
	.else
	.byte "none"
	.endif
	.if DEBUG = 0
	.byte 1
	.elseif DEBUG = 1
	.byte 2
	.else
	.byte 3
	.endif
	.ifdef DEBUG
	.byte 4
	.endif
	.ifndef NOPE
	.byte 5
	.endif
	.ifdef later
	.byte 6
	.endif
	.if 0
	.if 1
	.byte 7
	.endif
	.else
	.byte 8
	.endif
	.repeat 4, i
	.byte i * 2
	.endrepeat
	.repeat 3
	nop
	.endrep
	.repeat 2, j
	.repeat 2, k
	.byte j * 10 + k
	.endrep
	.endrep
	.repeat 0
	.byte $FF
	.endrep
n	.set 1
	.byte n
n	.set n + 1
	.byte n
loop1:	ldx #3
@l:	dex
	bne @l
	beq @out
@out:	rts
loop2:	ldy #3
@l:	dey
	bne @l
:	inx
	bne :-
	beq :+
	nop
:	bra :--
	bne :++
:	nop
:	rts
table:	.byte 1, 2, 3, 4
later	= 1
