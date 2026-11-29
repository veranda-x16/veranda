; pcm.s -- Veranda Composer's samples (DECISIONS V224): two voices mixed
; in software into VERA PCM's one stream, 8-bit mono at 12,207 Hz (rate
; 32), from the 60 Hz tick (eng.s calls PcmTick after the music's work).
;
; The stream: each tick writes a frame's bytes, 205 and 5/64 on average
; (VERA's 48,828.125 Hz / 4 against its 59.52 Hz frame: both from the same
; clock, so the level stays put), mixed into a buffer in main RAM, then
; put in the FIFO. The FIFO is kept a little ahead (the start writes 400
; bytes: about 33 ms), so a hit sounds that
; much after the tick that played it, as an FM note sounds within its
; frame. Two guards: the FIFO empty (AUDIO_CTRL bit 6) has a frame's
; bytes more written; its level at a quarter or more (ISR bit 3, AFLOW,
; read without its interrupt) has this frame's writing left out, so a host
; that drains the FIFO slower (the emulator without sound) never fills it.
;
; A voice: the sample's bank and address (pages across consecutive RAM
; banks from $A000), the output bytes left, the pitch step (8.8 fixed
; point: 1.0 at the root; the semitones from a 12-step table, octaves by
; shifts), the volume (4 levels by shifts: 1, 3/4, 1/2, 1/4, from the
; velocity and the slot's own), the tick to stop at (Note and Loop modes;
; $FFFF a Hit), the loop (Loop mode: from the start again while held).
; The first voice is stored into the buffer, the second added to it with
; saturation; no voice, zeros.
;
; In the interrupt (r0-r7 free: the kernel saved them); pcm_start,
; pcm_stop and the slots' table from the main loop.
;
; MIT licence (see LICENSE).

.include "x16hw.inc"
.export PcmTick, PcmHit, _pcm_start, _pcm_stop, _pcm_on, _pcm_mix
.export _pcm_hit
.export _sl_lo, _sl_bank, _sl_hi, _sl_lenl, _sl_lenh, _sl_root, _sl_mode, _sl_vol
.export _pa_slot, _pa_pitch, _pcm_buf, _pcm_cap, _vo_on, PcmAll, PcmOffPit, _pcm_hfr
.import _e_now, _e_rec, YmRec
.importzp ptr1, tmp1

RAMB = $00
NSLOT = 17                      ; (slot 0 unused: 1-16)
NV = 2
RATE = 32                       ; 12,207 Hz

; zero page in the interrupt (r0-r7)
sp_  = $02                      ; r0: the sample's address
cnt  = $04                      ; r1: output bytes left
frac = $06                      ; r2L: the step's fraction so far
si   = $07                      ; r2H: the step's whole part
sf   = $08                      ; r3L: its fraction
vb   = $09                      ; r3H: the sample's bank
n    = $0A                      ; r4L: bytes to mix
vol  = $0B                      ; r4H: the volume's level
md   = $0C                      ; r5L: 0 store, 1 add
k    = $0D                      ; r5H
t0   = $0E                      ; r6
t1   = $0F
run  = $10                      ; r7L: a run's bytes

.segment "BSS"
_pcm_on:	.res 1          ; the stream runs
_pcm_cap:	.res 1          ; (the gate) mix into pcm_buf only, no FIFO
_pcm_buf:	.res 256
acc:		.res 1          ; the 5/64 bytes a frame
_sl_lo:		.res NSLOT      ; each slot: its first byte's address's low byte ...
_sl_bank:	.res NSLOT      ; ... its bank ...
_sl_hi:		.res NSLOT      ; ... page (its address $xx00)
_sl_lenl:	.res NSLOT      ; its length in bytes (at most 32,767)
_sl_lenh:	.res NSLOT
_sl_root:	.res NSLOT      ; the note it sounds at as recorded
_sl_mode:	.res NSLOT      ; 0 hit, 1 note, 2 loop
_sl_vol:	.res NSLOT      ; its own volume's level 0-3
_vo_on:		.res NV
vo_bank:	.res NV
vo_lo:		.res NV
vo_hi:		.res NV
vo_cl:		.res NV
vo_ch:		.res NV
vo_frac:	.res NV
vo_si:		.res NV
vo_sf:		.res NV
vo_vol:		.res NV
vo_age:		.res NV
vo_offl:	.res NV
vo_offh:	.res NV
vo_slot:	.res NV
vo_pit:		.res NV
vo_fr:		.res NV          ; (V246) an audition's frames left (0: none)
_pcm_hfr:	.res 1          ; (V246) the next hit's frames (an audition), 0 none
vo_c0l:		.res NV          ; each voice's first count (Loop: again)
vo_c0h:		.res NV
age:		.res 1
_pa_slot:	.res 1          ; an audition asked for: its slot (0 none) ...
_pa_pitch:	.res 1          ; ... and note
hs:		.res 1          ; (PcmHit) the slot, the note, the velocity
hp:		.res 1
hv:		.res 1
hoffl:		.res 1
hoffh:		.res 1
dvd:		.res 3
dvs:		.res 2

