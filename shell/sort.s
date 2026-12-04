; Veranda shell: the sort (main.c's sort_win, DECISIONS V80, V270), in the
; resident part (the entries' bank is mapped at $A000 for the whole sort).
; In C it took about 10,000 cycles an entry (129 ms for a folder of 101
; entries), most of it in the comparison; here a name's every character is
; two loads, a case fold and a compare.
;
; void sort_ins(void):         sortO[0 .. sortN-1] (the order: entry
;                              numbers, entry i at $A000 + i * 64) sorted:
;                              a binary insertion, entries equal in all
;                              keep the folder's order
; sx, sy (zero page): the two entries compared (struct ent: type 0, size
; 4-7, date 8-12, name 13)
; after:                       1 if *sx goes after *sy in sortKey's order:
;                              the parent first, the folders, the files;
;                              then the key (the largest, the newest, the
;                              type string: type_cmp in C), then the name,
;                              case ignored
; signed char cmp_low(a, b):   the strings a and b, case ignored: -1, 0, 1
; unsigned char smFind(k):     (V572; look3.c's, overlay 12) the small
;                              icons' library: the key k (12 bytes) among
;                              the smN keys smKeys read into buf (12 bytes
;                              each from buf + 1; the overflow's, from
;                              key NSM on, a byte further: its count):
;                              its number, $FF none
.include "veranda.inc"

.importzp ptr1, ptr2, tmp1
.import popax, _sortKey, _type_cmp
.exportzp _sx, _sy, _sortO
.export _sort_ins, _sortN, _cmp_low
.export _smFind
.import _smN, _buf

NSM     = 46                    ; (look3.c)

E_SIZE  = 4
E_DATE  = 8
E_NAME  = 13

.segment "ZEROPAGE"
_sx:	.res 2
_sy:	.res 2
_sortO:	.res 2

.segment "BSS"
_sortN:	.res 1
si:	.res 1                  ; the entry put in
lo:	.res 1                  ; the search: lo .. hi
hi:	.res 1
mid:	.res 1

.segment "CODE"

_sort_ins:
	stz si
sNext:	lda si
	cmp _sortN
	bcs sDone
	jsr entp                ; sy: entry i
	sta _sy
	stx _sy+1
	stz lo                  ; into order[0 .. i-1] (sorted), after the
	lda si                  ; ones it does not go before
	sta hi
sFind:	lda lo
	cmp hi
	bcs sPut
	clc
	adc hi
	ror a                   ; (lo + hi) / 2
	sta mid
	tay
	lda (_sortO),y
	jsr entp
	sta _sx
	stx _sx+1
	jsr after
	lsr a
	lda mid
	bcc sRight
	sta hi                  ; order[mid] goes after it
	bra sFind
sRight:	ina
	sta lo
	bra sFind
sPut:	ldy si                  ; order[lo .. i-1] one up
sMove:	cpy lo
	beq sSet
	dey
	lda (_sortO),y
	iny
	sta (_sortO),y
	dey
	bra sMove
sSet:	lda si
	sta (_sortO),y
	inc si
	bra sNext
sDone:	rts

; A, X: entry A's address ($A000 + A * 64)
entp:	pha
	lsr a
	lsr a
	clc
	adc #$A0
	tax
	pla
	asl a
	asl a
	asl a
	asl a
	asl a
	asl a
	rts

after:
	lda (_sx)               ; the types: 'U' (..), 'D', 'F'
	cmp (_sy)
	beq sSame
	cmp #'U'                ; the parent first
	beq no
	cmp #'D'                ; a folder before a file
	bne yes
	lda (_sy)
	cmp #'F'
	beq no
yes:	lda #1
	ldx #0
	rts
no:	lda #0
	tax
	rts
sSame:	lda _sortKey
	beq name                ; S_NAME
	cmp #1
	bne sDate
	ldy #E_SIZE + 3         ; S_SIZE: the largest first (from the high byte)
sSize:	lda (_sx),y
	cmp (_sy),y
	bne less
	dey
	cpy #E_SIZE - 1
	bne sSize
	beq name
sDate:	cmp #2
	bne sType
	ldy #E_DATE             ; S_DATE: the newest first (year, month ... minute)
sDt:	lda (_sx),y
	cmp (_sy),y
	bne less
	iny
	cpy #E_DATE + 5
	bne sDt
	beq name
sType:	jsr _type_cmp           ; S_TYPE: the type strings first
	tax
	beq name
	bmi no
	bra yes
less:	bcc yes                 ; sx's below sy's: after it
	bra no

name:	clc                     ; the names, case ignored
	lda _sx
	adc #E_NAME
	sta ptr1
	lda _sx+1
	adc #0
	sta ptr1+1
	clc
	lda _sy
	adc #E_NAME
	sta ptr2
	lda _sy+1
	adc #0
	sta ptr2+1
	jsr cmpl
	cmp #1
	beq yes
	bra no

_cmp_low:
	sta ptr2
	stx ptr2+1
	jsr popax
	sta ptr1
	stx ptr1+1
	; fall through

; the strings at ptr1 and ptr2, case ignored: A (and X) 1, 0 or -1
cmpl:	ldy #0
@same:	lda (ptr1),y            ; the same bytes (the common case): on
	cmp (ptr2),y
	bne @fold
	tax                     ; both ended: equal
	beq @eq
	iny
	bne @same
@eq:	lda #0
	tax
	rts
@fold:	lda (ptr2),y            ; else both in lower case
	cmp #'A'
	bcc @1
	cmp #'Z' + 1
	bcs @1
	ora #$20
@1:	sta tmp1
	lda (ptr1),y
	cmp #'A'
	bcc @2
	cmp #'Z' + 1
	bcs @2
	ora #$20
@2:	cmp tmp1
	bne @ne
	iny                     ; (equal, so not both 0)
	bne @same
@ne:	bcc @lt
	lda #1
	ldx #0
	rts
@lt:	lda #$FF
	tax
	rts

;---------------------------------------------------------------
; smFind (V572)
;---------------------------------------------------------------
.segment "OVERLAY12"
_smFind:
	sta ptr1
	stx ptr1+1
	lda #<(_buf + 1)
	sta ptr2
	lda #>(_buf + 1)
	sta ptr2+1
	ldx #0
@l:	cpx _smN
	bcs @none
	cpx #NSM
	bne @c
	inc ptr2
	bne @c
	inc ptr2+1
@c:	ldy #11
@m:	lda (ptr2),y
	cmp (ptr1),y
	bne @n
	dey
	bpl @m
	txa
	ldx #0
	rts
@n:	lda ptr2
	clc
	adc #12
	sta ptr2
	bcc @x
	inc ptr2+1
@x:	inx
	bne @l
@none:	lda #$FF
	ldx #0
	rts
