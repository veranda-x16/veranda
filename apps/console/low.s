; Veranda Console (DECISIONS V400): the entries of the front end's main
; RAM part (LOW, at vb.s _ide_s0: con.cfg puts LOWENT first), as VeraBASIC's
; editor's (apps/vbasic/ide/low.s).
;
;   _ide_s0 + 0   jmp enter: main.c's ide_back calls it once the front
;                 end's part is in its place again: its BSS cleared the
;                 first time, the vectors, then con_back (edit.c)
;   appMain       main: con_tick; a request (ide_req) then goes to main.c's
;                 ide_go with overlay 1 mapped and made appBank (a jmp:
;                 nothing of ours is left on the stack while ide_go gives
;                 the interpreter its code back)
;   xcall         a routine of another bank (appBank meanwhile)
;   vr_win ...    the window chrome: overlay 7's (the runtime's main link
;                 compiled the SDK's vrwin.c there)
;
; MIT licence (LICENSE).

.setcpu "65C02"
.include "veranda.inc"
.include "x16hw.inc"

.import popa, pusha
.import _ide_banks, _ide_req, _ide_ovl1, _ide_govec, _vx_ovl7
.import _con_tick, _con_key, _scr_press, _con_back
.import __VRWIN__, __VRTITLE__, __VRSTATUS__
.import __BSS_RUN__, __BSS_SIZE__
.importzp ptr1
.export _vr_win, _vr_win_title, _vr_win_status, _xcall

.segment "LOWENT"
	jmp enter

.segment "DATA"
first:	.byte 1

.segment "CODE"

enter:	lda first
	beq @v
	stz first
	lda #<__BSS_RUN__       ; the part's variables cleared, once
	sta ptr1
	lda #>__BSS_RUN__
	sta ptr1+1
	ldx #>__BSS_SIZE__
	ldy #0
	tya
@p:	cpx #0
	beq @t
@pg:	sta (ptr1),y
	iny
	bne @pg
	inc ptr1+1
	dex
	bra @p
@t:	cpy #<__BSS_SIZE__
	beq @v
	sta (ptr1),y
	iny
	bra @t
@v:	lda #<_con_key
	sta keyVector
	lda #>_con_key
	sta keyVector+1
	lda #<_scr_press
	sta otherPressVec
	lda #>_scr_press
	sta otherPressVec+1
	lda #<main
	sta appMain
	lda #>main
	sta appMain+1
	lda _ide_banks          ; (B_HELP: any bank; ours run in main RAM: the
	sta appBank             ; kernel maps it when it calls us, and our code
	jsr pusha               ; maps appBank again after another bank)
	lda #<_con_back         ; (through xcall: overlay 1, ide_back's, mapped
	ldx #>_con_back         ; again after)
	jmp _xcall

; appMain
main:	jsr _con_tick
	lda _ide_req
	bne @go
	rts
@go:	lda _ide_ovl1
	sta appBank
	sta ram_bank
	jmp (_ide_govec)

; void __fastcall__ xcall(unsigned char bank, void (*f)(void))
_xcall:	sta @j+1
	stx @j+2
	jsr popa
	tay
	lda appBank
	pha
	lda ram_bank
	pha
	sty appBank
	sty ram_bank
@j:	jsr $FFFF
	pla
	sta ram_bank
	pla
	sta appBank
	rts

; the window chrome (vrwin.h): overlay 7's vr_win, vr_win_title,
; vr_win_status; their first argument on the C stack, the last in a/x
_vr_win:
	ldy #0
	bra vrw
_vr_win_title:
	ldy #2
	bra vrw
_vr_win_status:
	ldy #4
vrw:	sta @a
	stx @a+1
	lda vtab,y
	sta @j+1
	lda vtab+1,y
	sta @j+2
	lda ram_bank
	pha
	lda _vx_ovl7
	sta ram_bank
	lda @a
	ldx @a+1
@j:	jsr $FFFF
	pla
	sta ram_bank
	rts
@a:	.word 0
vtab:	.word __VRWIN__, __VRTITLE__, __VRSTATUS__
