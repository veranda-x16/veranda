; Veranda PDF on the X16: the ciphers' inner loops (overlay 11, with
; crypt.c; DECISIONS V591). crypt.c has the same in C for the PC.
;
;   void md5_block(void)              md_st (A B C D, little-endian words)
;                                     updated by the 64 bytes at md_mb
;   void __fastcall__ rc4(u8 n)       n bytes at rc_p xored with RC4's
;                                     stream (rc_S, rc_i, rc_j)
;   void __fastcall__ aes_cbc(u8 *b)  the 16 bytes at b decrypted (AES-128,
;                                     the round keys rk; isbox, xt) and
;                                     xored with iv; iv = their ciphertext
;
; MD5 as RFC 1321 describes it, AES as FIPS-197's inverse cipher (the
; columns' mixing as MixColumns after a step that makes it the inverse).
;
; MIT licence (see LICENSE).

        .export _md5_block, _rc4, _aes_cbc
        .import _md_st, _md_mb, _rc_p, _rc_S, _rc_i, _rc_j, _rk, _isbox, _xt, _iv
        .importzp ptr1, tmp1

        .segment "OVL11BSS"
w:      .res 16                         ; MD5: a b c d
t:      .res 4
i:      .res 1
cnt:    .res 1
s:      .res 16                         ; AES: the state (by columns)
u:      .res 16
ct:     .res 16
roff:   .res 1
tu:     .res 1
tv:     .res 1
tt:     .res 1
a0:     .res 1

        .segment "OVERLAY11"

;---------------------------------------------------------------
; MD5
;---------------------------------------------------------------
.macro ADDY src                         ; t += src[y .. y + 3]
        clc
        .repeat 4, k
        lda t+k
        adc src,y
        sta t+k
        .if k < 3
        iny
        .endif
        .endrepeat
.endmacro

_md5_block:
        ldx #15
@cp:    lda _md_st,x
        sta w,x
        dex
        bpl @cp
        lda #0
        sta i
step:   lda i
        lsr a
        lsr a
        lsr a
        lsr a
        ldx #3
        cmp #1
        beq r1
        bcs r23
@f0:    lda w+8,x                       ; F: d ^ (b & (c ^ d))
        eor w+12,x
        and w+4,x
        eor w+12,x
        sta t,x
        dex
        bpl @f0
        bmi add
r1:     lda w+4,x                       ; G: c ^ (d & (b ^ c))
        eor w+8,x
        and w+12,x
        eor w+8,x
        sta t,x
        dex
        bpl r1
        bmi add
r23:    cmp #2
        bne r3
@f2:    lda w+4,x                       ; H: b ^ c ^ d
        eor w+8,x
        eor w+12,x
        sta t,x
        dex
        bpl @f2
        bmi add
r3:     lda w+12,x                      ; I: c ^ (b | ~d)
        eor #$FF
        ora w+4,x
        eor w+8,x
        sta t,x
        dex
        bpl r3
add:    ldy #0                          ; t += a + K[i] + M[g]
        ADDY w
        lda i
        asl a
        asl a
        tay
        ADDY kt
        ldx i
        ldy gt,x
        ADDY _md_mb
        lda i                           ; the shift: sh[(i >> 4) * 4 + (i & 3)]
        and #3
        sta tmp1
        lda i
        lsr a
        lsr a
        and #$0C
        ora tmp1
        tax
        lda sh,x
        sta tmp1
@byte:  lda tmp1                        ; t rotated: whole bytes, then bits
        cmp #8
        bcc @bits
        sbc #8
        sta tmp1
        ldx t+3
        lda t+2
        sta t+3
        lda t+1
        sta t+2
        lda t
        sta t+1
        stx t
        jmp @byte
@bits:  ldx tmp1
        beq @mv0
@bit:   lda t+3
        asl a
        rol t
        rol t+1
        rol t+2
        rol t+3
        dex
        bne @bit
@mv0:   ldx #3                          ; a = d, d = c, c = b, b += t
@mv:    lda w+12,x
        sta w,x
        lda w+8,x
        sta w+12,x
        lda w+4,x
        sta w+8,x
        dex
        bpl @mv
        clc
        .repeat 4, k
        lda w+4+k
        adc t+k
        sta w+4+k
        .endrepeat
        inc i
        lda i
        cmp #64
        beq @sum0
        jmp step
@sum0:  ldx #0                          ; the state += a b c d
@sum:   clc
        .repeat 4
        lda _md_st,x
        adc w,x
        sta _md_st,x
        inx
        .endrepeat
        cpx #16
        bne @sum
        rts

;---------------------------------------------------------------
; RC4
;---------------------------------------------------------------
_rc4:   tax
        beq @end
        stx cnt
        lda _rc_p
        sta ptr1
        lda _rc_p+1
        sta ptr1+1
