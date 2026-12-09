/* Veranda PDF: the filters other than Flate (overlay 9 on the X16;
   DECISIONS V582). plat.c's run_stream reads a stream's bytes and sends
   them through:

     txt_dec    ASCII85 (z, the end mark ~>) and ASCIIHex (>): the text
                read at sbuf + 192 (64 bytes at most), its bytes written
                from sbuf (5 characters make 4 bytes, z 4 from 1: the
                writing stays behind the reading)
     cmp_feed   LZW (PDF's: codes of 9 to 12 bits, the first bit the
                highest; EarlyChange) and RunLength, their bytes to emit
     pred_feed  the predictor after either (or after Flate): PNG's (rows
                with a tag byte: None, Sub, Up, Average, Paeth; a row up
                to 512 bytes) and TIFF's 2 (8 bits a component), the rows
                to the sink

   rs_run (plat.c's run_stream through its door): the stream's bytes from
   the file, through these and inflate (plat.c's z_begin, z_step: overlay
   3), to the sink.

   LZW's table: 4 bytes a code (its last byte, its prefix's code, its
   first byte) in VRAM's back screen where inflate keeps its window
   ($09600, 16 KB: the two never run together; the program draws to the
   foreground only), through VERA's port 0 with the interrupts off for
   each entry; a string's bytes on a stack of 1 KB (a longer one ends the
   stream). On the PC (host.c) the same in an array.

   MIT licence (see LICENSE). */
#include <string.h>
#include "pdf.h"

#ifndef PDF_HOST
#pragma code-name ("OVERLAY9")
#pragma rodata-name ("OVL9RO")
#pragma bss-name ("OVL9BSS")
#pragma static-locals (on)
#endif

extern u8 sbuf[256];
u8 fdone;                               /* the data's end mark seen (or a filter's error) */
void FASTCALL f_seek(u32 off);
u16 FASTCALL f_read(void *d, u16 n, u32 at);
void FASTCALL z_begin(u32 zsize);
u8 FASTCALL z_step(const u8 *b, u16 n);
void FASTCALL pred_feed(const u8 *b, u16 n);
#define Z_MORE 0
#define Z_END  2
#define Z_BAD  3

/* the decoded bytes: through the predictor, to the sink */
void FASTCALL emit(const u8 *b, u16 n)
{
    if (sf.pred > 1)
        pred_feed(b, n);
    else
        sink(b, n);
}

/*---------------------------------------------------------------
  the text filters
 ---------------------------------------------------------------*/
static u32 av;                          /* ASCII85: the group so far */
static u8 an;                           /*   its characters */
static u8 hh;                           /* ASCIIHex: the first figure (0xFF none) */

static u8 FASTCALL hexd(u8 c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    c |= 0x20;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return 0xFF;
}

static u8 *ao;
static void FASTCALL aout(u8 k)        /* the group's first k bytes */
{
    u8 i;
    for (i = 0; i < k; ++i) {
        *ao++ = (u8)(av >> 24);
        av <<= 8;
    }
}

u16 FASTCALL txt_dec(u16 n)
{
    const u8 *p = sbuf + 192;
    u8 c, d;
    ao = sbuf;
    while (n--) {
        c = *p++;
        if (fdone)
            break;
        if (sf.f1 == FL_AHX) {
            if (c == '>') {
                if (hh != 0xFF)
                    *ao++ = hh << 4;
                fdone = 1;
                break;
            }
            d = hexd(c);
            if (d == 0xFF)
                continue;
            if (hh == 0xFF)
                hh = d;
            else {
                *ao++ = hh << 4 | d;
                hh = 0xFF;
            }
            continue;
        }
        if (c == '~') {                 /* the end: the last group's bytes */
            if (an > 1) {
                for (d = an; d < 5; ++d)
                    av = (av << 6) + (av << 4) + (av << 2) + av + 84;
                aout(an - 1);
            }
            fdone = 1;
            break;
        }
        if (c == 'z' && !an) {
            av = 0;
            aout(4);
            continue;
        }
        if (c < '!' || c > 'u')
            continue;
        av = (av << 6) + (av << 4) + (av << 2) + av + (c - '!');      /* (x 85) */
        if (++an == 5) {
            aout(4);
            av = 0;
            an = 0;
        }
    }
    return (u16)(ao - sbuf);
}

/*---------------------------------------------------------------
  LZW and RunLength
 ---------------------------------------------------------------*/
#define LSTK 1024
static u8 stk[LSTK];
static u8 ob[256];                      /* the bytes out */
static u16 on;
static u16 lnext, lprev;                /* the next code; the last code (0xFFFF: none) */
static u8 lw, lfirst, learly;           /* the code's width; the last string's first byte */
static u32 lbits;
static u8 lnb;
static u8 rlst, rlc;                    /* RunLength: 0 a length next, 1 copying rlc + 1, 2 repeating */

