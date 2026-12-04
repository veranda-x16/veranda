; Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
; DECISIONS V310): GIF's LZW in assembly, its tables in two RAM banks
; (gif.c's C did it with 16 KB of BSS, V301).
;
;   bank gif_lzwbank      $A000 the prefixes' low bytes, $B000 their high
;   bank gif_lzwbank + 1  $A000 the suffixes, $B000 the string's stack
;
; gif_run_lzw: the image's codes from the file's sub-blocks (ln, through
; gif.c's gif_fill when it is used up), each pixel to the scaler while
; the row has pixels to show (gif_put: its palette entry's colour into
; ps_r, ps_g, ps_b, then ps_put), gif.c's gif_row at each row's end. 1:
; the image done (or gif_row stopped it); PE_DATA: a code past the
; table, or the data ended first. The RAM bank mapped is kept.
;
; The zero page: ZEROPAGE (or ZEROPAGE2 with --asm-define PIC_ZP2), 4
; bytes.
;
; (V393) GIF_VRAM: the tables in VRAM instead, for a program with no RAM
; bank to spare (Veranda Web): code k's suffix, prefix low and high bytes
; at GIF_VT + 4 k (default the work area's start, PIC_WORK: 16 KB), the
; string's stack the 4 KB after them, each through VERA's port 0 with its
; address set for each entry and each byte (port 1 is never used: the
; interrupt's pointer may move it; the sink may use port 0 in its row's
; end, pixsink.h's rule). No RAM bank is mapped. gif_lzwbank is not used. GIF_OVL=n: its code and data in
; overlay n's segments (else CODE, RODATA, BSS).
;
; MIT licence (see LICENSE).

.setcpu "65C02"
.include "pixsink.inc"

.export _gif_run_lzw
.import _gif_ip, _gif_il, _ln, _gif_pr, _gif_pg, _gif_pb, _gif_min, _gif_put, _gif_left, _gif_lzwbank
.import _gif_fill, _gif_row, _ps_put, _ps_r, _ps_g, _ps_b
.ifdef GIF_ANIM
; (V454) an animation's frames (Veranda Pictures): gif_anim set, each
; pixel's index to gif_ap (a row's place, the program's: gif.c's gif_row
; puts the row where it goes) instead of the scaler; gif_lzw_end: the
; image's data passed over to its end, gif_ip and gif_il where the next
; block starts
.export _gif_anim, _gif_ap, _gif_lzw_end
.endif

RAM_BANK = $00
.ifdef GIF_VRAM
.ifndef GIF_VT
GIF_VT = PIC_WORK
.endif
GIF_VS = GIF_VT + $4000         ; the stack
VAL   = $9F20
VAM   = $9F21
VAH   = $9F22
VD0   = $9F23
VD1   = $9F24
VCTRL = $9F25
.endif

; (V324) PIC_ZPU: the zero page in a segment of its own, GIFZP (Veranda
; Pictures' linker configuration puts it where the other decoders' is)
.ifdef PIC_ZPU
.segment "GIFZP": zeropage
.elseif .defined(PIC_ZP2)
.segment "ZEROPAGE2": zeropage
.else
.segment "ZEROPAGE"
.endif
tp:	.res 2                  ; a table's entry: ($A0 + code's high byte, 0), y its low byte
sp:	.res 2                  ; the stack's top
.ifdef GIF_ANIM
_gif_ap: .res 2                 ; (V454) the frame row's next index
.endif

PIC_BSS GIF_OVL
rp:	.res 1                  ; ln's place, its bytes left
rleft:	.res 2
eofl:	.res 1                  ; the file ended
blk:	.res 1                  ; the sub-block's bytes left
dend:	.res 1                  ; the data's end (a 0 block)
acc:	.res 3                  ; the data's next bytes (nbytes of them), o bits of the first used
nbytes:	.res 1
o:	.res 1
t0:	.res 3
size:	.res 1
code:	.res 2
prev:	.res 2                  ; $FFFF: none (after a Clear)
next:	.res 2
clear:	.res 2
maxc:	.res 2                  ; 1 << size
first:	.res 1
k:	.res 2
b1:	.res 1
b2:	.res 1
keep:	.res 1
t1:	.res 1
.ifdef GIF_ANIM
_gif_anim: .res 1
.endif

PIC_RO GIF_OVL
; a code of n bits: its low byte's mask, its high byte's
masklo:	.byte 0, 1, 3, 7, 15, 31, 63, 127, 255, 255, 255, 255, 255
maskhi:	.byte 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 3, 7, 15

PIC_CODE GIF_OVL

; a = the file's next byte (0 at its end: eofl set)
rawb:	lda rleft
	ora rleft+1
	bne @have
.ifdef PIC_LZWKEEP
	ldy keep                ; (V324: gif.c in an overlay: its bank for the call)
	sty RAM_BANK
.endif
	jsr _gif_fill           ; (a/x the bytes; gif_ip 0)
	sta rleft
	stx rleft+1
	stz rp
	ora rleft+1
	bne @have
	lda #1
	sta eofl
	lda #0
	rts
@have:	ldx rleft
	bne @d
	dec rleft+1
@d:	dec rleft
	ldy rp
	inc rp
	lda _ln,y
	rts

; a = the data's next byte (gif.c's datab: 0 at the data's or the file's end)
datab:	lda blk
	bne @in
	lda dend
	ora eofl
	bne @zero
	jsr rawb
	sta blk
	cmp #0
	bne datab
	lda #1
	sta dend
@zero:	lda #0
	rts
@in:	dec blk
	jmp rawb

; the next code (size bits) in code; C set: the data ended first (as
; gif.c's was: a byte is read only while neither end was seen)
getcode:
@fill:	lda nbytes              ; the bits there: 8 nbytes - o
	asl
	asl
	asl
	sec
	sbc o
	cmp size
	bcs @have
	lda dend
	ora eofl
	beq @more
	sec
	rts
@more:	jsr datab
	ldx nbytes
	sta acc,x
	inc nbytes
	bra @fill
@have:	lda acc                 ; acc >> o
	sta t0
	lda acc+1
	sta t0+1
	lda acc+2
	sta t0+2
	ldx o
	beq @ext
@sh:	lsr t0+2
	ror t0+1
	ror t0
	dex
	bne @sh
@ext:	ldx size
	lda t0
	and masklo,x
	sta code
	lda t0+1
	and maskhi,x
	sta code+1
	clc                     ; o += size: the bytes used up out
	lda o
	adc size
@adv:	cmp #8
	bcc @done
	sbc #8
	tax
	lda acc+1
	sta acc
	lda acc+2
	sta acc+1
	dec nbytes
	txa
	bra @adv
@done:	sta o
	clc
	rts

; pixel a of the image; C set: the image done
pix:
.ifdef GIF_ANIM
	ldx _gif_anim
	beq @still
	sta (_gif_ap)           ; (V454) a frame's index, as it is
	inc _gif_ap
	bne @skip
	inc _gif_ap+1
	bra @skip
@still:
.endif
	tax
	lda _gif_put
	ora _gif_put+1
	beq @skip
	lda _gif_put
	bne @p
	dec _gif_put+1
@p:	dec _gif_put
	lda _gif_pr,x
	sta _ps_r
	lda _gif_pg,x
	sta _ps_g
	lda _gif_pb,x
	sta _ps_b
	jsr _ps_put
@skip:	lda _gif_left
	bne @l
	dec _gif_left+1
@l:	dec _gif_left
	lda _gif_left
	ora _gif_left+1
	bne @go
.ifdef PIC_LZWKEEP
	lda keep                ; (V324: the banks mapped again after it, as they are used)
	sta RAM_BANK
.endif
	jsr _gif_row
	cmp #0
	bne @end
@go:	clc
	rts
@end:	sec
	rts

; after a Clear
reset:	ldx _gif_min
	inx
	stx size
	lda #0
	sta maxc
	sta maxc+1
	sec
@m:	rol maxc
	rol maxc+1
	dex
	bpl @m
	clc
	lda clear
	adc #2
	sta next
	lda clear+1
	adc #0
	sta next+1
	lda #$FF
	sta prev
	sta prev+1
	rts

_gif_run_lzw:
	lda RAM_BANK
	sta keep
	lda _gif_lzwbank
	sta b1
	inc a
	sta b2
	lda _gif_ip
	sta rp
	sec
	lda _gif_il
	sbc _gif_ip
	sta rleft
	lda _gif_il+1
	sbc _gif_ip+1
	sta rleft+1
	stz eofl
	stz blk
	stz dend
	stz nbytes
	stz o
	stz tp
	lda #0                  ; clear = 1 << min
	sta clear
	sta clear+1
	ldx _gif_min
	sec
@c:	rol clear
	rol clear+1
	dex
	bpl @c
	jsr reset
	jsr _gif_row            ; (the first row's start)
	cmp #0
	beq loop
	jmp done

bad:	lda keep
	sta RAM_BANK
	lda #PE_DATA
	ldx #0
	rts

loop:	jsr getcode
	bcs bad                 ; (the data ended before the image)
	lda code                ; a Clear
	cmp clear
	bne @nc
	lda code+1
	cmp clear+1
	bne @nc
	jsr reset
	bra loop
@nc:	lda clear               ; the end (clear + 1)
	clc
	adc #1
	sta t1
	lda clear+1
	adc #0
	cmp code+1
	bne @ne
	lda t1
	cmp code
	beq bad                 ; (before the image's end)
@ne:	lda prev+1              ; the first code after a Clear
	cmp #$FF
	bne @two
	lda code+1              ; (code >= clear: bad)
	cmp clear+1
	bcc @lit
	bne bad
	lda code
	cmp clear
	bcs bad
@lit:	lda code
	sta first
	sta prev
	stz prev+1
	jsr pix
	bcc loop
	jmp done
@two:	lda next+1              ; code > next, or code = next = 4096: bad
	cmp code+1
	bcc @bd
	bne @ok
	lda next
	cmp code
	bcc @bd
	bne @ok
	lda next+1              ; (code = next)
	cmp #>4096
	bne @ok
@bd:	jmp bad
@ok:	lda code+1              ; a code below clear: its pixel (no stack)
	cmp clear+1
	bcc @lit2
	bne @str
	lda code
	cmp clear
	bcs @str
@lit2:	lda code
	sta first
	jsr pix
	bcs @dn
	jmp addent
@dn:	jmp done
.ifdef GIF_VRAM
@str:	stz sp                  ; (the string's bytes: sp, sp+1)
	stz sp+1
	lda code
	sta k
	lda code+1
	sta k+1
	cmp next+1              ; (KwKwK: code = next: prev's string, then its first)
	bne walk
	lda code
	cmp next
	bne walk
	lda first
	jsr spush
	lda prev
	sta k
	lda prev+1
	sta k+1
walk:	lda k+1                 ; while k >= clear
	cmp clear+1
	bcc @last
	bne @step
	lda k
	cmp clear
	bcc @last
@step:	lda VCTRL               ; entry k (GIF_VT + 4 k)
	and #$FE
	sta VCTRL
	lda k
	asl a
	asl a
	clc
	adc #<GIF_VT
	sta VAL
	lda k+1
	sta tp
	lda k
	lsr tp
	ror a
	lsr tp
	ror a
	lsr tp
	ror a
	lsr tp
	ror a
	lsr tp
	ror a
	lsr tp
	ror a
	clc
	adc #>GIF_VT
	sta VAM
	lda #$10 | ^GIF_VT
	sta VAH
	ldx VD0                 ; the suffix
	lda VD0                 ; the prefix
	sta k
	lda VD0
	sta k+1
	txa
	jsr spush
	bra walk
@last:	lda k
	sta first
	jsr spush
pop:	lda sp                  ; the stack's bytes out, the last first
	bne @d
	dec sp+1
@d:	dec sp
	jsr sseek
	lda VD0
	jsr pix
	bcc @more
	jmp done
@more:	lda sp
	ora sp+1
	bne pop
	bra addent

; port 0 at the stack's byte sp
sseek:	lda VCTRL
	and #$FE
	sta VCTRL
	clc
	lda sp
	adc #<GIF_VS
	sta VAL
	lda sp+1
	adc #>GIF_VS
	sta VAM
	lda #$10 | ^GIF_VS
	sta VAH
	rts

; a onto the stack (sp + 1)
spush:	pha
	jsr sseek
	pla
	sta VD0
	inc sp
	bne @r
	inc sp+1
@r:	rts
.else
@str:	lda #<$B000             ; the string onto the stack
	sta sp
	lda #>$B000
	sta sp+1
	lda b2
	sta RAM_BANK
	lda code
	sta k
	lda code+1
	sta k+1
	cmp next+1              ; (KwKwK: code = next: prev's string, then its first)
	bne walk
	lda code
	cmp next
	bne walk
	lda first
	sta (sp)
	inc sp
	lda prev
	sta k
	lda prev+1
	sta k+1
walk:	lda k+1                 ; while k >= clear
	cmp clear+1
	bcc @last
	bne @step
	lda k
	cmp clear
	bcc @last
@step:	lda k+1
	ora #$A0
	sta tp+1
	ldy k
	lda (tp),y              ; (b2) the suffix
	sta (sp)
	inc sp
	bne @s
	inc sp+1
@s:	ldx b1
	stx RAM_BANK
	lda (tp),y              ; the prefix's low byte
	sta k
	lda tp+1
	ora #$B0
	sta tp+1
	lda (tp),y              ; its high byte
	sta k+1
	lda b2
	sta RAM_BANK
	bra walk
@last:	lda k
	sta first
	sta (sp)
	inc sp
	bne pop
	inc sp+1
pop:	lda sp                  ; the stack's bytes out, the last first
	bne @d
	dec sp+1
@d:	dec sp
	lda b2
	sta RAM_BANK
	lda (sp)
	jsr pix
	bcc @more
	jmp done
@more:	lda sp
	cmp #<$B000
	bne pop
	lda sp+1
	cmp #>$B000
	bne pop
.endif
addent:	lda next+1              ; the table's new entry: prev's string and first
	cmp #>4096
	beq @full
.ifdef GIF_VRAM
	lda VCTRL
	and #$FE
	sta VCTRL
	lda next
	asl a
	asl a
	clc
	adc #<GIF_VT
	sta VAL
	lda next+1
	sta tp
	lda next
	lsr tp
	ror a
	lsr tp
	ror a
	lsr tp
	ror a
	lsr tp
	ror a
	lsr tp
	ror a
	lsr tp
	ror a
	clc
	adc #>GIF_VT
	sta VAM
	lda #$10 | ^GIF_VT
	sta VAH
	lda first
	sta VD0
	lda prev
	sta VD0
	lda prev+1
	sta VD0
.else
	ora #$A0
	sta tp+1
	ldy next
	lda b2
	sta RAM_BANK
	lda first               ; (b2) the suffix
	sta (tp),y
	lda b1
	sta RAM_BANK
	lda prev
	sta (tp),y
	lda tp+1
	ora #$B0
	sta tp+1
	lda prev+1
	sta (tp),y
.endif
	inc next
	bne @n
	inc next+1
@n:	lda next                ; (next = 1 << size: the codes a bit longer, to 12)
	cmp maxc
	bne @full
	lda next+1
	cmp maxc+1
	bne @full
	lda size
	cmp #12
	bcs @full
	inc size
	asl maxc
	rol maxc+1
@full:	lda code
	sta prev
	lda code+1
	sta prev+1
	jmp loop

done:	lda keep
	sta RAM_BANK
	lda #1
	ldx #0
	rts

.ifdef GIF_ANIM
; (V454) the image's data to its end (its sub-blocks to the 0 one); ln's
; place and bytes back into gif_ip, gif_il for gif.c's reader
_gif_lzw_end:
@l:	lda dend
	ora eofl
	bne @e
	jsr datab
	bra @l
@e:	lda rp
	sta _gif_ip
	stz _gif_ip+1
	clc
	adc rleft
	sta _gif_il
	lda #0
	adc rleft+1
	sta _gif_il+1
	rts
.endif
