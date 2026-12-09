; vrnet's CRC-8 (Dallas/Maxim, vrnet.c's table) over a packet's payload,
; in assembly (DECISIONS V210: every byte of a download goes through it;
; the C loop took some 60 cycles a byte, this one some 17). MIT licence
; (see LICENSE).
;
;   unsigned char __fastcall__ net_crc8(unsigned char n)
;       over STAGE's first n bytes ($A100) with the table CRCTAB ($A000),
;       vrnet's bank mapped (its step); 0 for none

.export _net_crc8
.importzp tmp1

CRCTAB = $A000
STAGE  = $A100

.segment "CODE"

_net_crc8:
	sta tmp1
	tay
	beq @r                  ; (A 0)
	lda #0
	ldy #0
@l:	eor STAGE,y
	tax
	lda CRCTAB,x
	iny
	cpy tmp1
	bne @l
@r:	ldx #0
	rts

; (V677) vrresend.s's one entry, through a vector (a call through a C
; function pointer costs cc65 some 30 bytes a place):
;   unsigned char __fastcall__ net__rshook(signed char ev)
; jumps to net__rs: vrresend.s's handler once net_resend_on has set it,
; else 0 (nothing taken: the socket fails, the packet is kept, no ATL)

.export _net__rshook, _net__rs

.segment "DATA"

_net__rs:
	.word rs_none

.segment "CODE"

_net__rshook:
	jmp (_net__rs)
rs_none:
	lda #0
	tax
	rts
