; Veranda Pictures (DECISIONS V310, V320): the assembly.
;
;   the sink      the shared decoders' (pixsink.h): each output pixel as
;                 RGB565 (little-endian) into orow, each output row
;                 (ps_oy) into the picture's store: rowbank, rowlo, rowhi
;   hist_run      the histogram of the store's picture (bank hbank: 4,096
;                 cells of 12 bits, counts lo at $A000, hi at $B000,
;                 stopping at $FFFF), and while it may matter the RGB565
;                 colours seen (a bit each in bank lbank): ndist of them,
;                 collide set when two fall in one cell (V320: a pixel
;                 the colour of the one before passed over; the count's
;                 cell incremented in place by patched pages)
;   box_scan      a box's (bx: r0 r1 g0 g1 b0 b1) counts by red, green and
;                 blue (24 bits: mlo, mmid, mhi; 16 each)
;   map_near      the map (bank qbank, $A000): each cell the nearest palette
;                 colour's entry (quant.c's seeds; the queue in bank hbank)
;   dither_run    the picture from the store onto the canvas through the
;                 map: 0 error diffusion (Floyd-Steinberg, serpentine,
;                 the errors' rows in bank qbank from $B000), 1 ordered
;                 4 x 4, 2 none. (V320) A row read back as two planes
;                 (fromrow: the pixels' low bytes, then their high ones);
;                 the diffusion's loop one body for both directions (iny
;                 or dey patched in), its reads and writes absolute,y at
;                 patched sites (the planes, the errors' rows a plane a
;                 channel, cur and nxt), the weights by the difference's
;                 sign (TP, TN: no clamp), nxt written for every pixel as
;                 3/16 e + pp, pp = 5/16 e + qq, qq = 1/16 e (the model's
;                 sums, in another order)
;   canvas_fill, canvas_rect, bars_keep, bars_back: canvas bytes
;
; MIT licence (see LICENSE).

.setcpu "65C02"

.export _gif_pr, _gif_pg, _gif_pb    ; (V324) GIF's palette while it opens: the palette's 8-bit colours' room
.export _ps_rowgo, _ps_px, _ps_row
.export _hist_run, _box_scan, _map_near, _dither_run, _canvas_fill, _canvas_rect, _bars_keep, _bars_back
.export _orow, _rowbank, _rowlo, _rowhi, _pq_w, _pq_h, _pq_addr
.import _hbank, _qbank, _lbank
.export _ndist, _collide, _dmax, _bx, _mlo, _mmid, _mhi, _nseed, _seed_e, _seed_h, _seed_l
.export _t_r8, _t_gh, _t_gl, _t_b8, _t_q, _t_q16, _pr8, _pg8, _pb8, _cr
.import _ps_r, _ps_g, _ps_b, _ps_oy, _pow_
.import clip_go, clip_px, inrow, _pc_on, _pc_w     ; (V451: sinks.s's, the window)

RAM_BANK  = $00
VERA_LO   = $9F20
VERA_MID  = $9F21
VERA_HI   = $9F22
VERA_D0   = $9F23
VERA_CTRL = $9F25
CANVAS    = $02800
; orow as two planes while a row is read back (fromrow): the pixels' low
; bytes, then their high bytes
OLO       = _orow
OHI       = _orow + 320
; (bank qbank) the errors' rows, a plane a channel: rows A and B by turns
; (cur, nxt), 336 bytes each (a row's i = x + 1 from 0 to w + 1)
EAR       = $B000
EAG       = $B150
EAB       = $B2A0
EBR       = $B3F0
EBG       = $B540
EBB       = $B690
; (bank qbank, main.c's q_tables) the diffusion's weights by the
; difference d = v - the entry's colour: TPw[d] for d 0-255 (the error
; min(d, 120)), TNw[d + 256] for d -255..-1 (max(d, -120)); each
; (w e + 8) >> 4
TP7       = $B800
TP5       = $B900
TP3       = $BA00
TP1       = $BB00
TN7       = $BC00
TN5       = $BD00
TN3       = $BE00
TN1       = $BF00

.segment "ZEROPAGE2": zeropage
op:	.res 2                  ; a pointer: orow's pixel; the store's row
p1:	.res 2                  ; the table's cell ($A0 + r, 0)
p2:	.res 2                  ; ($B0 + r, 0)
mp:	.res 2                  ; the map's cell ($A0 + q(r), 0)
vr:	.res 1                  ; (the pixel: in the zero page)
vg:	.res 1
vb:	.res 1
car:	.res 3                  ; (diffusion) the error carried along the row (7/16)
pp:	.res 3                  ; 5/16 of the last pixel's error + 1/16 of the one before's
qq:	.res 3                  ; 1/16 of the last pixel's error
cg:	.res 1                  ; the pixel's green
ent:	.res 1                  ; its entry
cnt:	.res 2                  ; the pixels left (lo, then hi + 1 when lo is not 0)

.segment "BSS"
_orow:	.res 640                ; a row of RGB565 (or its two planes: OLO, OHI)
_rowbank: .res 240              ; the store's rows: bank, address
_rowlo:	.res 240
_rowhi:	.res 240
_pq_w:	.res 2                  ; the picture's width, its rows (pow_, poh)
_pq_h:	.res 1
_pq_addr: .res 3                ; its top left pixel in VRAM
_ndist:	.res 2
_collide: .res 1
_dmax:	.res 1                  ; the palette's entries (distinct colours above it: no matter)
_bx:	.res 6
_mlo:	.res 48
_mmid:	.res 48
_mhi:	.res 48
_t_r8:	.res 256                ; a pixel's red by its high byte, blue by its low
_t_b8:	.res 256
_t_gh:	.res 256                ; its green: t_gh[hi] | t_gl[lo]
_t_gl:	.res 256
_t_q:	.res 256                ; 0-255 to its 4 bits (the nearest of n * 17), and that times 16
_t_q16:	.res 256
_gif_pr = _pr8
_gif_pg = _pg8
_gif_pb = _pb8
_pr8:	.res 256                ; the palette entries' colours, 8 bits (n * 17)
_pg8:	.res 256
_pb8:	.res 256
keep:	.res 1                  ; (box_scan, map_near) the bank they found
_nseed:	.res 1                  ; (map_near) the palette colours: entry, cell
_seed_e: .res 236
_seed_h: .res 236
_seed_l: .res 236
_cr:	.res 7                  ; canvas_rect: x (2), y, w (2), h, the byte
n16:	.res 2
y8:	.res 1
hi:	.res 1
lo:	.res 1
old:	.res 1
mode:	.res 1
adr:	.res 3
xc:	.res 2
pal:	.res 1
sx:	.res 1
sy:	.res 1
pv:	.res 1                  ; (hist_run's seen) plo, phi a colour seen
plo:	.res 1
phi:	.res 1
fpage:	.res 1                  ; (diffusion) the sites' page, its step (1, -1), the bases' offset (0, 24)
fdir:	.res 1
fbx:	.res 1

.segment "CODE"

; cnt for a/x pixels (x the high byte): the loop's dec cnt / bne / dec
; cnt+1 / bne
setcnt:	sta cnt
	cmp #1                  ; (carry: lo not 0)
	txa
	adc #0
	sta cnt+1
	rts

;---------------------------------------------------------------- the sink
_ps_rowgo:
	lda #<_orow
	sta op
	lda #>_orow
	sta op+1
	jmp clip_go

_ps_px:	lda _pc_on              ; (V451: a zoomed row's window)
	beq @all
	jsr clip_px
	bcc @all
	rts
@all:	lda _ps_g               ; low byte: ggg bbbbb
	and #$1C
	asl
	asl
	asl
	sta lo
	lda _ps_b
	lsr
	lsr
	lsr
	ora lo
	sta (op)
	lda _ps_r               ; high byte: rrrrr ggg
	and #$F8
	sta lo
	lda _ps_g
	lsr
	lsr
	lsr
	lsr
	lsr
	ora lo
	ldy #1
	sta (op),y
	clc
	lda op
	adc #2
	sta op
	bcc @r
	inc op+1
@r:	rts

; orow to the store's row ps_oy (pow_ * 2 bytes; V451: the window's)
_ps_row:
	lda _ps_oy
	ldx _ps_oy+1
	jsr inrow
	bcc @in
	rts
@in:	tax
	lda _rowlo,x
	sta op
	lda _rowhi,x
	sta op+1
	lda RAM_BANK
	pha
	lda _rowbank,x
	sta RAM_BANK
	lda _pc_w
	asl
	sta n16
	lda _pc_w+1
	rol
	sta n16+1
	jsr tostore
	pla
	sta RAM_BANK
	rts

; n16 bytes of orow to (op) (fromrow: the other way)
tostore:
	lda #<_orow
	sta p1
	lda #>_orow
	sta p1+1
	ldy #0
@pg:	lda n16+1
	beq @tail
@l:	lda (p1),y
	sta (op),y
	iny
	bne @l
	inc p1+1
	inc op+1
	dec n16+1
	bra @pg
@tail:	ldx n16
	beq @done
@t:	lda (p1),y
	sta (op),y
	iny
	dex
	bne @t
@done:	rts

; the store's row y8 (pq_w * 2 bytes) to orow
; the store's row y8 (pq_w pixels) into orow's planes OLO, OHI (128
; pixels a time: 256 bytes of the store); the store's bank left mapped
fromrow:
	ldx y8
	lda _rowlo,x
	sta op
	lda _rowhi,x
	sta op+1
	lda _rowbank,x
	sta RAM_BANK
	lda #<OLO
	sta @fl+1
	lda #>OLO
	sta @fl+2
	lda #<OHI
	sta @fh+1
	lda #>OHI
	sta @fh+2
	lda _pq_w
	sta xc
	lda _pq_w+1
	sta xc+1
@chunk:	lda xc+1
	bne @full
	lda xc
	cmp #128
	bcc @part
@full:	lda #128
@part:	sta n16
	tax
	beq @done
	ldy #0
	ldx #0
@l:	lda (op),y
@fl:	sta $FFFF,x
	iny
	lda (op),y
@fh:	sta $FFFF,x
	iny
	inx
	cpx n16
	bne @l
	inc op+1
	clc
	lda @fl+1
	adc #128
	sta @fl+1
	bcc @a
	inc @fl+2
@a:	clc
	lda @fh+1
	adc #128
	sta @fh+1
	bcc @b
	inc @fh+2
@b:	sec
	lda xc
	sbc n16
	sta xc
	bcs @c
	dec xc+1
@c:	lda xc
	ora xc+1
	bne @chunk
@done:	rts

;---------------------------------------------------------------- the histogram
; a pixel's cell (y its index in orow's planes): page ($A0 + q(r)) into
; hc0+2 and hc1+2, its low byte (q16(g) | q(b)) in x
_hist_run:
	stz y8
	stz pv
	stz p1
	stz p2
hrow:	lda y8
	cmp _pq_h
	bne hgo
	rts
hgo:	jsr fromrow
	lda _hbank
	sta RAM_BANK
	lda #<OLO               ; the planes' sites
	sta hl0+1
	sta hl1+1
	lda #>OLO
	sta hl0+2
	sta hl1+2
	lda #<OHI
	sta hh0+1
	sta hh1+1
	sta hh2+1
	lda #>OHI
	sta hh0+2
	sta hh1+2
	sta hh2+2
	lda _pq_w
	ldx _pq_w+1
	jsr setcnt
	ldy #0
hpx:
hh0:	ldx $FFFF,y             ; hi: red's page
	lda _t_r8,x
	tax
	lda _t_q,x
	ora #$A0
	sta hc0+2
hh1:	ldx $FFFF,y
	lda _t_gh,x
hl0:	ldx $FFFF,y             ; lo: green, blue
	ora _t_gl,x
	sta n16
	lda _t_b8,x
	tax
	lda _t_q,x
	ldx n16
	ora _t_q16,x
	tax
	lda _collide            ; (the colours seen, while it may matter)
	bne hc0
	jsr seen
hc0:	inc $A000,x             ; the count (stops at $FFFF)
	bne hnext
	lda hc0+2
	ora #$10
	sta hc1+2
hc1:	inc $B000,x
	bne hnext
	lda hc1+2               ; ($FFFF + 1: back)
	sta hc2+2
	lda hc0+2
	sta hc3+2
	lda #$FF
hc2:	sta $B000,x
hc3:	sta $A000,x
hnext:	iny
	bne hnw
	inc hl0+2
	inc hl1+2
	inc hh0+2
	inc hh1+2
	inc hh2+2
hnw:	dec cnt
	bne hpx
	dec cnt+1
	bne hpx
	inc y8
	jmp hrow

; (hist_run) the pixel at y, cell (hc0+2, x): the RGB565 colours seen (a
; bit each in bank lbank); collide set when a new one falls in a cell
; seen before, or when there are more than the palette holds. x, y kept,
; bank hbank mapped again
seen:	stx sx
	sty sy
hl1:	lda $FFFF,y
	sta lo
hh2:	lda $FFFF,y
	sta hi
	lda pv                  ; the pixel before's colour: seen already
	beq @new
	lda lo
	cmp plo
	bne @new
	lda hi
	cmp phi
	bne @new
	rts
@new:	lda lo
	sta plo
	lda hi
	sta phi
	lda #1
	sta pv
	lda hc0+2               ; old: the cell's count before this pixel
	sta p1+1
	ora #$10
	sta p2+1
	txa
	tay
	lda (p1),y
	ora (p2),y
	sta old
	lda _lbank
	sta RAM_BANK
	lda hi                  ; bit (hi lo) of $A000: byte hi << 5 | lo >> 3
	lsr
	lsr
	lsr
	ora #$A0
	sta p1+1
	lda hi
	and #7
	asl
	asl
	asl
	asl
	asl
	sta pal
	lda lo
	lsr
	lsr
	lsr
	ora pal
	tay
	lda lo
	and #7
	tax
	lda bits,x
	and (p1),y
	bne @r
	lda bits,x
	ora (p1),y
	sta (p1),y
	inc _ndist
	bne @nd
	inc _ndist+1
@nd:	lda old                 ; (a new colour in a cell seen before)
	beq @cnt
	lda #1
	sta _collide
@cnt:	lda _ndist+1            ; (more than the palette holds: no matter)
	bne @many
	lda _dmax
	cmp _ndist
	bcs @r
@many:	lda #1
	sta _collide
@r:	lda _hbank
	sta RAM_BANK
	ldx sx
	ldy sy
	rts

bits:	.byte 1, 2, 4, 8, 16, 32, 64, 128

;---------------------------------------------------------------- a box
_box_scan:
	lda RAM_BANK
	sta keep
	ldx #47
@z:	stz _mlo,x
	stz _mmid,x
	stz _mhi,x
	dex
	bpl @z
	lda _hbank
	sta RAM_BANK
	stz p1
	stz p2
	lda _bx                 ; r
	sta vr
@r:	lda vr
	ora #$A0
	sta p1+1
	ora #$10
	sta p2+1
	lda _bx+2               ; g
	sta vg
@g:	stz n16                 ; the row's sum (24 bits: n16, old)
	stz n16+1
	stz old
	lda vg                  ; y: (g, b0) to (g, b1)
	asl
	asl
	asl
	asl
	sta lo
	ora _bx+5
	sta hi                  ; (the row's last y)
	lda lo
	ora _bx+4
	tay
@b:	lda (p1),y
	ora (p2),y
	beq @nb
	tya                     ; blue's: m[32 + b] += the count
	and #15
	ora #32
	tax
	clc
	lda (p1),y
	adc _mlo,x
	sta _mlo,x
	lda (p2),y
	adc _mmid,x
	sta _mmid,x
	bcc @s
	inc _mhi,x
	clc
@s:	lda (p1),y              ; the row's sum
	adc n16
	sta n16
	lda (p2),y
	adc n16+1
	sta n16+1
	bcc @nb
	inc old
@nb:	cpy hi
	beq @rd
	iny
	bra @b
@rd:	lda n16                 ; red's and green's: the row's sum
	ora n16+1
	ora old
	beq @ng
	ldx vr
	jsr madd3
	lda vg
	ora #16
	tax
	jsr madd3
@ng:	lda vg
	inc vg
	cmp _bx+3
	bne @g
	lda vr
	inc vr
	cmp _bx+1
	beq @end
	jmp @r
@end:	lda keep
	sta RAM_BANK
	rts

; m[x] += the row's sum (n16, old)
madd3:	clc
	lda _mlo,x
	adc n16
	sta _mlo,x
	lda _mmid,x
	adc n16+1
	sta _mmid,x
	lda _mhi,x
	adc old
	sta _mhi,x
	rts

; the map: each of the 4,096 cells the nearest palette colour's entry,
; nearest by steps of one in red, green or blue (a breadth-first fill from
; the seeds' cells, nseed of them: seed_e the entry, seed_h and seed_l its
; cell; a cell goes to the first that reaches it: the seeds in order, the
; neighbours red - 1, red + 1, green - 1, green + 1, blue - 1, blue + 1).
; The queue: cells (hi, lo) in bank hbank from $A000.
_map_near:
	lda RAM_BANK
	sta keep
	lda _qbank              ; the map cleared
	sta RAM_BANK
	stz p1
	lda #$A0
	sta p1+1
	lda #0
@z:	ldy #0
@zz:	sta (p1),y
	iny
	bne @zz
	inc p1+1
	ldx p1+1
	cpx #$B0
	bne @z
	stz mp                  ; mp: the map's cell, p2: the queue's tail, p1 its head
	stz p2
	lda #$A0
	sta p2+1
	stz p1
	sta p1+1
	ldx #0
@seed:	cpx _nseed
	beq @run
	lda _seed_e,x
	sta ent
	lda _seed_h,x
	sta hi
	lda _seed_l,x
	sta lo
	phx
	jsr claim
	plx
	inx
	bra @seed
@run:	lda p1                  ; head = tail: done
	cmp p2
	bne @pop
	lda p1+1
	cmp p2+1
	bne @pop
	lda keep
	sta RAM_BANK
	rts
@pop:	lda _hbank
	sta RAM_BANK
	lda (p1)
	sta hi
	ldy #1
	lda (p1),y
	sta lo
	clc
	lda p1
	adc #2
	sta p1
	bcc @e
	inc p1+1
@e:	lda _qbank              ; its entry
	sta RAM_BANK
	lda hi
	ora #$A0
	sta mp+1
	ldy lo
	lda (mp),y
	sta ent
	lda hi                  ; red - 1
	beq @r1
	dec hi
	jsr claim
	inc hi
@r1:	lda hi                  ; red + 1
	cmp #15
	beq @g0
	inc hi
	jsr claim
	dec hi
@g0:	lda lo                  ; green - 1
	cmp #16
	bcc @g1
	sbc #16
	sta lo
	jsr claim
	lda lo
	clc
	adc #16
	sta lo
@g1:	lda lo                  ; green + 1
	cmp #$F0
	bcs @b0
	adc #16
	sta lo
	jsr claim
	lda lo
	sec
	sbc #16
	sta lo
@b0:	lda lo                  ; blue - 1
	and #15
	beq @b1
	dec lo
	jsr claim
	inc lo
@b1:	lda lo                  ; blue + 1
	and #15
	cmp #15
	beq @nx
	inc lo
	jsr claim
	dec lo
@nx:	jmp @run

; cell (hi, lo) not yet in the map: ent, and onto the queue
claim:	lda _qbank
	sta RAM_BANK
	lda hi
	ora #$A0
	sta mp+1
	ldy lo
	lda (mp),y
	bne @r
	lda ent
	sta (mp),y
	lda _hbank
	sta RAM_BANK
	lda hi
	sta (p2)
	lda lo
	ldy #1
	sta (p2),y
	clc
	lda p2
	adc #2
	sta p2
	bcc @r
	inc p2+1
@r:	rts

;---------------------------------------------------------------- onto the canvas
; the VRAM address adr, step: a = $10 (+1) or $18 (-1)
vaddr:	stz VERA_CTRL
	ora adr+2
	sta VERA_HI
	lda adr+1
	sta VERA_MID
	lda adr
	sta VERA_LO
	rts

; a = 0 diffusion, 1 ordered, 2 none
_dither_run:
	sta mode
	lda _qbank
	sta RAM_BANK
	lda #$B0                ; the errors' rows zeroed ($B000-$B7FF)
	sta p2+1
	stz p2
@z:	ldy #0
	tya
@zz:	sta (p2),y
	iny
	bne @zz
	inc p2+1
	lda p2+1
	cmp #$B8
	bne @z
	lda _pq_addr
	sta adr
	lda _pq_addr+1
	sta adr+1
	lda _pq_addr+2
	sta adr+2
	stz y8
@row:	lda y8
	cmp _pq_h
	bne @go
	rts
@go:	jsr fromrow
	lda _qbank
	sta RAM_BANK
	lda mode
	beq @fs
	jsr flat
	bra @nx
@fs:	jsr fsrow
@nx:	clc                     ; the next row
	lda adr
	adc #<320
	sta adr
	lda adr+1
	adc #>320
	sta adr+1
	bcc @c
	inc adr+2
@c:	inc y8
	bra @row

; (ordered, none) a row left to right
flat:	lda #$10
	jsr vaddr
	lda #<OLO
	sta fl0+1
	sta fl1+1
	lda #>OLO
	sta fl0+2
	sta fl1+2
	lda #<OHI
	sta fh0+1
	lda #>OHI
	sta fh0+2
	lda y8                  ; ordered: the matrix's row
	and #3
	asl
	asl
	sta n16
	lda _pq_w
	ldx _pq_w+1
	jsr setcnt
	ldy #0
fpx:
fl0:	ldx $FFFF,y             ; the pixel's colour
	lda _t_gl,x
fh0:	ldx $FFFF,y
	ora _t_gh,x
	sta vg
	lda _t_r8,x
	sta vr
fl1:	ldx $FFFF,y
	lda _t_b8,x
	sta vb
	lda mode
	cmp #1
	bne flook
	tya                     ; ordered: the matrix's (x & 3, y & 3)
	and #3
	ora n16
	tax
	lda bayer,x
	sta n16+1
	ldx #0
@ch:	lda n16+1
	bmi @neg
	clc
	adc vr,x
	bcc @put
	lda #255
	bra @put
@neg:	clc
	adc vr,x
	bcs @put
	lda #0
@put:	sta vr,x
	inx
	cpx #3
	bne @ch
flook:	ldx vr                  ; the map's entry
	lda _t_q,x
	ora #$A0
	sta @lk+2
	ldx vg
	lda _t_q16,x
	ldx vb
	ora _t_q,x
	tax
@lk:	lda $A000,x
	sta VERA_D0
	iny
	bne @w
	inc fl0+2
	inc fl1+2
	inc fh0+2
@w:	dec cnt
	bne fpx
	dec cnt+1
	bne fpx
	rts

; the 4 x 4 matrix as offsets: (m * 17) >> 4 - 8
bayer:	.byte <(0-8), <(8-8), <(2-8), <(10-8), <(12-8), <(4-8), <(14-8), <(6-8), <(3-8), <(11-8), <(1-8), <(9-8), <(15-8), <(7-8), <(13-8), <(5-8)
;	(m * 17 >> 4 is m for m < 15, and 15 for 15)

; (diffusion) channel k's value from s = cur[i] + carry: c + s, 0-255,
; into vr + k (c: the operand cval)
.macro FSV k, site, cval
	.local neg, put
site:	lda $FFFF,y
	clc
	adc car + k
	bmi neg
	clc
	adc cval
	bcc put
	lda #255
	bra put
neg:	clc
	adc cval
	bcs put
	lda #0
put:	sta vr + k
.endmacro

; (diffusion) channel k's error from the entry (x): d = v - its colour;
; nxt[i - dir] = 3/16 e + pp, pp = 5/16 e + qq, qq = 1/16 e, carry 7/16 e
; (e = d clamped to -120..120: the tables TP, TN by d's sign)
.macro FSW k, tab, sp, sn
	.local neg, done
	lda vr + k
	sec
	sbc tab,x
	tax
	bcc neg
	lda TP3,x
	clc
	adc pp + k
sp:	sta $FFFF,y
	lda TP5,x
	clc
	adc qq + k
	sta pp + k
	lda TP1,x
	sta qq + k
	lda TP7,x
	sta car + k
	bra done
neg:	lda TN3,x
	clc
	adc pp + k
sn:	sta $FFFF,y
	lda TN5,x
	clc
	adc qq + k
	sta pp + k
	lda TN1,x
	sta qq + k
	lda TN7,x
	sta car + k
done:
.endmacro

; (diffusion) a row's pixels, cnt of them, from i at y (the sites set by
; patch): dir 1 left to right, -1 right to left
.macro FSROW s, dir
	.local px, nw
px:
.ident(.sprintf("ol%s", s)):	ldx $FFFF,y     ; green: lo, hi
	lda _t_gl,x
.ident(.sprintf("oh%s", s)):	ldx $FFFF,y
	ora _t_gh,x
	sta cg
	FSV 0, .ident(.sprintf("cr%s", s)), {_t_r8,x}
	tax
	lda _t_q,x
	ora #$A0
	sta .ident(.sprintf("lk%s", s))+2
	FSV 1, .ident(.sprintf("cg%s", s)), cg
	tax
	lda _t_q16,x
	sta cg
.ident(.sprintf("om%s", s)):	ldx $FFFF,y     ; blue: lo
	FSV 2, .ident(.sprintf("cb%s", s)), {_t_b8,x}
	tax
	lda _t_q,x
	ora cg
	tax
.ident(.sprintf("lk%s", s)):	lda $A000,x     ; the entry
	sta VERA_D0
	sta ent
	tax
	FSW 0, _pr8, .ident(.sprintf("nrp%s", s)), .ident(.sprintf("nrn%s", s))
	ldx ent
	FSW 1, _pg8, .ident(.sprintf("ngp%s", s)), .ident(.sprintf("ngn%s", s))
	ldx ent
	FSW 2, _pb8, .ident(.sprintf("nbp%s", s)), .ident(.sprintf("nbn%s", s))
fstep:	iny                     ; (patched: iny or dey; the wrap 0 or $FF)
fwrap:	cpy #0
	bne nw
	jsr bump
nw:	dec cnt
	beq :+
	jmp px
:	dec cnt+1
	beq :+
	jmp px
:	lda .ident(.sprintf("nrp%s", s))+1     ; nxt[last] = pp (the pixel beyond: no error)
	sta p1
	lda .ident(.sprintf("nrp%s", s))+2
	sta p1+1
	lda pp
	sta (p1),y
	lda .ident(.sprintf("ngp%s", s))+1
	sta p1
	lda .ident(.sprintf("ngp%s", s))+2
	sta p1+1
	lda pp+1
	sta (p1),y
	lda .ident(.sprintf("nbp%s", s))+1
	sta p1
	lda .ident(.sprintf("nbp%s", s))+2
	sta p1+1
	lda pp+2
	sta (p1),y
	rts
.endmacro

; (diffusion) y has wrapped: the sites' page a step on or back
bump:	phy
	clc
	lda fpage
	adc fdir
	sta fpage
	jsr patch
	ply
	rts

fsone:	FSROW "l", 1

; the sites (their operands) and their bases: left to right (cur A, nxt
; B at i - 1), right to left (cur B, nxt A at i + 1)
.macro SITES s
	.word .ident(.sprintf("ol%s", s))+1, .ident(.sprintf("oh%s", s))+1, .ident(.sprintf("om%s", s))+1
	.word .ident(.sprintf("cr%s", s))+1, .ident(.sprintf("cg%s", s))+1, .ident(.sprintf("cb%s", s))+1
	.word .ident(.sprintf("nrp%s", s))+1, .ident(.sprintf("nrn%s", s))+1, .ident(.sprintf("ngp%s", s))+1
	.word .ident(.sprintf("ngn%s", s))+1, .ident(.sprintf("nbp%s", s))+1, .ident(.sprintf("nbn%s", s))+1
.endmacro
fsites:	SITES "l"
fbases:	.word OLO - 1, OHI - 1, OLO - 1, EAR, EAG, EAB, EBR - 1, EBR - 1, EBG - 1, EBG - 1, EBB - 1, EBB - 1
	.word OLO - 1, OHI - 1, OLO - 1, EBR, EBG, EBB, EAR + 1, EAR + 1, EAG + 1, EAG + 1, EAB + 1, EAB + 1

; the sites from fbx's bases (0 left to right, 24 right to left), page
; fpage added
patch:	ldx #0
@l:	lda fsites,x
	sta p1
	lda fsites+1,x
	sta p1+1
	txa
	clc
	adc fbx
	tay
	lda fbases,y
	sta (p1)
	lda fbases+1,y
	clc
	adc fpage
	ldy #1
	sta (p1),y
	inx
	inx
	cpx #24
	bne @l
	rts

; (diffusion) a row: even rows left to right, odd rows right to left; the
; errors' rows cur and nxt (i = x + 1, a plane a channel), nxt written
; for every pixel (so it needs no zeroing)
fsrow:	ldx #8
@z:	stz car,x               ; (car, pp, qq)
	dex
	bpl @z
	lda _pq_w
	ldx _pq_w+1
	jsr setcnt
	lda y8
	and #1
	bne @left
	lda #$10                ; left to right: from x 0 (i 1)
	jsr vaddr
	lda #$C8                ; (iny; wraps at 0)
	ldx #0
	ldy #1
	bra fsgo
@left:	lda _pq_w               ; right to left: from x w - 1 (i w)
	sec
	sbc #1
	sta n16
	lda _pq_w+1
	sbc #0
	sta n16+1
	clc                     ; the address + w - 1
	lda adr
	adc n16
	sta adr
	lda adr+1
	adc n16+1
	sta adr+1
	lda adr+2
	adc #0
	sta adr+2
	lda #$18
	jsr vaddr
	sec                     ; (adr back for the next row)
	lda adr
	sbc n16
	sta adr
	lda adr+1
	sbc n16+1
	sta adr+1
	lda adr+2
	sbc #0
	sta adr+2
	lda #$88                ; (dey; wraps at $FF)
	ldx #$FF
	ldy _pq_w
fsgo:	sta fstep
	stx fwrap+1
	stx fdir                ; (the page's step: +1, -1)
	lda fdir
	bne @r
	inc fdir
	ldx #0
	bra @p
@r:	ldx #24
@p:	stx fbx
	lda #0                  ; the first page: i's (0, or w's high byte)
	cpx #0
	beq @pg
	lda _pq_w+1
@pg:	sta fpage
	phy
	jsr patch
	ply
	jmp fsone

;---------------------------------------------------------------- canvas bytes
; a = the byte: the whole canvas
_canvas_fill:
	tax
	lda #<CANVAS
	sta adr
	lda #>CANVAS
	sta adr+1
	stz adr+2
	lda #$10
	jsr vaddr
	txa
	ldy #<300               ; 76,800 = 300 x 256
	sty n16
	ldy #>300
	sty n16+1
	ldx #0
@l:	sta VERA_D0
	dex
	bne @l
	ldy n16
	bne @d
	dec n16+1
@d:	dec n16
	ldy n16
	bne @l
	ldy n16+1
	bne @l
	rts

; cr: x, y, w, h, the byte
_canvas_rect:
	lda _cr+2               ; adr = CANVAS + 320 y + x
	sta n16
	stz n16+1
	stz adr+2
	lda n16                 ; 320 y = 256 y + 64 y
	sta adr+1
	stz adr
	ldx #6
	lda n16
	sta xc
	stz xc+1
@m:	asl xc
	rol xc+1
	dex
	bne @m
	clc
	lda adr
	adc xc
	sta adr
	lda adr+1
	adc xc+1
	sta adr+1
	bcc @a
	inc adr+2
@a:	clc
	lda adr
	adc #<CANVAS
	sta adr
	lda adr+1
	adc #>CANVAS
	sta adr+1
	bcc @b
	inc adr+2
@b:	clc
	lda adr
	adc _cr
	sta adr
	lda adr+1
	adc _cr+1
	sta adr+1
	bcc @c
	inc adr+2
@c:	lda _cr+5
	sta y8
@row:	lda y8
	beq @r
	lda #$10
	jsr vaddr
	lda _cr+3
	sta xc
	lda _cr+4
	sta xc+1
	lda _cr+6
@px:	ldx xc
	bne @x
	ldx xc+1
	beq @nr
	dec xc+1
@x:	dec xc
	sta VERA_D0
	bra @px
@nr:	clc
	lda adr
	adc #<320
	sta adr
	lda adr+1
	adc #>320
	sta adr+1
	bcc @e
	inc adr+2
@e:	dec y8
	bra @row
@r:	rts

; the canvas's rows under the bars (0-15, 216-239) into banks lbank and
; lbank + 1 (keep), or back (back)
_bars_keep:
	lda #0
	bra bars
_bars_back:
	lda #1
bars:	sta mode
	lda #<CANVAS
	sta adr
	lda #>CANVAS
	sta adr+1
	stz adr+2
	lda _lbank
	ldx #20                 ; 16 rows: 20 pages
	jsr band
	lda #<(CANVAS + 216 * 320)
	sta adr
	lda #>(CANVAS + 216 * 320)
	sta adr+1
	lda #^(CANVAS + 216 * 320)
	sta adr+2
	lda _lbank
	inc a
	ldx #30                 ; 24 rows: 30 pages
band:	sta RAM_BANK
	stx xc
	lda #$10
	jsr vaddr
	stz op
	lda #$A0
	sta op+1
@pg:	ldy #0
@l:	lda mode
	bne @back
	lda VERA_D0
	sta (op),y
	bra @n
@back:	lda (op),y
	sta VERA_D0
@n:	iny
	bne @l
	inc op+1
	dec xc
	bne @pg
	rts
