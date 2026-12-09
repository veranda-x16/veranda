; Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
; DECISIONS V300): the assembly half of pixsink.h. The work area, the
; errors and the colours' modes, and the segments a decoder assembles
; into.
;
; The work area (pixsink.h's descriptor): PIC_WORK, PIC_WORKSZ bytes of
; VRAM (PIC_WORK 256-byte aligned), defaults $09600 and $9600 (38,400
; bytes to $12BFF: the 640 x 480 back screen, which tile mode and a
; foreground-only program leave alone). Assemble with
; --asm-define PIC_WORK=... --asm-define PIC_WORKSZ=... for another one.
; Its layout, by decoder:
;   inflate (pngcore.s, inflate.s)  the window: 32 KB at PIC_WORK
;   PNG's row (pngcore.s)           PIC_ROW, PNG_ROWMAX bytes after the window
;   inflate's code lengths          PIC_CL: the last 768 bytes (320 used)
;   JPEG's planes (jpegcore.s)      from PIC_WORK, JPG_PLANES bytes
;   VERA FX's product (jpegcore.s)  PIC_SCR: the last 4 bytes
;
; MIT licence (see LICENSE).

.ifndef PIXSINK_INC
PIXSINK_INC = 1

.ifndef PIC_WORK
PIC_WORK   = $09600
.endif
.ifndef PIC_WORKSZ
PIC_WORKSZ = $9600
.endif
.assert (PIC_WORK & $FF) = 0, error, "pixsink: PIC_WORK must be 256-byte aligned"
PIC_CL     = PIC_WORK + PIC_WORKSZ - 768
PIC_ROW    = PIC_WORK + $8000
PNG_ROWMAX = PIC_CL - PIC_ROW
JPG_PLANES = PIC_CL - PIC_WORK
PIC_SCR    = PIC_WORK + PIC_WORKSZ - 4

; the errors (pixsink.h's PE_*)
PE_NOTPNG    = 2
PE_DATA      = 3
PE_INTERLACE = 4
PE_BIG       = 5
PE_PROG      = 6
PE_STOP      = 7

; the colours' modes (pmode)
PM_GRAY   = 0
PM_COLOUR = 1
PM_DIRECT = 2

; a decoder's segments: overlay n's when <name>_OVL = n is defined, else
; CODE, RODATA, BSS (cc65's cx16 or sim65 runtime, or main RAM)
.macro PIC_CODE ovl
.ifdef ovl
	.segment .sprintf("OVERLAY%d", ovl)
.else
	.segment "CODE"
.endif
.endmacro
.macro PIC_RO ovl
.ifdef ovl
	.segment .sprintf("OVL%dRO", ovl)
.else
	.segment "RODATA"
.endif
.endmacro
.macro PIC_BSS ovl
.ifdef ovl
	.segment .sprintf("OVL%dBSS", ovl)
.else
	.segment "BSS"
.endif
.endmacro

.endif
