;---------------------------------------------------------------- (V660) the PSG's voices
; A PSG track (tk_drum 3) plays on VERA's PSG: voices 0 to psg_n - 1 (16
; with Veranda's system sounds off, else 14: 14 and 15 are the system
; sounds'; voice 0 left to the click while the metronome or a count-in
; runs). A note takes the free voice keyed on longest ago, else the one
; keyed on longest ago; its frequency from the top octave's table shifted
; down, the track's wave and width (tk_patch byte 0: register 3's value),
; then a volume envelope stepped every frame: attack (tk_patch byte 1
; added a frame up to 255), decay (byte 2 taken a frame down to the
; sustain level, byte 3), sustain until the note's off tick, release
; (byte 4 a frame down to 0: the voice free). The volume written is the
; level / 4 less the note's attenuation (the velocity's, the track's and
; the master's, the YM2151's 0.75 dB steps as the PSG's 0.5 dB ones), with
; the track's pan (register 2's bits 6-7, as the YM2151's RL); a write only
; when it changes. The ZSM export logs the writes (ft_colb + 512: 1 a PSG
; register 0-63) and cuts the voices at a stop instead of releasing them.
; Main RAM holds the trampolines; the work and the voices are in overlay 7's
; bank (vel.c's, as recording's tick part).
.export _eng_lights, _eng_psg_on, _psg_make
.import _vel_bank, _trk, _cr_a
NP = 16
.segment "OVL7BSS"
p_note:	.res NP                 ; its note ($FF free)
p_trk:	.res NP
p_offl:	.res NP                 ; its off tick
p_offh:	.res NP
p_lvl:	.res NP                 ; the envelope's level, 0-255
p_ph:	.res NP                 ; 0 free, 1 attack, 2 decay, 3 sustain, 4 release
p_att:	.res NP                 ; its attenuation (0.5 dB steps)
p_vol:	.res NP                 ; register 2 as written last
p_agel:	.res NP
p_ageh:	.res NP
p_aud:	.res NP                 ; an audition's frames left
pr_r:	.res 1
p_lo:	.res 1

.segment "CODE"
; the trampolines: overlay 7 mapped (the callers map their own banks again)
PsgOnM:	lda _vel_bank
	sta RAMB
	jmp PsgOn
PsgDueM: lda _vel_bank
	sta RAMB
	jmp PsgDue
PsgEnvM: lda _vel_bank
	sta RAMB
	jmp PsgEnv
; (AllOff: also from the main loop) the bank and VERA's port 0 kept
PsgAllM: ldy #<PsgAll
	ldx #>PsgAll
PsgKeep: sty @j + 1
	stx @j + 2
	lda RAMB
	pha
	lda VERA_CTRL
	pha
	lda VERA_ADDR_L
	pha
	lda VERA_ADDR_M
	pha
	lda VERA_ADDR_H
	pha
	lda _vel_bank
	sta RAMB
@j:	jsr $FFFF
	pla
	sta VERA_ADDR_H
	pla
	sta VERA_ADDR_M
	pla
	sta VERA_ADDR_L
	pla
	sta VERA_CTRL
	pla
	sta RAMB
	rts
PsgClrM: ldy #<PsgClr
	ldx #>PsgClr
	bra PsgKeep

; void __fastcall__ eng_lights(unsigned char *n): each track's voices
; sounding (its FM channels and PSG voices, at most 4) into n[8]
_eng_lights:
	sta ptr1
	stx ptr1+1
	ldy #NT - 1
	lda #0
@z:	sta (ptr1),y
	dey
	bpl @z
	ldx #NV - 1
@f:	lda _v_note,x
	cmp #$FF
	beq @fn
	ldy _v_trk,x
	jsr @inc
@fn:	dex
	bpl @f
	lda RAMB
	pha
	lda _vel_bank
	sta RAMB
	ldx #NP - 1
@p:	lda p_ph,x
	beq @pn
	ldy p_trk,x
	jsr @inc
@pn:	dex
	bpl @p
	pla
	sta RAMB
	rts
@inc:	lda (ptr1),y
	cmp #4
	bcs @r
	ina
	sta (ptr1),y
@r:	rts

; unsigned char eng_psg_on(void): the PSG voices sounding
_eng_psg_on:
	lda RAMB
	pha
	lda _vel_bank
	sta RAMB
	ldy #0
	ldx #NP - 1
@l:	lda p_ph,x
	beq @n
	iny
@n:	dex
	bpl @l
	pla
	sta RAMB
	tya
	ldx #0
	rts

.segment "OVERLAY7"
; 2^17 / 48,828.125 x the frequency of C9 to B9 (MIDI 120-131): VERA's
; frequency words; an octave lower each shift right
ftab:	.word 22473, 23810, 25226, 26726, 28315, 29998, 31782, 33672, 35674, 37796, 40043, 42424
mul26:	.byte 0, 26, 52, 78, 104, 130, 156, 182

; port 0 for the PSG's registers
PsgSel:	lda VERA_CTRL
	and #$FE
	sta VERA_CTRL
	rts

