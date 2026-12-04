; tests/audio/robotdas.s -- gate robot's desk accessory's Return (with
; robotda.c): intFirstVector (V41: DoDlgBox keeps and clears the GEOS
; vectors, not this one) types a Return every 32 interrupts while it is on,
; so the OK box gets its key once it is open; c clear: the interrupt goes on
.export _ret_on, _ret_off
intFirstVector = $0578
.segment "CODE"
_ret_on:
	php
	sei
	lda #<Irq
	sta intFirstVector
	lda #>Irq
	sta intFirstVector+1
	plp
	rts
_ret_off:
	php
	sei
	stz intFirstVector+1
	stz intFirstVector
	plp
	rts
Irq:	inc cnt
	lda cnt
	and #31
	bne @r
	lda #13
	jsr $FEC3               ; (the ROM's kbdbuf_put)
@r:	clc
	rts
.segment "BSS"
cnt:	.res 1
