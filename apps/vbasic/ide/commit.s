; VeraBASIC, the editor (DECISIONS V640): textkit's save gives the
; temporary file the document's name through the SDK's vr_commit
; (vrsave.h), whose code is in B_CMD's bank (B7CODE: the Makefile;
; B_FILE and LOW have no room for it). This, in LOW, maps that bank
; around the call as xcall does (appBank too), the arguments (a/x and
; the C stack) and the result passed through as they are.
;
;   unsigned char __fastcall__ ide_commit(const char *tmp, const char *name);
;
; MIT licence (LICENSE).

.include "veranda.inc"
.include "x16hw.inc"
.import _vr_commit, _ide_banks
.export _ide_commit

B_CMD = 6                       ; (ide.h)

.segment "CODE"

_ide_commit:
	ldy appBank
	phy
	ldy ram_bank
	phy
	ldy _ide_banks + B_CMD
	sty appBank
	sty ram_bank
	jsr _vr_commit
	ply
	sty ram_bank
	ply
	sty appBank
	rts