; voice x's register a (0-3) = y; x kept (the export: logged)
PsgReg:	sta pr_r
	txa
	asl a
	asl a
	ora pr_r
	bit _e_rec
	bmi @rec
	ora #$C0
	sta VERA_ADDR_L
	lda #$F9
	sta VERA_ADDR_M
	lda #$01
	sta VERA_ADDR_H
	sty VERA_DATA0
	rts
@rec:	phx
	ldx _rec_n
	cpx #255
	bcs @f
	sta _ft_colb,x
	tya
	sta _ft_colb + 256,x
	lda #1
	sta _ft_colb + 512,x
	inc _rec_n
@f:	plx
	rts

; a note on track trk's PSG sound: pit (Tone's octave added), vel, off
; tick offl/offh; an audition's frames in pcm_hfr. c set (no FM channel)
PsgOn:	ldx trk
	lda _tk_trans,x
	beq @t
	clc
	adc pit
	bmi @t
	sta pit
@t:	lda vel
	lsr a
	lsr a
	lsr a
	tay
	lda velatt,y
	clc
	adc _tk_att,x
	adc _e_master
	sta tmp
	lsr a
	clc
	adc tmp
	cmp #64
	bcc @a
	lda #63
@a:	sta att
	; the voice: the free one keyed on longest ago, else the oldest
	lda _e_metro
	ora _e_cin
	beq @lo
	lda #1
@lo:	sta p_lo
	lda #$FF
	jsr @old
	cpx #$FF
	bne @got
	lda #0
	jsr @old
@got:	stx ch
	lda pit
	sta p_note,x
	lda trk
	sta p_trk,x
	lda offl
	sta p_offl,x
	lda offh
	sta p_offh,x
	lda att
	sta p_att,x
	stz p_lvl,x
	lda #1
	sta p_ph,x
	lda #$FF
	sta p_vol,x
	lda _pcm_hfr
	sta p_aud,x
	inc serl
	bne @s
	inc serh
@s:	lda serl
	sta p_agel,x
	lda serh
	sta p_ageh,x
	; the frequency: the semitone's word >> (10 - the octave)
	lda pit
	ldy #10
@d:	cmp #12
	bcc @dd
	sbc #12
	dey
	bra @d
@dd:	asl a
	tax
	lda ftab,x
	sta tmp
	lda ftab + 1,x
	sta tmp + 1
	cpy #0
	beq @sh0
@sh:	lsr tmp + 1
	ror tmp
	dey
	bne @sh
@sh0:	jsr PsgSel
	ldx ch
	ldy tmp
	lda #0
	jsr PsgReg
	ldy tmp + 1
	lda #1
	jsr PsgReg
	ldy trk
	lda _tk_pan,y
	pha
	lda mul26,y
	tay
	lda _tk_patch,y
	tay
	lda #3
	jsr PsgReg
	ply
	lda #2
	jsr PsgReg
.ifdef CO_TEST
	lda #4
	ldy pit
	jsr TLog
.endif
	sec
	rts
; the voice in p_lo .. psg_n - 1 keyed on longest ago (a = $FF: a free
; one only): x, $FF none
@old:	sta tmp + 1
	lda #$FF
	sta best
	sta bestl
	sta besth
	ldx p_lo
@ol:	lda tmp + 1
	beq @any
	lda p_ph,x
	bne @on
@any:	lda p_agel,x
	cmp bestl
	lda p_ageh,x
	sbc besth
	bcs @on
	lda p_agel,x
	sta bestl
	lda p_ageh,x
	sta besth
	stx best
@on:	inx
	cpx _psg_n
	bcc @ol
	ldx best
	rts

; voice x released (x kept)
PsgRel:	lda #4
	sta p_ph,x
.ifdef CO_TEST
	lda att
	pha
	lda #5
	ldy p_note,x
	jsr TLog
	pla
	sta att
.endif
	rts

; (Emit) the voices whose off tick has come released
PsgDue:	ldx #0
@v:	lda p_ph,x
	beq @n
	cmp #4
	bcs @n
	lda p_aud,x
	bne @n
	lda nowl
	cmp p_offl,x
	lda nowh
	sbc p_offh,x
	bcc @n
	jsr PsgRel
@n:	inx
	cpx _psg_n
	bcc @v
	rts

; (AllOff) every voice released; in the export cut silent
PsgAll:	jsr PsgSel
	ldx #0
@v:	lda p_ph,x
	beq @n
	bit _e_rec
	bmi @cut
	cmp #4
	bcs @n
	jsr PsgRel
	bra @n
@cut:	jsr PsgOff
@n:	inx
	cpx _psg_n
	bcc @v
	rts
; voice x free and silent
PsgOff:	stz p_ph,x
	lda #$FF
	sta p_note,x
	sta p_vol,x
	ldy #0
	lda #2
	jmp PsgReg