.segment "RODATA"
semi_l:	.byte <256, <271, <287, <304, <323, <342, <362, <384, <406, <431, <456, <483
semi_h:	.byte >256, >271, >287, >304, >323, >342, >362, >384, >406, >431, >456, >483

.segment "CODE"

; void pcm_start(void): the stream from silence: the FIFO emptied, 400
; zero bytes in it, the rate set, every voice off
_pcm_start:
	php
	sei
	stz _vo_on
	stz _vo_on+1
	stz acc
	lda #$80 | 15           ; (the FIFO emptied; 8-bit mono; the volume full)
	sta AUDIO_CTRL
	stz AUDIO_RATE
	ldx #200
@z:	stz AUDIO_DATA
	stz AUDIO_DATA
	dex
	bne @z
	lda #RATE
	sta AUDIO_RATE
	lda #1
	sta _pcm_on
	plp
	rts

; void pcm_stop(void): silent: the rate 0, the FIFO emptied, the voices off
_pcm_stop:
	php
	sei
	stz _pcm_on
	stz AUDIO_RATE
	lda #$80
	sta AUDIO_CTRL
	stz _vo_on
	stz _vo_on+1
	stz _pa_slot
	plp
	rts

; the tick's work: an audition asked for; the voices whose stop tick has
; come off; a frame's bytes mixed into the FIFO
PcmTick:
	lda _pcm_on
	bne @on
	rts
@on:	lda _pa_slot
	beq @np
	sta hs
	stz _pa_slot
	lda _pa_pitch
	sta hp
	lda #100
	sta hv
	lda #$FF
	sta hoffl
	sta hoffh
	lda #30                 ; (V246: half a second, as a key has no release here)
	sta _pcm_hfr
	jsr Hit
@np:	ldx #NV - 1             ; Note and Loop: off at their tick
@of:	lda _vo_on,x
	beq @on2
	lda vo_fr,x             ; (V246) an audition's time
	beq @nf
	dec vo_fr,x
	bne @on2
	stz _vo_on,x
	bra @on2
@nf:	lda vo_offh,x
	cmp #$FF
	beq @on2
	lda _e_now
	cmp vo_offl,x
	lda _e_now+1
	sbc vo_offh,x
	bcc @on2
	stz _vo_on,x
@on2:	dex
	bpl @of
	; the bytes this frame: 205 + 5/64; the FIFO empty: a frame more; at a
	; quarter or more: none
	lda #205
	sta n
	clc
	lda acc
	adc #5
	cmp #64
	bcc @a
	sbc #64
	inc n
@a:	sta acc
	lda VERA_ISR
	and #VERA_AFLOW
	bne @low
	rts                     ; (a quarter full or more: enough ahead)
@low:	lda AUDIO_CTRL
	and #$40
	beq @mix
	lda n                   ; (empty: a frame more, at most 255)
	clc
	adc #50
	sta n
@mix:	jsr Mix
	ldx #0
@w:	lda _pcm_buf,x
	sta AUDIO_DATA
	inx
	cpx n
	bne @w
	rts

; void pcm_mix(unsigned char n): (the gate, the interrupt off) n bytes
; mixed into pcm_buf, no FIFO
_pcm_mix:
	sta n
	php
	sei
	lda RAMB
	pha
	ldx #15
@s:	lda $02,x
	sta zs,x
	dex
	bpl @s
	jsr Mix
	ldx #15
@r:	lda zs,x
	sta $02,x
	dex
	bpl @r
	pla
	sta RAMB
	plp
	rts
.segment "BSS"
zs:	.res 16
.segment "CODE"

; n bytes into pcm_buf: the first voice stored (or zeros), the second
; added; the RAM bank kept
Mix:	lda RAMB
	pha
	stz md
	ldx #0
	jsr Voice
	lda #1
	sta md
	ldx #1
	jsr Voice
	pla
	sta RAMB
	rts

; voice x into the buffer (md: 0 store, 1 add); off: zeros stored, nothing added
Voice:	lda _vo_on,x
	bne @go
	lda md
	bne @r
	ldy #0
	lda #0
@zz:	sta _pcm_buf,y
	iny
	cpy n
	bne @zz