#ifdef PDF_HOST
static u8 lt[4096 * 4];
#define LSET(k, suf, pre, fst) (lt[(k) * 4] = (suf), lt[(k) * 4 + 1] = (u8)(pre), lt[(k) * 4 + 2] = (pre) >> 8, \
                                lt[(k) * 4 + 3] = (fst))
static u8 gsuf, gfst;
static u16 gpre;
static void FASTCALL lget(u16 k)
{
    gsuf = lt[k * 4];
    gpre = lt[k * 4 + 1] | lt[k * 4 + 2] << 8;
    gfst = lt[k * 4 + 3];
}
#else
#define VAL   (*(volatile u8 *)0x9F20)
#define VAM   (*(volatile u8 *)0x9F21)
#define VAH   (*(volatile u8 *)0x9F22)
#define VD0   (*(volatile u8 *)0x9F23)
#define VCTRL (*(volatile u8 *)0x9F25)
static u8 gsuf, gfst;
static u16 gpre;
static u16 va;
static void FASTCALL vset(u8 v)         /* (each byte its address set: as giflzw.s's) */
{
    VCTRL &= 0xFE;
    VAL = (u8)va;
    VAM = va >> 8;
    VAH = 0;
    VD0 = v;
    ++va;
}
static u8 vget(void)
{
    VCTRL &= 0xFE;
    VAL = (u8)va;
    VAM = va >> 8;
    VAH = 0;
    ++va;
    return VD0;
}
static void FASTCALL LSET(u16 k, u8 suf, u16 pre, u8 fst)
{
    __asm__("sei");
    va = 0x9600 + (k << 2);             /* (PIC_WORK: $09600, below $10000) */
    vset(suf);
    vset((u8)pre);
    vset(pre >> 8);
    vset(fst);
    __asm__("cli");
}
static u8 lo, hi;
static void FASTCALL lget(u16 k)
{
    __asm__("sei");
    va = 0x9600 + (k << 2);
    gsuf = vget();
    lo = vget();
    hi = vget();
    gfst = vget();
    __asm__("cli");
    gpre = hi << 8 | lo;
}
#endif

/* the predictors' state */
#define PROW 512
static u8 prow[PROW], crow[PROW];       /* the row before, this one */
static u16 pn_, plen;                   /* this row's bytes so far (with its tag); a row's */
static u8 ptag, pbpp;

static void FASTCALL put1(u8 c)
{
    ob[on++] = c;
    if (on == sizeof ob) {
        emit(ob, on);
        on = 0;
    }
}

void flt_start(void)
{
    av = 0;
    an = 0;
    hh = 0xFF;
    on = 0;
    lnext = 258;
    lprev = 0xFFFF;
    lw = 9;
    lbits = 0;
    lnb = 0;
    learly = sf.early ? sf.early - 1 : 1;
    rlst = 0;
    if (!sf.colors)
        sf.colors = 1;
    if (!sf.bpc)
        sf.bpc = 8;
    if (!sf.cols)
        sf.cols = 1;
    pn_ = 0;
    plen = (u16)(((u32)sf.cols * sf.colors * sf.bpc + 7) >> 3);
    pbpp = (u8)((sf.colors * sf.bpc + 7) >> 3);
    memset(prow, 0, sizeof prow);
}

/* a code's string out (its bytes from the stack) */
static u8 FASTCALL lstr(u16 c)
{
    u16 sp = LSTK;
    while (c >= 258) {
        if (!sp)
            return 0;
        lget(c);
        stk[--sp] = gsuf;
        c = gpre;
    }
    if (!sp)
        return 0;
    stk[--sp] = (u8)c;
    lfirst = (u8)c;
    for (; sp < LSTK; ++sp)
        put1(stk[sp]);
    return 1;
}

static void FASTCALL lcode(u16 c)
{
    u8 f;
    if (c == 256) {
        lnext = 258;
        lw = 9;
        lprev = 0xFFFF;
        return;
    }
    if (c == 257) {
        fdone = 1;
        return;
    }
    if (lprev == 0xFFFF) {
        if (c > 255) {
            fdone = 1;
            return;
        }
        put1((u8)c);
        lfirst = (u8)c;
        lprev = c;
        return;
    }
    if (c < lnext) {
        if (!lstr(c)) {
            fdone = 1;
            return;
        }
        f = lfirst;
    } else if (c == lnext) {            /* (the string just being made: the last one and its first byte) */
        if (!lstr(lprev)) {
            fdone = 1;
            return;
        }
        f = lfirst;
        put1(f);
    } else {
        fdone = 1;
        return;
    }
    if (lnext < 4096) {
        if (lprev < 256)
            LSET(lnext, f, lprev, (u8)lprev);
        else {
            lget(lprev);
            LSET(lnext, f, lprev, gfst);
        }
        ++lnext;
    }
    if (lnext + learly >= (1U << lw) && lw < 12)
        ++lw;
    lprev = c;
}