@loop:  inc _rc_i
        ldx _rc_i
        lda _rc_S,x                     ; t = S[i]
        sta tmp1
        clc
        adc _rc_j
        sta _rc_j
        tay
        lda _rc_S,y                     ; S[i] = S[j], S[j] = t
        sta _rc_S,x
        lda tmp1
        sta _rc_S,y
        clc
        adc _rc_S,x
        tax
        lda _rc_S,x                     ; S[t + S[i]]
        ldy #0
        eor (ptr1),y
        sta (ptr1),y
        inc ptr1
        bne @n
        inc ptr1+1
@n:     dec cnt
        bne @loop
@end:   rts

;---------------------------------------------------------------
; AES-128: a block of CBC
;---------------------------------------------------------------
_aes_cbc:
        sta ptr1
        stx ptr1+1
        ldy #15
@ld:    lda (ptr1),y
        sta ct,y
        sta s,y
        dey
        bpl @ld
        ldy #160
        jsr addk
        lda #144
        sta roff
@rnd:   jsr isr
        ldy roff
        jsr addk
        jsr imc
        lda roff
        sec
        sbc #16
        sta roff
        bne @rnd
        jsr isr
        ldy #0
        jsr addk
        ldy #15
@st:    lda s,y
        eor _iv,y
        sta (ptr1),y
        lda ct,y
        sta _iv,y
        dey
        bpl @st
        rts

addk:   ldx #0                          ; the round key at rk + y
@a:     lda s,x
        eor _rk,y
        sta s,x
        iny
        inx
        cpx #16
        bne @a
        rts

isr:    ldx #15                         ; InvShiftRows and InvSubBytes
@i:     ldy perm,x
        lda s,y
        tay
        lda _isbox,y
        sta u,x
        dex
        bpl @i
        ldx #15
@c:     lda u,x
        sta s,x
        dex
        bpl @c
        rts

imc:    ldx #0                          ; InvMixColumns, a column at a time
@col:   lda s,x
        eor s+2,x
        tay
        lda _xt,y
        tay
        lda _xt,y
        sta tu
        lda s+1,x
        eor s+3,x
        tay
        lda _xt,y
        tay
        lda _xt,y
        sta tv
        lda s,x
        eor tu
        sta s,x
        lda s+1,x
        eor tv
        sta s+1,x
        lda s+2,x
        eor tu
        sta s+2,x
        lda s+3,x
        eor tv
        sta s+3,x
        lda s,x                         ; then MixColumns
        sta a0
        eor s+1,x
        eor s+2,x
        eor s+3,x
        sta tt
        lda s,x
        eor s+1,x
        tay
        lda _xt,y
        eor tt
        eor s,x
        sta s,x
        lda s+1,x
        eor s+2,x
        tay
        lda _xt,y
        eor tt
        eor s+1,x
        sta s+1,x
        lda s+2,x
        eor s+3,x
        tay
        lda _xt,y
        eor tt
        eor s+2,x
        sta s+2,x
        lda s+3,x
        eor a0
        tay
        lda _xt,y
        eor tt
        eor s+3,x
        sta s+3,x
        txa
        clc
        adc #4
        tax
        cpx #16
        beq @done
        jmp @col
@done:  rts

        .segment "OVL11RO"
perm:   .byte 0, 13, 10, 7, 4, 1, 14, 11, 8, 5, 2, 15, 12, 9, 6, 3
sh:     .byte 7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21
gt:                                     ; each step's word of the block, x 4
        .repeat 16, k
        .byte k * 4
        .endrepeat
        .repeat 16, k
        .byte ((5 * k + 1) & 15) * 4
        .endrepeat
        .repeat 16, k
        .byte ((3 * k + 5) & 15) * 4
        .endrepeat
        .repeat 16, k
        .byte ((7 * k) & 15) * 4
        .endrepeat
kt:     .dword $d76aa478, $e8c7b756, $242070db, $c1bdceee, $f57c0faf, $4787c62a, $a8304613, $fd469501
        .dword $698098d8, $8b44f7af, $ffff5bb1, $895cd7be, $6b901122, $fd987193, $a679438e, $49b40821
        .dword $f61e2562, $c040b340, $265e5a51, $e9b6c7aa, $d62f105d, $02441453, $d8a1e681, $e7d3fbc8
        .dword $21e1cde6, $c33707d6, $f4d50d87, $455a14ed, $a9e3e905, $fcefa3f8, $676f02d9, $8d2a4c8a
        .dword $fffa3942, $8771f681, $6d9d6122, $fde5380c, $a4beea44, $4bdecfa9, $f6bb4b60, $bebfbc70
        .dword $289b7ec6, $eaa127fa, $d4ef3085, $04881d05, $d9d4d039, $e6db99e5, $1fa27cf8, $c4ac5665
        .dword $f4292244, $432aff97, $ab9423a7, $fc93a039, $655b59c3, $8f0ccc92, $ffeff47d, $85845dd1
        .dword $6fa87e4f, $fe2ce6e0, $a3014314, $4e0811a1, $f7537e82, $bd3af235, $2ad7d2bb, $eb86d391
