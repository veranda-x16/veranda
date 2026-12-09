; Veranda SDK: vr_commit (vrsave.h; DECISIONS V640): a temporary file
; that holds a whole document becomes the document, the old file never
; gone before the new one has the name. In assembly for the room. With
; -D VRC_OVL=n (ca65) its code goes into overlay n's segment (OVERLAYn)
; and its variables into OVLnDATA, with -D VRC_BANK=n its code into
; BnCODE; the name VR_BAK stays in main RAM, where the kernel reads it.
;
;   unsigned char __fastcall__ vr_commit(const char *tmp, const char *name);
;
;   1. VR_BAK (an earlier save's, if one went wrong) deleted;
;   2. name renamed VR_BAK (none: a new document);
;   3. tmp renamed name; if that fails, VR_BAK back to name (VC_FAIL, or
;      VC_BAK when that fails too);
;   4. VR_BAK deleted; when the card refuses because it is read-only (26
;      WRITE PROTECT ON: the old file was locked), the new file goes back
;      to tmp and the old one to name (VC_RDONLY).
;   The kernel's FRename refuses a command longer than its 80 bytes
;   ("R:" a "=" b: the two names 77 at most) before it sends it
;   (BFR_OVERFLOW, V640): at step 2, VC_LONG, nothing done; at step 3
;   (a temporary name longer than VR_BAK's 8), VC_FAIL, the old file back.
;
; MIT licence (see LICENSE).

.include "veranda.inc"
.import popax
.export _vr_commit

VC_LONG   = 1
VC_RDONLY = 2
VC_FAIL   = 3
VC_BAK    = 4
NM        = 0                   ; the names' pointers in ptrs
TP        = 2
BK        = 4

.segment "RODATA"
bak:	.byte "~BAK.TMP", 0

.ifdef VRC_OVL                  ; (only its code reads them: the overlay's)
.segment .sprintf("OVL%dDATA", VRC_OVL)
.else
.segment "DATA"
.endif
ptrs:	.word 0, 0, bak         ; name, tmp, VR_BAK
had:	.byte 0                 ; 0: the old file was renamed VR_BAK

.ifdef VRC_OVL
.segment .sprintf("OVERLAY%d", VRC_OVL)
.elseif .defined(VRC_BANK)
.segment .sprintf("B%dCODE", VRC_BANK)  ; (VeraBASIC's editor: its banks' code)
.else
.segment "CODE"
.endif

_vr_commit:
	sta ptrs+NM
	stx ptrs+NM+1
	jsr popax
	sta ptrs+TP
	stx ptrs+TP+1
	jsr del
	lda #NM                 ; name -> VR_BAK
	ldy #BK
	jsr ren
	stx had
	cpx #BFR_OVERFLOW       ; (the kernel's FRename: "R:" a "=" b longer
	bne @1                  ; than its 80 bytes: refused, not sent)
	lda #VC_LONG
	bra ret
@1:	lda #TP                 ; tmp -> name
	ldy #NM
	jsr ren
	beq named
	lda had
	bne fail                ; (no old file)
	jsr back
	bne bakk
fail:	lda #VC_FAIL
	bra ret
named:	lda had
	bne done
	jsr del
	beq done
	lda dosStatus
	cmp #26
	bne done                ; (another error: VR_BAK left, the next save deletes it)
	lda #NM                 ; read-only: name -> tmp, VR_BAK -> name
	ldy #TP
	jsr ren
	bne bakk
	jsr back
	bne bakk
	lda #VC_RDONLY
	bra ret
bakk:	lda #VC_BAK
	bra ret
done:	lda #0
ret:	ldx #0
	rts

; VR_BAK -> name
back:	lda #BK
	ldy #NM
; rename ptrs[a] to ptrs[y]: x the error, z set if none
ren:	tax
	lda ptrs,x
	sta r0
	lda ptrs+1,x
	sta r0+1
	lda ptrs,y
	sta r1
	lda ptrs+1,y
	sta r1+1
	jsr FRename
	txa
	rts

; delete VR_BAK: z set if done
del:	lda #<bak
	ldx #>bak
	sta r0
	stx r0+1
	jsr FDelete
	txa
	rts