void FASTCALL cmp_feed(const u8 *b, u16 n)
{
    u8 c;
    while (n-- && !fdone && !lx_stop) {
        c = *b++;
        if (sf.f2 == FL_LZW) {
            lbits = lbits << 8 | c;
            lnb += 8;
            while (lnb >= lw && !fdone) {
                lnb -= lw;
                lcode((u16)(lbits >> lnb) & ((1U << lw) - 1));
            }
            continue;
        }
        if (rlst == 0) {                /* RunLength */
            if (c == 128) {
                fdone = 1;
                break;
            }
            rlc = c;
            rlst = c < 128 ? 1 : 2;
        } else if (rlst == 1) {
            put1(c);
            if (!rlc--)
                rlst = 0;
        } else {
            for (rlc = 257 - rlc; rlc; --rlc)
                put1(c);
            rlst = 0;
        }
    }
    if (on) {
        emit(ob, on);
        on = 0;
    }
}

/*---------------------------------------------------------------
  the predictors
 ---------------------------------------------------------------*/
static u8 FASTCALL paeth(u8 a, u8 b, u8 c)
{
    int p = a + b - c, pa = p - a, pb = p - b, pc = p - c;
    if (pa < 0)
        pa = -pa;
    if (pb < 0)
        pb = -pb;
    if (pc < 0)
        pc = -pc;
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

void FASTCALL pred_feed(const u8 *b, u16 n)
{
    u16 i;
    u8 a, c, f;
    if (!plen || plen > PROW || !pbpp) {
        fdone = 1;                      /* (rows this long: pictures, not text) */
        return;
    }
    while (n--) {
        c = *b++;
        if (sf.pred >= 10) {            /* PNG: each row's tag first */
            if (!pn_) {
                ptag = c;
                pn_ = 1;
                continue;
            }
            i = pn_ - 1;
            f = ptag;
        } else {                        /* TIFF's 2: the byte to its left */
            i = pn_;
            f = 1;
        }
        a = i >= pbpp ? crow[i - pbpp] : 0;
        switch (f) {
        case 1: c += a; break;
        case 2: c += prow[i]; break;
        case 3: c += (u8)(((u16)a + prow[i]) >> 1); break;
        case 4: c += paeth(a, prow[i], i >= pbpp ? prow[i - pbpp] : 0); break;
        }
        crow[i] = c;
        ++pn_;
        if (i + 1 == plen) {
            sink(crow, plen);
            memcpy(prow, crow, plen);
            pn_ = 0;
        }
    }
}

/*---------------------------------------------------------------
  a stream: off its data's start, len its length, sf its filters; an
  encrypted file's stream (V591: kobj set, cstm its method) decrypted
  first (crypt.c through the door: 240 bytes at a time, 48 before a
  text filter, so that AES's held block fits)
 ---------------------------------------------------------------*/
u16 FASTCALL txt_dec(u16 n);
void FASTCALL cmp_feed(const u8 *b, u16 n);

u8 FASTCALL rs_run(u32 off, u32 len)
{
    u8 r = Z_MORE, fl = sf.f2 == FL_FLATE, zskip = 0, cm = kobj ? cstm : 0;
    u16 n, k;
    u8 *p;
    const u8 *b;
    f_seek(off);
    rsrc = 0;
    rat = 0xFFFFFF00UL;                 /* (the reader's buffer: not where the file is now) */
    rpos = rlen = 0;
    fdone = 0;
    if (sf.f1 || sf.f2 > FL_FLATE || sf.pred > 1)
        flt_start();
    if (cm) {
        dbank = bOv11;
        door(c_begin);
    }
    if (fl) {
        if (sf.f1 || cm)
            zskip = 2;                  /* (the zlib header: from the bytes decoded) */
        else {
            if (len < 2 || f_read(sbuf, 2, off) != 2 || (sbuf[0] & 15) != 8)
                return 1;
            len -= 2;
            off += 2;
        }
        z_begin(sf.f1 || cm ? 0xFFFFFFFFUL : len);
    }
    p = sf.f1 ? sbuf + 192 : sbuf;      /* (ASCII85, ASCIIHex: 64 bytes in at 192, out at 0) */
    k = sf.f1 ? (cm ? 48 : 64) : (cm ? 240 : 256);
    while (len && !lx_stop && !fdone) {
        b = sbuf;
        n = f_read(p, len > k ? k : (u16)len, off);
        if (!n)
            break;
        off += n;
        len -= n;
        if (cm) {
            cbuf = p;
            cn = (u8)n;
            clast = !len;
            dbank = bOv11;
            n = door(c_dec);
        }
        if (sf.f1)
            n = txt_dec(n);
        for (; zskip && n; --zskip, --n)
            ++b;
        if (!n)
            continue;
        if (!fl) {
            if (sf.f2)                  /* LZW, RunLength */
                cmp_feed(b, n);
            else
                emit(b, n);
            continue;
        }
        r = z_step(b, n);
        if (r == Z_END || r == Z_BAD)
            break;
    }
    if (fl && (sf.f1 || cm) && r == Z_MORE && !lx_stop)    /* (its size not known: the rest the ring holds) */
        r = z_step(0, 0);
    return r == Z_BAD;
}
