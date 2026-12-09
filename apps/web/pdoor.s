; Veranda Web: the pictures' doors in main RAM (stage W4; DECISIONS V390,
; V392). Code in one RAM bank cannot see another's, so a call into another
; overlay goes through main RAM, which maps that bank, calls, and maps the
; bank it found back (a and x passed both ways; the C stack as it is):
;   bcall   the function at bc_fn in bank bc_bank (pic.c's calls into the
;           decoders and the quantiser; png.c's into inflate)
;   qpx     (a decoder's sink, for each output pixel) quant's q_px with
;           the pixel in qr, qg, qb (QZP: the zero page the decoders leave)
;   qrow    (a decoder's sink, at each output row's end) quant's q_row,
;           the row in a/x
;
; MIT licence (see LICENSE).

	.setcpu "65C02"
	.export _bcall, _bcall2, _bc_bank, _bc_fn, _qpx, _qrow, _p_rts
	.export _pdo, _pdraw, _pic_zstart, _pic_zfeed, _pic_zrun, _pic_zn
	.exportzp _qr, _qg, _qb
	.import _q_px, _q_row, _bOv13, _bOv12, _bOv16, _bOv3, _pdo_o, _pdraw_o
	.import _z_start, _z_feed, _z_run, _zcount
	.importzp sreg

.segment "QZP": zeropage
_qr:	.res 1
_qg:	.res 1
_qb:	.res 1

.segment "BSS"
_bc_bank: .res 1
_bc_fn:	.res 2
_pic_zn: .res 2

.segment "CODE"
_bcall:
_bcall2:
	ldy $00
	phy
	ldy _bc_bank
	sty $00
	jsr bgo
	ply
	sty $00
_p_rts:                   ; (V473: the canvas's cover routine, mpic.s's: nothing)
	rts
bgo:	jmp (_bc_fn)

_qpx:	lda $00
	pha
	lda _bOv13
	sta $00
	jsr _q_px
	pla
	sta $00
	rts

_qrow:	ldy $00
	phy
	ldy _bOv13
	sty $00
	jsr _q_row
	ply
	sty $00
	rts

; pdo(op): pic.c's door (overlay 12); pdraw(op): picdraw.c's (16)
_pdo:	ldy $00
	phy
	ldy _bOv12
	sty $00
	jsr _pdo_o
	ply
	sty $00
	rts
_pdraw:	ldy $00
	phy
	ldy _bOv16
	sty $00
	jsr _pdraw_o
	ply
	sty $00
	rts

; png.c's inflate (picconf.h's PIC_ZSTART, PIC_ZFEED, PIC_ZRUN): overlay
; 3's, its output in ln (iobuf.s), its count in pic_zn
_pic_zstart:
	ldy $00
	phy
	ldy _bOv3
	sty $00
	lda #$FF                ; (its size not known)
	tax
	sta sreg
	sta sreg+1
	jsr _z_start
	ply
	sty $00
	rts
_pic_zfeed:
	ldy $00
	phy
	ldy _bOv3
	sty $00
	jsr _z_feed
	ply
	sty $00
	rts
_pic_zrun:
	ldy $00
	phy
	ldy _bOv3
	sty $00
	jsr _z_run
	ldx _zcount
	stx _pic_zn
	ldx _zcount+1
	stx _pic_zn+1
	ply
	sty $00
	ldx #0
	rts
