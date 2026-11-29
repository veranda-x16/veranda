; Veranda bank C: a long document name's short form (GetFile's, DECISIONS
; V82; from bank F in V260, where the overlays' clearing needed the room:
; bank F reaches it through FarGo)

.include "kernel.inc"

.export Short

.segment "BSS"

len:	.res 1                  ; the long name's length,
ext:	.res 1                  ; its extension's (with the dot),
pre:	.res 1                  ; the characters kept before "~"

.segment "CODE"

; dataFileName = dataLongName (its length a), or when it is longer than
; 16 its short form (DECISIONS V82): the first 11 characters less the
; extension's, "~", the CRC-16 of the whole name (the ROM's memory_crc) in
; four hexadecimal digits, the extension (a dot and 1-4 characters at the
; end; none for a GEOS document's name without one) and a 0
Short:	tay
	cpy #17
	bcs @long
@s:	lda dataLongName,y      ; (16 at most: as it is)
	sta dataFileName,y
	dey
	bpl @s
	rts
@long:	sty len
	ldx #0                  ; the extension's length with its dot
@e:	dey
	inx
	lda dataLongName,y
	cmp #'.'
	beq @dot
	cpx #5
	bne @e
@no:	ldx #0
@dot:	cpx #1                  ; (a dot at the end: none)
	beq @no
	stx ext
	lda #11
	sec
	sbc ext
	tax
	stx pre
@p:	dex
	lda dataLongName,x
	sta dataFileName,x
	txa
	bne @p
	ldx pre
	lda #'~'
	sta dataFileName,x
	LoadW r0, dataLongName
	lda len
	sta r1L
	stz r1H
	jsr k_memory_crc        ; r2 = the CRC-16 (r0-r2, x, y used)
	ldx pre
	inx
	lda r2H
	jsr Hex2
	lda r2L
	jsr Hex2
	lda len                 ; the extension and the 0
	sec
	sbc ext
	tay
@x:	lda dataLongName,y
	sta dataFileName,x
	inx
	iny
	cmp #0
	bne @x
	rts
Hex2:	pha
	lsr
	lsr
	lsr
	lsr
	jsr @h
	pla
	and #$0F
@h:	cmp #10
	bcc @d
	adc #6                  ; ('A' - '0' - 10 - the carry)
@d:	adc #'0'
	sta dataFileName,x
	inx
	rts
