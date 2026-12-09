; every 65C02 opcode (generated once from apps/asm/mkoptab.py)
	.setcpu "65C02"
back:
	adc #$5E
	ADC $A1
	adc $50,x
	ADC $7B9B
	adc $B972,X
	ADC $A985,y
	adc ($44)
	ADC ($DF,x)
	adc ($46),y
	AND #$29
	and $F8
	AND $E3,x
	and $9FDA
	AND $F58D,X
	and $7D6C,y
	AND ($A7)
	and ($2E,x)
	AND ($B1),y
	asl
	ASL $2B
	asl $42,x
	ASL $3995
	asl $5394,X
	BBR0 $6F, *-6
	bbr1 $16, *-6
	BBR2 $39, *-6
	bbr3 $48, *-6
	BBR4 $73, *-6
	bbr5 $AA, *-6
	BBR6 $9D, *-6
	bbr7 $BC, *-6
	BBS0 $37, *-6
	bbs1 $FE, *-6
	BBS2 $C1, *-6
	bbs3 $F0, *-6
	BBS4 $BB, *-6
	bbs5 $12, *-6
	BBS6 $A5, *-6
	bbs7 $E4, *-6
	BCC *+4
	bcs *+4
	BEQ *+4
	bit #$98
	BIT $03
	bit $7A,x
	BIT $0FAD
	bit $450C,X
	BMI *+4
	bne *+4
	BPL *+4
	bra *+4
	brk
	bvc *+4
	BVS *+4
	clc
	cld
	cli
	clv
	cmp #$E8
	CMP $93
	cmp $4A,x
	CMP $67BD
	cmp $D95C,X
	CMP $6B57,y
	cmp ($9E)
	CMP ($E1,x)
	cmp ($90),y
	CPX #$DB
	cpx $B2
	CPX $15C5
	cpy #$84
	CPY $1F
	cpy $C386
	dec
	dec $38
	DEC $23,x
	dec $5F1A
	DEC $99CD,X
	dex
	dey
	eor #$6E
	EOR $F1
	eor $E0,x
	EOR $996B
	eor $0782,X
	EOR $15D5,y
	eor ($D4)
	EOR ($AF,x)
	eor ($56),y
	inc
	inc $88
	INC $B3,x
	inc $3BEA
	INC $A9DD,X
	inx
	iny
	jmp $153E
	JMP ($ED01)
	jmp ($4130,x)
	JSR $6BFB
	lda #$52
	LDA $E5
	lda $24,x
	LDA $6D3F
	lda $A526,X
	LDA $DF89,y
	lda ($D8)
	LDA ($43,x)
	lda ($BA),y
	LDX #$ED
	ldx $4C
	LDX $07,y
	ldx $510E
	LDX $B711,y
	ldy #$80
	LDY $8B
	ldy $22,x
	LDY $2BF5
	ldy $5B74,X
	lsr
	lsr $F6
	LSR $99,x
	lsr $C528
	LSR $59D3,X
	nop
	ORA #$FD
	ora $9C
	ORA $97,x
	ora $79DE
	ORA $9D21,X
	ora $B5D0,y
	ORA ($1B)
	ora ($F2,x)
	ORA ($05),y
	pha
	php
	phx
	phy
	pla
	plp
	plx
	ply
	rmb0 $EC
	RMB1 $27
	rmb2 $AE
	RMB3 $31
	rmb4 $20
	RMB5 $AB
	rmb6 $C2
	RMB7 $15
	rol
	ROL $EF
	rol $96,x
	ROL $DBB9
	rol $9DC8,X
	ror
	ror $2A
	ROR $1D,x
	ror $153C
	ROR $11B7,X
	rti
	rts
	sbc #$70
	SBC $3B
	sbc $92,x
	SBC $7F25
	sbc $6164,X
	SBC $EF7F,y
	sbc ($66)
	SBC ($C9,x)
	sbc ($18),y
	sec
	sed
	sei
	smb0 $8C
	SMB1 $47
	smb2 $4E
	SMB3 $51
	smb4 $C0
	SMB5 $CB
	smb6 $62
	SMB7 $35
	sta $B4
	STA $0F,x
	sta $3B36
	STA $8FD9,X
	sta $A568,y
	STA ($13)
	sta ($CA,x)
	STA ($3D),y
	stx $DC
	STX $D7,y
	stx $551E
	STY $61
	sty $10,x
	STY $CD5B
	stz $32
	STZ $45,x
	stz $8B04
	STZ $179F,X
	tax
	tay
	trb $B8
	TRB $61A3
	tsb $9A
	TSB $234D
	tsx
	txa
	txs
	tya
	inc a
	dec A
	asl a
	lsr
	rol A
	ror a
	lda zpc
	lda zpc,x
	ldx zpc,y
	lda absc,y
	lda a:zpc
	lda z:absc & $FF
	sta (zpc),y
	jmp (absc)
	lda fwdz
	sta fwdz,x
	lda $FF
	lda $100
	lda $00FF
	lda 255+1-1
	ldx fwdz,y
fwd:	bra fwd
	bne fwd
	beq *+2
	bra *
zpc = $42
absc = $1234
fwdz = $10
