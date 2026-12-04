; eng.s -- Veranda Composer (apps/composer; DECISIONS V217, V218): the
; playback engine, in main RAM.
;
; The tick: intTopVector, every interrupt (59.52 a second: VERA's VGA frame), with
; the interrupt off and appBank mapped; the kernel has saved VERA's ports,
; the RAM bank and r0-r15 (the tick uses r0-r7 freely) and puts them back
; after. The tick reads the tracks' notes straight from their RAM banks
; (one bank a track: 8-byte notes sorted by tick, then pitch; mdl.c) through
; a cursor per track, so menus, boxes and drawing never stop the music.
;
; Time: e_pos is 16.16 fixed point ticks (96 a quarter note), e_step what
; one frame adds (the main loop sets it from the tempo: eng_tempo). At each
; frame the voices whose off tick has come are keyed off, then every track
; that plays emits the notes whose tick has come, in track order, each in
; the order of its bank (tick, pitch). Note-offs are not events: each voice
; carries its own off tick, so an edited or deleted note never hangs. At
; the loop's end every voice is keyed off and the cursors start again.
;
; The YM2151 is written directly ($9F40/$9F41, the busy flag waited for);
; a channel loads a patch only when the instrument it must play is not the
; one it holds (each track's patch, 26 bytes in main RAM; a drum note's
; from the presets bank). Carriers' TL follow velocity and the track's
; volume. The ROM's audio calls are used only at the start (the presets'
; capture, eng_cap_*), with the interrupt off: ROM bank $0A has no
; interrupt vectors in R49.
;
; Audition: a one-slot request (eng_audition) that the tick serves, so
; voices are only ever touched in the interrupt or under sei.
;
; MIT licence (see LICENSE).

.include "veranda.inc"
.include "x16hw.inc"

.export _far_call, _far_bank, _ovl_zero, _zr_a, _zr_n
.export _eng_init, _eng_irq_on, _eng_irq_off, _eng_play, _eng_stop, _eng_silence
.export _eng_tempo, _eng_reseek, _eng_patch_gone, _eng_audition, _eng_voices_on
.export _eng_cap_gm, _eng_cap_drum, _eng_kc_rom
.export _dr_smp, _tk_slot
.export _e_lstart, _e_master, _e_metro, _dr_att, _eng_swing
.export _e_end, _e_rec, _rec_n, _eng_render, _eng_forget, YmRec
.export _e_run, _e_loop, _e_len, _e_step, _e_pos, _e_ticks, _e_frames, _e_now
.export _tk_bank, _tk_nl, _tk_nh, _tk_on, _tk_lock, _tk_mask, _tk_drum, _tk_att, _tk_pan
.export _tk_trans, _tk_flat
.export _tk_patch, _kc_tab, _pre_bank, _psg_n
.export _v_note, _v_trk
.importzp ptr1, ptr2, tmp1
.import PcmTick, PcmHit, _pcm_stop, _ft_colb, PcmAll, PcmOffPit, _pcm_hfr

.ifdef CO_TEST
.export _t_cyc_max, _t_cyc_sum, _t_ticks, _t_gap_max, _t_log, _t_log_head, _t_fresh
.export _t_logh, _t_loga
.ifdef CO_SPIKE
.export _eng_line_on, _eng_line_off, _t_lines, _t_noteon
.endif
.endif

YM_ADDR = $9F40
YM_DATA = $9F41
ROMB    = $01
RAMB    = $00
YM_INIT     = $C063             ; the ROM's audio calls (bank $0A)
YM_LOADPATCH = $C069
YM_SETDRUM  = $C078
YM_READ     = $C081
NOTE2FM     = $C03C             ; notecon_midi2fm
NT = 8                          ; tracks
NV = 8                          ; YM2151 channels
DRUM0 = 27                      ; the first GM drum note the presets hold
NDRUM = 61                      ; 27-87
PRE_DRUM = $B000                ; the drums' patches in the presets bank: 28 bytes each

; zero page in the tick (r0-r7: the kernel saved them)
np   = $02                      ; r0: a note's address in its bank
pp   = $04                      ; r1: a patch's address
ch   = $06                      ; r2L: the channel
trk  = $07                      ; r2H: the track
nowl = $08                      ; r3: the tick being emitted
nowh = $09
pit  = $0A                      ; r4L: the note's pitch
vel  = $0B                      ; r4H: its velocity
offl = $0C                      ; r5: its off tick
offh = $0D
pid  = $0E                      ; r6L: the patch it needs
att  = $0F                      ; r6H: the attenuation
tmp  = $10                      ; r7