@r:	rts
@go:	stx k
	lda vo_lo,x
	sta sp_
	lda vo_hi,x
	sta sp_+1
	lda vo_cl,x
	sta cnt
	lda vo_ch,x
	sta cnt+1
	lda vo_frac,x
	sta frac
	lda vo_si,x
	sta si
	lda vo_sf,x
	sta sf
	lda vo_bank,x
	sta vb
	sta RAMB
	lda vo_vol,x
	sta vol
	ldy #0                  ; y: the byte in the buffer
@b:	lda cnt                 ; the end: the loop's start again, or the voice off
	ora cnt+1
	bne @s
	ldx k
	lda vo_slot,x
	tax
	lda _sl_mode,x
	cmp #2
	bne @end
	jsr Restart             ; (Loop: from the start)
	bra @s
@end:	ldx k
	stz _vo_on,x
	lda md
	beq @ze
	jmp @x
@ze:	lda #0                  ; (stored: the rest zeros)
	sta _pcm_buf,y
	iny
	cpy n
	bne @ze
	jmp @x
@s:	sec                     ; a run: the bytes to the count's end or the block's
	lda n
	sty t1
	sbc t1
	ldx cnt+1
	bne @rn
	cmp cnt
	bcc @rn
	lda cnt
@rn:	sta run
	sec                     ; (the count less the run)
	lda cnt
	sbc run
	sta cnt
	bcs @rc
	dec cnt+1
@rc:	ldx vol
	lda md
	beq @si
	jmp @ai
	; stored: the sample's byte at its volume, the step
@si:	lda (sp_)
	cpx #0
	beq @sv
	cmp #$80                ; (level 2: s/2; 3: s/4; 1: s/2 + s/4)
	ror a
	cpx #2
	beq @sv
	sta t0
	cmp #$80
	ror a
	cpx #3
	beq @sv
	clc
	adc t0
@sv:	sta _pcm_buf,y
	clc                     ; the step: the fraction, then the whole part
	lda frac
	adc sf
	sta frac
	lda sp_
	adc si
	sta sp_
	bcc @sc
	jsr Page
@sc:	iny
	dec run
	bne @si
	jmp @nx
	; added, saturated
@ai:	lda (sp_)
	cpx #0
	beq @av
	cmp #$80
	ror a
	cpx #2
	beq @av
	sta t0
	cmp #$80
	ror a
	cpx #3
	beq @av
	clc
	adc t0
@av:	clc
	adc _pcm_buf,y
	bvc @as
	bmi @p                  ; (overflowed upwards: the sign set)
	lda #$80
	bra @as
@p:	lda #$7F
@as:	sta _pcm_buf,y
	clc
	lda frac
	adc sf
	sta frac
	lda sp_
	adc si
	sta sp_
	bcc @ac
	jsr Page
@ac:	iny
	dec run
	bne @ai
@nx:	cpy n
	beq @x
	jmp @b
@x:	ldx k                   ; the voice's state back
	lda sp_
	sta vo_lo,x
	lda sp_+1
	sta vo_hi,x
	lda cnt
	sta vo_cl,x
	lda cnt+1
	sta vo_ch,x
	lda frac
	sta vo_frac,x
	lda vb
	sta vo_bank,x
	rts

; the sample's address past a page: the next bank past $BFFF
Page:	inc sp_+1
	lda sp_+1
	cmp #$C0
	bcc @r
	lda #$A0
	sta sp_+1
	inc vb
	lda vb
	sta RAMB
@r:	rts

; (voice k, its slot in x) back to the slot's start, its count again
Restart:
	lda _sl_bank,x
	sta vb
	sta RAMB
	lda _sl_hi,x
	sta sp_+1
	lda _sl_lo,x
	sta sp_
	stz frac
	ldx k
	lda vo_c0l,x            ; (the count it started with)
	sta cnt
	lda vo_c0h,x
	sta cnt+1
	rts

; void pcm_hit(unsigned char vel): (the gate, the stream off) slot pa_slot
; sounds note pa_pitch at vel now, whole
_pcm_hit:
	sta hv
	lda _pa_slot
	sta hs
	stz _pa_slot
	lda _pa_pitch
	sta hp
	lda #$FF
	sta hoffl
	sta hoffh
	php
	sei
	ldx #15
@s:	lda $02,x
	sta zs,x
	dex
	bpl @s
	jsr Hit
	ldx #15
@r:	lda zs,x
	sta $02,x
	dex
	bpl @r
	plp
	rts

