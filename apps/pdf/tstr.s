; Veranda PDF on the X16: a string token's bytes (walk.c's tstr; main
; RAM, DECISIONS V591). The same as walk.c's C version for the PC:
;
;   u8 __fastcall__ tstr(u8 hex)
;
; hex 0: a literal string, tch is its '('; its escapes decoded (\n \r \t
; \b \f, \ddd, a backslash before a line's end left out with it, any
; other byte itself), nested parentheses kept. hex 1: tch is the byte
; after '<', the figures read in pairs to '>' (others skipped; an odd
; last figure as its high half). The bytes go to tsp (at most tsmax of
; them, a 0 after them); tch is the byte after the string's end. -> the
; count.
;
; MIT licence (see LICENSE).

        .export _tstr
        .import _rd_fill, _rbuf, _rpos, _rlen, _tsp, _tsmax, _tch
        .importzp ptr1

        .segment "BSS"
tn:     .res 1                          ; the bytes so far
depth:  .res 1
h1:     .res 1                          ; a hex string's first figure ($FF: none)
val:    .res 1
cnt:    .res 1

        .segment "CODE"

; tch = the next byte of the reader (rd_byte), -1 at the end
getc:   lda _rpos+1
        cmp _rlen+1
        bcc @have
        bne @fill
        lda _rpos
        cmp _rlen
        bcs @fill
@have:  ldy _rpos                       ; (rpos < rlen <= 256: its high byte 0)
        lda _rbuf,y
        ldx #0
        inc _rpos
        bne @set
        inc _rpos+1
        bne @set
@fill:  jsr _rd_fill
@set:   sta _tch
        stx _tch+1
        rts

; A to tsp[tn] while tn < tsmax
put:    ldy tn
        cpy _tsmax
        bcs @full
        pha
        lda _tsp
        sta ptr1
        lda _tsp+1
        sta ptr1+1
        pla
        sta (ptr1),y
        inc tn
@full:  rts

; tch as a hex figure: carry clear and A its value; carry set if it is not
hexv:   lda _tch
        sec
        sbc #'0'
        cmp #10
        bcc @ok
        lda _tch
        ora #$20
        sec
        sbc #'a'
        cmp #6
        bcs @no
        adc #10                         ; (carry clear)
@ok:    clc
        rts
@no:    sec
        rts

_tstr:  ldx #0
        stx tn
        cmp #0
        beq @lit
        jmp hex
@lit:   lda #1
        sta depth
lnext:  jsr getc
lloop:  ldx _tch+1
        bmi done
        lda _tch
        cmp #'\'
        beq esc
        cmp #'('
        bne @close
        inc depth
        bne lput                        ; (always)
@close: cmp #')'
        bne lput
        dec depth
        beq dget
lput:   jsr put
        jmp lnext

dget:   jsr getc                        ; (the byte after the string's end)
done:   lda _tsp
        sta ptr1
        lda _tsp+1
        sta ptr1+1
        lda #0
        ldy tn
        sta (ptr1),y
        tya
        ldx #0
        rts

esc:    jsr getc
        ldx _tch+1
        bmi done
        lda _tch
        ldx #4
@e:     cmp escin,x
        beq @hit
        dex
        bpl @e
        cmp #13
        beq @cr
        cmp #10
        beq lnext                       ; (a backslash before a line's end: both left out)
        sec
        sbc #'0'
        cmp #8
        bcs @self                       ; (not a figure: the byte itself)
        sta val
        lda #2
        sta cnt
@oct:   jsr getc                        ; \ddd: up to three figures
        ldx _tch+1
        bmi @odone
        lda _tch
        sec
        sbc #'0'
        cmp #8
        bcs @odone
        asl val
        asl val
        asl val
        ora val
        sta val
        dec cnt
        bne @oct
        jsr getc
@odone: lda val
        jsr put
        jmp lloop                       ; (tch: the byte after the figures)
@hit:   lda escout,x
        jmp lput
@self:  lda _tch
        jmp lput
@cr:    jsr getc                        ; (CR, then LF too)
        ldx _tch+1
        bpl @cr2
        jmp done
@cr2:   lda _tch
        cmp #10
        bne @cr3
        jmp lnext
@cr3:   jmp lloop

hex:    lda #$FF
        sta h1
@loop:  ldx _tch+1
        bmi @end
        lda _tch
        cmp #'>'
        beq @end
        jsr hexv
        bcs @next
        ldx h1
        bpl @two
        sta h1
        bcc @next                       ; (always: carry clear)
@two:   sta val
        lda h1
        asl a
        asl a
        asl a
        asl a
        ora val
        jsr put
        lda #$FF
        sta h1
@next:  jsr getc
        jmp @loop
@end:   lda h1
        bmi @dg
        asl a
        asl a
        asl a
        asl a
        jsr put
@dg:    jmp dget

        .segment "RODATA"
escin:  .byte "nrtbf"
escout: .byte 10, 13, 9, 8, 12
