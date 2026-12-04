; Veranda Web: pictures made by the modem (overlay 3, beside inflate;
; DECISIONS V410-V414). With the optional Veranda Zimodem firmware on the
; Wi-Fi card (veranda-zimodem: Zimodem and AT+VPIC), the ESP32 fetches a
; picture itself, decodes it (GIF, JPEG baseline and progressive, PNG with
; Adam7, BMP), makes it the size shown, gives it 15 colours and sends its
; 4 bpp tiles: here they go straight into VRAM and its colours into its
; palette row, with no decoding on the X16. (In assembly: the same in C
; was 1.5 KB, more than the overlays have.)
;
; Asked once (the first picture): AT+VPIC"?:0" (vrnet's net_opencmd, the
; SDK's vrnetcmd.c, in overlay 15), whose connection's data is "VPIC 1.0
; ..."; Zimodem itself says ERROR, and every picture then is the X16's
; (pic.c's decoders), as is every one when Settings says "Pictures made by
; the modem: Off" (set_mpic).
;
; A picture: AT+VPIC"368,0,912,15,T4,FFF,R:<n>" (the view's
; "624,408,912,15,T4,FFF,S"), the n bytes of its address (hurl) written,
; then the reply read (the firmware's src/vpic/vpic.h): its 62-byte header
; (the sizes, the 15 colours), its tiles a tile row at a time to the tiles
; pic.c gave it (MTROW), its CRC-32 checked. A status, the HTTP status or
; the tiles' limit, ends it as the X16's would; any other failure (the
; modem's memory, a damaged reply, a lost connection, the CRC, 45 s of
; nothing) gives the picture back to the X16's decoders (MP_FAIL).
;
;   mp_open(view)    1: under way (pic.c's MS_MODEM), 0: the X16's
;   mp_step()        a step: MP_* (web.h; MP_HEAD, MP_BIG: x the kind; then
;                    pw x ph shown at pow_ x poh, fout the file's bytes;
;                    MP_MISS: fout the server's status)
;   mp_tiles(row)    (after MP_HEAD) its colours to palette row row, its
;                    tiles from here on to MTROW's
;   mp_halt()        stopped, the connection closed
;   mp_canv(a)       (V473) a = 1 the canvas on (the 320 x 240 mode, menus
;                    off), 2 its picture zeroed (Alt+Tab), 0 the 640 x 480
;                    mode again (ui.c's ui_again draws the rest)
;
; (V470-V474) VPIC 1.1 (its answer "VPIC 1.1 ..." or later: mp_have 4):
; a page's picture is asked with its palette rows after the fit
; ("...,R,n": n mp_open's a, 1-9), its reply's form 2 has the other
; palettes (to rows row + 1 on) and each tile's palette (to PTAB, VRAM
; $1EC00 + its tile) before the tiles; the full view is asked
; "320,240,0,236,T8,FFF,S,223" (MP_HEAD8: pic.c puts the canvas on, then
; mp_tiles): its colours to entries 16 and 21 on, its 76,800 pixels to
; the canvas ($02800). 1.0 is asked as before and its replies read as
; before. The reply's parts after its header go to VRAM a segment at a
; time (nseg: an address, a length).
;
; The reply's bytes come into ob (main RAM: the tokenizer's, which nothing
; uses while pictures come); the header and the tile rows' table are in
; inflate's tables ($B400: nothing inflates while the modem makes a
; picture). MIT licence (see LICENSE).

	.setcpu "65C02"
	.macpack longbranch
	.export _mp_open, _mp_halt, _mp_tiles, _mp_step, _mp_have, _mp_canv, _p_rows
	.import _net_sock, _net_avail, _net_read, _net_write, _net_close, _ser_now
	.import _crc_start, _crc_add, _crc_end, _crcv
	.import _pw, _ph, _pow_, _poh, _fout, _set_mpic, _net_on, _hurl, _ob, _line
	.import _bcall, _bcall2, _bc_bank, _bc_fn, _bOv15, _net_opencmd, _p_rts
	.import _pview, _crcbank, _bOv3, _pnp, _RW, _v_top, _row_get
	.import pusha, pushax
	.importzp sreg, ptr1

VAL   = $9F20
VAM   = $9F21
VAH   = $9F22
VD0   = $9F23
VCTRL = $9F25
HDR   = $B400                   ; (62) the reply's header
MTROW = $B440                   ; (128) pic.c's tiles_ready: each tile row's first tile
QBUF  = _line + 140             ; the question, in main RAM (vrnet copies it)

MP_RUN    = 0
MP_HEAD   = 1
MP_DONE   = 2
MP_MISS   = 3
MP_NOTPIC = 4
MP_BIG    = 5
MP_FAIL   = 6
MP_HEAD8  = 7
NET_EOF    = 5
NET_FAILED = 6
r0         = $02
r1         = $04
mouseOn    = $30
SetVideoMode = $8A48
ColorRect  = $8A96
BankCopy   = $8A81
r2         = $06
r3         = $08
QP         = $B4C0              ; (p_rows: a table entry, 26 bytes; inflate's tables, idle then)
HOLD       = $B4E0              ;   (rows 0-10 held by a picture shown)
SHOWN      = 51
appBank    = $0573

.segment "OVL3BSS"
_mp_have: .res 1                ; the firmware: 0 not asked yet, 2 it answers (1.0), 3 it does not, 4 1.1 or later
mst:	.res 1                  ; 0 idle (no socket), 1 the question, 2 the header, 3 the segments, 4 the CRC
msk:	.res 1

; (V474) the rest only while a picture is asked or made (and p_rows): in
; inflate's tables after the header and the tile rows' table, as they
mview   = $B4F0
mrows   = $B4F1                 ; (1.1) a page's picture's palette rows, 1-9
mapp    = $B4F2                 ; (1.1) the digit put after the question (0 none)
mrow    = $B4F3                 ; its first palette row
ph      = $B4F4                 ; the segments' part: 0 the palettes, 1 the tiles' palettes, 2 the tiles, 4-6 T8's
mi      = $B4F5
sa      = $B4F6                 ; (3) a segment's VRAM address
sl      = $B4F9                 ; (3)   its bytes left
mhn     = $B4FC
mth     = $B4FD
kk      = $B4FE
uleft   = $B500                 ; (2)
upos    = $B502
mt0     = $B504
rowb    = $B506
olen    = $B508
rbuf    = $B50A
nn      = $B50C
mcrc    = $B50E                 ; (4)

.segment "OVL3RO"
qask:	.byte "+VPIC", $22, "?", 0
qpage:	.byte "+VPIC", $22, "368,512,912,15,T4,FFF,R", 0   ; (V468: 512 high at most: 64 tile rows)
qview:	.byte "+VPIC", $22, "624,408,912,15,T4,FFF,S", 0
qview8:	.byte "+VPIC", $22, "320,240,0,236,T8,FFF,S,223", 0      ; (V473: the canvas, 236 colours)
vpic1:	.byte "VPIC 1."

.segment "OVERLAY3"

; the connection closed (when there is one)
shut:	lda mst
	beq @x
	stz mst
	lda msk
	jmp _net_close
@x:	rts

; the question at a/x (OVL3RO) with olen: copied to QBUF, the socket
; opened (vrnetcmd.c's net_opencmd, overlay 15): a = 1, else 0 (mst 0)
opencmd:
	sta ptr1
	stx ptr1+1
	ldy #$FF
@c:	iny
	lda (ptr1),y
	sta QBUF,y
	bne @c
	lda mapp                ; (1.1) ",n" after the fit
	beq @d
	sta QBUF+1,y
	lda #','
	sta QBUF,y
	lda #0
	sta QBUF+2,y
@d:	stz mhn
	jsr _ser_now
	sta mt0
	stx mt0+1
	lda _bOv15
	sta _bc_bank
	lda #<_net_opencmd
	sta _bc_fn
	lda #>_net_opencmd
	sta _bc_fn+1
	lda #<QBUF
	ldx #>QBUF
	jsr pushax
	lda olen
	ldx olen+1
	jsr _bcall2
	sta msk
	ldx #0
	tay
	bmi @no
	lda #1
	rts
@no:	stz mst
	txa
	rts

; the picture's question (mst 2), its address's length in uleft
mq:	lda #2
	sta mst
	stz upos
	stz upos+1
	jsr _crc_start
	ldx #3
@k:	lda _crcv,x
	sta mcrc,x
	dex
	bpl @k
	lda #<_hurl
	sta ptr1
	lda #>_hurl
	sta ptr1+1
	stz uleft
	stz uleft+1
@s:	lda (ptr1)
	beq @e
	inc uleft
	bne @t
	inc uleft+1
@t:	inc ptr1
	bne @s
	inc ptr1+1
	bra @s
@e:	lda uleft
	sta olen
	lda uleft+1
	sta olen+1
	stz mapp
	ldx _mp_have
	lda mview
	beq @p
	cpx #4
	beq @v8
	lda #<qview
	ldx #>qview
	jmp opencmd
@v8:	lda #<qview8
	ldx #>qview8
	jmp opencmd
@p:	cpx #4
	bne @p1
	lda mrows
	ora #'0'
	sta mapp
@p1:	lda #<qpage
	ldx #>qpage
	jmp opencmd

; (pic.c's fetch) the picture at hurl by the modem: 1 under way, 0 the X16's
_mp_open:
	tax
	and #$0F
	sta mrows
	txa
	and #$80
	sta mview
	stz mapp
	lda _set_mpic
	bne @no
	lda _net_on
	beq @no
	lda _mp_have
	cmp #3
	beq @no
	tax
	jne mq
	lda #1
	sta mst
	stz olen
	stz olen+1
	lda #<qask
	ldx #>qask
	jmp opencmd
@no:	lda #0
	tax
	rts

_mp_halt = shut

; (pic.c, at MP_HEAD) its colours to palette row a, its tiles next
_mp_tiles:
	sta mrow
	stz mi
	stz sl
	stz sl+1
	stz sl+2
	lda #3
	sta mst
	lda #4                  ; (T8: its colours first)
	sta ph
	lda HDR+30
	cmp #8
	beq @x
	stz ph
	lda mrow
	jsr palrow
	ldy #32
@p:	lda HDR,y
	sta VD0
	iny
	cpy #62
	bne @p
@x:	rts

.segment "OVL3HJ"                 ; (V474: $BB00, the other page they leave)

; sa: palette row a's entry 1 ($1FA02 + 32 a); VERA's port 0 there
palrow:	tay
	asl a
	asl a
	asl a
	asl a
	asl a
	ora #2
	sta sa
	tya
	lsr a
	lsr a
	lsr a
	clc
	adc #$FA
	sta sa+1
	lda #1
	sta sa+2
vset:	lda VCTRL
	and #$FE
	sta VCTRL
	lda sa
	sta VAL
	lda sa+1
	sta VAM
	lda sa+2
	ora #$10
	sta VAH
	rts

; (V471, pic.c's fetch) p_rows(i): the palette rows picture i may ask the
; modem's 1.1 for: the longest run of rows (2-10) not held by a picture
; near the page shown (next()'s window: from a screen above it to two
; below; the others' are given back when there is no room: pic.c's
; alloc_), shared by the pictures there still waiting for theirs (i too);
; at least 1 (a picture alone: all 9)
_p_rows:
	stz uleft               ; (the pictures waiting; uleft, mi, sa, sl: idle between pictures)
	clc                     ; (sa: the window's end)
	lda _v_top
	adc #3 * SHOWN
	sta sa
	lda _v_top+1
	adc #0
	sta sa+1
	ldx #10
@c:	stz HOLD,x
	dex
	bpl @c
	stz mi
@l:	lda mi
	cmp _pnp
	bcs @done
	jsr qget
	lda _RW                 ; in the window: its top below its end ...
	cmp sa
	lda _RW+1
	sbc sa+1
	bcs @nx
	lda _RW+11              ; ... and v_top below its top + its height + a screen
	clc
	adc #SHOWN
	adc _RW
	sta sl
	lda _RW+1
	adc #0
	sta sl+1
	lda _v_top
	cmp sl
	lda _v_top+1
	sbc sl+1
	bcs @nx
	ldx QP+23               ; its rows held
	beq @w
	ldy QP+24
	bne @m
	iny
@m:	lda #1
@mk:	sta HOLD,x
	inx
	dey
	bne @mk
@w:	lda QP+16               ; waiting
	bne @nx
	inc uleft
@nx:	inc mi
	bra @l
@done:	ldx #2                  ; the longest run free
	ldy #0
	stz mi
@r:	lda HOLD,x
	beq @z
	ldy #$FF
@z:	iny
	cpy mi
	bcc @rn
	sty mi
@rn:	inx
	cpx #11
	bne @r
	lda uleft
	bne @u
	inc uleft
@u:	lda mi                  ; / the pictures waiting
	ldy #0
	sec
@d:	cmp uleft
	bcc @dd
	sbc uleft
	iny
	bra @d
@dd:	tya
	bne @x
	lda #1
@x:	ldx #0
	rts

	.assert * <= $BC00, lderror, "mpic.s: OVL3HJ runs into inflate.s's ring ($BC00)"

.segment "OVL3HI"                 ; (V474: $B900, a page inflate.s's tables leave alone)

; the next segment (from ph, mi): sa, sl; c set: none left (the CRC next)
nseg:	lda ph
	bne @n1
	ldx mi                  ; 0: the other palettes (form 2's palettes used, HDR+17)
	inx
	cpx HDR+17
	bcs @nx
	stx mi
	txa
	clc
	adc mrow
	jsr palrow
	lda #30
	jmp @l8
@nx:	inc ph
	stz mi
	bra nseg
@end:	sec
	rts
@n1:	cmp #1
	bne @n2
	lda HDR+2               ; 1: each tile's palette (form 2), a tile row each
	cmp #2
	bne @nx
	jsr @trow
	bcs @nx
	lda _line               ; (the tile row's first tile)
	sta sa
	lda _line+1
	adc #$EC                ; ($1EC00 + t: PTAB)
	sta sa+1
	lda HDR+14
	bra @l8
@n2:	cmp #2
	bne @n4
	jsr @trow               ; 2: the tiles, a tile row each ($13000 + 32 t)
	bcs @end
	lda _line
	ldx #5
@sh:	asl a
	rol _line+1
	dex
	bne @sh
	sta sa
	lda _line+1
	adc #$30
	sta sa+1
	lda rowb
	sta sl
	lda rowb+1
	sta sl+1
	clc
	rts
@n4:	cmp #4
	bne @n5
	lda #$20                ; 4: T8's colour 0 at entry 16 ($1FA20)
	sta sa
	lda #2
	bra @c8
@n5:	cmp #5
	bne @n6
	lda #$2A                ; 5: its colours 1 on at entry 21 ($1FA2A)
	sta sa
	lda HDR+16
	dea
	asl a
	rol sl+1
@c8:	ldx #$FA
	stx sa+1
	ldx #1
	stx sa+2
	inc ph
@l8:	sta sl
	clc
	rts
@n6:	cmp #6
	jne @end
	inc ph                  ; 6: its 320 x 240 pixels at the canvas ($02800)
	stz sa
	lda #$28
	sta sa+1
	stz sa+2
	lda #<76800
	sta sl
	lda #>76800
	sta sl+1
	lda #^76800
	sta sl+2
	clc
	rts
; tile row mi's first tile into _line (mi + 1; c set: none left)
@trow:	lda mi
	cmp mth
	bcs @tx
	inc mi
	asl a
	tay
	lda MTROW,y
	sta _line
	lda MTROW+1,y
	sta _line+1
	lda #1
	sta sa+2
	clc
@tx:	rts

	.assert * <= $BA00, lderror, "mpic.s: OVL3HI runs into inflate.s's distance lengths ($BA00)"

.segment "OVERLAY3"

; (V473) a = 1: the canvas on (the 320 x 240 mode; no menus meanwhile;
; pview's PV_CANV); while it is on, 2: its picture zeroed (CANV_TIDY:
; Alt+Tab packs small), 0: the 640 x 480 mode again (1: it was on, pic.c
; then has ui.c's ui_again draw the screen; 0: it was not)
_mp_canv:
	tax
	dex
	beq @on1
	bit _pview
	bmi @was
	lda #0
	tax
	rts
@was:	tax
	bne @tidy
	lda #0                  ; (MODE_640x480)
	jsr SetVideoMode
	lda _pview
	and #$7F
	sta _pview
	lda #1
	ldx #0
	rts
@on1:	lda mouseOn
	and #<~$40
	sta mouseOn
	lda #2                  ; (MODE_320x240)
	jsr SetVideoMode
	lda _pview
	ora #$80
	sta _pview
	ldx #0
	bra @on
@tidy:	ldx #1
@on:	lda #<_p_rts            ; (its covers: none, the menus being off)
	sta r0
	lda #>_p_rts
	sta r0+1
	lda #<_line
	sta r1
	lda #>_line
	sta r1+1
	lda #$FC
	jmp ColorRect

; table entry a (or mi) to QP (BankCopy from crcbank's $AC00 + 26 a), its row to RW
qget:	ldx #$AC
	stx r0+1
	tay
	lda #0
	cpy #0
	beq @g
@a:	clc
	adc #26
	bcc @b
	inc r0+1
@b:	dey
	bne @a
@g:	sta r0
	lda #<QP
	sta r1
	lda #>QP
	sta r1+1
	lda #26
	sta r2
	stz r2+1
	lda _crcbank
	sta r3
	lda _bOv3
	sta r3+1
	jsr BankCopy
	lda QP
	ldx QP+1
	jsr pushax
	lda #<_RW
	ldx #>_RW
	jmp _row_get

; up to a/x bytes from the socket into rbuf: nn (the count, or < 0)
rd:	pha
	phx
	lda msk
	jsr pusha
	lda rbuf
	ldx rbuf+1
	jsr pushax
	plx
	pla
	jsr _net_read
	sta nn
	stx nn+1
	rts

; (after rd into ob) the bytes into the CRC, mt0 now: c set, or clear (none)
got:	lda nn+1
	bmi @no
	ora nn
	beq @no
	jsr _ser_now
	sta mt0
	stx mt0+1
	ldx #3
@k:	lda mcrc,x
	sta _crcv,x
	dex
	bpl @k
	lda #<_ob
	ldx #>_ob
	jsr pushax
	lda nn
	ldx nn+1
	jsr _crc_add
	ldx #3
@m:	lda _crcv,x
	sta mcrc,x
	dex
	bpl @m
	sec
	rts
@no:	clc
	rts

rbob:	lda #<_ob
	sta rbuf
	lda #>_ob
	sta rbuf+1
	rts

fail:	jsr shut
retf:	lda #MP_FAIL
	ldx #0
	rts
run:	lda #MP_RUN
	tax
	rts

; a step
_mp_step:
	lda mst
	jeq retf
	lda msk
	jsr _net_sock
	cmp #NET_FAILED
	beq @dead
	cmp #NET_EOF
	bne @live
	lda msk
	jsr _net_avail
	stx ptr1
	ora ptr1
	beq @dead
@live:	jsr _ser_now
	sec
	sbc mt0
	txa
	sbc mt0+1
	cmp #>2700              ; (45 s with nothing: 2,700 frames, to a page)
	bcc @t
@dead:	lda mst
	cmp #1
	jne fail
	lda #3                  ; (ERROR: Zimodem itself)
	sta _mp_have
	jmp fail
@t:	lda mst
	cmp #1
	bne @url
	; the question's answer: "VPIC 1.0 ..."
	clc
	lda #<_ob
	adc mhn
	sta rbuf
	lda #>_ob
	adc #0
	sta rbuf+1
	sec
	lda #40
	sbc mhn
	ldx #0
	jsr rd
	lda nn+1
	bmi @q
	lda nn
	clc
	adc mhn
	sta mhn
@q:	lda mhn
	cmp #9
	jcc run
	jsr shut
	ldy #6
@cmp:	lda _ob,y
	cmp vpic1,y
	bne @nv
	dey
	bpl @cmp
	lda #2                  ; "VPIC 1.0": 2; (V470) "VPIC 1.1" or later: 4
	ldx _ob+7
	cpx #'1'
	bcc @v0
	lda #4
@v0:	sta _mp_have
	jsr mq
	tax
	jeq retf
	jmp run
@nv:	lda #3
	sta _mp_have
	jmp retf
@url:	lda uleft               ; its address
	ora uleft+1
	beq @hdr
	lda msk
	jsr pusha
	clc
	lda #<_hurl
	adc upos
	tay
	lda #>_hurl
	adc upos+1
	tax
	tya
	jsr pushax
	lda uleft
	ldx uleft+1
	jsr _net_write
	cpx #$80
	jcs run
	sta nn
	clc
	adc upos
	sta upos
	txa
	adc upos+1
	sta upos+1
	sec
	lda uleft
	sbc nn
	sta uleft
	lda uleft+1
	stx nn+1
	sbc nn+1
	sta uleft+1
	jmp run
@hdr:	lda mst
	cmp #2
	beq @h
	jmp tiles
@h:	jsr rbob                ; the header
	sec
	lda #62
	sbc mhn
	ldx #0
	jsr rd
	jsr got
	bcs @h2
	jmp run
@h2:	ldx mhn
	ldy #0
@cp:	lda _ob,y
	sta HDR,x
	inx
	iny
	cpy nn
	bne @cp
	stx mhn
	cpx #62
	bcs @h3
	jmp run
@h3:	lda HDR
	cmp #'V'
	bne @bad
	lda HDR+1
	cmp #'P'
	bne @bad
	lda HDR+2
	cmp #1
	beq @h4
	cmp #2                  ; (1.1's form 2)
	beq @h4
@bad:	jmp fail
@h4:	ldx #1
@w:	lda HDR+6,x
	sta _pw,x
	lda HDR+8,x
	sta _ph,x
	lda HDR+10,x
	sta _pow_,x
	lda HDR+12,x
	sta _poh,x
	dex
	bpl @w
	ldx #3
@f:	lda HDR+20,x
	sta _fout,x
	dex
	bpl @f
	lda HDR+15
	sta mth
	lda HDR+14
	stz rowb+1
	ldx #5
@r:	asl a
	rol rowb+1
	dex
	bne @r
	sta rowb
	lda HDR+3
	beq @ok
	pha
	jsr shut
	pla
	cmp #1
	bne @s4
	lda HDR+18              ; (the server's status: as the X16's)
	sta _fout
	lda HDR+19
	sta _fout+1
	stz _fout+2
	stz _fout+3
	lda #MP_MISS
	ldx #0
	rts
@s4:	ldx #1                  ; (V468) the modem's word, exactly: x pic.c's why
	cmp #4                  ;   4 not a picture: 1
	beq @np
	ldx #2                  ;   6 damaged: 2
	cmp #6
	beq @np
	ldx #4                  ;   5 a kind not decoded (arithmetic, lossless, 12-bit, CMYK JPEG; RLE BMP): 4
	cmp #5
	beq @np
	ldx #5                  ;   9 over 16,384 pixels: 5
	cmp #9
	beq @np
	cmp #3                  ;   3 the file over 96 KB, 8 more tiles than 912: too large (the full view)
	beq @big
	cmp #8
	beq @big
	jmp retf
@np:	lda #MP_NOTPIC
	rts
@big:	ldx HDR+4               ; (its kind, as MP_HEAD's)
	cpx #5
	bcc @bk
	ldx #0
@bk:	lda #MP_BIG
	rts
@ok:	lda HDR+30
	cmp #8
	bne @t4
	lda #1                  ; (V473: T8, the view's: the canvas on, its colours and pixels next)
	jsr _mp_canv
	lda #0
	jsr _mp_tiles
	jmp run
@t4:	lda rowb
	ora rowb+1
	jeq fail
	lda mth
	jeq fail
	cmp #65
	jcs fail
	ldx HDR+4
	cpx #5
	bcc @k
	ldx #0
@k:	stx kk                  ; (V471: x its kind | its palettes << 4: 1.0's 1)
	lda #$10
	ldy HDR+2
	cpy #2
	bcc @k1
	lda HDR+17
	asl a
	asl a
	asl a
	asl a
@k1:	ora kk
	tax
	lda #MP_HEAD
	rts

tiles:	lda #4
	sta kk
@next:	lda mst
	cmp #3
	beq @t
	jmp crc
@t:	lda sl                  ; the segment's bytes, 256 at most a read, to VRAM at sa
	ora sl+1
	ora sl+2
	bne @s
	jsr nseg
	bcc @t
	lda #4                  ; (all in: the CRC)
	sta mst
	stz mhn
	jmp crc
@s:	lda sl+1
	ora sl+2
	beq @n
	lda #0                  ; (256)
	ldx #1
	bra @rd
@n:	lda sl
	ldx #0
@rd:	pha
	jsr rbob
	pla
	jsr rd
	jsr got
	bcs @v
	jmp run
@v:	jsr vset
	ldy #0
@wr:	lda _ob,y
	sta VD0
	iny
	cpy nn
	bne @wr
	clc
	lda sa
	adc nn
	sta sa
	lda sa+1
	adc nn+1
	sta sa+1
	bcc @a
	inc sa+2
@a:	sec
	lda sl
	sbc nn
	sta sl
	lda sl+1
	sbc nn+1
	sta sl+1
	bcs @b
	dec sl+2
@b:	dec kk
	jne @next
	jmp run

crc:	cmp #4                  ; its CRC-32
	beq @c
	jmp run
@c:	clc
	lda #<(_ob + 64)
	adc mhn
	sta rbuf
	lda #>(_ob + 64)
	adc #0
	sta rbuf+1
	sec
	lda #4
	sbc mhn
	ldx #0
	jsr rd
	lda nn+1
	bmi @q
	lda nn
	clc
	adc mhn
	sta mhn
@q:	lda mhn
	cmp #4
	bcs @e
	jmp run
@e:	ldx #3
@k:	lda mcrc,x
	sta _crcv,x
	dex
	bpl @k
	jsr _crc_end
	cmp _ob+64
	bne @bad
	cpx _ob+65
	bne @bad
	lda sreg
	cmp _ob+66
	bne @bad
	lda sreg+1
	cmp _ob+67
	bne @bad
	jsr shut
	lda #MP_DONE
	ldx #0
	rts
@bad:	jmp fail