; (NoteOn) slot a sounds note y at velocity x, stopping at hoffl/hoffh
; ($FFFF: a hit plays whole)
PcmHit:	bit _e_rec              ; (V233) the ZSM export: the hit logged (registers 2-4: the slot, the note, the velocity)
	bpl @p
	phy
	tay
	lda #2
	jsr YmRec
	ply
	lda #3
	jsr YmRec
	txa
	tay
	lda #4
	jsr YmRec
	lda #5                  ; (V246) its off tick (Note and Loop: a stop there)
	ldy $0C
	jsr YmRec
	lda #6
	ldy $0D
	jmp YmRec
@p:	sta hs
	sty hp
	stx hv
	lda $0C                 ; (eng.s's offl, offh: r5)
	sta hoffl
	lda $0D
	sta hoffh
Hit:	ldx hs
	bne @h1
@rr:	rts
@h1:	lda _sl_lenl,x
	ora _sl_lenh,x
	beq @rr
	; a voice: a free one, else the older
	ldx #0
	lda _vo_on
	beq @v
	inx
	lda _vo_on+1
	beq @v
	lda vo_age
	sec
	sbc vo_age+1            ; (ages wrap: the one further from age)
	bmi @v0
	ldx #1
	bra @v
@v0:	ldx #0
@v:	stx k
	inc age
	lda age
	sta vo_age,x
	lda hs
	sta vo_slot,x
	lda hp
	sta vo_pit,x
	ldy hs
	lda _sl_bank,y
	sta vo_bank,x
	lda _sl_hi,y
	sta vo_hi,x
	lda _sl_lo,y
	sta vo_lo,x
	stz vo_frac,x
	lda hoffl
	sta vo_offl,x
	lda hoffh
	sta vo_offh,x
	lda _sl_mode,y          ; (a hit plays whole)
	bne @m
	lda #$FF
	sta vo_offl,x
	sta vo_offh,x
@m:	; the volume: the velocity's level plus the slot's, at most 3
	lda hv
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a                   ; (0-3: 96-127 is 3)
	eor #3
	clc
	adc _sl_vol,y
	cmp #4
	bcc @vv
	lda #3
@vv:	sta vo_vol,x
	; the step: the note against the root, -12 to +24
	lda hp
	sec
	sbc _sl_root,y
	bvc @dd
	lda #0
@dd:	bpl @up
	cmp #<-12
	bcs @dn
	lda #<-12
@dn:	clc                     ; (down: the semitone up from an octave lower, halved)
	adc #12
	tay
	lda semi_l,y
	sta t0
	lda semi_h,y
	lsr a
	ror t0
	bra @st
@up:	cmp #25
	bcc @u
	lda #24
@u:	ldy #0                  ; (up: octaves by doubling)
@o:	cmp #12
	bcc @o2
	sbc #12
	iny
	bra @o
@o2:	tax
	lda semi_l,x
	sta t0
	lda semi_h,x
@sh:	cpy #0
	beq @st
	asl t0
	rol a
	dey
	bra @sh
@st:	ldx k
	sta vo_si,x
	lda t0
	sta vo_sf,x
	; the output bytes: length * 256 / step (16 bits)
	ldy hs
	lda #0
	sta dvd
	lda _sl_lenl,y
	sta dvd+1
	lda _sl_lenh,y
	sta dvd+2
	lda vo_sf,x
	sta dvs
	lda vo_si,x
	sta dvs+1
	jsr Div
	ldx k
	lda dvd
	sta vo_cl,x
	sta vo_c0l,x
	lda dvd+1
	sta vo_ch,x
	sta vo_c0h,x
	lda _pcm_hfr            ; (V246) an audition's frames
	sta vo_fr,x
	stz _pcm_hfr
	lda #1
	sta _vo_on,x
@r:	rts

; (V246) every voice stopped (eng.s's AllOff: a stop, the loop's end); in
; the ZSM export logged as register 7 (a stop)
PcmAll:	bit _e_rec
	bpl @s
	lda #7
	ldy #0
	jmp YmRec
@s:	stz _vo_on
	stz _vo_on+1
	rts

; (V246) the voices sounding note a stopped (a recording key's release on
; a sample track)
PcmOffPit:
	ldx #NV - 1
@l:	ldy _vo_on,x
	beq @n
	cmp vo_pit,x
	bne @n
	stz _vo_on,x
@n:	dex
	bpl @l
	rts

; dvd (24 bits) / dvs (16): the quotient in dvd (its low 16 bits)
Div:	stz t0
	stz t1
	ldx #24
@l:	asl dvd
	rol dvd+1
	rol dvd+2
	rol t0
	rol t1
	lda t0
	sec
	sbc dvs
	tay
	lda t1
	sbc dvs+1
	bcc @n
	sta t1
	sty t0
	inc dvd
@n:	dex
	bne @l
	rts
