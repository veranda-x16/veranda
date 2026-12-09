; Veranda shell: the start screen's bar (DECISIONS V620, V622), in the
; resident part. The kernel shows the start screen at a start and back
; from BASIC (kernel/res/splash.s) and keeps it for the desktop's first
; start: the kernel's splash byte bit 7, its bar's columns filled in bits
; 0-6 (kernel.inc's splash and SPL_*: the same numbers here). main.c calls
; spl at its stages and ends it before the desktop is drawn; nothing
; happens when it does not show (a program's exit to the desktop: the
; byte is 0).
;
; void __fastcall__ spl(unsigned char n):  the bar filled to n columns
;                              (SPL_N at most), on the foreground, only at
;                              640 x 480 (V626: palette entries 0 and 1
;                              stay the start screen's: the kernel's
;                              DefColors and look.c leave them meanwhile);
;                              SPL_HIDE, SPL_SHOW: below
.include "veranda.inc"

.export _spl, _spl_pal
.import _theme, _theme_look_, _theme_lk2, _theme_palette, _bMenu, _ovl_bk, _ovl_fn, _ovl_go

SPLASH    = $0595               ; (kernel.inc's splash)
SPL_PAPER = $07A8
SPL_X     = 192
SPL_N     = 32
SPL_Y     = 242

VCTRL  = $9F25
VADDRL = $9F20
VADDRM = $9F21
VADDRH = $9F22
VDATA0 = $9F23
DC_HSTART = $9F29               ; (DCSEL 1)
DC_HSTOP  = $9F2A
DC_BORDER = $9F2C               ; (DCSEL 0)
SPL_HIDE  = $80                 ; (shell.h's)

.segment "CODE"

_spl:	bit SPLASH
	bpl @r
	ldx graphMode
	bne @r
	cmp #SPL_HIDE
	bcs @hs
	sta tgt
	stz VCTRL
@l:	lda SPLASH
	and #$7F
	cmp tgt                 ; (SPL_N at most: main.c's)
	bcs @r
	adc #<(SPL_Y * 80 + SPL_X / 8)  ; (c clear)
	sta VADDRL
	lda #>(SPL_Y * 80 + SPL_X / 8)
	adc #0
	sta VADDRM
	lda #$C0                ; (increment 80: the next row)
	sta VADDRH
	lda #$FF
	ldx #4
@f:	sta VDATA0
	dex
	bne @f
	inc SPLASH
	bra @l
@r:	rts
@hs:	ldx _bMenu              ; (V626: Hide in overlay 19, for main RAM's room)
	stx _ovl_bk
	ldx #<Hide
	stx _ovl_fn
	ldx #>Hide
	stx _ovl_fn+1
	jmp _ovl_go

.segment "OVERLAY19"

; (V626) SPL_HIDE: before the desktop's copy to the screen (win.c), its
; colour map and the theme's palette: DC_HSTOP = DC_HSTART (no active
; area: the border alone, the pointer too), the border palette entry 15
; in the sage (theme_palette writes it last); SPL_SHOW (main.c, after
; theme_palette): DC_HSTOP back, the border entry 0 again: the desktop
; replaces the start screen at once
Hide:	php
	sei
	ldx #2                  ; DCSEL 1
	stx VCTRL
	lsr                     ; (c: SPL_SHOW)
	bcs @show
	lda DC_HSTOP
	sta hstop
	lda DC_HSTART
	sta DC_HSTOP
	stz VCTRL
	lda #$1E                ; entry 15 ($1FA1E) the sage
	sta VADDRL
	lda #$FA
	sta VADDRM
	lda #$11
	sta VADDRH
	lda #<SPL_PAPER
	sta VDATA0
	lda #>SPL_PAPER
	sta VDATA0
	lda #15
	bra @b
@show:	lda hstop
	sta DC_HSTOP
	stz VCTRL
	lda #0
@b:	sta DC_BORDER
	plp
	rts

; void spl_pal(void) (V626; look.c's theme_palette, in overlay 19 for main
; RAM's room): while the start screen shows the theme's palette entries
; 2-15 (theme_palette's, light or dark: the kernel's selections and gui.s
; read them), not 0 and 1 (the sage and the ink stay; main.c's
; theme_palette at the end); else theme_palette

_spl_pal:
	bit SPLASH
	bmi @s
	jmp _theme_palette
@s:	stz VCTRL
	lda #4                  ; entry 2 ($1FA04), increment 1
	sta VADDRL
	lda #$FA
	sta VADDRM
	lda #$11
	sta VADDRH
	ldx #4
	lda _theme+4            ; (theme.dark: the second table)
	beq @1
	ldx #32 + 4
@1:	ldy #28
@l:	lda _theme_look_,x
	sta VDATA0
	inx
	dey
	bne @l
	lda #1
	sta _theme_lk2
	rts

.segment "BSS"

tgt:	.res 1
hstop:	.res 1
