; Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
; DECISIONS V300): the JPEG decoder's core, Veranda Gemini's (V192:
; overlay 7 there): the entropy-coded data, the blocks, the IDCT, the
; planes in VRAM, the colours and the rows to the sink (pixsink.h), in
; assembly (jpghdr.c reads the header and builds the tables into jsx;
; tests/jpeg_ref.py is the same steps in Python). jstep: an MCU or a row
; at a time, until frames frames have gone by vrser's ser_frames
; (PIC_SLICE defined; else all of it).
;
; Assembled with JPG_OVL=n: overlay n's segments (Gemini: 7), else CODE,
; RODATA, BSS; JPG_ZP2: its zero page in ZEROPAGE2 (app-c-ovl.cfg's
; $D4-$FF), else ZEROPAGE. The work area: pixsink.inc's.
;
; bits      MSB first from main RAM's ln (jpghdr.c's jfill refills it: 256
;           bytes, the last ones of a short read moved to its end), 0xFF
;           0x00 a 0xFF, a marker the data's end (zeros after it)
; Huffman   canonical: the code a bit at a time against the first code
;           past each length (lim; 8 bits for lengths 1-8, all-ones codes
;           being reserved), the symbol from vals; the routines patched
;           with their table's address (hdc, hac)
; a block   DC (its predictor), AC by run and size into coef (natural
;           order), dequantised by the AAN-scaled table (one product's
;           low 16 bits; a value of +-1 the table's entry itself)
; IDCT      libjpeg's AAN ("ifast") in 16-bit integers: columns, then
;           rows; a column or row with no AC its DC; a block with no AC
;           one value; the products floor(x * c / 256), the odd part's
;           z12 * c1 + z10 * c2 as one sum. With VERA FX (firmware 0.3.1
;           or later, jfx bit 7): the 16 x 16 multiplier, its 32-bit
;           sum written to VRAM ($12BFC) through port 0 and its middle
;           two bytes read back through port 1, the interrupt off while
;           the cache is on (as kernel/g/xfx.s); without: shifts and
;           adds, the same numbers
; planes    the MCU row's samples in the work area from PIC_WORK: Y
;           (ystride a row), then Cb and Cr interleaved (cstride); a
;           picture shown at 1/8 or less keeps one sample a block (DC)
; rows      a shown row's Y and CbCr through ports 0 and 1, YCbCr to RGB
;           by tables (libjpeg's constants; tables beat the multiplier
;           here), then png.c's way: a box filter across (a pixel alone
;           or two without the sums), each output pixel to the sink
;           (_jpg_px: jpg_r, jpg_g, jpg_b), the row's end once for each
;           output row it is (_jpg_row; _joy counted after each)
;
; MIT licence (see LICENSE).

.setcpu "65C02"
.macpack longbranch

.export _jinit, _jstep, _jsx, _joy, _jfx, _jnofx, _jmark, _jidx
.ifdef JPG_ROVL
.export _jrinit, _jpg_rbank
.endif
.exportzp jpg_r := cr, jpg_g := cg, jpg_b := cb         ; (the sink's: pixsink.h)
.exportzp jpg_zc := zc, jpg_zv := zv, jpg_zd := zd, jpg_zt := zt, jpg_zn := znib
.import _jfill, _perr, _ln
.import _pw, _ph, _pow_, _poh, _jw, _jh
.import _jpg_rowgo, _jpg_px, _jpg_row
.ifdef PIC_SLICE
.import _ser_frames
.endif
.ifdef JPEG_PROF
.export _prof
.endif
.ifdef JPG_PROG
.export _jal
.import _jprog
.endif
.ifdef JPG_CROP
.export _jmx0, _jmx1, _jmy0, _jmy1
.import _pc_on, _pc_y, _pc_y1
.endif

VAL   = $9F20
VAM   = $9F21
VAH   = $9F22
VD0   = $9F23
VD1   = $9F24
VCTRL = $9F25
FXCTL = $9F29                   ; DCSEL 2
FXMUL = $9F2C                   ; DCSEL 2
CACHE = $9F29                   ; DCSEL 6: the cache's four bytes (reading
                                ; $9F29 clears the sum, $9F2A adds the product)
.include "pixsink.inc"
SCR   = PIC_SCR & $FFFF         ; the product's place in VRAM (the work area's last 4 bytes: $12BFC)
SCRB  = ^PIC_SCR
WORKH = >PIC_WORK               ; the planes' page, bank
WORKB = ^PIC_WORK

NBLK    = 6                     ; the blocks of an MCU at most

