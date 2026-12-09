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

.importzp ptr1, ptr2, tmp1, tmp2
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
	jsr fold
	sta tmp1
	lda (ptr1),y
	jsr fold
	cmp tmp1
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

; a character for the order: lower case; '.' just below a space (V783:
; "Primes.cvt" before "Primes compiled.cvt", a name before a longer one
; it begins, the extension's dot not compared as a character after ' ')
fold:	cmp #'.'
	beq @d
	cmp #'A'
	bcc @r
	cmp #'Z' + 1
	bcs @r
	ora #$20
@r:	rts
@d:	lda #$1F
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

;---------------------------------------------------------------
; (V715; look3.c's, overlay 12, in assembly for its room)
; void vput(unsigned int t):  vn tiles (0-16, 32 bytes each) from vp to
;                             VRAM's tile t ($13000 + t * 32, VERA's
;                             port 0); it was look3.c's tileAt (in C)
;                             and vout
; unsigned char ownSm(void):  ic3_file's: the listed file's own small
;                             icon (ic3_own16 below, overlay 19, reads
;                             it into record j of the desk bank's ring,
;                             its bytes at SO_BUF): its icon number
;                             NSM + NOVF + j, $FF none; j held another
;                             class's (bit 7): the windows' files that
;                             showed j forget it (wSm $FF: the generic
;                             one); j's tiles in VRAM already: the new
;                             ones written there
;---------------------------------------------------------------
NOVF    = 21                    ; (look3.c)
MAXICON = 48                    ; (shell.h)
SO_KEYS = 5152                  ; (shell.h)
SO_ICONS = 5332
NOWN    = 15
SO_BUF  = _buf + 512
SM_LEN  = 165

.export _vput, _ownSm, _ic3_own16
.import _wSm, _smT, _vp, _vn, _bMenu, _ovl_bk, _ovl_fn, _ovl_go
.import _FSeek, _FRead, _bget, _bput, _ic3H, _bDesk, pusha, pushax, incsp1

.segment "OVERLAY12"
_vput:
	stz tmp2                ; t * 32 in tmp2, x, a ($13000 added)
	ldy #5
@s:	asl a
	pha
	txa
	rol a
	tax
	rol tmp2
	pla
	dey
	bne @s
	stz $9F25
	sta $9F20
	txa
	clc
	adc #$30
	sta $9F21
	lda tmp2
	adc #$11                ; (1, and the increment: $10)
	sta $9F22
	lda _vp
	sta ptr1
	lda _vp+1
	sta ptr1+1
	ldx _vn
	beq @r
@t:	ldy #0
@w:	lda (ptr1),y
	sta $9F23
	iny
	cpy #32
	bne @w
	tya
	clc
	adc ptr1
	sta ptr1
	bcc @n
	inc ptr1+1
@n:	dex
	bne @t
@r:	rts

_ownSm:
	lda _bMenu
	sta _ovl_bk
	lda #<_ic3_own16
	sta _ovl_fn
	lda #>_ic3_own16
	sta _ovl_fn+1
	jsr _ovl_go
	cmp #$FF
	beq @r
	tay
	and #$7F
	clc
	adc #NSM + NOVF
	sta tmp1
	tya
	bpl @t
	ldx #2 * MAXICON - 1
@l:	lda _wSm,x
	cmp tmp1
	bne @n
	lda #$FF
	sta _wSm,x
@n:	dex
	bpl @l
@t:	lda tmp1
	asl a
	tay
	lda _smT,y
	ldx _smT+1,y
	bne @u
	tay
	beq @d
@u:	ldy #<(SO_BUF + 12)
	sty _vp
	ldy #>(SO_BUF + 12)
	sty _vp+1
	ldy #4
	sty _vn
	jsr _vput
@d:	lda tmp1
@r:	ldx #0
	rts

;---------------------------------------------------------------
; (V715) unsigned char ic3_own16(void): overlay 19's (ownSm above, from
; look3.c's ic3_file, from look3b.c's dir_info: the file ic3H open, its
; info block in fileHeader, its class not in the small library, flags
; bits 3 and 5; in assembly for the room: in C 446 bytes, more than any
; overlay had): its small icon, the 165 bytes just before the colour
; icon the I3 offset (bytes 225-229) gives, read in the same open to
; SO_BUF + 12 and kept in the desk bank's record of its class, else the
; next of the ring (NOWN: the classes from SO_KEYS, 12 bytes each, the
; icons from SO_ICONS); the record j, + $80 when it held another
; class's, $FF none (no I3, the offset in the first 508 bytes, a short
; read, more than 4 tiles). buf: look3.c is done with its keys
;---------------------------------------------------------------
.segment "OVL19BSS"
soN:	.res 1                  ; records used (BSS: 0 at every start, so the
soNext:	.res 1                  ; bank's are never read before they are written)
soJ:	.res 1
soR:	.res 1
soHi:	.res 1
soAt:	.res 2

.segment "OVERLAY19"
_ic3_own16:
	lda _ic3H               ; FSeek(ic3H, 225, 0)
	jsr pusha
	lda #225
	ldx #0
	jsr pushax
	lda #0
	tax
	jsr _FSeek
	tax
	bne @none
	lda #<_buf              ; FRead(ic3H, buf, 5)
	ldx #>_buf
	ldy #5
	jsr rd
	bne @none
	lda _buf
	cmp #'I'
	bne @none
	lda _buf+1
	cmp #'3'
	beq @go
	bra @none
@none2:	jsr incsp1              ; (FSeek's handle pushed)
@none:	lda #$FF
	ldx #0
	rts
@go:	lda _ic3H               ; FSeek(ic3H, the offset - 165)
	jsr pusha
	lda _buf+2
	sec
	sbc #SM_LEN
	tay
	lda _buf+3
	sbc #0
	tax
	lda _buf+4
	sbc #0
	sta soHi
	bne @ok                 ; (below 508: not after the info block)
	cpx #>508
	bcc @none2
	bne @ok
	cpy #<508
	bcc @none2
@ok:	tya
	jsr pushax
	lda soHi
	ldx #0
	jsr _FSeek
	tax
	bne @none
	lda #<(SO_BUF + 12)     ; FRead(ic3H, SO_BUF + 12, 165)
	ldx #>(SO_BUF + 12)
	ldy #SM_LEN
	jsr rd
	bne @none
	lda SO_BUF + 12
	cmp #5
	bcs @none
	ldy #11                 ; its class
@k:	lda fileHeader + 77,y
	sta SO_BUF,y
	dey
	bpl @k
	stz soR
	stz soJ
	lda #<SO_KEYS
	sta soAt
	lda #>SO_KEYS
	sta soAt+1
@s:	lda soJ                 ; its class's record
	cmp soN
	bcs @new
	lda _bDesk              ; bget(bDesk, soAt, buf, 12)
	jsr pusha
	lda soAt
	ldx soAt+1
	jsr pushax
	lda #<_buf
	ldx #>_buf
	jsr pushax
	lda #12
	ldx #0
	jsr _bget
	ldy #11
@c:	lda _buf,y
	cmp SO_BUF,y
	bne @nx
	dey
	bpl @c
	bra @put
@nx:	inc soJ
	lda #12
	jsr add
	bra @s
@new:	lda soNext              ; else the ring's next
	sta soJ
	inc a
	cmp #NOWN
	bcc @w
	lda #0
@w:	sta soNext
	lda soN
	cmp #NOWN
	bcc @inc
	lda #$80                ; (it held another class's)
	sta soR
	bra @put
@inc:	inc soN
@put:	lda #<SO_KEYS           ; its class: SO_KEYS + j * 12
	sta soAt
	lda #>SO_KEYS
	sta soAt+1
	ldx soJ
	beq @p1
@m1:	lda #12
	jsr add
	dex
	bne @m1
@p1:	lda #<SO_BUF
	ldx #>SO_BUF
	ldy #12
	jsr wr
	lda #<SO_ICONS          ; its icon: SO_ICONS + j * 165
	sta soAt
	lda #>SO_ICONS
	sta soAt+1
	ldx soJ
	beq @p2
@m2:	lda #SM_LEN
	jsr add
	dex
	bne @m2
@p2:	lda #<(SO_BUF + 12)
	ldx #>(SO_BUF + 12)
	ldy #SM_LEN
	jsr wr
	lda soJ
	ora soR
	ldx #0
	rts

; FRead(ic3H, a x, y): z when y bytes were read
rd:	phy
	phx
	pha
	lda _ic3H
	jsr pusha
	pla
	plx
	jsr pushax
	pla
	sta soHi
	ldx #0
	jsr _FRead
	cpx #0
	bne @r
	cmp soHi
@r:	rts

; bput(bDesk, soAt, a x, y)
wr:	phy
	phx
	pha
	lda _bDesk
	jsr pusha
	lda soAt
	ldx soAt+1
	jsr pushax
	pla
	plx
	jsr pushax
	pla
	ldx #0
	jmp _bput

; soAt += a (x kept)
add:	clc
	adc soAt
	sta soAt
	bcc @r
	inc soAt+1
@r:	rts
