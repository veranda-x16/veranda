; Veranda Web: a named entity looked up (DECISIONS V341, V461): ename's
; first n letters (a) to its code point (a/x), 0 none. Assembled three
; times, beside its table (ent.c's builds, tables.h's, apps/web/mktab.py):
;   ENT_A  overlay 6:  the common names, Latin-1's and Latin Extended-A's
;          letters (a letter and an accent's name: ent_sfx), then, when
;          not there, the next two through pdoor.s's bcall
;   ENT_B  overlay 14: HTML 4's Greek letters (one entry for a letter and
;          its capital: header $Fx), arrows, mathematics, symbols
;   ENT_C  overlay 11: HTML 5's punctuation and symbol names
; The table: a header (the name's length, or 0: a letter and an accent's
; number; in its high nibble the code point's high byte's place in ent_hi,
; or 15: a Greek letter), the name (or the letter and the accent's
; number), the code point's low byte; $FF ends. ent.c's C (the PC's build,
; tests/web_host.c) is the same.
;
; MIT licence (see LICENSE).

	.setcpu "65C02"
	.importzp ptr1, tmp1, tmp2, tmp3, tmp4
	.import _ename
.if .defined(ENT_B) .or .defined(ENT_C)
	ENTA = 0
.else
	ENTA = 1
.endif
.if .defined(ENT_B)
	.export _ent_find_b
	.import _ent_tab_b, _ent_hi_b
	TAB = _ent_tab_b
	HI = _ent_hi_b
.segment "OVERLAY14"
_ent_find_b:
.elseif .defined(ENT_C)
	.export _ent_find_c
	.import _ent_tab_c, _ent_hi_c
	TAB = _ent_tab_c
	HI = _ent_hi_c
.segment "OVERLAY11"
_ent_find_c:
.else
	.export _ent_find_o
	.import _ent_find_b, _ent_find_c
	.import _ent_tab, _ent_hi, _ent_sfx, _bcall, _bc_bank, _bc_fn, _bOv14, _bOv11
	TAB = _ent_tab
	HI = _ent_hi
.segment "OVERLAY6"
_ent_find_o:
.endif
	sta tmp1                ; n
.if ENTA
	lda #$FF                ; tmp3: the accent's number of ename's letters 1 .. n-1, $FF none
	sta tmp3
	stz tmp4
	ldx #0
@s:	lda _ent_sfx,x          ; its length
	beq @sd
	inc a
	cmp tmp1
	bne @sn
	phx
	ldy #1
@sc:	inx
	lda _ent_sfx,x
	cmp _ename,y
	bne @sm
	iny
	cpy tmp1
	bne @sc
	plx
	lda tmp4
	sta tmp3
	bra @sd
@sm:	plx
@sn:	txa                     ; the next: its length + 1 on
	sec
	adc _ent_sfx,x
	tax
	inc tmp4
	bra @s
@sd:
.endif
	lda #<TAB
	sta ptr1
	lda #>TAB
	sta ptr1+1
@e:	lda (ptr1)              ; the header
	cmp #$FF
	beq @none
	sta tmp2
	and #15
.if ENTA
	bne @plain
	ldy #1                  ; a letter and an accent: [h] letter accent low
	lda (ptr1),y
	cmp _ename
	bne @c4
	iny
	lda (ptr1),y
	cmp tmp3
	bne @c4
	iny
	lda (ptr1),y
	bra @hit
@c4:	lda #4
	bra @adv
@plain:
.endif
	cmp tmp1
	bne @skip
	ldy #2                  ; its letters 2 .. n the name's 1 .. n-1
	ldx #1
@pc:	cpx tmp1
	beq @pm
	lda (ptr1),y
	cmp _ename,x
	bne @skip
	iny
	inx
	bra @pc
@pm:	ldy #1                  ; its first letter
	lda (ptr1),y
	cmp _ename
	beq @ok
.if .defined(ENT_B)
	lda tmp2                ; a Greek letter's capital: 0x20 below it
	cmp #$F0
	bcc @skip
	lda _ename
	ora #32
	cmp (ptr1),y
	bne @skip
	ldy tmp1
	iny
	lda (ptr1),y
	sec
	sbc #32
	ldx #3
	bcs :+
	dex
:	rts
.endif
@skip:	lda tmp2
	and #15
	inc a
	inc a
@adv:	clc
	adc ptr1
	sta ptr1
	bcc @e
	inc ptr1+1
	bra @e
@ok:	ldy tmp1
	iny
	lda (ptr1),y            ; the low byte
@hit:	pha
	lda tmp2
	lsr a
	lsr a
	lsr a
	lsr a
	tax
	cpx #15
	bne :+
	ldx #3
	bra :++
:	lda HI,x
	tax
:	pla
	rts
@none:
.if ENTA
	lda tmp1                ; the next two tables (n kept: theirs use tmp1 too)
	pha
	lda _bOv14
	ldx #<_ent_find_b
	ldy #>_ent_find_b
	jsr @call
	bne @r
	pla
	pha
	lda _bOv11
	ldx #<_ent_find_c
	ldy #>_ent_find_c
	jsr @call
@r:	ply
	rts
@call:	sta _bc_bank            ; bcall(n): a/x the code point; Z when 0
	stx _bc_fn
	sty _bc_fn+1
	tsx
	lda $0103,x             ; (n: under this call's return)
	ldx #0
	jsr _bcall
	cmp #0
	bne :+
	cpx #0
:	rts
.else
	lda #0
	tax
	rts
.endif