.segment "BSS"
_far_bank:	.res 1
_e_run:		.res 1          ; the song plays
_e_loop:	.res 1          ; it loops (else stops at its end)
_e_master:	.res 1          ; (V219) the master volume: attenuation added to every note
_e_metro:	.res 1          ; the click on the beats
_dr_att:	.res NDRUM      ; (V222) each drum note's attenuation (its row's volume), $FF muted
_dr_smp:	.res NDRUM      ; (V224) each drum note's sample slot (its row's), 0 FM
_tk_slot:	.res NT         ; (V224) a sample track's slot
e_swing:	.res 1          ; (V222) the off-beat sixteenths' delay in ticks
xatt:		.res 1          ; (a note-on's) the drum row's attenuation
efl:		.res 1          ; (Emit) a note's tick with the swing
efh:		.res 1
_e_len:		.res 2          ; the song's length in ticks
_e_end:		.res 2          ; (V226) where it plays to: the cycle's end (Cycle on) or the song's
_e_rec:		.res 1          ; (V233) $80: the YM2151's writes and the samples' hits logged (the ZSM export)
_rec_n:		.res 1          ; the log's entries
_e_lstart:	.res 2          ; (V223) the loop's start
_e_step:	.res 4          ; ticks a frame, 16.16
_e_pos:		.res 4          ; the position, 16.16
_e_ticks:	.res 2          ; every interrupt
_e_frames:	.res 2          ; the frames played
_e_now:		.res 2          ; the last tick emitted
e_start:	.res 1          ; the next tick is the first: no step
_tk_bank:	.res NT         ; each track's notes' RAM bank
_tk_nl:		.res NT         ; its notes
_tk_nh:		.res NT
tk_il:		.res NT         ; its cursor: the next note
tk_ih:		.res NT
_tk_on:		.res NT         ; it plays (not muted, not left out by a solo)
_tk_lock:	.res NT         ; the main loop is changing its notes: left alone
tk_reseek:	.res NT         ; its cursor to be found again (an edit)
_tk_mask:	.res NT         ; the channels it may use
_tk_drum:	.res NT         ; a drum track
_tk_att:	.res NT         ; its volume as attenuation (0 loudest)
_tk_pan:	.res NT         ; $C0 both, $40 left, $80 right (register $20's RL)
_tk_trans:	.res NT         ; (V221) Tone's octave: semitones added (melodic)
_tk_flat:	.res NT         ; Tone's velocity: flat (every note at 100)
_tk_patch:	.res NT * 26    ; its patch (melodic tracks)
_kc_tab:	.res 128        ; MIDI note -> KC (main.c)
_pre_bank:	.res 1          ; the presets' bank
_psg_n:		.res 1          ; (V218) PSG voices the program may use: 16 or 14
_v_note:	.res NV         ; each channel's note, $FF free
v_pid:		.res NV         ; the patch it holds: a track (0-7), $80 + drum, $FF none
v_offl:		.res NV         ; its off tick
v_offh:		.res NV
v_agel:		.res NV         ; when it was keyed on (a serial)
v_ageh:		.res NV
v_aud:		.res NV         ; an audition's frames left (0: a song's note)
_v_trk:		.res NV
serl:		.res 1
serh:		.res 1
aud_t:		.res 1          ; the audition request: its track ...
aud_p:		.res 1          ; ... pitch ...
aud_v:		.res 1          ; ... velocity (0: none)
.ifdef CO_TEST
LOGN = 32
_t_cyc_max:	.res 4
_t_cyc_sum:	.res 4
_t_ticks:	.res 4
_t_gap_max:	.res 4
t_last:		.res 4
t_c0:		.res 4
t_d:		.res 4
_t_fresh:	.res 1
_t_log_head:	.res 1
_t_log:		.res LOGN * 4   ; kind, channel, note, the frame's low byte ... (the high in t_logh)
_t_logh:	.res LOGN
_t_loga:	.res LOGN      ; (V222) a key-on's attenuation
.ifdef CO_SPIKE                 ; (V660: the spike's build only)
_t_lines:	.res 1          ; the line interrupt's mode (the spike)
line_no:	.res 2
save_ctrl:	.res 1
save_bank:	.res 1
save_zp:	.res 16
.endif
.endif

.segment "RODATA"
; the carriers of each algorithm: bit k = operator slot k (+8k)
carmask:	.byte 8, 8, 8, 8, 12, 14, 14, 15
; velocity / 8 -> attenuation
velatt:		.byte 30, 26, 22, 19, 16, 14, 12, 10, 8, 7, 6, 4, 3, 2, 1, 0
; the patch's registers in its 26 bytes' order (+ the channel)
preg:		.byte $20, $38
		.byte $40, $48, $50, $58, $60, $68, $70, $78
		.byte $80, $88, $90, $98, $A0, $A8, $B0, $B8
		.byte $C0, $C8, $D0, $D8, $E0, $E8, $F0, $F8

.segment "CODE"

;---------------------------------------------------------------- far calls
; void far_call(void (*f)(void)): f called with RAM bank far_bank mapped,
; the caller's bank back after (MIDI Player's, apps/midiplay/engine.s)
_far_call:
	sta @j+1
	stx @j+2
	lda RAMB
	pha
	lda _far_bank
	sta RAMB
	jsr @j
	pla
	sta RAMB
	rts
@j:	jmp $FFFF

; void __fastcall__ ovl_zero(unsigned char bank): (V244) zr_n bytes from zr_a
; in RAM bank bank cleared (an overlay's BSS: the loader does not clear it)
_ovl_zero:
	ldx RAMB
	phx
	sta RAMB
	lda _zr_a
	sta ptr1
	lda _zr_a + 1
	sta ptr1 + 1
@l:	lda _zr_n
	ora _zr_n + 1
	beq @x
	lda #0
	sta (ptr1)
	inc ptr1
	bne @n
	inc ptr1 + 1
@n:	lda _zr_n
	bne @d
	dec _zr_n + 1
@d:	dec _zr_n
	bra @l
@x:	pla
	sta RAMB
	rts
.segment "BSS"
_zr_a:	.res 2
_zr_n:	.res 2
.segment "CODE"

;---------------------------------------------------------------- set-up
_eng_init:
	php
	sei
	stz _e_run
	stz aud_v
	ldx #NV - 1
@v:	lda #$FF
	sta _v_note,x
	sta v_pid,x
	stz v_aud,x
	stz v_agel,x
	stz v_ageh,x
	dex
	bpl @v
	ldx #NT - 1
@t:	stz _tk_lock,x
	stz tk_reseek,x
	dex
	bpl @t
	plp
	jmp _eng_silence

_eng_irq_on:
	php
	sei
.ifdef CO_TEST
	lda #1
	sta _t_fresh
.endif
	lda #<Tick
	sta intTopVector
	lda #>Tick
	sta intTopVector+1
	plp
	rts

_eng_irq_off:
	php
	sei
	stz intTopVector
	stz intTopVector+1
	plp
	rts

; void eng_silence(void): the YM2151 reset (the ROM's ym_init: every key
; off, the registers cleared), the PSG's voices the program may use
; silent (psg_n: 16 with the system sounds off, else 0-13: 14 and 15 are
; Veranda's), every channel's patch forgotten
_eng_silence:
	php
	sei
	lda RAMB
	pha
	lda ROMB
	pha
	lda #$0A
	sta ROMB
	jsr YM_INIT
	pla
	sta ROMB
	jsr _pcm_stop           ; (V224) the samples' stream silent too
	lda #$18                ; (V221) the LFO for Tone's vibrato: about 5 Hz,
	ldy #$C4                ; a triangle, the phase depth a little
	jsr YmW
	lda #$19
	ldy #$80 | $18
	jsr YmW
	lda #$1B
	ldy #2
	jsr YmW
	pla
	sta RAMB
	ldx #NV - 1
@p:	lda #$FF
	sta v_pid,x
	sta _v_note,x
	stz v_aud,x
	stz v_agel,x
	stz v_ageh,x
	dex
	bpl @p
	stz serl
	stz serh
	lda VERA_CTRL
	pha
	and #$FE
	sta VERA_CTRL
	lda VERA_ADDR_L
	pha
	lda VERA_ADDR_M
	pha
	lda VERA_ADDR_H
	pha
	lda #$01                ; $1F9C2: voice 0's volume, step 0
	sta VERA_ADDR_H
	lda #$F9
	sta VERA_ADDR_M
	ldx #0
@s:	txa
	asl
	asl
	ora #$C2
	sta VERA_ADDR_L
	stz VERA_DATA0
	inx
	cpx _psg_n
	bcc @s
	pla
	sta VERA_ADDR_H
	pla
	sta VERA_ADDR_M
	pla
	sta VERA_ADDR_L
	pla
	sta VERA_CTRL
	jsr PsgClrM             ; (V660) the voices free
	plp
	rts

; void eng_tempo(unsigned char bpm): the step for bpm (40-250):
; bpm * 96 / 60 ticks a second at 59.52 frames a second (VERA's VGA
; frame: 25 MHz / (800 x 525); V248, was 59.94), in 16.16:
; (bpm * 112750) >> 6 (tests/check_composer.py computes the same)
_eng_tempo:
	sta tmp1
	; ptr1:ptr2 = bpm * 112750 ($1B86E)
	stz ptr1
	stz ptr1+1
	stz ptr2
	stz ptr2+1
	ldx #8
@m:	asl ptr1                ; (shift-add, the multiplier's bits from the top)
	rol ptr1+1
	rol ptr2
	rol ptr2+1
	asl tmp1
	bcc @n
	clc
	lda ptr1
	adc #$6E
	sta ptr1
	lda ptr1+1
	adc #$B8
	sta ptr1+1
	lda ptr2
	adc #$01
	sta ptr2
	lda ptr2+1
	adc #0
	sta ptr2+1
@n:	dex
	bne @m
	ldx #6
@s:	lsr ptr2+1
	ror ptr2
	ror ptr1+1
	ror ptr1
	dex
	bne @s
	php
	sei
	lda ptr1
	sta _e_step
	lda ptr1+1
	sta _e_step+1
	lda ptr2
	sta _e_step+2
	lda ptr2+1
	sta _e_step+3
	plp
	rts

; void eng_play(void): the song from its start
_eng_play:
	php
	sei
	jsr AllOff
	stz _e_pos
	stz _e_pos+1
	stz _e_pos+2
	stz _e_pos+3
	stz _e_now
	stz _e_now+1
	stz _e_frames
	stz _e_frames+1
	ldx #NT - 1
@c:	stz tk_il,x
	stz tk_ih,x
	stz tk_reseek,x
	dex
	bpl @c
	lda #1
	sta e_start
	sta _e_run
	sta sndOwner            ; (DECISIONS V532: no Robot UI sounds meanwhile)
	plp
	rts

; void eng_stop(void): stopped, every voice keyed off
_eng_stop:
	php
	sei
	stz _e_run
	stz sndOwner            ; (V532)
	jsr AllOff
	plp
	rts

; void eng_reseek(unsigned char t): track t's notes changed: its cursor is
; found again at the next tick
_eng_reseek:
	tax
	lda #1
	sta tk_reseek,x
	rts

; void eng_patch_gone(unsigned char t): track t's patch changed: no
; channel holds it any more
_eng_patch_gone:
	php
	sei
	ldx #NV - 1
@l:	cmp v_pid,x
	bne @n
	pha
	lda #$FF
	sta v_pid,x
	pla
@n:	dex
	bpl @l
	plp
	rts

; void eng_audition(unsigned char t, unsigned char pitch) (velocity 100):
; track t's instrument sounds pitch for a fifth of a second
_eng_audition:
	sta aud_p
	jsr popa
	sta aud_t
	lda #100
	sta aud_v
	rts
.import popa

; unsigned char eng_voices_on(void): the channels sounding
_eng_voices_on:
	ldx #NV - 1
	lda #0
@l:	ldy _v_note,x
	cpy #$FF
	beq @n
	ina
@n:	dex
	bpl @l
	ldx #0
	rts

;---------------------------------------------------------------- the presets' capture
; void eng_cap_gm(unsigned char n, unsigned char *dst): ROM patch n loaded
; into channel 7 (ym_loadpatch) and its 26 registers read back from the
; ROM's shadow (ym_read, raw) to dst (in the presets bank: mapped here)
_eng_cap_gm:
	sta ptr1
	stx ptr1+1
	jsr popa
	tax
	php
	sei
	lda ROMB
	pha
	lda #$0A
	sta ROMB
	lda #7
	sec
	jsr YM_LOADPATCH
	jsr Cap26
	pla
	sta ROMB
	plp
	rts

; void eng_cap_drum(unsigned char note, unsigned char *dst): the ROM's
; drum note (ym_setdrum on channel 7): the 26 registers, KC, KF
_eng_cap_drum:
	sta ptr1
	stx ptr1+1
	jsr popa
	tax
	php
	sei
	lda ROMB
	pha
	lda #$0A
	sta ROMB
	lda #7
	jsr YM_SETDRUM
	jsr Cap26
	ldx #$28 + 7
	clc
	jsr YM_READ
	ldy #26
	jsr CapPut
	ldx #$30 + 7
	clc
	jsr YM_READ
	ldy #27
	jsr CapPut
	pla
	sta ROMB
	plp
	rts

; (ROM bank $0A mapped) the 26 registers of channel 7 to ptr1
Cap26:	ldy #0
@r:	phy
	lda preg,y
	ora #7
	tax
	clc
	jsr YM_READ
	ply
	jsr CapPut
	iny
	cpy #26
	bne @r
	rts
; a to (ptr1),y in the presets bank
CapPut:	ldx RAMB
	phx
	ldx _pre_bank
	stx RAMB
	sta (ptr1),y
	plx
	stx RAMB
	rts

; unsigned char eng_kc_rom(unsigned char note): the ROM's KC for a MIDI
; note (notecon_midi2fm), $FF an error (the spike checks kc_tab with it)
_eng_kc_rom:
	tax
	php
	sei
	lda ROMB
	pha
	lda #$0A
	sta ROMB
	jsr NOTE2FM
	txa
	bcc @k
	lda #$FF
@k:	sta tmp1
	pla
	sta ROMB
	plp
	lda tmp1
	ldx #0
	rts

;---------------------------------------------------------------- the YM2151
; register a = y (the busy flag waited for); x kept
YmW:	bit _e_rec              ; (V233) the ZSM export: logged, not written
	bmi YmRec
	phx                     ; (V255) a stuck chip: on after 256 tries (the ROM's YM_TIMEOUT)
	ldx #0
@w:	bit YM_DATA
	bpl @r
	dex
	bne @w
@r:	plx
	sta YM_ADDR
	nop                     ; (V235) a real YM2151 drops the value written
	nop                     ; sooner than about 10 cycles after the address
	nop                     ; (the X16's Sound Programming chapter, Write
	nop                     ; Timing); the emulator takes it at once
	nop
	sty YM_DATA
	rts
; (the export) register a = y into the log: _ft_colb's 256 registers, 256 values
YmRec:	phx
	ldx _rec_n
	cpx #255
	bcs @f
	sta _ft_colb,x
	stz _ft_colb + 512,x    ; (V660: a YM2151 register; 1 a PSG one)
	pha
	tya
	sta _ft_colb + 256,x
	pla
	inc _rec_n
@f:	plx
	rts

; void eng_render(void): (the ZSM export, e_rec set) a frame's work, the
; interrupt's, from the main loop
_eng_render:
	php
	sei
	lda RAMB                ; (the tracks' banks mapped: the caller's put back)
	pha
	jsr Serve
	jsr PsgEnvM             ; (V660)
	pla
	sta RAMB
	plp
	rts

; void eng_forget(void): (V233) every channel's patch forgotten (the ZSM's
; loop point: the patches loaded again after it)
_eng_forget:
	ldx #NV - 1
	lda #$FF
@l:	sta v_pid,x
	dex
	bpl @l
	rts

; channel x keyed off (x kept)
KeyOff:
.ifdef CO_TEST
	lda #2
	ldy _v_note,x
	jsr TLog
.endif
	txa
	tay
	lda #$08
	jsr YmW
	lda #$FF
	sta _v_note,x
	stz v_aud,x
	rts

; every channel keyed off
AllOff:	jsr PcmAll              ; (V246) the samples' voices too
	jsr PsgAllM             ; (V660) the PSG's
	ldx #NV - 1
@l:	lda _v_note,x
	cmp #$FF
	beq @n
	jsr KeyOff
@n:	dex
	bpl @l
	stz aud_v
	ldx #QN - 1             ; (V229) no repeat waiting
@q:	stz q_on,x
	dex
	bpl @q
	rts

; (V229) a drum note of choke group tmp starts (pit): the channels sounding
; another drum of the group keyed off (a closed hat cuts the open one)
Choke:	ldx #NV - 1
@c:	lda _v_note,x
	cmp #$FF
	beq @n
	cmp pit
	beq @n
	lda v_pid,x
	bpl @n
	lda _v_note,x
	sec
	sbc #DRUM0
	bcc @n
	cmp #NDRUM
	bcs @n
	tay
	lda _dr_att,y
	cmp #$FF
	beq @n
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	and #3
	cmp tmp
	bne @n
	jsr KeyOff
@n:	dex
	bpl @c
	rts

; (V229) a drum step's repeats and flam (rpt: the note's spare byte; efl,
; efh its tick; pit, vel, trk): the flam a full hit 6 ticks later, this one
; at 5/8 of its velocity; 2-4 repeats a hit every 24 / n ticks after it
Ratchet:
	lda vel
	sta rvel
	lda rpt
	and #4
	beq @r
	lda #6
	jsr Sched
	lda vel                 ; (5/8: v - v/4 - v/8)
	lsr a
	lsr a
	sta tmp
	lsr a
	clc
	adc tmp
	eor #$FF
	sec
	adc vel
	sta vel
@r:	lda rpt
	and #3
	beq @x
	tax
	lda rint,x
	sta rstep
	sta rat
@k:	phx
	lda rat
	jsr Sched
	plx
	clc
	lda rat
	adc rstep
	sta rat
	dex
	bne @k
@x:	rts

; a hit a ticks after efl/efh: pit, rvel, trk into a free entry
Sched:	clc
	adc efl
	sta rtl
	lda efh
	adc #0
	sta rth
	ldy #QN - 1
@f:	lda q_on,y
	beq @s
	dey
	bpl @f
	rts                     ; (none free: left out)
@s:	lda #1
	sta q_on,y
	lda rtl
	sta q_tl,y
	lda rth
	sta q_th,y
	lda trk
	sta q_tk,y
	lda pit
	sta q_pt,y
	lda rvel
	sta q_vl,y
	rts
.segment "RODATA"
rint:	.byte 0, 12, 8, 6       ; (repeats 2, 3, 4: a hit every 24 / n ticks)
.segment "BSS"
QN = 8
q_on:	.res QN
q_tl:	.res QN
q_th:	.res QN
q_tk:	.res QN
q_pt:	.res QN
q_vl:	.res QN
rpt:	.res 1
rvel:	.res 1
rstep:	.res 1
rat:	.res 1
rtl:	.res 1
rth:	.res 1
.segment "CODE"

.include "rec.inc"
.include "psg.inc"

;---------------------------------------------------------------- the tick
Tick:	inc _e_ticks
	bne @t
	inc _e_ticks+1
@t:
.ifdef CO_TEST
	lda _vel_bank           ; (V662: TStart and TEnd in overlay 7, the room)
	sta RAMB
	jsr TStart
.endif
	jsr Serve
	jsr PsgEnvM             ; (V660) the PSG voices' envelopes
	jsr MetTick             ; (V234) the count-in, the click
	jsr PcmTick             ; (V224) the samples' stream
.ifdef CO_TEST
	lda _vel_bank
	sta RAMB
	jmp TEnd
.else
	rts
.endif

; a frame's work (the 60 Hz tick or, in the spike, a line interrupt's)
Serve:	jsr RecTick             ; (V234) the keys played and recorded
	; the auditions' time
	ldx #NV - 1
@a:	lda v_aud,x
	beq @an
	dec v_aud,x
	bne @an
	jsr KeyOff
@an:	dex
	bpl @a
	lda aud_v               ; an audition asked for
	beq @song
	sta vel
	stz aud_v
	lda aud_t
	sta trk
	lda aud_p
	sta pit
	lda #$FF
	sta offl
	sta offh
	lda #12                 ; (V246) a sample's audition: as long
	sta _pcm_hfr
	jsr NoteOn
	stz _pcm_hfr
	bcs @song
	lda #12                 ; (0.2 s)
	sta v_aud,x
@song:	lda _e_run
	bne @run
	rts
@run:	lda e_start
	beq @step
	stz e_start
.ifdef CO_TEST
	lda #3                  ; (the first tick: the test's frame 0)
	ldx #0
	ldy #0
	jsr TLog
.endif
	stz nowl
	stz nowh
	jmp Emit
@step:	clc
	lda _e_pos
	adc _e_step
	sta _e_pos
	lda _e_pos+1
	adc _e_step+1
	sta _e_pos+1
	lda _e_pos+2
	adc _e_step+2
	sta _e_pos+2
	sta nowl
	lda _e_pos+3
	adc _e_step+3
	sta _e_pos+3
	sta nowh
	inc _e_frames
	bne @f
	inc _e_frames+1
@f:	lda nowl                ; now < len: the notes up to now
	cmp _e_end
	lda nowh
	sbc _e_end+1
	bcs @wrap
	jmp Emit
@wrap:	sec                     ; the loop's end: its last notes, every voice off,
	lda _e_end              ; the cursors at its start
	sbc #1
	sta nowl
	lda _e_end+1
	sbc #0
	sta nowh
	jsr Emit
	jsr AllOff
	ldx #NT - 1
@c:	stz tk_il,x
	stz tk_ih,x
	stz tk_reseek,x
	dex
	bpl @c
	sec                     ; (now - len + the loop's start, V223)
	lda _e_pos+2
	sbc _e_end
	sta _e_pos+2
	lda _e_pos+3
	sbc _e_end+1
	sta _e_pos+3
	clc
	lda _e_pos+2
	adc _e_lstart
	sta _e_pos+2
	sta nowl
	lda _e_pos+3
	adc _e_lstart+1
	sta _e_pos+3
	sta nowh
	lda _e_loop
	beq @once
	lda _e_lstart           ; from the loop's start: every cursor found again
	ora _e_lstart+1         ; past it (the last tick emitted its tick - 1)
	bne @ls
	jmp Emit
@ls:	ldx #NT - 1
	lda #1
@rs:	sta tk_reseek,x
	dex
	bpl @rs
	sec
	lda _e_lstart
	sbc #1
	sta _e_now
	lda _e_lstart+1
	sbc #0
	sta _e_now+1
	jmp Emit
@once:
	stz _e_run              ; (no loop: stopped at the start)
	stz _e_pos
	stz _e_pos+1
	stz _e_pos+2
	stz _e_pos+3
	stz _e_now
	stz _e_now+1
	rts

; the notes due at tick now: the voices whose off tick has come keyed off,
; then each playing track's notes up to now keyed on
Emit:	lda _e_now
	sta prevl
	lda _e_now+1
	sta prevh
	lda nowl
	sta _e_now
	lda nowh
	sta _e_now+1
	ldx #NV - 1
@o:	lda _v_note,x
	cmp #$FF
	beq @on
	lda v_aud,x
	bne @on
	lda nowl                ; off <= now ?
	cmp v_offl,x
	lda nowh
	sbc v_offh,x
	bcc @on
	jsr KeyOff
@on:	dex
	bpl @o
	jsr PsgDueM             ; (V660) the PSG voices' off ticks
	ldx #QN - 1             ; (V229) the repeats and flams due
@q:	lda q_on,x
	beq @qn
	lda nowl
	cmp q_tl,x
	lda nowh
	sbc q_th,x
	bcc @qn
	stz q_on,x
	phx
	lda q_tk,x
	sta trk
	lda q_pt,x
	sta pit
	lda q_vl,x
	sta vel
	clc
	lda q_tl,x
	adc #12
	sta offl
	lda q_th,x
	adc #0
	sta offh
	jsr NoteOn
	plx
@qn:	dex
	bpl @q
	stz trk
@trk:	ldx trk
	lda _tk_on,x
	beq @skip
	lda _tk_lock,x
	beq @play
@skip:	jmp @next
@play:
	lda _tk_bank,x
	sta RAMB
	lda tk_reseek,x
	beq @cur
	jsr Reseek
	ldx trk
@cur:	lda tk_il,x             ; np = $A000 + 8 * index
	sta np
	lda tk_ih,x
	asl np
	rol a
	asl np
	rol a
	asl np
	rol a
	ora #$A0
	sta np+1
@note:	ldx trk
	lda tk_il,x             ; the end of its notes?
	cmp _tk_nl,x
	lda tk_ih,x
	sbc _tk_nh,x
	bcs @next
	jsr Swung               ; (V222) its tick, an off-beat sixteenth later by the swing: efl/efh
	lda nowl                ; its tick > now: not yet
	cmp efl
	lda nowh
	sbc efh
	bcc @next
	clc                     ; off = tick + duration
	lda efl
	ldy #2
	adc (np),y
	sta offl
	lda efh
	ldy #3
	adc (np),y
	sta offh
	bcc @o16
	lda #$FF                ; (past 16 bits: at the loop's end)
	sta offl
	sta offh
@o16:	ldy #4
	lda (np),y
	sta pit
	iny
	lda (np),y
	sta vel
	ldy #7                  ; (V229) a drum step's repeats and flam
	lda (np),y
	and #7
	sta rpt
	beq @on1
	ldx trk
	lda _tk_drum,x
	cmp #1
	bne @on1
	jsr Ratchet
@on1:	jsr NoteOn
	ldx trk
	lda _tk_bank,x          ; (NoteOn may map the presets' bank)
	sta RAMB
	inc tk_il,x
	bne @i
	inc tk_ih,x
@i:	clc
	lda np
	adc #8
	sta np
	bcs @np
	jmp @note
@np:	inc np+1
	jmp @note
@next:	inc trk
	lda trk
	cmp #NT
	bcs @done
	jmp @trk
@done:	rts

; (V222) the note at np's tick into efl/efh, plus e_swing if it is an
; off-beat sixteenth (tick mod 48 = 24: tick & 15 = 8 and (tick >> 4)
; mod 3 = 1; 16 and 256 are 1 mod 3, so the digits' sums keep the mod)
Swung:	lda (np)
	sta efl
	ldy #1
	lda (np),y
	sta efh
	lda e_swing
	beq @r
	lda efl
	and #15
	cmp #8
	bne @r
	lda efh                 ; v = tick >> 4: (efh << 4) | (efl >> 4); its mod 3:
	and #15                 ; (efl >> 4) + (efh & 15) + (efh >> 4)
	sta tmp
	lda efh
	lsr a
	lsr a
	lsr a
	lsr a
	clc
	adc tmp
	sta tmp
	lda efl
	lsr a
	lsr a
	lsr a
	lsr a
	clc
	adc tmp                ; (at most 45)
@m:	cmp #3
	bcc @d
	sbc #3
	bra @m
@d:	cmp #1
	bne @r
	clc
	lda efl
	adc e_swing
	sta efl
	bcc @r
	inc efh
@r:	rts

; void eng_swing(unsigned char pc): the swing, 50-75 %: the off-beat
; sixteenths (pc - 50) * 48 / 100 ticks later (at 75 %, 12: a sixteenth's
; half, 24 ticks, moved to 2/3 of a beat's half)
_eng_swing:
	sec
	sbc #50
	bcs @p
	lda #0
@p:	sta tmp1                ; d * 48 / 100 = d * 12 / 25
	asl a
	adc tmp1                ; (* 3)
	asl a
	asl a                   ; (* 12: at most 300)
	sta tmp1
	lda #0
	rol a
	tax                     ; (the high bit)
	lda tmp1
	ldy #0
@q:	cpx #0                  ; / 25
	bne @s
	cmp #25
	bcc @e
@s:	sec
	sbc #25
	bcs @t
	dex
@t:	iny
	bra @q
@e:	sty e_swing
	rts

; track x's cursor: its first note after the last tick emitted (e_now
; before this frame's: a note at it has sounded); its bank mapped
Reseek:	stz tk_reseek,x
	stz tk_il,x
	stz tk_ih,x
	lda #$A0
	sta np+1
	stz np
@l:	lda tk_il,x
	cmp _tk_nl,x
	lda tk_ih,x
	sbc _tk_nh,x
	bcs @x
	ldy #1                  ; tick > last emitted: here
	lda prevl
	cmp (np)
	lda prevh
	sbc (np),y
	bcc @x
	clc
	lda np
	adc #8
	sta np
	bcc @i
	inc np+1
@i:	inc tk_il,x
	bne @l
	inc tk_ih,x
	bra @l
@x:	rts
.segment "BSS"
prevl:	.res 1                  ; (the tick before this frame's: Serve sets it)
prevh:	.res 1
.segment "CODE"

; key on pit at vel for track trk (off at offl/offh): a channel chosen
; (one free that holds the patch, else the free one keyed on longest ago,
; else the one keyed on longest ago is taken), its patch loaded if it
; does not hold it, pan, the carriers' TL, KC, KF, the key on. c set:
; nothing played (a drum note the kit lacks); else x the channel
NoteOn:	ldx trk
	lda _tk_flat,x          ; (V221) Tone: a flat velocity
	beq @fl
	lda #100
	sta vel
@fl:	stz xatt
	lda _tk_drum,x
	beq @tr
	cmp #3                  ; (V660) a PSG track
	bne @ps
	jmp PsgOnM
@ps:	cmp #2
	bne @dj
	lda _tk_slot,x          ; (V224) a sample track: its slot at the note's pitch
	ldy pit
	ldx vel
	jsr PcmHit
	sec
	rts
@dj:	jmp @dr
@tr:	lda _tk_trans,x         ; the octave
	beq @mel
	clc
	adc pit
	bmi @mel                ; (out of 0-127: as written)
	sta pit
	bra @mel
@dr:
	lda pit                 ; a drum: its patch $80 + (note - 27)
	sec
	sbc #DRUM0
	bcc @no
	cmp #NDRUM
	bcs @no
	tay
	lda _dr_att,y           ; (V222) its row: muted ($FF) or its volume
	cmp #$FF
	beq @no
	pha
	and #$1F
	sta xatt
	pla                     ; (V229) its choke group (bits 5-6): the others of it cut
	lsr a
	lsr a
	lsr a
	lsr a
	lsr a
	and #3
	beq @nc
	sta tmp
	phy
	jsr Choke
	ply
@nc:
	lda _dr_smp,y           ; (V224) its row a sample's: the slot at its root
	beq @fm
	stz offl                ; (a hit plays whole: no stop tick)
	dec offl
	stz offh
	dec offh
	ldx vel
	ldy #60
	jsr PcmHit
	sec
	rts
@fm:	tya
	ora #$80
	bra @pid
@no:	sec
	rts
@mel:	txa
@pid:	sta pid
	jsr Alloc
	cpx #$FF
	bne @got
	sec
	rts
@got:	stx ch
	lda _v_note,x
	cmp #$FF
	beq @free
	jsr KeyOff              ; (stolen)
	ldx ch
@free:	; the patch's address
	lda pid
	bmi @drum
	ldx trk                 ; tk_patch + 26 * track
	lda #<_tk_patch
	sta pp
	lda #>_tk_patch
	sta pp+1
	cpx #0
	beq @load
@pm:	clc
	lda pp
	adc #26
	sta pp
	bcc @pn
	inc pp+1
@pn:	dex
	bne @pm
	bra @load
@drum:	and #$7F                ; PRE_DRUM + 28 * d, the presets' bank mapped
	tax
	lda #<PRE_DRUM
	sta pp
	lda #>PRE_DRUM
	sta pp+1
	cpx #0
	beq @dm
@dl:	clc
	lda pp
	adc #28
	sta pp
	bcc @dn
	inc pp+1
@dn:	dex
	bne @dl
@dm:	lda _pre_bank
	sta RAMB
@load:	ldx ch
	lda v_pid,x
	cmp pid
	beq @have
	jsr LoadPatch
	ldx ch
	lda pid
	sta v_pid,x
@have:	; pan and connection
	ldx trk
	lda (pp)
	and #$3F
	ora _tk_pan,x
	tay
	lda ch
	ora #$20
	jsr YmW
	; the attenuation: velocity and the track's volume
	lda vel
	lsr
	lsr
	lsr
	tay
	lda velatt,y
	clc
	adc _tk_att,x
	adc _e_master
	adc xatt
	cmp #$80                ; (at most 127)
	bcc @at
	lda #$7F
@at:	sta att
	; the carriers' TL
	lda (pp)
	and #7
	tay
	lda carmask,y
	sta tmp
	ldy #6                  ; TL of slot 0 at patch byte 6
	lda ch
	ora #$60
	sta tmp+1
@tl:	lsr tmp
	bcc @tn
	lda (pp),y
	and #$7F
	clc
	adc att
	cmp #$80
	bcc @tv
	lda #$7F
@tv:	phy
	tay
	lda tmp+1
	jsr YmW
	ply
@tn:	iny
	lda tmp+1
	clc
	adc #8
	sta tmp+1
	cpy #10
	bne @tl
	; KC, KF
	lda pid
	bmi @dk
	ldx pit
	ldy _kc_tab,x
	lda ch
	ora #$28
	jsr YmW
	ldy #0
	bra @kf
@dk:	ldy #26
	lda (pp),y
	tay
	lda ch
	ora #$28
	jsr YmW
	ldy #27
	lda (pp),y
	tay
@kf:	lda ch
	ora #$30
	jsr YmW
	; the key on
	lda ch
	ora #$78
	tay
	lda #$08
	jsr YmW
	ldx ch
	lda pit
	sta _v_note,x
	lda offl
	sta v_offl,x
	lda offh
	sta v_offh,x
	lda trk
	sta _v_trk,x
	stz v_aud,x
	inc serl
	bne @s
	inc serh
@s:	lda serl
	sta v_agel,x
	lda serh
	sta v_ageh,x
.ifdef CO_TEST
	lda #1
	ldy pit
	jsr TLog
	ldx ch
.endif
	clc
	rts

; the patch at pp into channel ch (26 writes)
LoadPatch:
	ldy #0
@l:	phy
	lda (pp),y
	pha
	lda preg,y
	ora ch
	ply                     ; (the value)
	jsr YmW
	ply
	iny
	cpy #26
	bne @l
	rts

; a channel for trk (tk_mask), needing patch pid: x
Alloc:	ldx trk
	lda _tk_mask,x
	sta tmp
	; 1. a free one that holds the patch (the lowest)
	ldx #0
@h:	lda tmp
	and bit_of,x
	beq @hn
	lda _v_note,x
	cmp #$FF
	bne @hn
	lda v_pid,x
	cmp pid
	bne @hn
	rts
@hn:	inx
	cpx #NV
	bne @h
	; 2. the free one keyed on longest ago; 3. else any, keyed on longest ago
	lda #$FF                ; (pass 1: free ones only)
	jsr Oldest
	cpx #$FF
	bne @r
	lda #0
	jsr Oldest
@r:	rts

; the channel in tmp's mask with the lowest age; a = $FF: free ones only.
; x = $FF: none
Oldest:	sta tmp+1
	lda #$FF
	sta best
	sta bestl
	sta besth
	ldx #0
@l:	lda tmp
	and bit_of,x
	beq @n
	lda tmp+1
	beq @any
	lda _v_note,x
	cmp #$FF
	bne @n
@any:	lda v_agel,x            ; age < best ?
	cmp bestl
	lda v_ageh,x
	sbc besth
	bcs @n
	lda v_agel,x
	sta bestl
	lda v_ageh,x
	sta besth
	stx best
@n:	inx
	cpx #NV
	bne @l
	ldx best
	rts
.segment "BSS"
best:	.res 1
bestl:	.res 1
besth:	.res 1
.segment "RODATA"
bit_of:	.byte 1, 2, 4, 8, 16, 32, 64, 128
.segment "CODE"

;---------------------------------------------------------------- the test build
.ifdef CO_TEST
; a logged event: kind a, channel x, note y; the frame e_ticks
TLog:	pha
	phx
	phy
	lda _t_log_head
	asl
	asl
	tay
	pla                     ; (the note)
	sta _t_log+2,y
	pla                     ; (the channel)
	sta _t_log+1,y
	tax
	pla
	sta _t_log,y
	lda _e_ticks
	sta _t_log+3,y
	ldy _t_log_head
	lda _e_ticks+1
	sta _t_logh,y
	lda att
	sta _t_loga,y
	iny
	tya
	and #LOGN - 1
	sta _t_log_head
	rts

.segment "OVERLAY7"              ; (V662: TStart and TEnd, overlay 7 mapped by their callers)
; the emulator's cycle counter ($9FB8: the first read latches all four)
TStart:	ldx #0
@c:	lda $9FB8,x
	sta t_c0,x
	inx
	cpx #4
	bne @c
	sec
	lda t_c0
	sbc t_last
	sta t_last
	lda t_c0+1
	sbc t_last+1
	sta t_last+1
	lda t_c0+2
	sbc t_last+2
	sta t_last+2
	lda t_c0+3
	sbc t_last+3
	sta t_last+3
	lda _t_fresh
	stz _t_fresh
	bne @n
	lda _e_run
	beq @n
	lda t_last+3
	cmp _t_gap_max+3
	bne @g
	lda t_last+2
	cmp _t_gap_max+2
	bne @g
	lda t_last+1
	cmp _t_gap_max+1
	bne @g
	lda t_last
	cmp _t_gap_max
@g:	bcc @n
	ldx #3
@g1:	lda t_last,x
	sta _t_gap_max,x
	dex
	bpl @g1
@n:	ldx #3
@n1:	lda t_c0,x
	sta t_last,x
	dex
	bpl @n1
	rts

TEnd:	lda _e_run
	bne @m0
	rts
@m0:	lda $9FB8
	sta t_d
	lda $9FB9
	sta t_d+1
	lda $9FBA
	sta t_d+2
	lda $9FBB
	sta t_d+3
	sec
	ldx #0
	ldy #4
@s:	lda t_d,x
	sbc t_c0,x
	sta t_d,x
	inx
	dey
	bne @s
	clc
	ldx #0
	ldy #4
@a:	lda _t_cyc_sum,x
	adc t_d,x
	sta _t_cyc_sum,x
	inx
	dey
	bne @a
	inc _t_ticks
	bne @m
	inc _t_ticks+1
	bne @m
	inc _t_ticks+2
@m:	lda t_d+3
	cmp _t_cyc_max+3
	bne @g
	lda t_d+2
	cmp _t_cyc_max+2
	bne @g
	lda t_d+1
	cmp _t_cyc_max+1
	bne @g
	lda t_d
	cmp _t_cyc_max
@g:	bcc @r
	ldx #3
@g1:	lda t_d,x
	sta _t_cyc_max,x
	dex
	bpl @g1
@r:	rts
.segment "CODE"

.ifdef CO_SPIKE                 ; (V660: the spike's build only: the room)
; void t_noteon(unsigned char t, unsigned char pitch): (the spike, with the
; interrupt off) track t's note-on, held: its cost measured by the caller
_t_noteon:
	sta pit
	jsr popa
	sta trk
	lda #100
	sta vel
	lda #$FF
	sta offl
	sta offh
	lda RAMB
	pha
	jsr NoteOn
	pla
	sta RAMB
	rts

; (the spike) the tick from VERA's line interrupt, 4 a frame, through
; intFirstVector (before the kernel saves anything: VERA's CTRL, the RAM
; bank and r0-r7 kept here); intTopVector off meanwhile. The step is the
; caller's (a quarter of the 60 Hz one).
LINE_A = 0
.segment "RODATA"
line_tab: .byte 0, 131, <262, <393
.segment "CODE"
_eng_line_on:
	php
	sei
	stz intTopVector
	stz intTopVector+1
	lda #1
	sta _t_lines
	sta _t_fresh
	stz line_no
	stz line_no+1
	stz VERA_IRQ_LINE_L
	lda VERA_IEN
	and #$7F                ; (line bit 8: 0)
	ora #VERA_LINEIRQ
	sta VERA_IEN
	lda #<LineIrq
	sta intFirstVector
	lda #>LineIrq
	sta intFirstVector+1
	plp
	rts

_eng_line_off:
	php
	sei
	lda VERA_IEN
	and #<~VERA_LINEIRQ
	sta VERA_IEN
	stz intFirstVector
	stz intFirstVector+1
	stz _t_lines
	plp
	jmp _eng_irq_on

LineIrq:
	lda VERA_ISR
	and #VERA_LINEIRQ
	bne @mine
	clc
	rts
@mine:	sta VERA_ISR            ; (acknowledged)
	inc _e_ticks
	bne @tk
	inc _e_ticks+1
@tk:
	lda RAMB
	sta save_bank
	lda VERA_CTRL
	sta save_ctrl
	ldx #15
@z:	lda $02,x
	sta save_zp,x
	dex
	bpl @z
	lda line_no             ; the next of lines 0, 131, 262, 393
	ina
	and #3
	sta line_no
	tax
	lda line_tab,x
	sta VERA_IRQ_LINE_L
	lda VERA_IEN
	and #$7F
	cpx #2
	bcc @h
	ora #$80
@h:	sta VERA_IEN
	lda _vel_bank
	sta RAMB
	jsr TStart
	jsr Serve
	lda _vel_bank
	sta RAMB
	jsr TEnd
	ldx #15
@zr:	lda save_zp,x
	sta $02,x
	dex
	bpl @zr
	lda save_ctrl
	sta VERA_CTRL
	lda save_bank
	sta RAMB
	sec
	rts
.endif
.endif
