; Veranda shell: Preferences' "At power on" on the card (DECISIONS V385,
; V386): boot_sync(0) before Preferences (or a desk accessory) starts sets
; the settings' bits from the card's top folder: PREFS_BOOT (in
; PREFS_SAVER) when its AUTOBOOT.X16 is Veranda's, PREFS_BOOTX (in the
; flags, byte 6) when it is another program's; boot_sync(1) after it
; closes does what the bits then say:
;   PREFS_BOOT, no AUTOBOOT.X16: Veranda's written (Stub: the BASIC line
;     10 DOS"CD:/VERANDA":BOOT, which goes to /VERANDA and BOOTs the
;     AUTOBOOT.X16 there, a copy of VERANDA.PRG that the package and
;     Veranda Update keep up to date)
;   PREFS_BOOT, another program's: a question; Yes keeps it as
;     AUTOBOOT.OLD and writes Veranda's; No leaves it (never written over)
;   no PREFS_BOOT, Veranda's there: deleted, AUTOBOOT.OLD (if any) back
;     as AUTOBOOT.X16, and a box says how to start Veranda from BASIC
; then the bits from the card again (SysPrefs PREFS_SET), the folder
; curDirName again. The code in overlay 1 (win.c's), its names, stub and
; texts in overlay 6 (OVL6RO), copied into buf with bget (the kernel reads
; them below $A000). (Nothing logged, for the room: gate shutdown reads
; the card.)
.include "veranda.inc"
.include "macros.inc"

.export _boot_sync
.import _buf, _shell_yes, _shell_say, _bget, _bMouse
.import pusha, pushax

B_RD    = 16                    ; buf: the settings block at 0, a read, the block
B_BLK   = 48
STUBLEN = StubEnd - Stub
VARS    = _buf + 1000
after   = VARS                  ; 1: after Preferences
st      = VARS + 1              ; the card: 0 none, 1 Veranda's, 2 another's
h       = VARS + 2
n       = VARS + 3
.define AT(s) (_buf + B_BLK + (s - Blk))

.segment "OVERLAY1"

ToSet:	jmp Set

_boot_sync:
	sta after
	lda _bMouse             ; the names, the stub, the texts
	jsr pusha
	lda #<(Blk - $A000)	; ovl-ok (buf's copy)
	ldx #>(Blk - $A000)	; ovl-ok (buf's copy)
	jsr pushax
	lda #<(_buf + B_BLK)
	ldx #>(_buf + B_BLK)
	jsr pushax
	lda #<(BlkEnd - Blk)	; ovl-ok (buf's copy)
	ldx #>(BlkEnd - Blk)	; ovl-ok (buf's copy)
	jsr _bget
	LoadW r0, _buf
	lda #PREFS_GET
	jsr SysPrefs
	jsr State
	lda after
	beq ToSet
	bit _buf + PREFS_SAVER  ; (PREFS_BOOT: bit 7)
	bmi @on
	jmp Off
@on:
	lda st
	cmp #1
	beq ToSet               ; (Veranda's already)
	cmp #2
	bne @w
	lda #<AT(tAsk1)         ; another program's: asked (ovl-ok)
	ldx #>AT(tAsk1)	; ovl-ok (buf's copy)
	jsr pushax
	lda #<AT(tAsk2)	; ovl-ok (buf's copy)
	ldx #>AT(tAsk2)	; ovl-ok (buf's copy)
	jsr _shell_yes
	tax
	beq ToSet
	jsr Root
	LoadW r0, AT(tOld)	; ovl-ok (buf's copy)
	jsr FDelete
	LoadW r0, AT(tName)	; ovl-ok (buf's copy)
	LoadW r1, AT(tOld)	; ovl-ok (buf's copy)
	jsr FRename
@w:	jsr Root                ; Veranda's written
	LoadW r0, AT(tName)	; ovl-ok (buf's copy)
	lda #'w'
	jsr Open
	bcs Again
	LoadW r0, AT(Stub)	; ovl-ok (buf's copy)
	LoadW r1, STUBLEN
	lda h
	jsr FWrite
	lda h
	jsr FClose
	bra Again
Off:	lda st
	cmp #1
	bne Set
	jsr Root                ; Veranda's deleted, another's back
	LoadW r0, AT(tName)	; ovl-ok (buf's copy)
	jsr FDelete
	LoadW r0, AT(tOld)	; ovl-ok (buf's copy)
	LoadW r1, AT(tName)	; ovl-ok (buf's copy)
	jsr FRename
	lda #<AT(tHint)	; ovl-ok (buf's copy)
	ldx #>AT(tHint)	; ovl-ok (buf's copy)
	jsr _shell_say
Again:	jsr State
Set:	lda _buf + PREFS_SAVER  ; the bits from the card
	and #<~PREFS_BOOT
	ldx st
	cpx #1
	bne @1
	ora #PREFS_BOOT
@1:	sta _buf + PREFS_SAVER
	lda _buf + 6
	and #<~PREFS_BOOTX
	cpx #2
	bne @2
	ora #PREFS_BOOTX
@2:	sta _buf + 6
	LoadW r0, _buf
	lda #PREFS_SET
	jsr SysPrefs
	LoadW r0, curDirName
	jmp ChDir

; the card's top AUTOBOOT.X16 -> st (0 none, 1 Veranda's, 2 another's)
State:	stz st
	jsr Root
	LoadW r0, AT(tName)	; ovl-ok (buf's copy)
	lda #'r'
	jsr Open
	bcs @r
	LoadW r0, _buf + B_RD
	LoadW r1, STUBLEN + 1
	lda h
	jsr FRead
	MoveB r1L, n
	lda h
	jsr FClose
	inc st
	lda n
	cmp #STUBLEN
	bne @x
	ldx #STUBLEN - 1
@c:	lda _buf + B_RD,x
	cmp _buf + B_BLK + (Stub - Blk),x	; ovl-ok (buf's copy)
	bne @x
	dex
	bpl @c
	rts
@x:	inc st
@r:	rts

; FOpen (r0 the name, a the mode) -> h; c set: none
Open:	jsr FOpen
	sta h
	cmp #2
	bcc @no
	cmp #10
	bcs @no
	lda dosStatus
	cmp #20
	rts
@no:	sec
	rts

Root:	LoadW r0, AT(tRoot)	; ovl-ok (buf's copy)
	jmp ChDir

.segment "OVL6RO"
Blk:
; Veranda's AUTOBOOT.X16 for the card's top folder: 10 DOS"CD:/VERANDA":BOOT
; (tests/autoboot_gate.py checks it against the ROM's tokenizer)
Stub:	.byte $01, $08, $18, $08, $0A, $00, $CE, $81, $22, $43, $44, $3A, $2F, $56, $45, $52
	.byte $41, $4E, $44, $41, $22, $3A, $CE, $93, $00, $00, $00
StubEnd:
tRoot:	.byte "/", 0
tName:	.byte "AUTOBOOT.X16", 0
tOld:	.byte "AUTOBOOT.OLD", 0
tAsk1:	.byte "Another program starts when the X16 is switched on.", 0
tAsk2:	.byte "Start Veranda instead? Its AUTOBOOT.X16 is kept as AUTOBOOT.OLD.", 0
tHint:	.byte "Veranda will not start by itself now. To start it from BASIC, type "
	.byte "DOS", $22, "CD:/VERANDA", $22, " and then BOOT.", 0
BlkEnd:
.assert B_BLK + BlkEnd - Blk <= 1024, error, "boot.s: buf"