; (eng_silence: the voices already silent) every voice free, its age 0
PsgClr:	ldx #NP - 1
@c:	stz p_ph,x
	stz p_aud,x
	stz p_agel,x            ; (as the channels' ages: eng_silence starts them again)
	stz p_ageh,x
	lda #$FF
	sta p_note,x
	dex
	bpl @c
	rts

; (recording, a key's release) track rec_t's voices sounding note a released
PsgOffPit:
	sta tmp
	ldx #0
@v:	lda p_ph,x
	beq @n
	cmp #4
	bcs @n
	lda p_note,x
	cmp tmp
	bne @n
	lda p_trk,x
	cmp _rec_t
	bne @n
	jsr PsgRel
@n:	inx
	cpx _psg_n
	bcc @v
	rts

; every frame: the envelopes stepped, the volumes written that changed
PsgEnv:	jsr PsgSel
	ldx #0
@v:	lda p_ph,x
	beq @n
	jsr PsgStep
@n:	inx
	cpx _psg_n
	bcc @v
	rts
; voice x's frame (x kept)
PsgStep: lda p_aud,x
	beq @ph
	dec p_aud,x
	bne @ph
	jsr PsgRel
@ph:	ldy p_trk,x
	lda mul26,y
	tay
	lda p_ph,x
	cmp #2
	bcc @at
	beq @de
	cmp #4
	bcc @out
	lda p_lvl,x             ; release
	sec
	sbc _tk_patch + 4,y
	bcs @r1
	lda #0
@r1:	sta p_lvl,x
	bne @out
	stz p_ph,x
	lda #$FF
	sta p_note,x
	bra @out
@at:	lda p_lvl,x             ; attack
	clc
	adc _tk_patch + 1,y
	bcc @a1
	lda #$FF
@a1:	sta p_lvl,x
	cmp #$FF
	bne @out
	lda #2
	sta p_ph,x
	bra @out
@de:	lda p_lvl,x             ; decay
	sec
	sbc _tk_patch + 2,y
	bcc @d0
	cmp _tk_patch + 3,y
	bcs @d1
@d0:	lda #3
	sta p_ph,x
	lda _tk_patch + 3,y
@d1:	sta p_lvl,x
@out:	lda p_lvl,x
	lsr a
	lsr a
	sec
	sbc p_att,x
	bcs @o1
	lda #0
@o1:	ldy p_trk,x
	ora _tk_pan,y
	cmp p_vol,x
	beq @x
	sta p_vol,x
	tay
	lda #2
	jmp PsgReg
@x:	rts

; void psg_make(void): (cor.c's patch_make, through far_call) track cr_a's
; base (its 6 bytes in tk_patch: wave, width, attack, decay, sustain,
; release) made the engine's: wave << 6 | width + Bright x 4 (1-63), the
; attack's step (+ Tone's Attack), the decay's, the sustain level x 17,
; the release's step (Tone's Release: longer)
TRK_LEN = 45                    ; (co.h's struct track: bright at 20, attack,
TK_BRIGHT = 20                  ; release, vib at 23)
_psg_make:
	lda #<_trk
	sta ptr1
	lda #>_trk
	sta ptr1 + 1
	ldx _cr_a
	ldy mul26,x
	sty tmp
@m:	dex
	bmi @k
	clc
	lda ptr1
	adc #TRK_LEN
	sta ptr1
	bcc @m
	inc ptr1 + 1
	bra @m
@k:	ldx tmp
	ldy #TK_BRIGHT
	lda (ptr1),y
	asl a
	asl a
	clc
	adc _tk_patch + 1,x
	bpl @w1
	lda #1
@w1:	cmp #64
	bcc @w2
	lda #63
@w2:	cmp #0
	bne @w3
	lda #1
@w3:	sta tmp + 1
	ldy #TK_BRIGHT + 3      ; (vib: the wave, 0-3, into bits 6-7)
	lda (ptr1),y
	and #3
	lsr a
	ror a
	ror a
	ora tmp + 1
	sta _tk_patch,x
	ldy #TK_BRIGHT + 1      ; attack
	lda (ptr1),y
	clc
	adc _tk_patch + 2,x
	jsr @rt
	sta _tk_patch + 1,x
	lda _tk_patch + 3,x     ; decay
	jsr @rt
	sta _tk_patch + 2,x
	lda _tk_patch + 4,x     ; sustain x 17
	and #15
	sta tmp + 1
	asl a
	asl a
	asl a
	asl a
	ora tmp + 1
	sta _tk_patch + 3,x
	ldy #TK_BRIGHT + 2      ; release
	lda (ptr1),y
	eor #$FF
	sec
	adc _tk_patch + 5,x
	jsr @rt
	sta _tk_patch + 4,x
	rts
; a (signed) to 0-15, then its step
@rt:	bpl @r1
	lda #0
@r1:	cmp #16
	bcc @r2
	lda #15
@r2:	tay
	lda prt,y
	rts
prt:	.byte 1, 2, 3, 4, 5, 6, 8, 10, 13, 16, 20, 26, 34, 48, 80, 255

.segment "CODE"
