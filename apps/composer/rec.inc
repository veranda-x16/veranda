;---------------------------------------------------------------- (V234) recording
; Recording from the keyboard. The ROM's key number hook ($032E: called in
; its interrupt with every key's number, bit 7 set when the key goes up)
; gets RecHook in front of Veranda's own while Composer is armed (rec.c
; puts it there and back). A key of the recording layout (13 piano keys,
; Z and X for the octave, Q R I for drum rows 9, 12 and 16) without Ctrl or
; Alt is queued (its index, bit 7 up, bit 6 Shift) and taken from Veranda;
; any other key goes on to Veranda's hook. The tick (RecServe, before the
; frame's notes) plays each press at once (NoteOn: off tick never) and
; keys it off on its release; while recording (rec_on bit 6) a released
; note, from its press to its release in the song's ticks, goes into the
; done ring (6 bytes) for the main loop to put into the track. A drum key
; is a hit: into the ring at once, its length 0 (rec.c puts it on a step).
; Metro (after the frame's notes): the count-in (a bar of clicks, then the
; song from its start and recording) and the click on the beats (PSG voice
; 0) while the metronome is on or a take records. Main RAM holds only the
; hook, the queues and what the C side reads; the tick's part is in
; overlay 7's bank (vel.c's), which RecTick and MetTick map (NoteOn may map
; the presets' bank: NoteOnB puts overlay 7's back).
KEYHDL = $032E
NK = 18
.export _rec_on, _rec_t, _rec_vel, _rec_oct, _rec_drum, _rec_dn, _rec_old, _rec_hook
.export _press_ok, _press_x, _press_y, _cin_h, _rd_tl, _rd_th, _rd_dl, _rd_dh, _rd_p, _rd_v, _rd_h, _rd_t, _e_cin, _e_beats, _rq_clear
.ifdef CO_TEST
.export _rec_key
.endif
.segment "BSS"
_rec_on:	.res 1          ; bit 7 armed (the keys taken), bit 6 recording
_rec_t:		.res 1          ; the track
_rec_vel:	.res 1          ; a note's velocity (Shift: + 24)
_rec_oct:	.res 1          ; the octave (-3 to 3: Z and X)
_rec_drum:	.res 1          ; the track is the kit: the keys its rows
_rec_dn:	.res 16         ; each row's note ($FF none)
_rec_old:	.res 2          ; the hook before RecHook
rq:		.res 16         ; the keys pressed and released
rq_h:		.res 1
rq_t:		.res 1
rmods:		.res 1
rev:		.res 1
rkey:		.res 1
_rd_tl:		.res 8          ; the done ring: tick, length (0 a drum hit), note, velocity
_rd_th:		.res 8
_rd_dl:		.res 8
_rd_dh:		.res 8
_rd_p:		.res 8
_rd_v:		.res 8
_rd_h:		.res 1
_rd_t:		.res 1
_e_cin:		.res 1          ; the count-in's beats left (0: none)
_e_beats:	.res 1          ; beats a bar
_press_ok:	.res 1          ; (V290) bit 0: the tick saw the button go down (there), bit 1: and up since
_press_x:	.res 2
_press_y:	.res 2
press_was:	.res 1          ; (the button's last state: bit 7 up)
_cin_l:		.res 2          ; the count-in's beat: the fraction and the ticks
_cin_h:		.res 1          ; (V244: main RAM, rec_go clears it: a Stop in the count-in left it set)
.segment "OVL7BSS"
h_ch:		.res NK         ; each key: $FF up, $FE down with no channel, else its channel
h_snd:		.res NK         ; the note it sounds (with Tone's octave)
h_pit:		.res NK         ; the note it records
h_vel:		.res NK         ; its velocity, bit 7: pressed while recording
h_tl:		.res NK         ; the tick it was pressed at
h_th:		.res NK
cl_n:		.res 1          ; the click's frames left
cl_b:		.res 4          ; PSG voice 0: frequency, volume, wave
m_nl:		.res 1          ; the next beat's tick
m_nh:		.res 1
m_bc:		.res 1          ; its beat in the bar
m_ll:		.res 1          ; the tick the last frame played
m_lh:		.res 1
.segment "CODE"
; a, w, s, e ... (the piano: C to C), Z, X, Q, R, I
KeyTab:	.byte $1F, $12, $20, $13, $21, $22, $15, $23, $16, $24, $17, $25, $26, $2E, $2F, $11, $14, $18

_rec_hook:
	bit _rec_on
	bpl @pass
	pha
	jsr $FEC0               ; kbdbuf_get_modifiers
	sta rmods
	pla
	bmi RecKey              ; (a release: always ours if the key is)
	pha
	lda rmods
	and #6                  ; Ctrl or Alt: Veranda's
	beq @k
	pla
@pass:	jmp (_rec_old)
@k:	pla
RecKey:	pha
	and #$7F
	ldy #NK - 1
@f:	cmp KeyTab,y
	beq @hit
	dey
	bpl @f
	pla
	jmp (_rec_old)
@hit:	pla
	and #$80
	sta rev
	lda rmods
	lsr a                   ; Shift: bit 6
	bcc @ns
	lda #$40
	tsb rev
@ns:	tya
	ora rev
	ldy rq_h
	sta rq,y
	iny
	tya
	and #15
	cmp rq_t
	beq @full
	sta rq_h
@full:	lda #0                  ; (taken)
	rts

.ifdef CO_TEST
; void __fastcall__ rec_key(unsigned char k): (the gate) key number k
; (bit 7 up, bit 6 Shift) as the hook gets it
_rec_key:
	pha
	and #$40
	asl a
	asl a                   ; (c: Shift)
	lda #0
	rol a
	sta rmods
	pla
	and #$BF
	php
	sei
	jsr RecKey
	plp
	rts
.endif

.import _vel_bank
; void rq_clear(void): (rec.c, arming) no key queued or held
_rq_clear:
	php
	sei
	lda RAMB
	pha
	lda _vel_bank
	sta RAMB
	ldx #NK - 1
	lda #$FF
@c:	sta h_ch,x
	dex
	bpl @c
	lda rq_h
	sta rq_t
	pla
	sta RAMB
	plp
	rts

; the tick's calls: overlay 7 mapped around them (the kernel puts the RAM
; bank back after the interrupt; Serve maps the tracks' banks itself)
RecTick:
	lda rq_t
	cmp rq_h
	beq Rts0
	lda _vel_bank
	sta RAMB
	jmp RecServe
MetTick:
	lda _vel_bank
	sta RAMB
	jmp Metro
NoteOnB:
	jsr NoteOn
	lda _vel_bank
	sta RAMB
Rts0:	rts

.segment "OVERLAY7"
DrRow:	.byte 0, 9, 1, 10, 2, 3, 12, 4, 13, 5, 14, 6, 7, $FF, $FF, 8, 11, 15
; the keys since the last frame: played, released, recorded
RecServe:
@l:	ldy rq_t
	cpy rq_h
	bne @e
	rts
@e:	lda rq,y
	sta rev
	iny
	tya
	and #15
	sta rq_t
	lda rev
	and #$1F
	tay
	ldx _rec_drum
	bne @dr
	cpy #13
	bcc @mel
	cpy #15
	bcs @l
	bit rev                 ; Z, X: the octave, on the press
	bmi @l
	lda _rec_oct
	cpy #13
	bne @up
	cmp #$FD
	beq @l
	dec _rec_oct
	bra @l
@up:	cmp #3
	beq @l
	inc _rec_oct
	bra @l
@dr:	ldx DrRow,y
	bmi @l
	lda _rec_dn,x
	cmp #$FF
	beq @l
	bra @p
@mel:	tya
	clc
	adc #60
	ldx _rec_oct
	beq @p
	bmi @neg
@pl:	clc
	adc #12
	dex
	bne @pl
	bra @p
@neg:	sec
	sbc #12
	inx
	bne @neg
@p:	sta pit
	bit rev
	bmi @rel
	lda h_ch,y              ; a press: held already (the keyboard's repeat)
	cmp #$FF
	bne @l
	lda pit
	sta h_pit,y
	lda _rec_vel
	bit rev
	bvc @va
	clc
	adc #24
	bpl @va
	lda #127
@va:	sta vel
	bit _rec_on
	bvc @vr
	ora #$80
@vr:	sta h_vel,y
	lda _e_now
	sta h_tl,y
	sta offl
	lda _e_now + 1
	sta h_th,y
	sta offh
	lda _rec_t
	sta trk
	sty rkey
	lda _rec_drum
	bne @dt
	lda #$FF                ; (held: no off tick)
	sta offl
	sta offh
	bra @on
@dt:	clc                     ; (a drum: 12 ticks)
	lda offl
	adc #12
	sta offl
	bcc @on
	inc offh
@on:	jsr NoteOnB
	ldy rkey
	lda #$FE
	bcs @nc
	txa
@nc:	sta h_ch,y
	lda pit
	sta h_snd,y
	lda _rec_drum
	beq @j
	lda #0                  ; a hit: recorded now, its length 0
	sta rev
	sta rkey + 0
	jsr Done
@j:	jmp @l
@rel:	ldx h_ch,y
	cpx #$FF
	beq @j
	lda #$FF
	sta h_ch,y
	cpx #$FE
	bne @fm
	lda _rec_drum           ; (V246) a sample track's voice stopped
	bne @nk
	lda h_snd,y
	sty rkey
	ldx _rec_t              ; (V660) a PSG track's released
	ldy _tk_drum,x
	cpy #3
	bne @pc
	jsr PsgOffPit
	bra @pk
@pc:	jsr PcmOffPit
@pk:
	ldy rkey
	bra @nk
@fm:	lda _v_note,x
	cmp h_snd,y
	bne @nk
	sty rkey
	jsr KeyOff
	ldy rkey
@nk:	lda _rec_drum
	bne @j
	; its length: now - the press (past the loop's end: to the end)
	sec
	lda _e_now
	sbc h_tl,y
	sta rev
	lda _e_now + 1
	sbc h_th,y
	sta rkey
	bcs @len
	sec
	lda _e_end
	sbc h_tl,y
	sta rev
	lda _e_end + 1
	sbc h_th,y
	sta rkey
@len:	lda rev
	ora rkey
	bne @d
	inc rev
@d:	jsr Done
	jmp @l

; key y's note into the done ring, its length rev/rkey, if it was pressed
; while recording and the take still records
Done:	lda h_vel,y
	bpl @x
	bit _rec_on
	bvc @x
	ldx _rd_h
	and #$7F
	sta _rd_v,x
	lda h_pit,y
	sta _rd_p,x
	lda h_tl,y
	sta _rd_tl,x
	lda h_th,y
	sta _rd_th,x
	lda rev
	sta _rd_dl,x
	lda rkey
	sta _rd_dh,x
	inx
	txa
	and #7
	cmp _rd_t
	beq @x                  ; (full: lost)
	sta _rd_h
@x:	rts

; after the frame's notes: the click's end, the count-in, the beats' clicks
Metro:	lda mouseData           ; (V290) the pointer where the button went down: the main
	and #$80                ; loop may take the press frames later (a long drawing)
	cmp press_was
	beq @pz
	sta press_was
	cmp #$80                ; (up now: bit 1, released since)
	bne @pd
	lda _press_ok
	beq @pz
	ora #2
	sta _press_ok
	bra @pz
@pd:	lda mouseXPos
	sta _press_x
	lda mouseXPos + 1
	sta _press_x + 1
	lda mouseYPosW
	sta _press_y
	lda mouseYPosW + 1
	sta _press_y + 1
	lda #1
	sta _press_ok
@pz:	lda cl_n
	beq @m
	dec cl_n
	bne @m
	stz cl_b + 2
	jsr PsgW
@m:	lda _e_cin
	beq @play
	ldx _cin_h
	bne @adv
	inc _cin_h               ; (its first frame: the first beat)
	stz _cin_l
	stz _cin_l + 1
	lda #1
	jmp Click
@adv:	clc
	lda _cin_l
	adc _e_step + 1
	sta _cin_l
	lda _cin_l + 1
	adc _e_step + 2
	sta _cin_l + 1
	cmp #96
	bcc @r
	sbc #96
	sta _cin_l + 1
	dec _e_cin
	beq @go
	lda #0
	jmp Click
@go:	stz _cin_h
	lda #$40
	tsb _rec_on
	ldx #NK - 1             ; (V251) a key held over the count-in's end: from the song's start
@hk:	lda h_ch,x
	cmp #$FF
	beq @hn
	lda h_vel,x
	ora #$80
	sta h_vel,x
	stz h_tl,x
	stz h_th,x
@hn:	dex
	bpl @hk
	jmp _eng_play
@play:	lda _e_run
	bne @run
	lda #$FF                ; (stopped: the next play from its start)
	sta m_lh
@r:	rts
@run:	lda _e_metro
	bit _rec_on
	bvc @mo
	lda #1
@mo:	tax
	lda _e_now              ; went back (the loop, a new start): the next beat again
	cmp m_ll
	lda _e_now + 1
	sbc m_lh
	bcs @fw
	stz m_nl
	stz m_nh
	stz m_bc
@c:	lda m_nl
	cmp _e_now
	lda m_nh
	sbc _e_now + 1
	bcs @fw
	jsr Beat
	bra @c
@fw:	lda _e_now
	sta m_ll
	lda _e_now + 1
	sta m_lh
	lda _e_now              ; a beat reached
	cmp m_nl
	lda _e_now + 1
	sbc m_nh
	bcc @r
	lda m_bc
	pha
	jsr Beat
	pla
	cpx #0
	beq @r
	cmp #0
	beq @acc
	lda #0
	jmp Click
@acc:	lda #1
	; (falls into Click)
; a click: a = 1 the bar's first beat (higher, louder)
Click:	tax
	lda ClkF,x
	sta cl_b
	lda ClkF + 2,x
	sta cl_b + 1
	lda ClkV,x
	sta cl_b + 2
	lda #$3F
	sta cl_b + 3
	lda #3
	sta cl_n
; PSG voice 0's four registers from cl_b (the kernel saved VERA's ports)
PsgW:	lda VERA_CTRL
	and #$FE
	sta VERA_CTRL
	lda #$11
	sta VERA_ADDR_H
	lda #$F9
	sta VERA_ADDR_M
	lda #$C0
	sta VERA_ADDR_L
	ldx #0
@w:	lda cl_b,x
	sta VERA_DATA0
	inx
	cpx #4
	bne @w
	rts
Beat:	clc                     ; the next beat: 96 ticks on
	lda m_nl
	adc #96
	sta m_nl
	bcc @b
	inc m_nh
@b:	inc m_bc
	lda m_bc
	cmp _e_beats
	bcc @r
	stz m_bc
@r:	rts
ClkF:	.byte <2684, <4295, >2684, >4295        ; 1,000 Hz, 1,600 Hz
ClkV:	.byte $C0 | 40, $C0 | 63

.segment "CODE"
