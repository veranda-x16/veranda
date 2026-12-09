; Veranda Asm: core.c's get_raw in 65C02 code (DECISIONS V750), the X16's
; (the PC's build uses the C in core.c). A line of the input on top of
; the stack (struct in: kind 0, bank 1, file 2, ifd 3, addr 4-5, line
; 6-7) from the text pool's banks into buf (at most 255 characters and
; a 0): LF, CR or CR LF ends it, a 0 ends the input (0 returned, the
; line empty); the caller's RAM bank put back.
;
;   unsigned char __fastcall__ get_raw(char *buf);
;
; MIT licence (see LICENSE).

.export _get_raw
.import _top
.importzp ptr1, ptr2, ptr3, tmp2, tmp3

RAM_BANK = $00

.segment "CODE"

_get_raw:
	sta ptr2                ; buf
	stx ptr2+1
	lda _top
	sta ptr3
	lda _top+1
	sta ptr3+1
	lda RAM_BANK
	sta tmp3                ; the caller's bank
	ldy #1
	lda (ptr3),y
	sta tmp2                ; the pool's bank
	sta RAM_BANK
	ldy #4
	lda (ptr3),y
	sta ptr1                ; its address
	iny
	lda (ptr3),y
	sta ptr1+1
	ldy #0                  ; the characters so far
@next:	lda ptr1+1
	cmp #$C0
	bne @in
	jsr bank_on
@in:	lda (ptr1)
	beq @zero
	inc ptr1
	bne :+
	inc ptr1+1
:	cmp #10
	beq @end
	cmp #13
	beq @cr
	cpy #255
	beq @next
	sta (ptr2),y
	iny
	bra @next

@cr:	lda ptr1+1              ; CR LF: the LF too
	cmp #$C0
	bne :+
	jsr bank_on
:	lda (ptr1)
	cmp #10
	bne @end
	inc ptr1
	bne @end
	inc ptr1+1
	bra @end

@zero:	cpy #0
	bne @end
	jsr store               ; the input's end
	lda #0
	tax
	rts

@end:	lda #0
	sta (ptr2),y
	jsr store
	ldy #6                  ; ++top->line
	lda (ptr3),y
	inc a
	sta (ptr3),y
	bne :+
	iny
	lda (ptr3),y
	inc a
	sta (ptr3),y
:	lda #1
	ldx #0
	rts

; the next bank, from $A000
bank_on:
	inc tmp2
	lda tmp2
	sta RAM_BANK
	lda #$A0
	sta ptr1+1
	stz ptr1
	rts

; the address and bank back into top; the caller's bank mapped
store:	ldy #4
	lda ptr1
	sta (ptr3),y
	iny
	lda ptr1+1
	sta (ptr3),y
	ldy #1
	lda tmp2
	sta (ptr3),y
	lda tmp3
	sta RAM_BANK
	rts
