; VeraBASIC Run: a compiled program's native code (DECISIONS V760;
; docs/vbasic/COMPILE.md). Included by vb.s, not in the editor's builds.
;
; A compiled program is the prepared program (records 0-3, run as ever)
; and record 4: 6502 code that tools/vbcomp.py made of it, in RAM banks
; of its own at $A000. Each statement of the program has a place (its
; token offset in record 1); the code of each place does what the
; interpreter does from there: natively (integer assignments, IF, the
; loops' ends, GOTO), or by handing the statement to the interpreter
; (c_interp), which runs it and goes on at "next" as ever. stmt's first
; instruction (vb.s) is then "jmp c_stmt": a statement the interpreter is
; about to start is looked up, and its native code runs instead.
;
; The rules: native code runs with its bank mapped and the 6502 stack at
; sp0 (between statements); it keeps nothing in zero page across
; statements; its expressions have no side effects before their single
; store, so on anything unusual (an overflow, a division by zero, a loop's
; exit that may pop frames) it gives the statement to the interpreter
; from its start ("bail"), which then does exactly what it always does.
;
; The main RAM part is small (the program's names share main RAM); the
; loader is in overlay 5. MIT licence (LICENSE).

NAT_NRT = 8                     ; the runtime entries (c_rtab), the ABI

.segment "BSS"
c_dp:	.res 2                  ; c_interp's data (its address - 1), its bank
c_contb: .res 1
c_j:	.res 2
c_rb:	.res 1
c_ci:	.res 1                  ; the lookup's cache: 8 places (offset, code as c_farnat takes it)
c_bi:	.res 1
c_cache: .res 32
_vb_ncb: .res 1                 ; the code's banks (0: none, the program is interpreted)
_vb_ncbase: .res 1
_vb_nfirst: .res 16             ; each code bank's first place (offset)
_vn_sb:	.res 1                  ; the loader's source: record 4 at bank, offset, its size;
_vn_so:	.res 2                  ; 1: an application's records (8191 bytes a bank)
_vn_size: .res 2
_vn_ch:	.res 1
_vn_r1:	.res 2                  ; record 1's size (record 4 must have been made for it)
.export _vb_ncb, _vb_ncbase, _vn_sb, _vn_so, _vn_size, _vn_ch, _vn_r1

.segment "CODE"
; the runtime entries the code's banks call (each bank's jump table, and
; kind-1 relocations: tools/vbcomp.py RT_*)
c_rtab:	.word c_interp, c_pro, c_farnat, c_goto, c_lld, c_lst, scount, c_next
.assert (* - c_rtab) = 2 * NAT_NRT, error, "vbnat.s: c_rtab"

; the hook (vb.s stmt): a = the statement's first byte, ip at it, pbank
; mapped. Its native code: the place c_interp's data expects after its
; statement, or the other place it names (ip and pbank as next and the
; interpreter's jumps make them), else the place's offset in the cache or
; its bank's map; none: the interpreter
c_stmt:	ldx ip+1
	cpx #$A0
	jcc @int                ; (main RAM: WAIT EVENTS' stub)
	lda c_dp
	sta p0
	lda c_dp+1
	sta p0+1
	lda c_contb
	sta ram_bank
	ldy #4
	jsr c_same
	bne @alt
	lda p0                  ; its code: after the data
	clc
	adc #12
	sta c_j
	lda p0+1
	adc #0
	sta c_j+1
	jmp c_go
@alt:	ldy #7
	jsr c_same
	bne @look
	ldy #11
	lda (p0),y
	tax
	dey
	lda (p0),y
	jmp c_farst
@look:	MAPP
	jsr ip_to_off           ; n0
	lda n0
	ldx n0+1
	sta r0
	stx r0+1
	eor r0+1                ; the cache's entry: (low ^ high) & 7
	and #7
	asl a
	asl a
	tay
	lda r0
	cmp c_cache,y
	bne @miss
	lda r0+1
	cmp c_cache+1,y
	bne @miss
	lda c_cache+2,y
	ldx c_cache+3,y
	jmp c_farst
@miss:	sty c_ci
	ldy _vb_ncb
@b:	dey
	bmi @nf
	tya
	asl a
	tax
	lda r0
	cmp _vb_nfirst,x
	lda r0+1
	sbc _vb_nfirst+1,x
	bcc @b
	sty c_bi
	tya
	clc
	adc _vb_ncbase
	sta ram_bank
	jsr $A003               ; the bank's lookup: carry set, a/x the code
	bcc @nf
	sta c_j
	stx c_j+1
	ldy c_ci                ; into the cache
	sta c_cache+2,y
	lda r0
	sta c_cache,y
	lda r0+1
	sta c_cache+1,y
	lda c_bi
	asl a
	asl a
	asl a
	asl a
	asl a
	sta c_rb
	txa
	and #$1F
	ora c_rb
	sta c_cache+3,y
	jmp c_go
@nf:	MAPP
@int:	lda (ip)
	jmp stmt_i

; the place at (p0),y (address, bank from the program's first) is ip and
; pbank? (z set)
c_same:	lda (p0),y
	cmp ip
	bne @r
	iny
	lda (p0),y
	cmp ip+1
	bne @r
	iny
	lda (p0),y
	clc
	adc _pbase
	cmp pbank
@r:	rts

; the hook's far word a/x (as c_farnat), then c_go
c_farst:
	sta c_j
	txa
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	clc
	adc _vb_ncbase
	sta ram_bank
	txa
	and #$1F
	ora #$A0
	sta c_j+1
; the hook found the code at c_j (its bank mapped): a stub (jsr c_interp
; through the table's entry 0, $A006) is interpreted at once, as c_interp
; would (ip is its place, next took the count); else the native code,
; whose prologue counts the statement again
c_go:	lda c_j
	sta p0
	lda c_j+1
	sta p0+1
	lda (p0)
	cmp #$20
	bne @nat
	ldy #1
	lda (p0),y
	cmp #$06
	bne @nat
	iny
	lda (p0),y
	cmp #$A0
	bne @nat
	lda ram_bank
	sta c_contb
	lda p0
	clc
	adc #2                  ; (as c_interp: the jsr's last byte)
	sta c_dp
	lda p0+1
	adc #0
	sta c_dp+1
	lda pbank
	sta ram_bank
	lda (ip)
	jmp stmt_i
@nat:	inc scount
	jmp (c_j)

; a/x: code (bits 13-15 of x the bank's number, the rest the address - $A000)
c_farnat:
	sta c_j
	txa
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	clc
	adc _vb_ncbase
	sta ram_bank
	txa
	and #$1F
	ora #$A0
	sta c_j+1
	jmp (c_j)

; jsr c_interp, then 11 bytes: the statement's place (address, bank from
; the program's first), the place after it (its code follows the bytes;
; address 0: none), another place and its code (bits 13-15 the bank). The
; interpreter runs the statement as ever
c_interp:
	pla
	sta c_dp
	sta p0
	pla
	sta c_dp+1
	sta p0+1
	lda ram_bank
	sta c_contb
	ldy #1
	lda (p0),y
	sta ip
	iny
	lda (p0),y
	sta ip+1
	iny
	lda (p0),y
	clc
	adc _pbase
	sta pbank
	sta ram_bank
	dec scount
	bne @go
	jsr slice_over
	bcc @more
	jmp yield               ; (ip at the statement: the next slice starts it)
@more:	lda #32
	sta scount
@go:	lda (ip)
	jmp stmt_i

; a native statement's prologue, when scount has run out: x/y its address,
; a its bank (from the program's first): the slice's time used, a yield
; there (the next slice comes back through the hook)
c_pro:	stx sip
	sty sip+1
	clc
	adc _pbase
	sta sipb
	jsr slice_over
	bcs @y
	lda #32
	sta scount
	rts
@y:	lda sip
	sta ip
	lda sip+1
	sta ip+1
	lda sipb
	sta pbank
	jmp yield

; a/x: an offset in record 1: the interpreter goes on from there (next)
c_goto:	sta n0
	stx n0+1
	jsr off_to_ip
	jmp next

; a local: y its offset in the frame (8 * slot) -> a/x (an integer)
c_lld:	lda ram_bank
	sta c_rb
	lda _sbank
	sta ram_bank
	iny
	lda (fp),y
	tax
	dey
	lda (fp),y
	ldy c_rb
	sty ram_bank
	rts

; a local = a/x (y its offset)
c_lst:	pha
	lda ram_bank
	sta c_rb
	lda _sbank
	sta ram_bank
	pla
	sta (fp),y
	iny
	txa
	sta (fp),y
	lda c_rb
	sta ram_bank
	rts

; NEXT of the FOR at offset a/x, by the NEXT cache (vb.s st_next's fast
; way): a = 0 on at the body, 1 the loop ended (its frame gone), 2 not
; the cache's loop or not an integer one: the interpreter's NEXT
c_next:	ldy nc_ok
	beq @slow
	cmp nc_for
	bne @slow
	cpx nc_for+1
	bne @slow
	lda nc_type
	cmp #TY_I
	bne @slow
	lda nc_cell
	sta p0
	lda nc_cell+1
	sta p0+1
	lda (p0)
	clc
	adc nc_step
	sta n1
	ldy #1
	lda (p0),y
	adc nc_step+1
	bvs @end                ; past the integers: it ends, v stays
	sta n1+1
	bit nc_step+1
	bmi @dn
	lda nc_lim              ; v <= limit
	cmp n1
	lda nc_lim+1
	sbc n1+1
	bvc @c1
	eor #$80
@c1:	bmi @endst
	bra @again
@dn:	lda n1                  ; v >= limit
	cmp nc_lim
	lda n1+1
	sbc nc_lim+1
	bvc @c2
	eor #$80
@c2:	bmi @endst
@again:	lda n1
	sta (p0)
	lda n1+1
	sta (p0),y
	lda #0
	rts
@endst:	lda n1
	sta (p0)
	lda n1+1
	sta (p0),y
@end:	lda bsp
	sec
	sbc #FR_FOR
	sta bsp
	bcs @e1
	dec bsp+1
@e1:	jsr nc_pop
	lda #1
	rts
@slow:	lda #2
	rts

; the program goes (vb_free): its code's banks freed, the hook off
nat_free:
	lda _vb_ncb
	beq @r
	stz _vb_ncb
	lda #$2C                ; (bit abs)
	sta stmt
	lda _vb_ncbase
	jmp BankFree
@r:	rts

; main.c's load: record 4 at _vn_sb/_vn_so (_vn_size bytes): the code
; into banks of its own, made ready (overlay 5)
_vb_nload:
	lda #<nl_load
	ldx #>nl_load
	ldy _vt_ovl5
	jmp bcall
.export _vb_nload

;---------------------------------------------------------------
; overlay 5: the loader
;---------------------------------------------------------------
.segment "OVL5BSS"
nl_hdr:	.res 48                 ; record 4's header (bank 0's $A050)
nl_left: .res 2                 ; bytes still to copy
nl_db:	.res 1                  ; the bank copied to, its offset
nl_do:	.res 2
nl_n:	.res 2
nl_i:	.res 1

.segment "OVERLAY5"
NB_HDR  = $A050                 ; (tools/vbcomp.py)

nl_load:
	lda _vn_size            ; the banks: (size - 1) / 8192 + 1
	ora _vn_size+1
	jeq @r
	lda _vn_size
	cmp #1
	lda _vn_size+1
	sbc #0
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	inc a
	cmp #9
	jcs @r
	sta nl_i
	jsr BankAlloc
	cmp #0
	jeq @r
	sta _vb_ncbase
	sta nl_db
	stz nl_do
	stz nl_do+1
	lda _vn_size
	sta nl_left
	lda _vn_size+1
	sta nl_left+1
	jsr nl_copy
	LoadW r0, NB_HDR        ; the header
	LoadW r1, nl_hdr
	LoadW r2, 48
	lda _vb_ncbase
	sta r3L
	lda ram_bank
	sta r3H
	jsr BankCopy
	ldx #3
@v:	lda nl_hdr,x
	cmp nl_vbnc,x
	jne @bad
	dex
	bpl @v
	lda nl_hdr+4            ; the form
	cmp #1
	bne @bad
	lda nl_hdr+5            ; the runtime entries it uses
	cmp #NAT_NRT + 1
	bcs @bad
	lda nl_hdr+6            ; its banks
	cmp nl_i
	bne @bad
	lda nl_hdr+8            ; record 1's size, as made for
	cmp _vn_r1
	bne @bad
	lda nl_hdr+9
	cmp _vn_r1+1
	bne @bad
	ldx #15
@f:	lda nl_hdr+16,x
	sta _vb_nfirst,x
	dex
	bpl @f
	; each bank's relocations (its own routine at $A000): r0 the cells,
	; r1 the runtime's entries
@p:	dec nl_i
	bmi @ok
	MoveW _cellbase, r0
	LoadW r1, c_rtab
	lda nl_i
	clc
	adc _vb_ncbase
	tay
	lda #<$A000
	ldx #>$A000
	jsr bcall
	bra @p
@ok:	lda nl_hdr+6
	sta _vb_ncb
	LoadW c_dp, NB_HDR - 1  ; (c_interp's places: none, "VBNC" is not a place)
	lda _vb_ncbase
	sta c_contb
	lda #$FF                ; (the cache: none)
	ldx #31
@y:	sta c_cache,x
	dex
	bpl @y
	lda #$4C                ; (jmp abs) the hook on
	sta stmt
@r:	rts
@bad:	lda _vb_ncbase
	jmp BankFree
nl_vbnc: .byte "VBNC"

; nl_left bytes from the source (_vn_sb, _vn_so: 8192 bytes a bank, or
; 8191 for an application's records) to nl_db/nl_do (8192 a bank)
nl_copy:
@l:	lda nl_left
	ora nl_left+1
	jeq @r
	; n = the least of: left, the source bank's rest, the target's
	lda #<8192
	sec
	sbc _vn_so
	sta nl_n
	lda #>8192
	sbc _vn_so+1
	sta nl_n+1
	lda _vn_ch
	beq @1
	lda nl_n                ; (8191)
	bne @d
	dec nl_n+1
@d:	dec nl_n
@1:	lda #<8192
	sec
	sbc nl_do
	tax
	lda #>8192
	sbc nl_do+1
	cmp nl_n+1
	bcc @2
	bne @3
	cpx nl_n
	bcs @3
@2:	stx nl_n
	sta nl_n+1
@3:	lda nl_left+1
	cmp nl_n+1
	bcc @4
	bne @5
	lda nl_left
	cmp nl_n
	bcs @5
@4:	MoveW nl_left, nl_n
@5:	lda _vn_so
	sta r0
	lda _vn_so+1
	ora #$A0
	sta r0+1
	lda nl_do
	sta r1
	lda nl_do+1
	ora #$A0
	sta r1+1
	MoveW nl_n, r2
	lda _vn_sb
	sta r3L
	lda nl_db
	sta r3H
	jsr BankCopy
	; on: the source, the target, what is left
	lda _vn_so
	clc
	adc nl_n
	sta _vn_so
	lda _vn_so+1
	adc nl_n+1
	sta _vn_so+1
	lda _vn_ch
	beq @a1
	lda _vn_so              ; (8191: the bank's last byte unused)
	cmp #<8191
	bne @6
	lda _vn_so+1
	cmp #>8191
	bne @6
	bra @a2
@a1:	lda _vn_so+1            ; (8192)
	cmp #>8192
	bne @6
@a2:	stz _vn_so
	stz _vn_so+1
	inc _vn_sb
@6:	lda nl_do
	clc
	adc nl_n
	sta nl_do
	lda nl_do+1
	adc nl_n+1
	sta nl_do+1
	cmp #>8192
	bcc @7
	stz nl_do
	stz nl_do+1
	inc nl_db
@7:	lda nl_left
	sec
	sbc nl_n
	sta nl_left
	lda nl_left+1
	sbc nl_n+1
	sta nl_left+1
	jmp @l
@r:	rts

.segment "CODE"