.ifdef JPG_ZPU
.segment "JPGZP": zeropage      ; (V324: a segment of its own: Veranda Pictures' linker configuration)
.elseif .defined(JPG_ZP2)
.segment "ZEROPAGE2": zeropage  ; ($D4-$FF: passing values only; fill keeps zc, zv over the card's reads)
.else
.segment "ZEROPAGE": zeropage
.endif
zc:	.res 2
zv:	.res 2
x0:	.res 2          ; the IDCT's eight values
x1:	.res 2
x2:	.res 2
x3:	.res 2
x4:	.res 2
x5:	.res 2
x6:	.res 2
x7:	.res 2
t7:	.res 2
o10:	.res 2
o11:	.res 2
o12:	.res 2
zd:	.res 2
cr:	.res 1          ; a pixel; then the shown one
cg:	.res 1
cb:	.res 1
drl:	.res 1          ; the chroma's differences
drh:	.res 1
dgl:	.res 1
dgh:	.res 1
dbl:	.res 1
dbh:	.res 1
zt:	.res 1          ; (store; the sink's)
znib:	.res 1          ; (store; the sink's)
.ifdef JPG_FASTHUF
pk:	.res 1          ; (V321) peek's: the next byte's bits
.endif
ZPN = 4                 ; (zc, zv: fill)

.segment "BSS"          ; (main RAM: jpghdr.c's too)
_jmark:	.res 1          ; a marker met (no more data)
_jidx:	.res 1          ; ln's next byte
_jfx:	.res 1          ; bit 7: VERA FX's multiplier used
_jnofx:	.res 1          ; (the bench: 1 FX not used)
.ifdef JPG_PROG
_jal:	.res 1          ; (V453) a progressive picture's first scan: the DC's Al
.endif
.ifdef JPG_CROP
; (V451) a zoomed picture's window (picvars.c's pc_*): the MCU columns
; and rows whose IDCT is wanted (jpghdr.c's), the MCU row now
_jmx0:	.res 2
_jmx1:	.res 2
_jmy0:	.res 2
_jmy1:	.res 2
jmy:	.res 2
.endif
PIC_BSS JPG_OVL
; the picture's set-up (jpeg.h's struct jstate, written by jpghdr.c)
_jsx:
jnblk:	.res 1          ; the blocks of an MCU
jbt:	.res NBLK       ; a block's component (0-2)
jbq:	.res NBLK       ; its quantisation table (0-3)
jbdc:	.res NBLK*2     ; its DC table (the address)
jbac:	.res NBLK*2     ; its AC table
jbd0:	.res NBLK*2     ; its place in an MCU row's first MCU (from $09600)
jbstep:	.res NBLK       ; the step to the next MCU's
jbinc:	.res NBLK       ; VERA's increment ($10 1, $20 2)
jbstr:	.res NBLK*2     ; its plane's stride
jbs:	.res 1          ; samples a block across: 8, or 1 (DC alone)
jhmax:	.res 1          ; Y's samples a chroma sample across (1, 2)
jgray:	.res 1          ; one component
jvmask:	.res 1          ; Y's rows a chroma row - 1
jmcux:	.res 2          ; MCUs a row
jyrows:	.res 1          ; an MCU row's rows
jystr:	.res 2          ; the planes' strides
jcstr:	.res 2
jcbase:	.res 2          ; the CbCr plane (from $09600)
jdri:	.res 2          ; the restart interval (MCUs)
.ifdef JPG_FASTHUF
jbfa:	.res NBLK*2     ; (V321) a block's AC lookup (its address in jfast)
.endif
jhtab:	.res 2*67 + 2*307 ; the Huffman tables: DC 0, 1, AC 0, 1; each
                        ; lim[17], limh[17], off[17], vals
jqlo:	.res 256        ; the quantisation tables (zigzag order), AAN-scaled
jqhi:	.res 256
.ifdef JPG_FASTHUF
jfast:	.res 1024       ; (V321) AC 0, 1's lookups of the next 8 bits: 256 bytes
                        ; (a code and its value in them: the run << 4 | the bits,
                        ; else its length << 4, 0 for a longer code), 256 (the
                        ; value; else the symbol)
.assert * - _jsx = 1348 + 12 + 1024, error, "jpeg.h's struct jstate"
.else
.assert * - _jsx = 1348, error, "jpeg.h's struct jstate"
.endif
fxon_:	.res 1          ; (the cache on now: fill turns it off and on again)
fxuse:	.res 1          ; bit 7: the multiplier for this picture (FX, and 8 x 8 blocks)
lastdc:	.res 2          ; the tables patched in
lastac:	.res 2
zbuf:	.res 1          ; the bits left of the byte, a 1 below them
.ifdef JPG_FASTHUF
f0:	.res 1          ; (V321) the data's next two bytes, f0's first
f1:	.res 1          ; bo2 / 2 bits used
bo2:	.res 1          ; (0, 2 ... 14)
gtmp:	.res 1
.endif
.ifdef JPG_FASTHUF
qn64:	.res 1          ; the block's table * 64
gs:	.res 1          ; (receive's)
gs2:	.res 1
.endif
.ifdef JPG_SCALED
gfold:	.res 1
.ifndef JPG_ROVL
pq:	.res 1          ; (the reduced IDCTs: pix's row)
.endif
.endif
.ifdef JPG_SCALED
bs2:	.res 1          ; jbs * jbs
.endif
jpred:	.res 6          ; the components' DC predictors (lo, hi)
jbd:	.res NBLK*3     ; a block's place now (lo, mid, bank), from $09600
phase:	.res 1          ; jstep: 0 the MCUs, 1 the rows
mx:	.res 2
ry:	.res 1
rcount:	.res 2
iy:	.res 2
t0:	.res 2
frames:	.res 1
.ifdef JPG_ROVL
.segment "BSS"          ; (V321: main RAM, the overlay's room for the code)
.endif
coefl:	.res 64         ; a block's coefficients (natural order)
coefh:	.res 64
wsl:	.res 64         ; after the columns
wsh:	.res 64
pix:	.res 64         ; its samples
.ifdef JPG_ROVL
PIC_BSS JPG_OVL
.endif
nzl:	.res 64         ; the coefficients written (to clear)
nzn:	.res 1
.ifdef JPG_ROVL
.segment "BSS"          ; (V321: the IDCT's, in the rows' overlay)
.endif
colac:	.res 1          ; the columns with AC below row 0
colany:	.res 1          ; the columns with any coefficient
anyac:	.res 1
.ifdef JPG_ROVL
rbs:	.res 1          ; jbs for the IDCT
pq:	.res 1          ; (the reduced IDCTs: pix's row)
ma:	.res 4          ; (the products without FX; the tables)
mb:	.res 3
mc:	.res 2
PIC_BSS JPG_OVL
.endif
blk:	.res 1          ; the block
qn:	.res 1          ; its quantisation table
comp2:	.res 1          ; its component * 2
zk:	.res 1          ; the coefficient (zigzag)
cntb:	.res 1
.ifndef JPG_ROVL
ma:	.res 4          ; (the products without FX; the tables)
mb:	.res 3
mc:	.res 2
.endif
zpkeep:	.res ZPN        ; (jfill)
.ifdef JPEG_PROF
_prof:	.res 16         ; cycles: Huffman, IDCT, the planes, the rows
pt0:	.res 4
.endif
; the rows' (JPG_ROVL, V321: the rows in an overlay of their own, these
; shared with it in main RAM, its own in its BSS)
.ifdef JPG_ROVL
.segment "BSS"
_jpg_rbank: .res 1      ; the rows' overlay's RAM bank (the program's)
rhmax:	.res 1          ; jhmax, jgray for the rows
rgray:	.res 1
.endif
jya:	.res 3          ; jrow: the Y row's address
jca:	.res 3          ; the CbCr row's
accy:	.res 2
_joy:	.res 2          ; the output rows done
.ifdef JPG_ROVL
PIC_BSS JPG_ROVL
.endif
jshow:	.res 1          ; (jrow: the output rows this row is)
pcnt:	.res 2          ; jrow: the pixels left
hcnt:	.res 1
accx:	.res 2
sr:	.res 2
sg:	.res 2
sbl:	.res 2
nsum:	.res 1
rcrl:	.res 256        ; Cr's red, Cb's blue, Cb's and Cr's green (the low
bcbl:	.res 256        ; bytes: red's and blue's high byte is the index's sign)
gcb:	.res 256
gcr:	.res 256
.ifdef JPG_ROVL
rma:	.res 4          ; (_jrinit's)
rcnt:	.res 1
.endif
.ifdef JPG_SCALED
tl181:	.res 256        ; (V321) idct4p's products (mtabs)
tl237:	.res 256
tl98:	.res 256
th181l:	.res 256
th181h:	.res 256
th237l:	.res 256
th237h:	.res 256
th98l:	.res 256
th98h:	.res 256
.endif
.ifdef JPG_ROVL
PIC_BSS JPG_OVL
.endif

PIC_RO JPG_OVL
zz:	.byte 0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14
	.byte 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60
	.byte 61, 54, 47, 55, 62, 63
bit8:	.byte 1, 2, 4, 8, 16, 32, 64, 128
; the colour tables' constants (16.16): 1.402, 1.772, -0.34414, -0.71414
.ifndef JPG_ROVL
ktab:	.dword 91881, 116130, $FFFFA7E6, $FFFF492E
tlo_l:	.byte <rcrl, <bcbl, <gcb, <gcr
tlo_h:	.byte >rcrl, >bcbl, >gcb, >gcr
.endif
.ifdef JPG_SCALED
.ifndef JPG_ROVL
mtab:	.word m1f, m2f, m3f, m4f, m8f, m1s, m2s, m3s, m4s, m8s
.endif
bsq:	.byte 0, 1, 4, 0, 16, 0, 0, 0, 64
u013:	.byte 0, 1, 3
; (V321) a coefficient's place in the 4 x 4 (zigzag order: its natural index,
; 8 a row), $FF dropped: the frequencies below 4 alone (at 1/4 not 2 either)
fz4:	.byte $00, $01, $08, $10, $09, $02, $03, $0A, $11, $18, $FF, $19, $12, $0B, $FF, $FF
	.byte $FF, $13, $1A, $FF, $FF, $FF, $FF, $FF, $1B, $FF, $FF, $FF, $FF, $FF, $FF, $FF
	.byte $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF
	.byte $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF
fz2:	.byte $00, $01, $08, $FF, $09, $FF, $03, $FF, $FF, $18, $FF, $19, $FF, $0B, $FF, $FF
	.byte $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $1B, $FF, $FF, $FF, $FF, $FF, $FF, $FF
	.byte $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF
	.byte $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF, $FF
.else
mtab:	.word m1f, m2f, m3f, m4f, m1s, m2s, m3s, m4s
.endif
.ifdef JPG_FASTHUF
prt:	.word 0, pr7, pr6, pr5, pr4, pr3, pr2, pr1
plt:	.word 0, pl1, pl2, pl3, pl4, pl5, pl6, pl7
.ifdef JPG_SCALED
aprt:	.word 0, afr7, afr6, afr5, afr4, afr3, afr2, afr1
aplt:	.word 0, afl1, afl2, afl3, afl4, afl5, afl6, afl7
a1rt:	.word 0, a1r7, a1r6, a1r5, a1r4, a1r3, a1r2, a1r1
a1lt:	.word 0, a1l1, a1l2, a1l3, a1l4, a1l5, a1l6, a1l7
.endif
vrt:	.word 0, vr7, vr6, vr5, vr4, vr3, vr2, vr1, vr0
bitm:	.byte $80, 0, $40, 0, $20, 0, $10, 0, 8, 0, 4, 0, 2, 0, 1, 0
topb:	.byte 0, 1, 2, 4, 8, 16, 32, 64, 128
ones:	.byte 0, 1, 3, 7, 15, 31, 63, 127, 255
.endif

PIC_CODE JPG_OVL

.ifdef JPEG_PROF
; the cycle counter ($9FB8: the emulator's; the bench only) into pt0
.macro PSTART
	jsr pstart
.endmacro
; the cycles since PSTART added to _prof + n
.macro PSTOP p_n
	ldx #p_n
	jsr pstop
.endmacro
pstart:	lda $9FB8
	sta pt0
	lda $9FB9
	sta pt0+1
	lda $9FBA
	sta pt0+2
	lda $9FBB
	sta pt0+3
	rts
pstop:	lda $9FB8
	sec
	sbc pt0
	sta pt0
	lda $9FB9
	sbc pt0+1
	sta pt0+1
	lda $9FBA
	sbc pt0+2
	sta pt0+2
	lda $9FBB
	sbc pt0+3
	sta pt0+3
	clc
	ldy #0
@a:	lda _prof,x
	adc pt0,y
	sta _prof,x
	inx
	iny
	tya
	eor #4
	bne @a
	rts
.else
.macro PSTART
.endmacro
.macro PSTOP p_n
.endmacro
.endif

;---------------------------------------------------------------- VERA FX
; jfxcheck: jfx bit 7 when DCSEL 63 reads "V" and 0.3.1 or later (tests/
; fxver.s's rule, the kernel's FxCheck)
jfxcheck:
	stz _jfx
	lda #63 << 1
	sta VCTRL
	lda $9F29
	cmp #$56                ; ('V')
	bne @no
	lda $9F2A               ; major
	bne @yes
	lda $9F2B               ; minor
	cmp #3
	bcc @no
	bne @yes
	lda $9F2C               ; patch
	beq @no
@yes:	lda #$80
	sta _jfx
@no:	stz VCTRL
	rts

; the multiplier on: interrupts off, cache writes, the sum cleared; port 0
; at SCR (no step), port 1 at SCR + 1 (step 1); DCSEL 6, ADDRSEL 1 left
fxon:	sei
	lda #2 << 1
	sta VCTRL
	lda #$40                ; cache write enable
	sta FXCTL
	lda #$90                ; clear the sum, the multiplier on
	sta FXMUL
	lda #6 << 1
	sta VCTRL
	lda #<SCR
	sta VAL
	lda #>SCR
	sta VAM
	lda #SCRB               ; (bank 1, no step)
	sta VAH
	lda #(6 << 1) | 1
	sta VCTRL
	lda #<(SCR + 1)
	sta VAL
	lda #>SCR
	sta VAM
	lda #$10 | SCRB
	sta VAH
	lda #1
	sta fxon_
	rts

fxoff:	lda #2 << 1
	sta VCTRL
	stz FXCTL
	stz FXMUL
	stz VCTRL
	stz fxon_
	cli
	rts

;---------------------------------------------------------------- the bits
; ln's next byte (jfill when it is used up) -> a; x, y kept
fill:	phx
	phy
	pha
	lda fxon_               ; (the card's read with the cache off, the interrupt on)
	pha
	beq @1
	jsr fxoff
@1:	ldx #ZPN - 1            ; (the card's reads may change $D4-$FF)
@k:	lda zc,x
	sta zpkeep,x
	dex
	bpl @k
	jsr _jfill
	ldx #ZPN - 1
@b:	lda zpkeep,x
	sta zc,x
	dex
	bpl @b
	pla
	beq @2
	jsr fxon
@2:	pla
	ply
	plx
	rts

; the data's next byte -> a (0xFF 0x00: 0xFF; a marker: 0, and after it); x kept
nextbyte:
	lda _jmark
	bne @zero
	ldy _jidx
	lda _ln,y
	iny
	sty _jidx
	bne @1
	jsr fill
@1:	cmp #$FF
	beq @ff
	rts
@ff:	ldy _jidx
	lda _ln,y
	iny
	sty _jidx
	bne @2
	jsr fill
@2:	cmp #0
	beq @stuffed
	sta _jmark
@zero:	lda #0
	rts
@stuffed:
	lda #$FF
	rts

; (zbuf empty) the next byte's first bit -> carry; a, x kept
refill:	pha
	phx
	jsr nextbyte
	sec
	rol a
	sta zbuf
	plx
	pla
	rts

.ifndef JPG_FASTHUF
; the next bit -> carry
.macro GETBIT
	asl zbuf
	bne :+
	jsr refill
:
.endmacro
.else
;---------------------------------------------------------------- (V321) the bits by bytes
; The data's next two bytes in f0, f1 (nextbyte's: 0xFF 0x00 a 0xFF,
; zeros after a marker), bo2 / 2 of f0's bits used (the highest first): a
; code's next 8 bits are (f0 f1 << bo) >> 8, by shifts of a byte in a
; (a chain entered by jmp (abs,x)), and n bits are used by adding 2 n to
; bo2 (the bytes moved on past 16). jpghdr.c's lookups (jsx.fast) take a
; code and its value from those 8 bits at once.
.macro GETBIT
	jsr getbit
.endmacro

; the next byte into the FIFO: f0 = f1, f1 = the data's next; x, y kept
shift:	lda f1
	sta f0
	phy
	jsr nextbyte
	sta f1
	ply
	rts

; the next 8 bits -> a (x changed; y kept)
peek:	ldx bo2
	beq pk_z
	lda f1
	jmp (prt,x)
pk_z:	lda f0
	rts
pr7 = *
	lsr a                   ; (8 - bo shifts)
pr6 = *
	lsr a
pr5 = *
	lsr a
pr4 = *
	lsr a
pr3 = *
	lsr a
pr2 = *
	lsr a
pr1 = *
	lsr a
	sta pk
	lda f0
	jmp (plt,x)
pl7 = *
	asl a                   ; (bo shifts)
pl6 = *
	asl a
pl5 = *
	asl a
pl4 = *
	asl a
pl3 = *
	asl a
pl2 = *
	asl a
pl1 = *
	asl a
	ora pk
	rts

.ifdef JPG_SCALED
; (V321) peek's chains again for the loops 1/2, 1/4 (acf) and 1/8 (ac1),
; each back to its lookup
.macro CHAINS p_r, p_l, p_back
	.ident(.sprintf("%sr7", p_r)) = *
	lsr a
	.ident(.sprintf("%sr6", p_r)) = *
	lsr a
	.ident(.sprintf("%sr5", p_r)) = *
	lsr a
	.ident(.sprintf("%sr4", p_r)) = *
	lsr a
	.ident(.sprintf("%sr3", p_r)) = *
	lsr a
	.ident(.sprintf("%sr2", p_r)) = *
	lsr a
	.ident(.sprintf("%sr1", p_r)) = *
	lsr a
	sta pk
	lda f0
	jmp (p_l,x)
	.ident(.sprintf("%sl7", p_r)) = *
	asl a
	.ident(.sprintf("%sl6", p_r)) = *
	asl a
	.ident(.sprintf("%sl5", p_r)) = *
	asl a
	.ident(.sprintf("%sl4", p_r)) = *
	asl a
	.ident(.sprintf("%sl3", p_r)) = *
	asl a
	.ident(.sprintf("%sl2", p_r)) = *
	asl a
	.ident(.sprintf("%sl1", p_r)) = *
	asl a
	ora pk
	jmp p_back
.endmacro
	CHAINS "af", aplt, acfp
	CHAINS "a1", a1lt, ac1p
.endif

; a (1-8) bits used; x, y kept
eat:	asl a
	adc bo2                 ; (carry clear: a <= 16)
	cmp #16
	bcc @s
	sbc #16
	sta bo2
	jmp shift
@s:	sta bo2
	rts

; the next bit -> carry; a, x, y kept
getbit:	pha
	phx
	ldx bo2
	lda f0
	and bitm,x
	sta gtmp
	inx
	inx
	cpx #16
	bcc @s
	jsr shift
	ldx #0
@s:	stx bo2
	plx
	lda gtmp
	cmp #1
	pla
	rts

; the FIFO filled (the start, after a restart marker)
fifo:	stz bo2
	jsr nextbyte
	sta f0
	jsr nextbyte
	sta f1
	rts
.endif

; (at a restart interval's end) the bits left dropped, the marker found
; (RST0-7, else damaged), the predictors 0
jrestart:
	lda #$80
	sta zbuf
@f:	lda _jmark
	bne @m
	jsr nextbyte
	bra @f
@m:	and #$F8
	cmp #$D0
	beq @ok
	lda #PE_DATA
	sta _perr
@ok:	stz _jmark
	ldx #5
@z:	stz jpred,x
	dex
	bpl @z
.ifdef JPG_FASTHUF
	jmp fifo
.else
	rts
.endif

;---------------------------------------------------------------- Huffman
; a symbol -> a (carry clear); carry set: no such code. The table's
; address patched in (patch)
.macro HDEC lim8, limh, liml, off, vals
.local l8, l16, n16, f16, found
	lda #0
	ldx #1
l8:	GETBIT
	rol a
lim8:	cmp $FFFF,x
	bcc found
	inx
	cpx #9
	bne l8
	sta zc
	stz zc+1
l16:	GETBIT
	rol zc
	rol zc+1
	lda zc+1
limh:	cmp $FFFF,x
	bcc f16
	bne n16
	lda zc
liml:	cmp $FFFF,x
	bcc f16
n16:	inx
	cpx #17
	bne l16
	sec
	rts
f16:	lda zc
found:	clc
off:	adc $FFFF,x
	tay
vals:	lda $FFFF,y
	clc
	rts
.endmacro

hdc:	HDEC dc8, dch, dcl, dco, dcv
.ifndef JPG_FASTHUF
hac:	HDEC ac8, ach, acl, aco, acv
.else
; (V321) an AC code longer than 8 bits: its first 8 used, then a bit at a
; time against the first code past each length -> a (carry clear); carry
; set: no such code (the operands patched in, as hac's were)
hlong:	jsr peek
	sta zc
	stz zc+1
	lda #8
	jsr eat
	ldx #9
hl_l16:	GETBIT
	rol zc
	rol zc+1
	lda zc+1
lh = *
	cmp $FFFF,x
	bcc hl_f
	bne hl_n
	lda zc
ll = *
	cmp $FFFF,x
	bcc hl_f
hl_n:	inx
	cpx #17
	bne hl_l16
	sec
	rts
hl_f:	lda zc
	clc
lo = *
	adc $FFFF,x
	tay
lv = *
	lda $FFFF,y
	clc
	rts
.endif

; the table at a/x into hdc's operands (y: 0) or hac's (y: 1)
patch:	sta zc
	stx zc+1
	cpy #0
	bne @ac
	sta dc8 + 1
	stx dc8 + 2
	sta dcl + 1
	stx dcl + 2
	jsr @adv
	sta dch + 1
	stx dch + 2
	jsr @adv
	sta dco + 1
	stx dco + 2
	jsr @adv
	sta dcv + 1
	stx dcv + 2
	rts
@ac:
.ifndef JPG_FASTHUF
	sta ac8 + 1
	stx ac8 + 2
	sta acl + 1
	stx acl + 2
	jsr @adv
	sta ach + 1
	stx ach + 2
	jsr @adv
	sta aco + 1
	stx aco + 2
	jsr @adv
	sta acv + 1
	stx acv + 2
.else
	sta ll + 1
	stx ll + 2
	jsr @adv
	sta lh + 1
	stx lh + 2
	jsr @adv
	sta lo + 1
	stx lo + 2
	jsr @adv
	sta lv + 1
	stx lv + 2
.endif
	rts
@adv:	clc                     ; zc += 17 -> a/x
	lda zc
	adc #17
	sta zc
	lda zc+1
	adc #0
	sta zc+1
	tax
	lda zc
	rts

; a (1-15) bits, extended (a first bit 0: negative) -> zv
receive:
.ifdef JPG_FASTHUF
	cmp #9
	bcs rc_slow
	sta gs
	asl a
	sta gs2
	jsr peek                ; the next 8 bits, their highest s the value
	ldx gs2
	jmp (vrt,x)
vr7 = *
	lsr a
vr6 = *
	lsr a
vr5 = *
	lsr a
vr4 = *
	lsr a
vr3 = *
	lsr a
vr2 = *
	lsr a
vr1 = *
	lsr a
vr0 = *
	sta zv
	stz zv+1
	lda gs
	jsr eat
	ldx gs
	lda zv
	and topb,x
	bne rc_pos
	lda zv                  ; (v - 2^s + 1)
	sec
	sbc ones,x
	sta zv
	lda #$FF
	sta zv+1
rc_pos:	rts
rc_slow:
.endif
	tax
	GETBIT
	bcs @p
	lda #$FF
	sta zv
	sta zv+1
	bra @r
@p:	stz zv
	stz zv+1
@r:	rol zv
	rol zv+1
	dex
	beq @e
@b:	GETBIT
	rol zv
	rol zv+1
	dex
	bne @b
@e:	lda zv+1
	bpl @x
	inc zv                  ; (v - 2^s + 1)
	bne @x
	inc zv+1
@x:	rts

;---------------------------------------------------------------- products
; zv * the table's entry k (zk), its low 16 bits -> zd
dqidx:
.ifdef JPG_FASTHUF
	lda qn64                ; x = qn * 64 + zk
.else
	lda qn                  ; x = qn * 64 + zk
	asl a
	asl a
	asl a
	asl a
	asl a
	asl a
.endif
	ora zk
	tax
	rts

dequant:
	jsr dqidx
	lda zv+1                ; +-1: the entry itself
	bne @neg
	lda zv
	cmp #1
	bne @mul
	lda jqlo,x
	sta zd
	lda jqhi,x
	sta zd+1
	rts
@neg:	cmp #$FF
	bne @mul
	lda zv
	cmp #$FF
	bne @mul
	sec
	lda #0
	sbc jqlo,x
	sta zd
	lda #0
	sbc jqhi,x
	sta zd+1
	rts
@mul:
dqmul:	bit fxuse
	bpl dqsoft
	lda zv                  ; VERA FX: zv * q, bytes 0 and 1
	sta CACHE
	lda zv+1
	sta CACHE+1
	lda jqlo,x
	sta CACHE+2
	lda jqhi,x
	sta CACHE+3
	stz VD0
	lda #<SCR
	sta VAL
	lda VD1
	sta zd
	lda VD1
	sta zd+1
	lda #<(SCR + 1)
	sta VAL
	rts
dqsoft:	lda jqlo,x             ; q * |zv|: q shifted, |zv|'s bits; negated after
	sta mc
	lda jqhi,x
	sta mc+1
	lda zv
	sta ma
	lda zv+1
	sta ma+1
	sta mb                  ; (the sign)
	bpl @p
	sec
	lda #0
	sbc ma
	sta ma
	lda #0
	sbc ma+1
	sta ma+1
@p:	stz zd
	stz zd+1
	ldy #16
@b:	lsr ma+1
	ror ma
	bcc @n
	clc
	lda zd
	adc mc
	sta zd
	lda zd+1
	adc mc+1
	sta zd+1
@n:	lda ma
	ora ma+1
	beq @d
	asl mc
	rol mc+1
	dey
	bne @b
@d:	bit mb
	bpl @r
	sec
	lda #0
	sbc zd
	sta zd
	lda #0
	sbc zd+1
	sta zd+1
@r:	rts

; FX: one product a * c (a 16-bit value at zero page, c a constant) ->
; floor(a * c / 256) at r
.macro FMUL p_a, p_c, p_r
	lda p_a
	sta CACHE
	lda p_a+1
	sta CACHE+1
	lda #<(p_c)
	sta CACHE+2
	lda #>(p_c)
	sta CACHE+3
	stz VD0
	lda #<(SCR + 1)
	sta VAL
	lda VD1
	sta p_r
	lda VD1
	sta p_r+1
.endmacro
; FX: floor((a * c1 + b * c2) / 256) at r
.macro FMUL2 p_a, p_c1, p_b, p_c2, p_r
	lda p_a
	sta CACHE
	lda p_a+1
	sta CACHE+1
	lda #<(p_c1)
	sta CACHE+2
	lda #>(p_c1)
	sta CACHE+3
	lda CACHE+1             ; (the sum += the product)
	lda p_b
	sta CACHE
	lda p_b+1
	sta CACHE+1
	lda #<(p_c2)
	sta CACHE+2
	lda #>(p_c2)
	sta CACHE+3
	stz VD0
	lda #<(SCR + 1)
	sta VAL
	lda VD1
	sta p_r
	lda VD1
	sta p_r+1
	lda CACHE               ; (the sum cleared)
.endmacro

;---------------------------------------------------------------- (V321) JPG_ROVL: the IDCT
; in the rows' overlay (called through idctcall: its numbers in main RAM)
.ifdef JPG_ROVL
PIC_CODE JPG_ROVL
IBS = rbs
IBIT8 = rbit8
IU013 = ru013
.else
IBS = jbs
IBIT8 = bit8
.ifdef JPG_SCALED
IU013 = u013
.endif
.endif
; without FX: ma (24 bits) += the 16-bit value at (x) * a/y (a constant, lo/hi)
smac:	sta mc
	sty mc+1
	lda 0,x
	sta mb
	lda 1,x
	sta mb+1
	and #$80                ; (sign-extended)
	beq @p
	lda #$FF
@p:	sta mb+2
	lda mc+1                ; a negative constant: the value negated
	bpl @b
	sec
	lda #0
	sbc mc
	sta mc
	lda #0
	sbc mc+1
	sta mc+1
	sec
	lda #0
	sbc mb
	sta mb
	lda #0
	sbc mb+1
	sta mb+1
	lda #0
	sbc mb+2
	sta mb+2
@b:	lsr mc+1
	ror mc
	bcc @n
	clc
	lda ma
	adc mb
	sta ma
	lda ma+1
	adc mb+1
	sta ma+1
	lda ma+2
	adc mb+2
	sta ma+2
@n:	lda mc
	ora mc+1
	beq @d
	asl mb
	rol mb+1
	rol mb+2
	bra @b
@d:	rts

.macro SMUL p_a, p_c, p_r
	stz ma
	stz ma+1
	stz ma+2
	ldx #p_a
	lda #<(p_c)
	ldy #>(p_c)
	jsr smac
	lda ma+1
	sta p_r
	lda ma+2
	sta p_r+1
.endmacro
.macro SMUL2 p_a, p_c1, p_b, p_c2, p_r
	stz ma
	stz ma+1
	stz ma+2
	ldx #p_a
	lda #<(p_c1)
	ldy #>(p_c1)
	jsr smac
	ldx #p_b
	lda #<(p_c2)
	ldy #>(p_c2)
	jsr smac
	lda ma+1
	sta p_r
	lda ma+2
	sta p_r+1
.endmacro

; the IDCT's four products (tests/jpeg_ref.py's mul, mul2), through the
; jumps m1-m4: VERA FX's (m1f ...) or, patched by jinit, the shifts' (m1s)
m1:	jmp m1f                 ; x2 = M(x2, 362)
m2:	jmp m2f                 ; o11 = M(zd, 362)
m3:	jmp m3f                 ; o10 = M2(z12, -196, z10, -473)
m4:	jmp m4f                 ; o12 = M2(z10, -196, z12, 473)
.ifdef JPG_SCALED
m8:	jmp m8f                 ; o10 = M2(x1, 167, x3, -69)
.endif
m1f:	FMUL x2, 362, x2
	rts
m2f:	FMUL zd, 362, o11
	rts
m3f:	FMUL2 x7, -196, x3, -473, o10
	rts
m4f:	FMUL2 x3, -196, x7, 473, o12
	rts
.ifdef JPG_SCALED
; (V321) the reduced transforms' products (tests/jpeg_ref.py's idct4p, idct2p)
m8f:	FMUL2 x1, 167, x3, -69, o10
	rts
m8s:	SMUL2 x1, 167, x3, -69, o10
	rts
.endif
m1s:	SMUL x2, 362, x2
	rts
m2s:	SMUL zd, 362, o11
	rts
m3s:	SMUL2 x7, -196, x3, -473, o10
	rts
m4s:	SMUL2 x3, -196, x7, 473, o12
	rts

;---------------------------------------------------------------- the IDCT
; r = a + b, r = a - b (16 bits, zero page)
.macro ADD p_r, p_a, p_b
	clc
	lda p_a
	adc p_b
	sta p_r
	lda p_a+1
	adc p_b+1
	sta p_r+1
.endmacro
.macro SUB p_r, p_a, p_b
	sec
	lda p_a
	sbc p_b
	sta p_r
	lda p_a+1
	sbc p_b+1
	sta p_r+1
.endmacro
; r = a + b and s = a - b at once (either may be a or b)
.macro BFLY p_r, p_s, p_a, p_b
	clc
	lda p_a
	adc p_b
	tax
	lda p_a+1
	adc p_b+1
	tay
	sec
	lda p_a
	sbc p_b
	sta p_s
	lda p_a+1
	sbc p_b+1
	sta p_s+1
	stx p_r
	sty p_r+1
.endmacro
; one 8-point pass on x0-x7 (tests/jpeg_ref.py's idct1); colout, rowout its outputs
idct1:	BFLY x0, x4, x0, x4             ; t10 = x0 + x4, t11 = x0 - x4
	BFLY x6, x2, x2, x6             ; t13 = x2 + x6, x2 - x6
	jsr m1                          ; t12 = M(x2 - x6) - t13
	SUB x2, x2, x6
	BFLY x0, x6, x0, x6             ; e0 = t10 + t13 (x0), e3 = t10 - t13 (x6)
	BFLY x4, x2, x4, x2             ; e1 = t11 + t12 (x4), e2 = t11 - t12 (x2)
	BFLY x5, x3, x5, x3             ; the odd part: z13 (x5), z10 (x3)
	BFLY x1, x7, x1, x7             ; z11 (x1), z12 (x7)
	ADD t7, x1, x5
	SUB zd, x1, x5
	jsr m2
	jsr m3
	jsr m4
	SUB o12, o12, t7                ; t6
	SUB o11, o11, o12               ; t5
	ADD o10, o10, o11               ; t4
	rts                             ; (the outputs: e0-e3 in x0, x4, x2, x6; t4-t7 in o10, o11, o12, t7)

; the outputs of a column (zc) into ws
.macro OCOL p_n, p_a, p_b, p_op
	.if p_op
	clc
	lda p_a
	adc p_b
	sta wsl + 8 * p_n,x
	lda p_a+1
	adc p_b+1
	sta wsh + 8 * p_n,x
	.else
	sec
	lda p_a
	sbc p_b
	sta wsl + 8 * p_n,x
	lda p_a+1
	sbc p_b+1
	sta wsh + 8 * p_n,x
	.endif
.endmacro
colout:	ldx zc
	OCOL 0, x0, t7, 1
	OCOL 7, x0, t7, 0
	OCOL 1, x4, o12, 1
	OCOL 6, x4, o12, 0
	OCOL 2, x2, o11, 1
	OCOL 5, x2, o11, 0
	OCOL 4, x6, o10, 1
	OCOL 3, x6, o10, 0
	rts
; the outputs of a row (zc = 8 r) into pix
.macro OROW p_n, p_a, p_b, p_op
	.if p_op
	ADD zd, p_a, p_b
	.else
	SUB zd, p_a, p_b
	.endif
	jsr desc
	sta pix + p_n,x
.endmacro
rowout:	ldx zc
	OROW 0, x0, t7, 1
	OROW 7, x0, t7, 0
	OROW 1, x4, o12, 1
	OROW 6, x4, o12, 0
	OROW 2, x2, o11, 1
	OROW 5, x2, o11, 0
	OROW 4, x6, o10, 1
	OROW 3, x6, o10, 0
	rts

; zd -> a: ((zd + 16) >> 5) + 128, 0-255
desc:	clc
	lda zd
	adc #16
	sta zd
	lda zd+1
	adc #0
	tay
	clc
	adc #$10                ; (the high byte -16..15: in range)
	cmp #$20
	bcs @out
	asl a
	asl a
	asl a
	sta zd+1
	lda zd
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	ora zd+1
	rts
@out:	tya
	bmi @z
	lda #$FF
	rts
@z:	lda #0
	rts

.ifdef JPG_SCALED
;---------------------------------------------------------------- (V321) the reduced IDCTs
; A block decoded at 1/2 (IBS 4) or 1/4 (2): its frequencies below 4 alone
; in the top left 4 x 4 (block's fz4, fz2; libjpeg's way, a low-pass); with
; AAN's scales each one's weight is G(u) / 2 sqrt 2, so these transforms
; are the 8-point one's 2 x 2 (4 x 4) means but for the higher ones
; (tests/jpeg_ref.py's fold, idct4, idct2)
; 4-point: x0-x3 -> y0 = x0 + o10, y1 = x2 + o11, y2 = x2 - o11, y3 = x0 - o10
; (the products M(x, c) = floor(x c / 256) by tables, x = 256 h + l:
; h c + floor(l c / 256), for c = 181, 237, 98: mtabs')
.macro TMUL p_x, p_c, p_r
	ldy p_x+1
	ldx p_x
	clc
	lda .ident(.sprintf("th%dl", p_c)),y
	adc .ident(.sprintf("tl%d", p_c)),x
	sta p_r
	lda .ident(.sprintf("th%dh", p_c)),y
	adc #0
	sta p_r+1
.endmacro
idct4p:	lda x2                          ; (a2 0: t 0)
	ora x2+1
	beq @e
	TMUL x2, 181, x2                ; t = M(a2, 181)
	BFLY x0, x2, x0, x2             ; e0 = a0 + t (x0), e1 = a0 - t (x2)
	bra @o
@e:	lda x0
	sta x2
	lda x0+1
	sta x2+1
@o:	lda x1                          ; (a1, a3 0: o0, o1 0)
	ora x1+1
	ora x3
	ora x3+1
	bne @od
	stz o10
	stz o10+1
	stz o11
	stz o11+1
	rts
@od:	TMUL x1, 237, o10               ; o0 = M(a1, 237) + M(a3, 98)
	TMUL x3, 98, zd
	ADD o10, o10, zd
	TMUL x1, 98, o11                ; o1 = M(a1, 98) - M(a3, 237)
	TMUL x3, 237, zd
	SUB o11, o11, zd
	rts

; (V321) the tables of products for idct4p: tlC[l] = floor(l C / 256),
; thC[h] = (signed h) C, 16 bits (lo, hi), for C = 181, 237, 98
.macro MTAB p_c
	.local l, h
	stz ma                  ; tl: a running sum's high byte
	stz ma+1
	ldx #0
l:	lda ma+1
	sta .ident(.sprintf("tl%d", p_c)),x
	clc
	lda ma
	adc #<p_c
	sta ma
	lda ma+1
	adc #>p_c
	sta ma+1
	inx
	bne l
	stz ma                  ; th: 0, C ... 127 C, then -128 C ... -C
	stz ma+1
h:	lda ma
	sta .ident(.sprintf("th%dl", p_c)),x
	lda ma+1
	sta .ident(.sprintf("th%dh", p_c)),x
	clc
	lda ma
	adc #<p_c
	sta ma
	lda ma+1
	adc #>p_c
	sta ma+1
	inx
	cpx #128
	bne :+
	lda #<(-128 * p_c)
	sta ma
	lda #>(-128 * p_c)
	sta ma+1
:	cpx #0
	bne h
.endmacro
mtabs:	MTAB 181
	MTAB 237
	MTAB 98
	rts
col4out: ldx zc
	OCOL 0, x0, o10, 1
	OCOL 3, x0, o10, 0
	OCOL 1, x2, o11, 1
	OCOL 2, x2, o11, 0
	rts
; a row's four outputs into pix + pq
.macro OR4 p_n, p_a, p_b, p_op
	.local dz, dsat, dd
	.if p_op
	ADD zd, p_a, p_b
	.else
	SUB zd, p_a, p_b
	.endif
	lda zd+1                ; (desc4's, here)
	bmi dz
	cmp #$20
	bcs dsat
	asl a
	asl a
	asl a
	sta pk
	lda zd
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	ora pk
	bra dd
dz:	lda #0
	bra dd
dsat:	lda #$FF
dd:	ldx pq
	sta pix + p_n,x
.endmacro
row4out: OR4 0, x0, o10, 1
	OR4 3, x0, o10, 0
	OR4 1, x2, o11, 1
	OR4 2, x2, o11, 0
	rts
; (the DC biased by 4112 = 16 + 128 * 32: the rounding and the 128 in
; every sample, as the transforms are sums) zd -> a: zd >> 5, 0-255
desc4:	lda zd+1
	bmi @z
	cmp #$20
	bcs @f
	asl a
	asl a
	asl a
	sta pk
	lda zd
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	ora pk
	rts
@z:	lda #0
	rts
@f:	lda #$FF
	rts

; the DC biased (4112) at a block's start (V321: the reduced transforms'
; desc4), and the columns' flags: colany a column's coefficients in the
; rows kept (bit 8 for the rows 0-3, or 0, 1, 3), colac those below row 0,
; anyac any but the DC (the 1/2 and 1/4 loops keep no list)
bias:	clc
	lda coefl
	adc #<4112
	sta coefl
	lda coefh
	adc #>4112
	sta coefh
	stz colac
	stz colany
	ldx #3
@c:	lda coefl + 8,x
	ora coefh + 8,x
	ora coefl + 24,x
	ora coefh + 24,x
	ldy IBS
	cpy #2
	beq @two
	ora coefl + 16,x
	ora coefh + 16,x
@two:	tay
	lda IBIT8,x
	cpy #0
	beq @n0
	tsb colac
	tsb colany
	bra @nx
@n0:	ldy coefl,x
	bne @a
	ldy coefh,x
	beq @nx
@a:	tsb colany
@nx:	dex
	bpl @c
	lda colany
	and #$0E
	ora colac
	sta anyac
	rts

; the 4 x 4 (1/2) or 3 x 3 (1/4) cleared for the next block
fclear:	ldx #3
@c:	stz coefl,x
	stz coefh,x
	stz coefl + 8,x
	stz coefh + 8,x
	stz coefl + 16,x
	stz coefh + 16,x
	stz coefl + 24,x
	stz coefh + 24,x
	dex
	bpl @c
	rts

; the block's DC alone into pix's first a + 1 samples
dconly:	pha
	lda coefl
	sta zd
	lda coefh
	sta zd+1
	jsr desc4
	plx
@f:	sta pix,x
	dex
	bpl @f
	rts
idct4:	jsr bias
	lda anyac
	bne @go
	lda #15
	jsr dconly
	jmp fclear
@go:	ldx #0                  ; the columns
@c:	stx zc
	lda colac
	and IBIT8,x
	bne @cf
	lda colany
	and IBIT8,x
	beq @cz
	lda coefl,x
	ldy coefh,x
	bra @cs
@cz:	lda #0
	tay
@cs:	.repeat 4, r
	sta wsl + 8 * r,x
	.endrepeat
	tya
	.repeat 4, r
	sta wsh + 8 * r,x
	.endrepeat
	bra @cn
@cf:	.repeat 4, r
	lda coefl + 8 * r,x
	sta x0 + 2 * r
	lda coefh + 8 * r,x
	sta x0 + 2 * r + 1
	.endrepeat
	jsr idct4p
	jsr col4out
@cn:	ldx zc
	inx
	cpx #4
	bne @c
	jsr fclear
	stz pq
	lda colany              ; the rows: only column 0 has values?
	and #$0E
	bne @rows
	ldx #0
@r1:	stx zc
	lda wsl,x
	sta zd
	lda wsh,x
	sta zd+1
	jsr desc4
	ldx pq
	.repeat 4, c
	sta pix + c,x
	.endrepeat
	inx
	inx
	inx
	inx
	stx pq
	lda zc
	clc
	adc #8
	tax
	cpx #32
	bne @r1
	rts
@rows:	ldx #0
@r:	stx zc
	.repeat 4, c
	lda wsl + c,x
	sta x0 + 2 * c
	lda wsh + c,x
	sta x0 + 2 * c + 1
	.endrepeat
	jsr idct4p
	jsr row4out
	lda pq
	clc
	adc #4
	sta pq
	lda zc
	clc
	adc #8
	tax
	cpx #32
	bne @r
	rts
; m8 but h 0 when a1 and a3 are
m8z:	lda x1
	ora x1+1
	ora x3
	ora x3+1
	beq @z
	jmp m8
@z:	stz o10
	stz o10+1
	rts

; 1/4: the frequencies 0, 1, 3 of each column, then of each row
idct2:	jsr bias
	lda anyac
	bne i2_go
	lda #3
	jsr dconly
	jmp fclear
i2_go:	ldy #0
i2_c:	ldx IU013,y
	stx zc
	sty pq
	lda colac
	and IBIT8,x
	bne i2_cf
	lda colany
	and IBIT8,x
	beq i2_cz
	lda coefl,x
	sta wsl,x
	sta wsl + 8,x
	lda coefh,x
	sta wsh,x
	sta wsh + 8,x
	bra i2_cn
i2_cz:	stz wsl,x
	stz wsl + 8,x
	stz wsh,x
	stz wsh + 8,x
	bra i2_cn
i2_cf:	lda coefl,x
	sta x0
	lda coefh,x
	sta x0+1
	lda coefl + 8,x
	sta x1
	lda coefh + 8,x
	sta x1+1
	lda coefl + 24,x
	sta x3
	lda coefh + 24,x
	sta x3+1
	jsr m8z                 ; h = M2(a1, 167, a3, -69)
	ldx zc
	OCOL 0, x0, o10, 1
	OCOL 1, x0, o10, 0
i2_cn:	ldy pq
	iny
	cpy #3
	jne i2_c
	jsr fclear
	ldx #0                  ; the rows
	stz pq
i2_r:	stx zc
	lda wsl,x
	sta x0
	lda wsh,x
	sta x0+1
	lda wsl + 1,x
	sta x1
	lda wsh + 1,x
	sta x1+1
	lda wsl + 3,x
	sta x3
	lda wsh + 3,x
	sta x3+1
	jsr m8z
	OR4 0, x0, o10, 1
	OR4 1, x0, o10, 0
	inc pq
	inc pq
	lda zc
	clc
	adc #8
	tax
	cpx #16
	jne i2_r
	rts
.endif

; the block's samples into pix (8 x 8; IBS 1: pix[0] alone)
idct:	lda IBS
	cmp #8
	beq @full
.ifdef JPG_SCALED
	cmp #4
	jeq idct4
	cmp #2
	jeq idct2
.endif
	lda coefl               ; (1/8: the DC alone)
	sta zd
	lda coefh
	sta zd+1
	jsr desc
	sta pix
	rts
@dc:	lda coefl               ; (no AC: the DC alone)
	sta zd
	lda coefh
	sta zd+1
	jsr desc
	ldx #63
@f:	sta pix,x
	dex
	bpl @f
	rts
@full:	lda anyac
	beq @dc
	ldx #0                  ; the columns
@c:	stx zc
	lda colac
	and IBIT8,x
	bne @cf
	lda colany              ; no AC below row 0: its DC in every row
	and IBIT8,x
	beq @cz
	lda coefl,x
	ldy coefh,x
	bra @cs
@cz:	lda #0
	tay
@cs:	.repeat 8, r
	sta wsl + 8 * r,x
	.endrepeat
	tya
	.repeat 8, r
	sta wsh + 8 * r,x
	.endrepeat
	jmp @cn
@cf:	.repeat 8, r            ; the column into x0-x7
	lda coefl + 8 * r,x
	sta x0 + 2 * r
	lda coefh + 8 * r,x
	sta x0 + 2 * r + 1
	.endrepeat
	jsr idct1
	jsr colout
@cn:	ldx zc
	inx
	cpx #8
	jne @c
	lda colany              ; the rows: only column 0 has values?
	and #$FE
	bne @rows
	ldx #0
@r1:	stx zc
	lda wsl,x
	sta zd
	lda wsh,x
	sta zd+1
	jsr desc
	ldx zc
	.repeat 8, c
	sta pix + c,x
	.endrepeat
	txa
	clc
	adc #8
	tax
	cpx #64
	bne @r1
	rts
@rows:	ldx #0
@r:	stx zc
	.repeat 8, c            ; the row into x0-x7
	lda wsl + c,x
	sta x0 + 2 * c
	lda wsh + c,x
	sta x0 + 2 * c + 1
	.endrepeat
	jsr idct1
	jsr rowout
	lda zc
	clc
	adc #8
	tax
	cpx #64
	jne @r
	rts

.ifdef JPG_ROVL
; (V321) _jrinit's other half: the IDCT's products, FX's or the shifts' (jfx: jinit's)
jrprod:	ldx #0
	bit _jfx
	bmi @m
	ldx #10
@m:	ldy #0
@mj:	lda rmtab,x
	sta m1+1,y
	lda rmtab+1,x
	sta m1+2,y
	inx
	inx
	iny
	iny
	iny
	cpy #15
	bne @mj
	jmp mtabs
PIC_RO JPG_ROVL
rmtab:	.word m1f, m2f, m3f, m4f, m8f, m1s, m2s, m3s, m4s, m8s
rbit8:	.byte 1, 2, 4, 8, 16, 32, 64, 128
ru013:	.byte 0, 1, 3
.segment "CODE"
; the IDCT from the MCUs' overlay (main RAM)
idctcall:
	lda $00
	pha
	lda _jpg_rbank
	sta $00
	jsr idct
	pla
	sta $00
	rts
PIC_CODE JPG_OVL
.endif
;---------------------------------------------------------------- a block
; the block blk: its coefficients, pix; carry set: damaged
block:	ldx blk
	lda jbq,x
	sta qn
.ifdef JPG_FASTHUF
	lsr a                   ; (qn * 64: dqidx's)
	ror a
	ror a
	sta qn64
.endif
	lda jbt,x
	asl a
	sta comp2
	txa                     ; the tables (patched in when they change)
	asl a
	tax
	lda jbdc,x
	cmp lastdc
	bne bk_pd
	lda jbdc+1,x
	cmp lastdc+1
	beq bk_sd
bk_pd:	lda jbdc,x
	sta lastdc
	lda jbdc+1,x
	sta lastdc+1
	phx
	tax
	lda lastdc
	ldy #0
	jsr patch
	plx
bk_sd:	lda jbac,x
	cmp lastac
	bne bk_pa
	lda jbac+1,x
	cmp lastac+1
	beq bk_sa
bk_pa:
.ifdef JPG_FASTHUF
	lda jbfa,x              ; (V321) the lookup: fta its first 256, ftb its second
	sta fta+1
	sta ftb+1
	sta ftc+1
.ifdef JPG_SCALED
	sta afta+1
	sta aftb+1
	sta aftc+1
	sta a1ta+1
	sta a1tc+1
.endif
	lda jbfa+1,x
	sta fta+2
.ifdef JPG_SCALED
	sta afta+2
	sta a1ta+2
.endif
	inc a
	sta ftb+2
	sta ftc+2
.ifdef JPG_SCALED
	sta aftb+2
	sta aftc+2
	sta a1tc+2
.endif
.endif
	lda jbac,x
	sta lastac
	lda jbac+1,x
	sta lastac+1
	tax
	lda lastac
	ldy #1
	jsr patch
bk_sa:
	stz colac
	lda #1                  ; (column 0: its DC)
	sta colany
	stz anyac
	stz nzn
	jsr hdc                 ; DC: its size
	jcs bk_bad
	cmp #12
	jcs bk_bad
	stz zv
	stz zv+1
	cmp #0
	beq bk_d0
	jsr receive
bk_d0:	ldx comp2               ; the predictor + the difference
	clc
	lda jpred,x
	adc zv
	sta jpred,x
	sta zv
	lda jpred+1,x
	adc zv+1
	sta jpred+1,x
	sta zv+1
.ifdef JPG_PROG
	ldx _jal                ; (V453) the DC's top bits: << Al
	beq @al
@sh:	asl zv
	rol zv+1
	dex
	bne @sh
@al:
.endif
	stz zk
	jsr dqidx               ; (the product always)
	jsr dqmul
	lda zd
	sta coefl
	lda zd+1
	sta coefh
.ifdef JPG_PROG
	lda _jprog              ; (the DC scan: no AC in it)
	jne bk_end
.endif
	lda #1                  ; AC
	sta zk
.if .defined(JPG_FASTHUF) && .defined(JPG_SCALED)
	lda jbs                 ; (V321) 1/8, 1/4, 1/2: loops of their own
	cmp #8
	beq bk_ac
	cmp #1
	jeq ac1
	jmp acf
.endif
.ifdef JPG_FASTHUF
bk_ac:	jsr peek                ; (V321) the next 8 bits' lookup
	tay
fta = *
	lda $FFFF,y
	beq bk_long
	tax
	and #15
	beq bk_code
	jsr eat                 ; a code and its value: its bits used
	txa
	lsr a                   ; the run
	lsr a
	lsr a
	lsr a
	clc
	adc zk
	sta zk
	cmp #64
	jcs bk_bad
ftb = *
	lda $FFFF,y             ; the value
	sta zv
	bmi bk_neg
	stz zv+1
	jmp bk_val
bk_neg:	lda #$FF
	sta zv+1
	jmp bk_val
bk_code:	txa                     ; the code alone (its length): the symbol, then its value
	lsr a
	lsr a
	lsr a
	lsr a
	jsr eat
ftc = *
	lda $FFFF,y
	bra bk_sym
bk_long:	jsr hlong               ; (a code of 9-16 bits)
	jcs bk_bad
bk_sym:
.else
bk_ac:	jsr hac
	jcs bk_bad
.endif
	tax
	and #15
	bne bk_v
	cpx #$F0                ; ZRL: 16 zeros
	bne bk_end                ; (EOB)
	lda zk
	clc
	adc #16
	sta zk
	cmp #64
	bcc bk_ac
	beq bk_end
	bra bk_bad
bk_v:	pha                     ; the run, then the value
	txa
	lsr a
	lsr a
	lsr a
	lsr a
	clc
	adc zk
	sta zk
	cmp #64
	bcs bk_badp
	pla
	jsr receive
bk_val:	inc anyac
	lda jbs
	cmp #8
.ifdef JPG_SCALED
	jne bk_fold
.else
	bne bk_nx                 ; (1/8: the AC not needed)
.endif
	jsr dequant
	ldx zk                  ; coef[zz[k]]
	ldy zz,x
	lda zd
	sta coefl,y
	lda zd+1
	sta coefh,y
	ldx nzn
	tya
	sta nzl,x
	inc nzn
	and #7
	tax
	lda bit8,x
	tsb colany
	cpy #8
	bcc bk_nx
	tsb colac
bk_nx:	inc zk
	lda zk
	cmp #64
	jcc bk_ac
bk_end:	clc
	rts
bk_badp:	pla
bk_bad:	sec
	rts
.if .defined(JPG_FASTHUF) && .defined(JPG_SCALED)
;---------------------------------------------------------------- (V321) 1/2, 1/4
; the AC coefficients below 4 to their places (fz4, fz2: fzt's, patched by jinit),
; dequantised (+-1 the table's entry; else VERA FX's product or the
; shifts'), no list of them: the IDCT finds its columns, the 4 x 4 cleared
acf:
acfx = *
	ldx bo2                 ; the next 8 bits (peek's, here)
	beq af_p0
	lda f1
	jmp (aprt,x)
af_p0:	lda f0
acfp = *
	tay
afta = *
	lda $FFFF,y
	jeq af_long
	tax
	and #15
	jeq af_code
	asl a                   ; the code and its value: their bits used
	adc bo2
	cmp #16
	bcc af_s
	sbc #16
	sta bo2
	lda f1                  ; (shift's, here)
	sta f0
	lda _jmark
	bne af_m
	phy
	ldy _jidx
	lda _ln,y
	cmp #$FF
	beq af_n
	iny
	beq af_n
	sty _jidx
	ply
	sta f1
	bra af_r
af_n:	jsr nextbyte
	ply
	sta f1
	bra af_r
af_m:	stz f1                  ; (zeros after a marker)
	bra af_r
af_s:	sta bo2
af_r:	txa                     ; k = zk + the run; zk = k + 1
	lsr a
	lsr a
	lsr a
	lsr a
	clc
	adc zk
	cmp #64
	jcs bk_bad
	tax
	inc a
	sta zk
aftb = *
	lda $FFFF,y             ; the value
	sta zv
afz = *
	lda $FFFF,x             ; its fold
	cmp #$FF
	jeq af_nx
	sta gfold
	txa
	ora qn64
	tax
	lda zv
	cmp #1
	beq af_p1
	cmp #$FF
	beq af_m1
	bit fxuse               ; (VERA FX's product, here; else dqmul's shifts)
	bpl af_sf
	sta CACHE
	cmp #$80                ; (its high byte)
	lda #0
	bcc af_hi
	lda #$FF
af_hi:	sta CACHE+1
	lda jqlo,x
	sta CACHE+2
	lda jqhi,x
	sta CACHE+3
	stz VD0
	lda #<SCR
	sta VAL
	lda VD1
	sta zd
	lda VD1
	sta zd+1
	lda #<(SCR + 1)
	sta VAL
	bra af_add
af_sf:	tay
	lda #0
	cpy #$80
	bcc af_h2
	lda #$FF
af_h2:	sta zv+1
	jsr dqsoft
	bra af_add
af_p1:	lda jqlo,x
	sta zd
	lda jqhi,x
	sta zd+1
	bra af_add
af_m1:	sec
	lda #0
	sbc jqlo,x
	sta zd
	lda #0
	sbc jqhi,x
	sta zd+1
af_add:	lda gfold
	and #$3F
	tay
	bit gfold
	bvs af_sub
	clc
	lda coefl,y
	adc zd
	sta coefl,y
	lda coefh,y
	adc zd+1
	sta coefh,y
	bra af_nx
af_sub:	sec
	lda coefl,y
	sbc zd
	sta coefl,y
	lda coefh,y
	sbc zd+1
	sta coefh,y
af_nx:	lda zk
	cmp #64
	jcc acfx
	clc
	rts
af_long:	jsr hlong               ; (a code of 9-16 bits)
	jcs bk_bad
	bra af_sym
af_code:	txa                     ; the code alone: its length, the symbol, its value's bits
	lsr a
	lsr a
	lsr a
	lsr a
	jsr eat
aftc = *
	lda $FFFF,y
af_sym:	tax
	and #15
	bne af_v
	cpx #$F0                ; ZRL: 16 zeros; else EOB
	bne af_end
	lda zk
	clc
	adc #16
	sta zk
	cmp #65
	jcc acfx
	jmp bk_bad
af_end:	clc
	rts
af_v:	pha                     ; k = zk + the run; the value, 16 bits
	txa
	lsr a
	lsr a
	lsr a
	lsr a
	clc
	adc zk
	cmp #64
	bcs af_bp
	sta zk
	pla
	jsr receive
	ldx zk
	inc zk
	lda afz+1               ; (fzt's table)
	sta af_fz+1
	lda afz+2
	sta af_fz+2
af_fz:	lda $FFFF,x
	cmp #$FF
	beq af_nx
	sta gfold
	stx zk                  ; (dqidx's k)
	jsr dqidx
	inc zk
	jsr dqmul
	jmp af_add
af_bp:	pla
	jmp bk_bad

;---------------------------------------------------------------- (V321) 1/8
; the AC coefficients' bits passed over (the DC alone is shown)
ac1:
ac1x = *
	ldx bo2
	beq a1_p0
	lda f1
	jmp (a1rt,x)
a1_p0:	lda f0
ac1p = *
	tay
a1ta = *
	lda $FFFF,y
	beq a1_long
	tax
	and #15
	beq a1_code
	asl a
	adc bo2
	cmp #16
	bcc a1_s
	sbc #16
	sta bo2
	lda f1                  ; (shift's, here)
	sta f0
	lda _jmark
	bne a1_m
	phy
	ldy _jidx
	lda _ln,y
	cmp #$FF
	beq a1_n
	iny
	beq a1_n
	sty _jidx
	ply
	sta f1
	bra a1_r
a1_n:	jsr nextbyte
	ply
	sta f1
	bra a1_r
a1_m:	stz f1                  ; (zeros after a marker)
	bra a1_r
a1_s:	sta bo2
a1_r:	txa                     ; zk += the run + 1
	lsr a
	lsr a
	lsr a
	lsr a
	sec
	adc zk
	sta zk
	cmp #64
	jcc ac1x
	beq a1_end
	jmp bk_bad
a1_long:	jsr hlong
	jcs bk_bad
	bra a1_sym
a1_code:	txa
	lsr a
	lsr a
	lsr a
	lsr a
	jsr eat
a1tc = *
	lda $FFFF,y
a1_sym:	tax
	and #15
	bne a1_v
	cpx #$F0
	bne a1_end
	lda zk
	clc
	adc #16
	sta zk
	cmp #65
	jcc ac1x
	jmp bk_bad
a1_end:	clc
	rts
a1_v:	tay                     ; s, the value's bits passed over
	txa
	lsr a
	lsr a
	lsr a
	lsr a
	sec
	adc zk
	sta zk
	cmp #65
	jcs bk_bad
	tya
	cmp #9
	bcc a1_e
	sbc #8
	pha
	lda #8
	jsr eat
	pla
a1_e:	jsr eat
	lda zk
	cmp #64
	jcc ac1x
	clc
	rts
.endif

.ifdef JPG_SCALED
bk_fold:	cmp #1                  ; (V321) 1/2, 1/4: the coefficient onto its fold (fz4, fz2)
	jeq bk_nx                 ; (1/8: the AC not needed)
	ldy zk
fzt = *
	lda $FFFF,y
	cmp #$FF
	jeq bk_nx
	sta gfold
	jsr dequant
	lda gfold
	and #$3F
	tay
	bit gfold
	bvs bk_sub
	clc
	lda coefl,y
	adc zd
	sta coefl,y
	lda coefh,y
	adc zd+1
	sta coefh,y
	bra bk_mark
bk_sub:	sec
	lda coefl,y
	sbc zd
	sta coefl,y
	lda coefh,y
	sbc zd+1
	sta coefh,y
bk_mark:	ldx nzn
	tya
	sta nzl,x
	inc nzn
	and #7
	tax
	lda bit8,x
	tsb colany
	cpy #8
	jcc bk_nx
	tsb colac
	jmp bk_nx
.endif

; the coefficients written back to 0
clear:	ldy nzn
	beq @r
@l:	ldx nzl-1,y
	stz coefl,x
	stz coefh,x
	dey
	bne @l
@r:	stz coefl
	stz coefh
	rts

; pix to the block's place (jbd), then the place moved to the next MCU's
store:	ldx blk
	lda jbinc,x
	sta zt
	txa
	asl a
	tax
	lda jbstr,x
	sta zv
	lda jbstr+1,x
	sta zv+1
	lda blk                 ; (x = blk * 3)
	asl a
	adc blk
	tax
	lda jbd,x
	sta zc
	lda jbd+1,x
	sta zc+1
	lda jbd+2,x
	sta znib
	stz VCTRL
	ldy #0                  ; pix's next
@row:	clc                     ; PIC_WORK ($09600) + the place
	lda zc
	sta VAL
	lda zc+1
	adc #WORKH
	sta VAM
	lda znib
	adc #WORKB
	ora zt
	sta VAH
	lda jbs
	cmp #8
.ifdef JPG_SCALED
	beq @eight
	cmp #1
	beq @one
	tax                     ; (V321) 1/2, 1/4: jbs samples a row
@g:	lda pix,y
	sta VD0
	iny
	dex
	bne @g
	bra @nr
@eight:
.else
	bne @one
.endif
	.repeat 8
	lda pix,y
	sta VD0
	iny
	.endrepeat
@nr:	clc                     ; the next row
	lda zc
	adc zv
	sta zc
	lda zc+1
	adc zv+1
	sta zc+1
	bcc @nc
	inc znib
.ifdef JPG_SCALED
@nc:	cpy bs2
.else
@nc:	cpy #64
.endif
	bne @row
	bra @next
@one:	lda pix
	sta VD0
@next:	lda blk                 ; jbd += jbstep
	asl a
	adc blk
	tax
	ldy blk
	clc
	lda jbd,x
	adc jbstep,y
	sta jbd,x
	bcc @r
	inc jbd+1,x
	bne @r
	inc jbd+2,x
@r:	rts

; jmcu: the MCU's blocks to the planes (perr when damaged)
jmcu:	stz blk
@b:	PSTART
	bit fxuse
	bpl @1
	jsr fxon
@1:	jsr block
	bcc @2
	bit fxuse
	bpl @e
	jsr fxoff
@e:	lda #PE_DATA
	sta _perr
	rts
@2:	PSTOP 0
	PSTART
.ifdef JPG_CROP
	jsr cropped
	bcs @sk
.endif
.ifdef JPG_ROVL
	jsr idctcall
.else
	jsr idct
.endif
@sk:	bit fxuse
	bpl @3
	jsr fxoff
@3:	jsr clear
	PSTOP 4
	PSTART
	jsr store
	PSTOP 8
	inc blk
	lda blk
	cmp jnblk
	bne @b
	rts

.ifdef JPG_CROP
; (V451) carry set: the MCU (mx, jmy) is outside the window (pc_on, 8 x 8
; blocks), its IDCT not wanted
cropped:
	lda _pc_on
	beq @in
	lda jbs
	cmp #8
	bne @in
	lda mx                  ; mx < jmx0
	cmp _jmx0
	lda mx+1
	sbc _jmx0+1
	bcc @out
	lda _jmx1               ; jmx1 < mx
	cmp mx
	lda _jmx1+1
	sbc mx+1
	bcc @out
	lda jmy
	cmp _jmy0
	lda jmy+1
	sbc _jmy0+1
	bcc @out
	lda _jmy1
	cmp jmy
	lda _jmy1+1
	sbc jmy+1
	bcc @out
@in:	clc
	rts
@out:	sec
	rts
.endif

;---------------------------------------------------------------- the rows
.ifdef JPG_ROVL
PIC_CODE JPG_ROVL
.endif
; the input pixel into the sums (the first as it is: the high bytes are 0)
addsum:	lda nsum
	bne @add
	inc nsum
	lda cr
	sta sr
	lda cg
	sta sg
	lda cb
	sta sbl
	rts
@add:	clc
	lda cr
	adc sr
	sta sr
	bcc @1
	inc sr+1
@1:	clc
	lda cg
	adc sg
	sta sg
	bcc @2
	inc sg+1
@2:	clc
	lda cb
	adc sbl
	sta sbl
	bcc @3
	inc sbl+1
@3:	inc nsum
	rts

; (PIXEL, accx >= pw: carry set, a = accx's high byte - pw's) the pixel
; with the ones summed before it shown, then again while accx >= pw
emitpx:	sta accx+1
	lda accx
	sbc _pw
	sta accx
	lda nsum
	beq @d                  ; (alone: as it is)
	cmp #1
	bne @3
	sec                     ; (one before it: (a + b + 1) / 2)
	lda cr
	adc sr
	ror a
	sta cr
	sec
	lda cg
	adc sg
	ror a
	sta cg
	sec
	lda cb
	adc sbl
	ror a
	sta cb
	stz nsum
	bra @d
@3:	jsr addsum
	ldx #0
	jsr mean
	sta cr
	ldx #2
	jsr mean
	sta cg
	ldx #4
	jsr mean
	sta cb
	stz nsum
	stz sr
	stz sr+1
	stz sg
	stz sg+1
	stz sbl
	stz sbl+1
@d:	jsr _jpg_px
@l:	lda accx
	cmp _pw
	lda accx+1
	sbc _pw+1
	bcc @r
	sta accx+1
	lda accx
	sbc _pw
	sta accx
	jsr _jpg_px
	bra @l
@r:	rts

; (sum + nsum / 2) / nsum for the sum at sr + x -> a (nsum >= 2)
mean:	lda nsum
	cmp #2
	bne @g
	lda sr,x                ; (2: (sum + 1) / 2)
	clc
	adc #1
	sta zd
	lda sr+1,x
	adc #0
	lsr a
	lda zd
	ror a
	rts
@g:	lsr a
	clc
	adc sr,x
	sta zd
	lda sr+1,x
	adc #0
	sta zd+1
	lda #0
	ldy #16
@b:	asl zd
	rol zd+1
	rol a
	bcs @s
	cmp nsum
	bcc @n
@s:	sbc nsum
	inc zd
@n:	dey
	bne @b
	lda zd
	rts

; the input pixel cr, cg, cb (png.c's pixel): accx += pow_; shown when
; accx >= pw (with the ones summed before it), else summed
.macro PIXEL
	clc
	lda accx
	adc _pow_
	sta accx
	lda accx+1
	adc _pow_+1
	sta accx+1
	lda accx
	cmp _pw
	lda accx+1
	sbc _pw+1
	bcc :+
	jsr emitpx
	bra :++
:	jsr addsum
:
.endmacro

; y + the difference (drl/drh at x) -> a, 0-255
.macro CLAMP lo, hi
	clc
	adc lo
	tay
	lda hi
	adc #0
	beq :++
	bmi :+
	ldy #$FF
	bra :++
:	ldy #0
:	tya
.endmacro

; jrow: a row of the MCU row (jya, jca) out: shown jshow times (accy),
; the sink's (_jpg_rowgo, _jpg_px, _jpg_row); iy + 1
jrow:
.ifndef JPG_ROVL
	PSTART
.endif
	stz jshow
	clc
	lda accy
	adc _poh
	sta accy
	lda accy+1
	adc _poh+1
	sta accy+1
@s:	lda accy
	cmp _ph
	lda accy+1
	sbc _ph+1
	bcc @c
	sta accy+1
	lda accy
	sbc _ph
	sta accy
	inc jshow
	bra @s
@c:	lda jshow
	jeq @none
.ifdef JPG_CROP
	lda _pc_on              ; (V451) the rows outside the window: counted only
	beq @in
	clc                     ; joy + jshow <= pc_y
	lda _joy
	adc jshow
	sta sr
	lda _joy+1
	adc #0
	sta sr+1
	lda _pc_y
	cmp sr
	lda _pc_y+1
	sbc sr+1
	bcs @skip
	lda _joy                ; joy >= pc_y1
	cmp _pc_y1
	lda _joy+1
	sbc _pc_y1+1
	bcc @in
@skip:	lda sr
	sta _joy
	lda sr+1
	sta _joy+1
	jmp @none
@in:
.endif
	jsr _jpg_rowgo          ; (the sink's row)
	stz accx
	stz accx+1
	stz nsum
	stz sr
	stz sr+1
	stz sg
	stz sg+1
	stz sbl
	stz sbl+1
	stz VCTRL               ; port 0: the Y row
	lda jya
	sta VAL
	lda jya+1
	sta VAM
	lda jya+2
	ora #$10
	sta VAH
	lda #1
	sta VCTRL               ; port 1: CbCr
	lda jca
	sta VAL
	lda jca+1
	sta VAM
	lda jca+2
	ora #$10
	sta VAH
	stz VCTRL
	lda _pw
	sta pcnt
	lda _pw+1
	sta pcnt+1
.ifdef JPG_ROVL
	lda rgray
.else
	lda jgray
.endif
	jne @gray
	lda #1
	sta hcnt
@px:	dec hcnt                ; a chroma sample every jhmax pixels
	bne @same
.ifdef JPG_ROVL
	lda rhmax
.else
	lda jhmax
.endif
	sta hcnt
	ldy VD1                 ; Cb
	ldx VD1                 ; Cr
	lda rcrl,x
	sta drl
	cpx #$80                ; (the high byte: $FF below 128)
	lda #$FF
	adc #0
	sta drh
	lda bcbl,y
	sta dbl
	cpy #$80
	lda #$FF
	adc #0
	sta dbh
	stz dgh                 ; green: gcb + gcr (8 bits each, signed)
	lda gcb,y
	bpl @g1
	dec dgh
@g1:	clc
	adc gcr,x
	sta dgl
	lda gcr,x
	bpl @g2
	dec dgh
@g2:	lda dgh
	adc #0
	sta dgh
@same:	lda VD0                 ; Y
	tax
	CLAMP drl, drh
	sta cr
	txa
	CLAMP dgl, dgh
	sta cg
	txa
	CLAMP dbl, dbh
	sta cb
	PIXEL
	lda pcnt
	bne @p1
	dec pcnt+1
@p1:	dec pcnt
	lda pcnt
	ora pcnt+1
	jne @px
	jmp @pad
@gray:	lda VD0
	sta cr
	sta cg
	sta cb
	PIXEL
	lda pcnt
	bne @p2
	dec pcnt+1
@p2:	dec pcnt
	lda pcnt
	ora pcnt+1
	bne @gray
@pad:
@out:	jsr _jpg_row            ; (the sink's: once for each output row)
	inc _joy
	bne @o1
	inc _joy+1
@o1:	dec jshow
	bne @out
@none:
.ifndef JPG_ROVL
	PSTOP 12
.endif
	rts

.ifdef JPG_ROVL
; (V321) _jrinit: the colour tables (jinit's, in the rows' overlay)
_jrinit: ldy #0
@t:	sty rcnt
	tya
	asl a
	asl a
	tax
	lda rktab,x
	sta x0
	lda rktab+1,x
	sta x0+1
	lda rktab+2,x
	sta x1
	lda rktab+3,x
	sta x1+1
	stz rma
	lda #$80
	sta rma+1
	stz rma+2
	stz rma+3
	ldx #128
@s:	sec
	lda rma
	sbc x0
	sta rma
	lda rma+1
	sbc x0+1
	sta rma+1
	lda rma+2
	sbc x1
	sta rma+2
	lda rma+3
	sbc x1+1
	sta rma+3
	dex
	bne @s
	ldy rcnt
	lda rtlo_l,y
	sta zc
	lda rtlo_h,y
	sta zc+1
	ldy #0
@i:	lda rma+2
	sta (zc),y
	clc
	lda rma
	adc x0
	sta rma
	lda rma+1
	adc x0+1
	sta rma+1
	lda rma+2
	adc x1
	sta rma+2
	lda rma+3
	adc x1+1
	sta rma+3
	iny
	bne @i
	ldy rcnt
	iny
	cpy #4
	jne @t
	jmp jrprod
PIC_RO JPG_ROVL
rktab:	.dword 91881, 116130, $FFFFA7E6, $FFFF492E
rtlo_l:	.byte <rcrl, <bcbl, <gcb, <gcr
rtlo_h:	.byte >rcrl, >bcbl, >gcb, >gcr

; the rows' call from the MCUs' overlay (main RAM)
.segment "CODE"
jrowcall:
	lda $00
	pha
	lda _jpg_rbank
	sta $00
	jsr jrow
	pla
	sta $00
	rts
PIC_CODE JPG_OVL
.endif

;---------------------------------------------------------------- the start
; jinit: the colour tables (floor((k * (i - 128) + 32768) / 65536)), the
; bits, the predictors, accy, the profile
_jinit:	jsr jfxcheck
	lda _jnofx
	beq @fx
	stz _jfx
@fx:
.ifdef JPG_ROVL
	lda jhmax               ; (the rows' copies)
	sta rhmax
	lda jgray
	sta rgray
.else
	ldy #0                  ; the four tables
@t:	sty cntb
	tya
	asl a
	asl a
	tax
	lda ktab,x              ; k (x0, x1)
	sta x0
	lda ktab+1,x
	sta x0+1
	lda ktab+2,x
	sta x1
	lda ktab+3,x
	sta x1+1
	stz ma                  ; ma..ma+3 = 32768 - 128 k
	lda #$80
	sta ma+1
	stz ma+2
	stz ma+3
	ldx #128
@s:	sec
	lda ma
	sbc x0
	sta ma
	lda ma+1
	sbc x0+1
	sta ma+1
	lda ma+2
	sbc x1
	sta ma+2
	lda ma+3
	sbc x1+1
	sta ma+3
	dex
	bne @s
	ldy cntb                ; the table's addresses (lo, hi)
	lda tlo_l,y
	sta zc
	lda tlo_h,y
	sta zc+1
	ldy #0
@i:	lda ma+2                ; the entry: bits 16-23, 24-31
	sta (zc),y
	clc                     ; + k
	lda ma
	adc x0
	sta ma
	lda ma+1
	adc x0+1
	sta ma+1
	lda ma+2
	adc x1
	sta ma+2
	lda ma+3
	adc x1+1
	sta ma+3
	iny
	bne @i
	ldy cntb
	iny
	cpy #4
	jne @t
.endif
	stz lastdc
	stz lastdc+1
	stz lastac
	stz lastac+1
.ifdef JPG_SCALED
	lda _jfx                ; (V321) FX for every size (the products the same)
	sta fxuse
	lda jbs                 ; jbs * jbs; the fold's table
	tax
	lda bsq,x
	sta bs2
	lda #<fz4
	ldy #>fz4
	cpx #4
	beq @fz
	lda #<fz2
	ldy #>fz2
@fz:	sta fzt+1
	sty fzt+2
.ifdef JPG_FASTHUF
	sta afz+1
	sty afz+2
.endif
.ifdef JPG_ROVL
	lda jbs                 ; (the IDCT's, in the rows' overlay: _jrinit patches its products)
	sta rbs
.else
	jsr mtabs               ; (the 4-point's products)
	ldx #0                  ; the IDCT's products: FX's or the shifts'
	bit _jfx
	bmi @m
	ldx #10
@m:	ldy #0
@mj:	lda mtab,x
	sta m1+1,y
	lda mtab+1,x
	sta m1+2,y
	inx
	inx
	iny
	iny
	iny
	cpy #12
	bne @mj
	ldy #0
	lda mtab,x              ; (m8, the 2-point's)
	sta m8+1
	lda mtab+1,x
	sta m8+2
.endif
.else
	lda jbs                 ; FX for 8 x 8 blocks
	cmp #8
	lda #0
	bcc @f8
	lda _jfx
@f8:	sta fxuse
	ldx #0                  ; the IDCT's products: FX's or the shifts'
	bit _jfx
	bmi @m
	ldx #8
@m:	ldy #0
@mj:	lda mtab,x
	sta m1+1,y
	lda mtab+1,x
	sta m1+2,y
	inx
	inx
	iny
	iny
	iny
	cpy #12
	bne @mj
.endif
	lda #$80
	sta zbuf
	stz _jmark
.ifdef JPG_FASTHUF
	jsr fifo
.endif
	ldx #5
@z:	stz jpred,x
	dex
	bpl @z
	stz accy
	stz accy+1
	stz _joy
	stz _joy+1
	stz phase
	stz mx
	stz mx+1
	stz ry
	stz rcount
	stz rcount+1
	stz iy
	stz iy+1
.ifdef JPG_CROP
	stz jmy
	stz jmy+1
.endif
	jsr places
	ldx #63
@c:	stz coefl,x
	stz coefh,x
	dex
	bpl @c
.ifdef JPEG_PROF
	ldx #15
@pz:	stz _prof,x
	dex
	bpl @pz
.endif
	rts

; the blocks' places at an MCU row's start; the rows' addresses at its first
places:	ldx #0
	ldy #0
@b:	lda jbd0,x
	sta jbd,y
	lda jbd0+1,x
	sta jbd+1,y
	lda #0
	sta jbd+2,y
	inx
	inx
	iny
	iny
	iny
	cpx #NBLK*2
	bne @b
	stz jya                 ; (PIC_WORK: $09600)
	lda #WORKH
	sta jya+1
.if WORKB
	lda #WORKB
	sta jya+2
.else
	stz jya+2
.endif
	clc
	lda jcbase
	sta jca
	lda jcbase+1
	adc #WORKH
	sta jca+1
	lda #WORKB
	adc #0
	sta jca+2
	rts

; jstep(frames): about frames' worth of decoding: 0 more to come, 1 done,
; PE_* (without PIC_SLICE: all of it)
_jstep:	sta frames
.ifdef PIC_SLICE
	lda _ser_frames
	sta t0
	lda _ser_frames+1
	sta t0+1
.endif
@l:	lda _perr
	jne @ret
	lda phase
	bne @row
	lda jdri                ; a restart interval's end?
	ora jdri+1
	beq @m
	lda rcount
	cmp jdri
	bne @m
	lda rcount+1
	cmp jdri+1
	bne @m
	stz rcount
	stz rcount+1
	jsr jrestart
@m:	inc rcount
	bne @1
	inc rcount+1
@1:	jsr jmcu
	inc mx
	bne @2
	inc mx+1
@2:	lda mx
	cmp jmcux
	jne @t
	lda mx+1
	cmp jmcux+1
	jne @t
	inc phase               ; the MCU row's rows next
	stz ry
	jmp @t
.ifdef JPG_ROVL
@row:	jsr jrowcall
.else
@row:	jsr jrow
.endif
	inc iy
	bne @3
	inc iy+1
@3:	lda iy                  ; iy >= ph: done
	cmp _ph
	lda iy+1
	sbc _ph+1
	bcc @4
	lda _perr
	bne @ret
	lda _jw                 ; (the picture's size again, for the status bar)
	sta _pw
	lda _jw+1
	sta _pw+1
	lda _jh
	sta _ph
	lda _jh+1
	sta _ph+1
	lda #1
@ret:	rts
@4:	inc ry
	lda ry
	cmp jyrows
	bne @5
	stz phase               ; the next MCU row
	stz mx
	stz mx+1
.ifdef JPG_CROP
	inc jmy
	bne @7
	inc jmy+1
@7:
.endif
	jsr places
	jmp @t
@5:	clc                     ; the next row: Y's, CbCr's when its row changes
	lda jya
	adc jystr
	sta jya
	lda jya+1
	adc jystr+1
	sta jya+1
	bcc @6
	inc jya+2
@6:	lda ry
	and jvmask
	jne @t
	clc
	lda jca
	adc jcstr
	sta jca
	lda jca+1
	adc jcstr+1
	sta jca+1
	bcc @t
	inc jca+2
@t:
.ifdef PIC_SLICE
	sec
	lda _ser_frames
	sbc t0
	tax
	lda _ser_frames+1
	sbc t0+1
	bne @no                 ; (a long time)
	cpx frames
	jcc @l
@no:	lda #0
	rts
.else
	jmp @l
.endif
