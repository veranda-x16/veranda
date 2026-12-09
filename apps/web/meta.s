; Veranda Web: a <meta> refresh (overlay 4, with url.c; DECISIONS V463):
; tags.c's meta calls it through pdoor.s's bcall (overlay 6 has no room).
; meta.c's C, step for step (tests/web_host.c builds that one for the PC;
; tests/web_model.py's do_refresh is their model): its content is in rel
; (an address: its case kept), rn bytes, the first 255 looked at; "N",
; "N; url=X", "N, X", X quoted or not; with an address, a block of its
; own: "This page moves on to: " and the address, as written (60 bytes
; shown), its link; h_refresh that link + 1, h_rdelay N (99 at most).
;
; MIT licence (see LICENSE).

	.setcpu "65C02"
	.export _meta_o
	.import _rel, _rn, _doc_links, _heap_add, _h_refresh, _h_rdelay, _wl, _wloff, _flush, _chr_, _memmove
	.import pusha, pushax
	.importzp ptr1, tmp2, sreg

.segment "OVL4BSS"
i:	.res 1
n:	.res 1
d:	.res 1
q:	.res 1
e:	.res 2

.segment "OVL4RO"
moves:	.byte "This page moves on to: ", 0
sets:
SDIG:	.byte ".0123456789", 0
SSEP:	.byte ";, "             ; (its last: SSP)
SSP = SSEP + 2
	.byte 0

.segment "OVERLAY4"

; a = rel[i]; C set when i >= n (Z: a is 0)
cur:	ldy i
	cpy n
	bcs @r
	lda _rel,y
	clc
@r:	rts

; i past the bytes of the set at sets + x
skip:	stx tmp2
@l:	jsr cur
	bcs @r
	beq @r
	ldx tmp2
@m:	ldy sets,x
	beq @r
	cmp sets,x
	beq @in
	inx
	bra @m
@in:	inc i
	bra @l
@r:	rts

_meta_o:
	lda _rn                 ; n: its first 255 bytes
	ldx _rn+1
	beq :+
	lda #255
:	sta n
	stz i
	stz d
@dg:	jsr cur                 ; N
	bcs @d1
	cmp #'0'
	bcc @d1
	cmp #'9'+1
	bcs @d1
	sbc #'0'-1              ; (C clear: a - '0')
	tax
	lda d
	cmp #10
	bcs @dn
	asl a
	sta tmp2
	asl a
	asl a
	adc tmp2                ; (d x 10)
	stx tmp2
	adc tmp2
	sta d
@dn:	inc i
	bra @dg
@d1:	ldx #SDIG-sets
	jsr skip
	ldx #SSEP-sets
	jsr skip
	lda i
	sta q
	lda n                   ; "url", then "=" (else not)
	sec
	sbc i
	cmp #3
	bcc @nu
	ldy i
	lda _rel,y
	ora #32
	cmp #'u'
	bne @nu
	lda _rel+1,y
	ora #32
	cmp #'r'
	bne @nu
	lda _rel+2,y
	ora #32
	cmp #'l'
	bne @nu
	iny
	iny
	iny
	sty i
	ldx #SSP-sets
	jsr skip
	jsr cur
	bcs @nq
	cmp #'='
	bne @nq
	inc i
	ldx #SSP-sets
	jsr skip
	bra @nu
@nq:	lda q
	sta i
@nu:	lda _rn                 ; e: the address's end
	sta e
	lda _rn+1
	sta e+1
	jsr cur
	bcs @ne
	cmp #'"'
	beq @qt
	cmp #$27
	bne @ne
@qt:	sta q                   ; quoted: to its quote
	inc i
	lda i
	sta e
	stz e+1
	clc
	adc #<_rel
	sta ptr1
	lda #>_rel
	adc #0
	sta ptr1+1
@ql:	lda e
	cmp _rn
	lda e+1
	sbc _rn+1
	bcs @ne
	lda (ptr1)
	cmp q
	beq @ne
	inc ptr1
	bne :+
	inc ptr1+1
:	inc e
	bne @ql
	inc e+1
	bra @ql
@rt:	rts
@ne:	lda i                   ; nothing, or the links full: no refresh
	cmp e
	lda #0
	sbc e+1
	bcs @rt
	lda _doc_links+1
	cmp #>2048
	bcs @rt
	lda #'P'                ; FLUSH()
	jsr pusha
	lda #0
	jsr _flush
	stz _wl
	lda e                   ; rn = e - i: the address to rel's start
	sec
	sbc i
	sta _rn
	lda e+1
	sbc #0
	sta _rn+1
	lda #<_rel
	ldx #>_rel
	jsr pushax
	lda i
	clc
	adc #<_rel
	pha
	lda #>_rel
	adc #0
	tax
	pla
	jsr pushax
	lda _rn
	ldx _rn+1
	jsr _memmove
	stz i
@t:	ldy i                   ; "This page moves on to: "
	lda moves,y
	beq @t1
	jsr _chr_
	inc i
	bra @t
@t1:	lda #<_rel              ; wloff = heap_add(rel, rn)
	ldx #>_rel
	jsr pushax
	lda _rn
	ldx _rn+1
	jsr _heap_add
	sta _wloff
	stx _wloff+1
	ldy sreg
	sty _wloff+2
	ldy sreg+1
	sty _wloff+3
	cmp #$FF                ; (BADOFF: the heap failed, no refresh)
	bne @ok
	cpx #$FF
	bne @ok
	lda sreg
	cmp #$FF
	beq @nl
@ok:	lda _doc_links          ; h_refresh: the link's number + 1 (want_link gives it doc_links)
	clc
	adc #1
	sta _h_refresh
	lda _doc_links+1
	adc #0
	sta _h_refresh+1
	lda d
	sta _h_rdelay
@nl:	lda #1                  ; the address, its link (wl 1: its address in the heap)
	sta _wl
	stz i
@a:	lda i
	cmp #60
	bcs @a1
	ldx _rn+1
	bne :+
	cmp _rn
	bcs @a1
:	ldy i
	lda _rel,y
	cmp #' '
	bcc @qm
	cmp #127
	bcc @pc
@qm:	lda #'?'
@pc:	jsr _chr_
	inc i
	bra @a
@a1:	stz _wl
	lda #'P'
	jsr pusha
	lda #0
	jmp _flush

