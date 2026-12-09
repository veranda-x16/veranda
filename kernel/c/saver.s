; Veranda bank C: the screen saver (DECISIONS V350)
;
; After blankDelay seconds without input (bank G2's Idle, kernel/g2/
; feedback.s) the settings' byte PREFS_SAVER chooses: blanking as before
; (V184: VERA's output off, bank G2's Blank), or one of the savers here:
; SAVER_PIPES, SAVER_STARS, SAVER_CLOCK. The program underneath keeps
; running; the saver runs in the interrupt (irq.s maps this bank after
; bank G2's FbIrq while kSaver is not 0), a small step a frame: its start
; and its end are cut into steps too (none over about 5,000 cycles: the
; interrupt is never held off long, the serial driver's polls and a
; program's own interrupt work go on).
;
; What it borrows, and puts back at the wake:
; - DC_VIDEO's layer bits 4-5 off (bit 6, the sprites, on): the program's
;   screen is not shown, nothing of it is touched. screenSaver ($057E,
;   the API's) = $80 + the layer bits as the program has them: the
;   kernel's and the SDK's readers of those bits OR it in. A layer turned
;   on while it runs (a mode set, the colour map, a program's own) ends
;   it: kKeyAct as if a key came, and the program's layers kept.
; - DC_HSCALE and DC_VSCALE $40 (320 x 240: an 8-pixel picture is 16 on
;   the screen); each back unless the program set its own meanwhile.
; - Palette rows 0, 1 (every entry the saver's dark ground: the kernel's
;   pointer, its text prompt and a program's sprites in those rows vanish
;   with the layers) and 11-15 (the saver's colours); each entry back
;   unless the program wrote another value meanwhile.
; - VRAM $1F800-$1F95F (352 bytes of $1F800-$1F9BF, between the ROM's
;   character set and the PSG, which neither Veranda nor the ROM uses):
;   the pictures, 4 bpp: a pipe across (32 x 8), a pipe down (8 x 32), a
;   joint, a star, a dot (8 x 8); kept and put back.
; - Sprites 8-127, only when all of them are zero (SetVideoMode leaves
;   them so; else the screen is blanked instead): each one the saver used
;   (its picture in that VRAM) zeroed again.
; - Sprites 0-7 (the pointer, the prompt, a program's): their z-depth 0
;   (in the ground's colours they would still cover the saver's), each
;   frame again if the program wrote byte 6 meanwhile; at the wake each
;   one byte 6 as the program last wrote it, unless it wrote another
;   since the saver's (a prompt's blink, written as the saver had it,
;   shows on until its next blink).
;
; The kinds (kSaver bits 0-1): 1 pipes (a pipe grows from cell to cell of
; a 10 x 7 grid, turning now and then, a joint at each turn, over one it
; crosses straight on, a new pipe in the next colour when it is stuck;
; the screen full or the sprites used up: a pause, the pipes taken away
; oldest first, again), 2 stars (96 in three layers drifting left at three
; speeds, one at a time lit gold), 3 the clock (the kernel's hour and
; minute in segments, the unlit ones dim, the colon blinking each second,
; moving about the screen).
;
; The screen off later: PREFS_SAVER's bits 4-6 (n of 1, 2, 5, 10, 15, 30,
; 60 minutes) after the saver started, VERA's output off as Blank does
; (kBlanked has the output mode from the start, so bank G2's Wake puts it
; back); the saver draws nothing more then.
;
; kSaver (resident): bit 6 starting (bank G2's Idle: blankDelay passed, or
; a preview a second after Preferences asked, SysPrefs PREFS_PREVIEW),
; bit 7 running, bit 5 stop (Idle: the input that wakes; a crash), bit 3
; a preview's (blankDelay 0 does not end it), bit 4 a preview asked for.

.include "kernel.inc"

.export SavIrq
.import kSaver, kSavCfg, kBlanked, kKeyAct

PICS    = $1F800                ; the pictures (VRAM nobody uses)
PICLEN  = 352
P_HSEG  = (PICS >> 5) & 255     ; sprite address bits 5-12 of each picture
P_VSEG  = P_HSEG + 4
P_BALL  = P_HSEG + 8
P_STAR  = P_HSEG + 9            ; a cross
P_DOT   = P_HSEG + 10
P_HI    = (PICS >> 13) & 15     ; byte 1: bits 13-16, 4 bpp
.assert PICS + PICLEN <= VRAM_PSG, error, "saver.s: the pictures reach the PSG"

PALROW1 = VRAM_PALETTE + 11 * 32 ; rows 11-15 (rows 0-1 at VRAM_PALETTE)
BG      = $0012                 ; the ground: a deep night blue
R_DIM   = 11
R_GOLD  = 12
R_SKY   = 15
Z_FRONT = $0C
SZ_H    = $20                   ; 32 wide, 8 high
SZ_V    = $80                   ; 8 wide, 32 high
FIRST   = 8                     ; the sprites: 8-127, the last placed first
LAST    = 127
MID     = 68                    ; (the start and the end look at them in two halves)
INC8    = $40                   ; ADDR_H: the address steps by 8

GW      = 10                    ; the pipes' grid: 10 x 7 cells of 32
GH      = 7
GX      = 16                    ; the first cell's middle
GY      = 24

NSTAR   = 96                    ; the stars: sprites LAST down to LAST - 95
CLOCK0  = LAST - 29             ; the clock: sprites CLOCK0 .. LAST

.segment "SAVBSS"               ; ($BDD0-$BEFF: past the unpack image's most, PKIMG_B + PK_MAX)

palBak:	.res 224                ; palette rows 0, 1, 11-15 as they were
.assert PKIMG_B + PK_MAX <= $BDD0, error, "saver.s: SAVBSS over the unpack image's room"
grid:	.res GW * GH            ; the pipes: 0 empty, 1 a pipe across, 2 down, 3 a joint or a crossing
cx:	.res 1
cy:	.res 1
dir:	.res 1                  ; 0 right, 1 down, 2 left, 3 up
row:	.res 1                  ; the pipe's palette row
alive:	.res 1                  ; $80: a pipe grows
force:	.res 1                  ; $80: across a pipe, straight on next; else the misses
nspr:	.res 1                  ; the next sprite (down from LAST)
phase:	.res 1                  ; 0 growing, 1 the pause, 2 taken away
tmr:	.res 1
.assert * <= C_TASKMSK, error, "saver.s: SAVBSS reaches C_TASKMSK"

.segment "BSS"

picBak:	.res PICLEN
vid:	.res 1                  ; DC_VIDEO as it was
hs:	.res 2                  ; DC_HSCALE, DC_VSCALE as they were
gm:	.res 1                  ; graphMode as it was
st:	.res 1                  ; the start's or the end's step
lo:	.res 1                  ; the first sprite the kind uses
kind:	.res 1
dark:	.res 1                  ; $80: the screen off (PREFS_SAVER's bits 4-6)
frm:	.res 1
fsec:	.res 1
secs:	.res 2
offAt:	.res 2                  ; the seconds to the screen off (0 never)
seed:	.res 2
pipes:	.res 1
nx:	.res 1
ny:	.res 1
tw:	.res 1                  ; the stars: the lit one; the ones placed
ox:	.res 1                  ; the clock: where it is (0-120, 0-168 of 320 x 240)
oy:	.res 1
dx:	.res 1                  ; 1 or $FF
dy:	.res 1
dig:	.res 4
pz:	.res 8                  ; the program's sprites 0-7: byte 6 as it last wrote it
oz:	.res 8                  ; and as the saver left it (its z-depth 0: hidden)

; a sprite's attributes, as written (Put)
s_pic   = r1L
s_hi    = r1H
s_x     = r2
s_y     = r3
s_z     = r4L
s_sz    = r4H

.segment "CODE"

;---------------------------------------------------------------
; the interrupt (irq.s, kSaver not 0)
;---------------------------------------------------------------
SavIrq:
	lda kSaver
	bit #$20
	beq @1
	jmp Stop                ; (the wake, or a crash)
@1:	bit #$40
	beq @2
	jmp Start
@2:	bmi Step
	rts                     ; (a preview asked for: bank G2 starts it)

;---------------------------------------------------------------
; Step: a frame of it
;---------------------------------------------------------------
Step:	stz VERA_CTRL
	lda VERA_DC_VIDEO
	and #$30
	beq @1
	LoadB kKeyAct, $80      ; a layer turned on: back to the program
@1:	jsr Hide0               ; (the program's sprites 0-7 stay hidden)
	bit dark
	bmi @r
	inc frm
	dec fsec
	bne @k
	LoadB fsec, 60
	inc secs
	bne @c
	inc secs+1
@c:	lda offAt
	ora offAt+1
	beq @k
	lda secs
	cmp offAt
	bne @k
	lda secs+1
	cmp offAt+1
	bne @k
	lda VERA_DC_VIDEO       ; the screen off: VERA's output (kBlanked
	and #%01111100          ; has the mode: Wake puts it back)
	sta VERA_DC_VIDEO
	LoadB dark, $80
@r:	rts
@k:	lda kind
	asl
	tax
	jmp (StepT,x)

;---------------------------------------------------------------
; Start, in steps (st): 0, 1 sprites 8-127 zero (else blanking instead);
; 2 the palette's rows kept; 3, 4 the pictures' VRAM kept; 5 the pictures
; written; 6 the palette's rows written; 7 the display the sprites'
; only, the kind's start. Nothing is seen before 7.
;---------------------------------------------------------------
Start:	lda st
	asl
	tax
	inc st
	jmp (StartT,x)

St0:	stz VERA_CTRL
	lda VERA_DC_VIDEO
	sta vid
	and #3
	ora #$80
	sta kBlanked            ; (the wake's key is not passed on: KeyPoll)
	lda #FIRST
	ldx #(MID - FIRST) * 2
	bra Zero
St1:	lda #MID
	ldx #(LAST + 1 - MID) * 2
; sprites a .. a + x / 2 - 1 all zero, else blanking instead (V184)
Zero:	jsr Spr
@z:	lda VERA_DATA0
	ora VERA_DATA0
	ora VERA_DATA0
	ora VERA_DATA0
	bne @blank
	dex
	bne @z
	rts
@blank:	lda vid
	and #%01111100
	sta VERA_DC_VIDEO
	lda kSaver              ; (a preview's stays one: blankDelay 0 keeps it)
	and #$08
	sta kSaver
	stz st
	rts

St2:	jsr PalAt               ; the palette's rows kept
	ldx #0
@p:	lda VERA_DATA0
	sta palBak,x
	inx
	cpx #64
	bne @p
	jsr PalAt1              ; (rows 11-15 after rows 0-1)
	ldx #0
@p1:	lda VERA_DATA0
	sta palBak+64,x
	inx
	cpx #160
	bne @p1
	rts

St3:	jsr PicAt               ; the pictures' VRAM kept, in two halves
	ldx #0
@q:	lda VERA_DATA0
	sta picBak,x
	inx
	cpx #PICLEN / 2
	bne @q
	rts
St4:	jsr PicAt2
	ldx #0
@q:	lda VERA_DATA0
	sta picBak+PICLEN/2,x
	inx
	cpx #PICLEN / 2
	bne @q
	rts

St5:	jsr PicAt               ; the pictures
	ldy #0                  ; the pipe across: 8 rows of 16 bytes
@h:	lda Prof,y
	ldx #16
@h1:	sta VERA_DATA0
	dex
	bne @h1
	iny
	cpy #8
	bne @h
	ldx #32                 ; the pipe down: 32 rows of 4 bytes
@v:	lda VProf
	sta VERA_DATA0
	lda VProf+1
	sta VERA_DATA0
	lda VProf+2
	sta VERA_DATA0
	lda VProf+3
	sta VERA_DATA0
	dex
	bne @v
@b:	lda Pics,x              ; the joint, the star, the dot
	sta VERA_DATA0
	inx
	cpx #96
	bne @b
	rts

St6:	jsr PalAt               ; the palette's rows
	ldx #32
@g:	LoadB VERA_DATA0, <BG
	LoadB VERA_DATA0, >BG
	dex
	bne @g
	jsr PalAt1              ; (rows 11-15 after rows 0-1)
@g1:	lda PalTab,x
	sta VERA_DATA0
	inx
	cpx #160
	bne @g1
	rts

St7:	ldx #7                  ; the program's sprites hidden
	lda #$FF
@o:	sta oz,x
	dex
	bpl @o
	jsr Hide0
	stz VERA_CTRL           ; the display: the sprites only, 320 x 240
	lda vid
	and #$30
	ora #$80
	sta screenSaver
	MoveB VERA_DC_HSCALE, hs
	MoveB VERA_DC_VSCALE, hs+1
	MoveB graphMode, gm
	lda VERA_DC_VIDEO
	and #%10001111
	ora #%01000000
	sta VERA_DC_VIDEO
	LoadB VERA_DC_HSCALE, $40
	sta VERA_DC_VSCALE
	; the kind's start
	lda kSaver
	and #3                  ; (SAVER_KIND 4-7: 0-3, 0 the pipes)
	sta kind
	lda kSaver
	and #$0F
	ora #$80
	sta kSaver
	stz st
	stz dark
	stz frm
	LoadB fsec, 60
	stz secs
	stz secs+1
	lda kSavCfg             ; the screen off after n minutes
	lsr
	lsr
	lsr
	and #$0E
	tax
	lda OffSec,x
	sta offAt
	lda OffSec+1,x
	sta offAt+1
	lda random
	ora #1
	sta seed
	lda random+1
	sta seed+1
	lda kind
	asl
	tax
	jmp (InitT,x)

;---------------------------------------------------------------
; Stop, in steps (st): 0 the saver's sprites hidden (a dark frame); 1
; palette rows 11-15 back; 2 rows 0-1 and the display back (the program
; seen again); 3, 4 the saver's sprites zeroed; 5, 6 the pictures' VRAM
; back (the output mode: bank G2's Wake, before step 0). Started but not
; running yet: the pictures' VRAM back if the start wrote them.
;---------------------------------------------------------------
Stop:	bit kSaver
	bmi @run
	bvc @done               ; (a preview's blanking woken)
	lda st                  ; starting: what it wrote back
	cmp #6
	bcc @done
	beq @pic
	jsr Sp1                 ; (the palette's rows)
	jsr Sp2p
@pic:	jsr Sp5                 ; (the pictures)
	jmp Sp6
@done:	stz st
	stz kSaver
	rts
@run:	lda st
	asl
	tax
	inc st
	jmp (StopT,x)

Sp0:	lda lo                  ; the saver's sprites hidden (port 1 at their
	jsr Spr                 ; byte 1, port 0 at byte 6, both stepping 8)
	inc VERA_ADDR_L
	LoadB VERA_ADDR_H, ^VRAM_SPRATTR | INC8
	jsr Port1
	lda VERA_ADDR_L
	eor #7                  ; (byte 1 to byte 6)
	sta VERA_ADDR_L
	ldx lo
@h:	lda VERA_DATA1
	cmp #P_HI
	bne @h1
	stz VERA_DATA0
	bra @h2
@h1:	lda VERA_DATA0
@h2:	inx
	bpl @h
	rts

; the palette: each entry back that is still the saver's (port 1 reads,
; port 0 writes)
Sp1:	jsr PalAt1              ; rows 11-15
	jsr Port1
	ldx #0
@p:	lda PalTab,x
	cmp VERA_DATA1
	bne @no
	lda PalTab+1,x
	cmp VERA_DATA1
	bne @no1
	lda palBak+64,x
	sta VERA_DATA0
	lda palBak+65,x
	sta VERA_DATA0
	bra @n
@no:	lda VERA_DATA1          ; (the program's: kept)
@no1:	lda VERA_DATA0
	lda VERA_DATA0
@n:	inx
	inx
	cpx #160
	bne @p
	rts

Sp2:	jsr Sp2p
	jsr Show0               ; the program's sprites as it last wrote them
	stz VERA_CTRL           ; the display back
	lda VERA_DC_VIDEO
	bit #$30
	bne @sc                 ; a layer the program turned on: its layers
	and #%10001111
	sta kTmp
	lda vid
	and #%01110000
	ora kTmp
	sta VERA_DC_VIDEO
@sc:	lda graphMode           ; a video mode the program set: its scale
	cmp gm
	bne @kept
	lda VERA_DC_HSCALE      ; the scale back, unless set meanwhile
	cmp #$40
	bne @hs
	MoveB hs, VERA_DC_HSCALE
@hs:	lda VERA_DC_VSCALE
	cmp #$40
	bne @kept
	MoveB hs+1, VERA_DC_VSCALE
@kept:	stz screenSaver
	rts

Sp2p:	jsr PalAt               ; rows 0-1
	jsr Port1
	ldx #0
@p:	lda #<BG
	cmp VERA_DATA1
	bne @no
	lda #>BG
	cmp VERA_DATA1
	bne @no1
	lda palBak,x
	sta VERA_DATA0
	lda palBak+1,x
	sta VERA_DATA0
	bra @n
@no:	lda VERA_DATA1          ; (the program's: kept)
@no1:	lda VERA_DATA0
	lda VERA_DATA0
@n:	inx
	inx
	cpx #64
	bne @p
	rts

; the program's sprites 0-7 hidden (V350: its pointer, prompt or own
; would cover the saver's in the ground's colour): each one's byte 6 the
; program wrote since (not the saver's oz) kept in pz, written with its
; z-depth 0
Hide0:	jsr At06
	ldx #0
@l:	lda VERA_DATA1
	cmp oz,x
	beq @same
	sta pz,x
	and #$F3
	sta oz,x
	sta VERA_DATA0
	bra @n
@same:	lda VERA_DATA0          ; (port 0 on)
@n:	inx
	cpx #8
	bne @l
	rts
; and back: each one still the saver's as the program last wrote it
Show0:	jsr At06
	ldx #0
@l:	lda VERA_DATA1
	cmp oz,x
	bne @keep
	lda pz,x
	sta VERA_DATA0
	bra @n
@keep:	lda VERA_DATA0
@n:	inx
	cpx #8
	bne @l
	rts
; ports 0 and 1 at sprite 0's byte 6, stepping 8
At06:	stz VERA_CTRL
	LoadB VERA_ADDR_L, <(VRAM_SPRATTR + 6)
	LoadB VERA_ADDR_M, >(VRAM_SPRATTR + 6)
	LoadB VERA_ADDR_H, ^VRAM_SPRATTR | INC8
	jmp Port1

Sp3:	lda lo                  ; the saver's sprites zeroed: lo-MID, MID-LAST
	ldx #MID
	bra Clr
Sp4:	lda #MID
	cmp lo
	bcs @1
	lda lo
@1:	ldx #LAST + 1
; sprites a .. x - 1 whose byte 1 is the pictures' zeroed (port 1 reads
; byte 1 stepping 8, port 0 writes)
Clr:	stx kTmp+3
	cmp kTmp+3
	bcs @r
	sta kTmp+2
	jsr Spr
	inc VERA_ADDR_L
	LoadB VERA_ADDR_H, ^VRAM_SPRATTR | INC8
	jsr Port1
	dec VERA_ADDR_L
	LoadB VERA_ADDR_H, ^VRAM_SPRATTR | VERA_INC1
	ldx kTmp+2
@s:	lda VERA_DATA1
	cmp #P_HI
	bne @k
	stz VERA_DATA0          ; (8 bytes, unrolled: the step under 5,000 cycles)
	stz VERA_DATA0
	stz VERA_DATA0
	stz VERA_DATA0
	stz VERA_DATA0
	stz VERA_DATA0
	stz VERA_DATA0
	stz VERA_DATA0
	bra @n
@k:	lda VERA_ADDR_L         ; (another's: port 0 on to the next)
	clc
	adc #8
	sta VERA_ADDR_L
	bcc @n
	inc VERA_ADDR_M
@n:	inx
	cpx kTmp+3
	bne @s
@r:	rts

Sp5:	jsr PicAt               ; the pictures' VRAM back, in two halves
	ldx #0
@q:	lda picBak,x
	sta VERA_DATA0
	inx
	cpx #PICLEN / 2
	bne @q
	rts
Sp6:	jsr PicAt2
	ldx #0
@q:	lda picBak+PICLEN/2,x
	sta VERA_DATA0
	inx
	cpx #PICLEN / 2
	bne @q
	stz st                  ; the end
	stz kSaver
	rts

;---------------------------------------------------------------
; VERA's ports at things
;---------------------------------------------------------------
PalAt:	stz VERA_CTRL
	LoadB VERA_ADDR_L, <VRAM_PALETTE
	LoadB VERA_ADDR_M, >VRAM_PALETTE
	LoadB VERA_ADDR_H, ^VRAM_PALETTE | VERA_INC1
	rts
PalAt1:	stz VERA_CTRL
	LoadB VERA_ADDR_L, <PALROW1
	LoadB VERA_ADDR_M, >PALROW1
	LoadB VERA_ADDR_H, ^PALROW1 | VERA_INC1
	rts
; port 1 where port 0 is, stepping as it does (VERA_CTRL 0 after)
Port1:	lda VERA_ADDR_H
	pha
	lda VERA_ADDR_M
	pha
	ldx VERA_ADDR_L
	lda #1
	sta VERA_CTRL
	stx VERA_ADDR_L
	pla
	sta VERA_ADDR_M
	pla
	sta VERA_ADDR_H
	stz VERA_CTRL
	rts
PicAt:	lda #<PICS
	bra PicA
PicAt2:	lda #<(PICS + PICLEN / 2)
PicA:	stz VERA_CTRL
	sta VERA_ADDR_L
	LoadB VERA_ADDR_M, >PICS
	LoadB VERA_ADDR_H, ^PICS | VERA_INC1
	rts
.assert >(PICS + PICLEN / 2) = >PICS, error, "saver.s: PicAt2's page"

; port 0 at sprite a's attributes (byte 0), step 1
Spr:	stz VERA_CTRL
	pha
	lsr
	lsr
	lsr
	lsr
	lsr
	clc
	adc #>VRAM_SPRATTR
	sta VERA_ADDR_M
	pla
	asl
	asl
	asl
	sta VERA_ADDR_L
	LoadB VERA_ADDR_H, ^VRAM_SPRATTR | VERA_INC1
	rts

; sprite a's attributes from s_pic .. s_sz
Put:	jsr Spr
	ldx #0
@l:	lda s_pic,x
	sta VERA_DATA0
	inx
	cpx #8
	bne @l
	rts

; a picture a, 8 x 8 (s_x, s_y, s_sz as set)
Put8:	sta s_pic
	LoadB s_hi, P_HI
	LoadB s_z, Z_FRONT
	rts

; a random byte (xorshift, 16 bits)
Rnd:	lda seed+1
	lsr
	lda seed
	ror
	eor seed+1
	sta seed+1
	ror
	eor seed
	sta seed
	eor seed+1
	sta seed+1
	rts

; a random number below a (a > 0): the high byte of a random byte times a
RndN:	sta kTmp
	jsr Rnd
	sta kTmp+1
	lda #0
	ldx #8
	lsr kTmp+1
@l:	bcc @n
	clc
	adc kTmp
@n:	ror
	ror kTmp+1
	dex
	bne @l
	rts

;---------------------------------------------------------------
; the pipes
;---------------------------------------------------------------
PipeInit:
	LoadB lo, FIRST
	stz force
	ldx #GW * GH - 1
@g:	stz grid,x
	dex
	bpl @g
	LoadB nspr, LAST
	stz phase
	stz alive
	LoadB tmr, 30
	rts

PipeStep:
	lda phase
	beq @grow
	dec tmr
	bne @r
	lsr                     ; (phase 1: the pause over)
	bcc @take
	LoadB phase, 2
	LoadB tmr, 1
	LoadB nx, LAST          ; (the next to take away)
	rts
@take:	inc tmr                 ; one sprite a frame, the oldest first
	lda nx
	cmp nspr
	beq PipeInit
	jsr Spr
	lda #6
	tsb VERA_ADDR_L
	stz VERA_DATA0
	dec nx
@r:	rts
@grow:	dec tmr
	bne @r
	LoadB tmr, 5
	lda nspr
	cmp #FIRST + 3          ; (a move takes two, the end one)
	bcs @g1
	bit alive
	bpl @full
	stz alive
	jsr Cap
	bra @full
@g1:	bit alive
	bmi Move
	; a new pipe at an empty cell (4 tries a move's time, 24 in all)
	ldy #4
@try:	lda #GW
	jsr RndN
	sta cx
	lda #GH
	jsr RndN
	sta cy
	jsr Cell
	lda grid,x
	beq @new
	dey
	bne @try
	inc force               ; (no pipe: the misses; bit 7 a crossing's)
	lda force
	and #$7F
	cmp #6
	bcc @r
@full:	LoadB phase, 1          ; the screen full: a pause, then taken away
	LoadB tmr, 180
	rts
@new:	lda #3
	sta grid,x
	jsr Rnd
	and #3
	sta dir
	stz force
	inc pipes
	lda pipes
	and #3
	ora #R_GOLD
	sta row
	LoadB alive, $80
	jmp Ball                ; its end

; the next move: straight on (or a turn now and then), else turn, else
; the pipe ends
Move:	ldx dir
	bit force
	bmi @st
	jsr Rnd
	cmp #56                 ; (a turn first, 22 %)
	bcs @st
	jsr Turns
	bcc @go
@st:	ldx dir
	jsr Ok
	bcc @go
	bit force
	bmi @end
	jsr Turns
	bcc @go
@end:	stz alive
	jmp Cap
@go:	; segment from (cx, cy) to (nx, ny) in direction x
	phx
	txa
	lsr
	bcs @down
	lda cx                  ; across: from the left cell's middle
	cmp nx
	bcc @l
	lda nx
@l:	jsr XOf
	lda cy
	jsr YOf
	jsr Less4y
	lda #SZ_H
	ldx #P_HSEG
	bra @put
@down:	lda cx
	jsr XOf
	jsr Less4x
	lda cy
	cmp ny
	bcc @u
	lda ny
@u:	jsr YOf
	lda #SZ_V
	ldx #P_VSEG
@put:	ora row
	sta s_sz
	txa
	jsr Put8
	jsr Next
	plx
	; a turn: a joint at the cell left (over both pipes: placed after)
	cpx dir
	stx dir
	beq @nt
	jsr Cell
	lda #3
	sta grid,x
	jsr Ball
@nt:	MoveB nx, cx
	MoveB ny, cy
	jsr Cell
	lda grid,x
	stz force
	beq @mark
	lda #$80                ; across a pipe: straight on next
	sta force
	lda #3
	bra @m
@mark:	lda dir
	and #1
	ina
@m:	sta grid,x
	rts

; the two turns from dir in a random order: c clear with x the one free
Turns:	jsr Rnd
	and #2
	ina                     ; 1 or 3
	clc
	adc dir
	and #3
	tax
	jsr Ok
	bcc @r
	txa
	eor #2
	tax
	jsr Ok
@r:	rts

; the cell from (cx, cy) in direction x free (or a pipe across it, going
; straight on): c clear, nx, ny; x kept
Ok:	lda cx
	clc
	adc Dx,x
	sta nx
	cmp #GW
	bcs @r
	lda cy
	clc
	adc Dy,x
	sta ny
	cmp #GH
	bcs @r
	phx
	lda ny
	asl
	asl
	adc ny
	asl
	adc nx
	tay
	plx
	lda grid,y
	beq @r                  ; (c clear)
	cpx dir                 ; across: straight on over a pipe the other way
	bne @no
	eor #3                  ; (1 across, 2 down: the other way is dir's
	dea                     ; and 1 = 0, ... )
	sta kTmp
	txa
	and #1
	cmp kTmp
	beq @yes
@no:	sec
@r:	rts
@yes:	clc
	rts

; x = the cell (cx, cy)
Cell:	lda cy
	asl
	asl
	adc cy
	asl
	adc cx
	tax
	rts

; s_x = the middle of column a, s_y of row a
XOf:	asl
	asl
	asl
	asl
	asl
	stz s_x+1
	rol s_x+1
	adc #GX
	sta s_x
	bcc @r
	inc s_x+1
@r:	rts
YOf:	asl
	asl
	asl
	asl
	asl
	adc #GY
	sta s_y
	stz s_y+1
	rts
Less4x:	lda s_x
	sec
	sbc #4
	sta s_x
	bcs @r
	dec s_x+1
@r:	rts
Less4y:	lda s_y
	sec
	sbc #4
	sta s_y
	rts

; a joint at (cx, cy)
Cap:
Ball:	lda cx
	jsr XOf
	jsr Less4x
	lda cy
	jsr YOf
	jsr Less4y
	lda row
	sta s_sz
	lda #P_BALL
	jsr Put8
; the sprite placed: the next one down
Next:	lda nspr
	jsr Put
	dec nspr
	rts

;---------------------------------------------------------------
; the stars: sprites LAST down to LAST - 95, star j in layer j mod 3
;---------------------------------------------------------------
StarInit:
	stz nx                  ; (the stars placed)
	stz ny                  ; (the next one's layer)
	stz tw
	LoadB lo, LAST - NSTAR + 1
	rts

; the first 16 frames: 6 stars placed each; then a frame: layer 2 every
; other frame, 1 every 4th, 0 every 8th, one pixel left (at 0 to 327, off
; the right edge); every 16th frame another star of layer 2 lit gold
StarStep:
	lda nx
	cmp #NSTAR
	bcs @run
	lda #6
	sta kTmp+3
@pl:	jsr Rnd                 ; x 0-318, y 0-239
	sta s_x
	stz s_x+1
	jsr Rnd
	and #63
	clc
	adc s_x
	sta s_x
	bcc @x
	inc s_x+1
@x:	lda #240
	jsr RndN
	sta s_y
	stz s_y+1
	ldy ny
	lda StRow,y
	sta s_sz
	lda StPic,y
	jsr Put8
	lda #LAST
	sec
	sbc nx
	jsr Put
	ldy ny
	iny
	cpy #3
	bcc @l
	ldy #0
@l:	sty ny
	inc nx
	dec kTmp+3
	bne @pl
	rts
@run:	lda frm
	ldy #2
	lsr
	bcc @go
	dey
	lsr
	bcc @tw
	dey
	lsr
	bcc @go
	rts
@tw:	lsr                     ; (frames 4n + 1: layer 1; 16n + 1 the lit one)
	bcs @go
	lsr
	bcs @go
	phy
	lda tw
	beq @t1
	jsr Spr7
	LoadB VERA_DATA0, R_SKY
@t1:	lda #NSTAR / 3
	jsr RndN
	sta kTmp
	asl
	adc kTmp                ; x 3 (c clear)
	eor #$FF
	sec
	adc #LAST - 2           ; LAST - 2 - 3j: a star of layer 2
	sta tw
	jsr Spr7
	LoadB VERA_DATA0, R_GOLD
	ply
@go:	tya                     ; layer y: sprites LAST - y, LAST - y - 3, ...:
	eor #$FF                ; their x (bytes 2, 3)
	sec
	adc #LAST
	jsr Spr
	lda #2
	tsb VERA_ADDR_L
@n:	lda VERA_ADDR_L
	ldx VERA_DATA0
	ldy VERA_DATA0
	sta VERA_ADDR_L
	txa
	bne @d
	tya
	bne @d1
	lda #<327
	ldy #>327
	bra @w
@d1:	dey
@d:	dex
	txa
@w:	sta VERA_DATA0
	sty VERA_DATA0
	lda VERA_ADDR_L         ; three sprites down (and the two bytes back)
	sec
	sbc #26
	sta VERA_ADDR_L
	bcs @c
	dec VERA_ADDR_M
@c:	lda VERA_ADDR_M         ; (the stars are sprites 32-127: $1FD00 on)
	cmp #>(VRAM_SPRATTR + 8 * (LAST - NSTAR + 1))
	bcs @n
	rts
.assert <(VRAM_SPRATTR + 8 * (LAST - NSTAR + 1)) = 0, error, "saver.s: the stars' last test"

; port 0 at sprite a's byte 7 (its size and palette row)
Spr7:	jsr Spr
	lda #7
	tsb VERA_ADDR_L
	rts

;---------------------------------------------------------------
; the clock: sprites CLOCK0 .. LAST, 4 digits of 7 segments and the
; colon's two joints, written whole every 4th frame, a pixel further
;---------------------------------------------------------------
ClockInit:
	LoadB ox, 60
	LoadB oy, 84
	LoadB dx, 1
	sta dy
	LoadB lo, CLOCK0
	rts

ClockStep:
	lda frm
	and #3
	beq @mv
	rts
@mv:	lda ox                  ; on, off the edges
	clc
	adc dx
	sta ox
	beq @fx
	cmp #120
	bne @y
@fx:	lda dx
	eor #$FE                ; (1 <-> $FF)
	sta dx
@y:	lda oy
	clc
	adc dy
	sta oy
	beq @fy
	cmp #168
	bne @t
@fy:	lda dy
	eor #$FE
	sta dy
@t:	lda hour                ; the digits
	ldx #0
	jsr Tens
	lda minutes
	ldx #2
	jsr Tens
	lda #CLOCK0             ; the sprites' attributes in one run
	jsr Spr
	ldy #0                  ; digit y
@dg:	ldx dig,y
	lda Seg7,x
	sta kTmp+2
	ldx #0                  ; segment x: a, d, g across; b, c, e, f down
@sg:	lda #P_HSEG
	bit Seg7T,x
	bpl @h
	lda #P_VSEG
@h:	sta VERA_DATA0
	lda #P_HI
	sta VERA_DATA0
	lda Seg7X,x
	clc
	adc DigX,y
	adc ox
	sta VERA_DATA0
	lda #0
	rol
	sta VERA_DATA0
	lda Seg7Y,x             ; (c clear)
	adc oy
	sta VERA_DATA0
	stz VERA_DATA0
	lda #Z_FRONT
	sta VERA_DATA0
	lsr kTmp+2
	lda Seg7T,x
	bcs @lit
	ora #R_DIM
	.byte $2C               ; (bit abs: over the next)
@lit:	ora #R_GOLD
	sta VERA_DATA0
	inx
	cpx #7
	bne @sg
	iny
	cpy #4
	bne @dg
	ldx #20                 ; the colon, blinking
	jsr @col
	ldx #48
@col:	lda #P_BALL
	sta VERA_DATA0
	lda #P_HI
	sta VERA_DATA0
	lda ox
	clc
	adc #100
	sta VERA_DATA0
	lda #0
	rol
	sta VERA_DATA0
	txa                     ; (c clear)
	adc oy
	sta VERA_DATA0
	stz VERA_DATA0
	lda secs
	lsr
	lda #Z_FRONT
	bcc @on
	lda #0
@on:	sta VERA_DATA0
	lda #R_GOLD
	sta VERA_DATA0
	rts

; a (0-99) as two digits at dig + x
Tens:	ldy #0
@l:	cmp #10
	bcc @d
	sbc #10
	iny
	bra @l
@d:	sta dig+1,x
	tya
	sta dig,x
	rts

.segment "RODATA"

; the steps of the start and of the end; the kinds' (kSaver bits 0-1; 0,
; from a SAVER_KIND of 4-7, the pipes)
StartT:	.word St0, St1, St2, St3, St4, St5, St6, St7
StopT:	.word Sp0, Sp1, Sp2, Sp3, Sp4, Sp5, Sp6
StepT:	.word PipeStep, PipeStep, StarStep, ClockStep
InitT:	.word PipeInit, PipeInit, StarInit, ClockInit

; the pipes' shade across (rows of the pipe across, columns of the pipe
; down): the light from above left, 1 the brightest, 5 the darkest
Prof:	.byte $00, $33, $11, $22, $33, $44, $55, $00
VProf:	.byte $03, $12, $34, $50

; 8 x 8 pictures, 4 bpp: the joint, a star, a dot
Pics:	.byte $00, $32, $23, $00
	.byte $02, $11, $23, $40
	.byte $31, $12, $23, $45
	.byte $21, $22, $33, $45
	.byte $32, $23, $34, $45
	.byte $33, $33, $44, $55
	.byte $04, $44, $45, $50
	.byte $00, $55, $55, $00
	.byte $00, $00, $00, $00        ; a star
	.byte $00, $00, $00, $00
	.byte $00, $03, $00, $00
	.byte $00, $31, $30, $00
	.byte $00, $03, $00, $00
	.byte $00, $00, $00, $00
	.byte $00, $00, $00, $00
	.byte $00, $00, $00, $00
	.byte $00, $00, $00, $00        ; a dot
	.byte $00, $00, $00, $00
	.byte $00, $00, $00, $00
	.byte $00, $02, $00, $00
	.byte $00, $00, $00, $00
	.byte $00, $00, $00, $00
	.byte $00, $00, $00, $00
	.byte $00, $00, $00, $00

; palette rows 11-15 ($0RGB): entries 1-5 the shades (1 the lightest),
; the others the ground: dim slate (the clock's unlit segments, the far
; stars), Sunroom's gold, terracotta, sage, sky
.macro Row c1, c2, c3, c4, c5
	.word BG, c1, c2, c3, c4, c5, BG, BG, BG, BG, BG, BG, BG, BG, BG, BG
.endmacro
PalTab:	Row $0668, $0557, $0446, $0335, $0224
	Row $0FFC, $0FD6, $0EB3, $0C82, $0852
	Row $0FDB, $0F97, $0D65, $0A43, $0622
	Row $0DFE, $08DB, $05B9, $0386, $0154
	Row $0FFF, $0BDF, $08AE, $057B, $0346

; PREFS_SAVER's bits 4-6: the screen off after (seconds)
OffSec:	.word 0, 60, 120, 300, 600, 900, 1800, 3600

; the pipes' moves: right, down, left, up
Dx:	.byte 1, 0, $FF, 0
Dy:	.byte 0, 1, 0, $FF

; the stars' layers: the picture, the palette row
StPic:	.byte P_DOT, P_DOT, P_STAR
StRow:	.byte R_DIM, R_SKY, R_SKY

; the clock: segments a-g (bit 0 a) of each digit, their places in a
; digit and their pictures' sizes, the digits' places
Seg7:	.byte $3F, $06, $5B, $4F, $66, $6D, $7D, $07, $7F, $6F
Seg7X:	.byte 4, 32, 32, 4, 0, 0, 4
Seg7Y:	.byte 0, 4, 36, 64, 36, 4, 32
Seg7T:	.byte SZ_H, SZ_V, SZ_V, SZ_H, SZ_V, SZ_V, SZ_H
DigX:	.byte 0, 48, 112, 160
