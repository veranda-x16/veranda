; vrnet: a damaged packet asked again (DECISIONS V677; vrnet.h's
; net_resend_on). Its own object, so that only a program that calls
; net_resend_on links it (some 340 bytes of main RAM; in assembly for that:
; the same in C was some 500); vrnet calls it through one vector (net__rshook,
; vrnetcrc.s: 0 without it). MIT licence (see LICENSE).
;
; Without it a packet that comes damaged (its CRC-8 wrong: a byte changed
; on the line) or cut short (bytes lost: the X16's UART FIFO overran, or
; the modem's loop held past vrnet's 3 s) fails its connection: one bad
; packet among the thousands of a long download or a long streamed answer
; ends it. With it the packet is asked for again: ATL<id>, Zimodem's
; doLastPacket (zcommand.ino, 4.0.x; its README: "ATLn: Re-sends the most
; recently sent data packet for connection id n"), which sends the
; connection's last packet as it was, its number and CRC, and no OK after
; it. vrnet sends it as a pull (OP_PULL) once nothing else is under way (a
; cut packet: after the recovery's AT), up to RS_TRIES times; then the
; connection fails as before (NET_EIO).
;
; The packets numbered (ATS45=4, BTYPE_NORMAL_PLUS: "[ id num size crc ]";
; a connection's first is 1, WiFiClientNode's nextPacketNum, a byte that
; wraps): each socket keeps the number of the last packet it took (sock.pn,
; 0: none known), so the packet after it is the one taken, the same one
; again (an ATL's answer to a packet already taken) dropped, another (one
; lost between them) NET_EIO. This also catches what the resend alone
; could not: an XON that a timed-out pull sent again made the modem send a
; second packet after the damaged one, so its "last packet" is that one. A
; modem that sends no numbers (the emulator's, which takes ATS45 and
; ignores it) gets the resend taken as it comes, and a packet for the
; socket between the damaged one and its ATL fails it.
;
; net__rshook(ev) (vrnetp.h), A the event, the answer in A (X 0):
;   RS_SEND    nothing under way: 1, ATL<id> sent (op OP_PULL)
;   RS_TAKE    a good packet for channel pch, its socket open: 1 drop it
;   (a numbered packet two after the last taken, one between missing: it
;   is dropped and the one between asked with ATL0<id>, then this one
;   with ATL<id>: Zimodem keeps a connection's last two packets)
;   NET_EBADCRC, or NET_EIO with pst 2 (fail()'s): 1, pch's packet to be
;              asked again instead of the failure (0: another is being
;              asked already, this one fails)

.export _net_resend_on
.import _net__sk, _net__pch, _net__hn, _net__hv, _net__pst, _net__op
.import _net_stats, _net__profile, _net__rs, _net__fail, _net__cmd_id
.import pushax
.importzp tmp1

NSOCK    = 4                    ; NET_SOCKS
SKSZ     = 16                   ; sizeof (struct sock) (vrnetp.h)
S_ST     = 0
S_ID     = 2
S_PN     = 12
NET_OPEN = 3
NET_EOF  = 5
EBADCRC  = $FB                  ; NET_EBADCRC (-5)
EIO      = $F5                  ; NET_EIO (-11)
RS_TAKE  = 1
RS_SEND  = 2
OP_PULL  = 4
RS_TRIES = 3
RESENDS  = 14                   ; net_stats.resends

.segment "BSS"

rs_k:   .res 1                  ; the socket asked again: its offset in sk ($FF none)
rs_n:   .res 1                  ; times asked
rs_q:   .res 1                  ; its ATL sent
rs_d:   .res 1                  ; 1: the last packet asked (ATL), 2: the one before it (ATL0)

.segment "RODATA"

atl:    .asciiz "ATL"
atl0:   .asciiz "ATL0"
s45:    .asciiz "ATS40=254S45=4S0=0"

.segment "CODE"

_net_resend_on:
	lda #<rs
	sta _net__rs
	lda #>rs
	sta _net__rs+1
	lda #<s45                       ; (the profile's third line: the packets numbered)
	sta _net__profile+4
	lda #>s45
	sta _net__profile+5
	lda #$FF
	sta rs_k
	rts

; pch's socket (open, closing or at its end): X its offset, c clear; c set: none
chan:
	ldx #0
@l:	lda _net__sk+S_ST,x
	cmp #NET_OPEN
	bcc @n
	cmp #NET_EOF+1
	bcs @n
	lda _net__sk+S_ID,x
	cmp _net__pch
	bne @n
	lda _net__sk+S_ID+1,x
	cmp _net__pch+1
	bne @n
	clc
	rts
@n:	txa
	clc
	adc #SKSZ
	tax
	cpx #NSOCK * SKSZ
	bne @l
	sec
	rts

; fail(&sk[X], NET_EIO)
failx:
	txa
	clc
	adc #<_net__sk
	tay
	lda #0
	adc #>_net__sk
	tax
	tya
	jsr pushax
	lda #EIO
	jmp _net__fail

rs:
	cmp #RS_SEND
	bne @n
	jmp send
@n:	pha
	jsr chan
	pla
	bcs no
	cmp #RS_TAKE
	beq take
	cmp #EBADCRC                    ; (a failure: a damaged packet, or one cut short)
	beq @d
	cmp #EIO
	bne no
	ldy _net__pst
	cpy #2
	bne no
@d:	ldy rs_k
	bpl @e
	lda #1                          ; (the last packet: ATL)
	sta rs_d
	bra @s
@e:	cpx rs_k
	bne no                          ; (another is being asked: this one fails)
@s:	stx rs_k                        ; (asked at the next RS_SEND)
	stz rs_q
yes:	lda #1
	ldx #0
	rts
no:	lda #0
	tax
	rts

take:
	lda _net__hn
	cmp #4
	bne @nn
	lda _net__sk+S_PN,x             ; (its number against the last taken: d)
	beq @ok                         ; (none known yet)
	sta tmp1
	lda _net__hv+2
	sec
	sbc tmp1
	beq yes                         ; (d 0: that one again: dropped)
	cmp #1
	beq @ok
	cmp #2
	bne @f                          ; (more than one missing: lost for good)
	ldy rs_k                        ; (d 2: the one between missing, as when the packet after a damaged
	bmi @w                          ;  one came too, or its header was eaten: Zimodem keeps the last two,
	cpx rs_k                        ;  ATL0<id> the one before the last)
	bne @f
@w:	stx rs_k
	lda #2
	sta rs_d
	stz rs_q
	bra yes                         ; (dropped: asked again after the one before it)
@f:	jsr failx
	bra yes
@ok:	lda _net__hv+2
	sta _net__sk+S_PN,x
	cpx rs_k
	bne no
	lda rs_d                        ; (the one asked for: with ATL0, the last is the next to ask)
	dec a
	beq @c
	sta rs_d
	stz rs_q
	stz rs_n
	bra no
@nn:	cpx rs_k                        ; (no numbers: another before the resend fails it)
	bne no
	lda rs_q
	bne @c
	jsr failx
	bra yes
@c:	lda #$FF                        ; (the resend, whole)
	sta rs_k
	stz rs_n
	bra no

send:
	ldx rs_k
	bmi no
	lda _net__pst
	bne no
	lda #$FF
	sta rs_k
	lda _net__sk+S_ST,x
	cmp #NET_OPEN
	beq @o
	cmp #NET_EOF
	bne @z
@o:	inc rs_n
	lda rs_n
	cmp #RS_TRIES + 1
	bcs @g
	stx rs_k
	lda #1
	sta rs_q
	inc _net_stats+RESENDS
	bne @i
	inc _net_stats+RESENDS+1
@i:	lda _net__sk+S_ID+1,x           ; cmd_id("ATL", its id, 0): as a pull
	pha
	lda _net__sk+S_ID,x
	pha
	lda #<atl
	ldx #>atl
	ldy rs_d                        ; (2: "ATL0<id>", the one before the last)
	cpy #2
	bne @a
	lda #<atl0
	ldx #>atl0
@a:	jsr pushax
	pla
	sta tmp1
	plx
	lda tmp1
	jsr pushax
	lda #0
	jsr _net__cmd_id
	lda #OP_PULL
	sta _net__op
	jmp yes
@g:	jsr failx                       ; (asked RS_TRIES times)
@z:	stz rs_n
	jmp no
