/* Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
   DECISIONS V300): JPEG, the header, Veranda Gemini's (V192: overlay 6
   there).

   A JPEG file is decoded as png.c decodes a PNG (the same scaling, its
   rows to the sink: pixsink.h); this reads its header and sets the
   decoder up, jpegcore.s (Gemini's overlay 7) decodes it an MCU or a row
   at a time from the main loop:

     the header    the quantisation tables (AAN-scaled for the IDCT), the
                   Huffman tables (canonical: the first code past each
                   length), the frame (8-bit baseline or extended
                   Huffman: SOF0, SOF1), the restart interval, the scan;
                   progressive and arithmetic-coded pictures refused
                   (PE_PROG), 12-bit samples, samplings other than Y at
                   1 x 1 to 2 x 2 with Cb and Cr at 1 x 1, and separate
                   scans for the components too (PE_BIG)
     the size      a picture shown at 1/8 of its size or less is decoded
                   at 1/8: each block's DC alone (bs 1)
     the planes    an MCU row in the work area (pixsink.inc: by default
                   VRAM's back screen from $09600, JPG_PLANES = 37,632
                   bytes to $128FF: the PNG decoder's window and row):
                   Y's rows, then Cb and Cr interleaved

   The tables and the set-up go into jpegcore.s's jsx (jpeg.h) through
   picconf.h's PIC_TOJ (Gemini: BankCopy from overlay 6 to 7).
   tests/jpeg_ref.py is the same steps in Python; tests/jpeg_bench.c runs
   this and jpegcore.s on the X16's own (cx16) runtime for gate gemini's
   timings, tests/picdec.c for gate picdec.

   Segments: the command line's (Gemini's overlay 6), but jfill and its
   numbers in main RAM (CODE, DATA: jpegcore.s calls jfill from its own
   overlay).

   MIT licence (see LICENSE). */
#include <string.h>
#include "picconf.h"
#include "pixsink.h"
#include "jpeg.h"
#define TO7(d, s, n) PIC_TOJ(d, s, n)

/*---------------------------------------------------------------- main RAM */
#pragma code-name (push, "CODE")
#pragma bss-name (push, "BSS")
unsigned char jeof = 0;                 /* (initialised: main RAM's DATA; cc65 puts tentative BSS where the last bss-name says) */
unsigned int jw = 0, jh = 0;            /* the picture's size (the status bar's) */
#ifdef JPG_PROG
unsigned char jprog = 0;                /* (V453) progressive: its first scan (DC alone) decoded */
#endif
#ifdef JPG_INFO
unsigned char jsamp = 0;                /* (V452) Y's sampling (h << 4 | v; 0 grey) */
#endif

/* ln refilled (jpegcore.s's fill, and rawb): 256 bytes, a short read's
   moved to its end; at the file's end 0xFF 0xD9 (EOI) over and over */
void jfill(void)
{
    unsigned int n = PIC_READ(256);
    if (!n) {
        ln[254] = 0xFF;
        ln[255] = 0xD9;
        jidx = 254;
        jeof = 1;
        return;
    }
    if (n < 256)
        memmove(ln + 256 - n, ln, n);
    jidx = (unsigned char)(256 - n);
}

/*---------------------------------------------------------------- the overlay (the command line's) */
#pragma code-name (pop)
#pragma bss-name (pop)

static struct jcfg jc;
#ifdef JPG_PROG
extern unsigned char jal;               /* (jpegcore.s, main RAM) the DC scan's Al */
#endif
#ifdef JPG_CROP
extern unsigned int jmx0, jmx1, jmy0, jmy1;    /* (jpegcore.s, main RAM) */
#endif
static unsigned char tb[307];           /* a table on its way to overlay 7 */
static unsigned char nc, cid[3], csamp[3], ctq[3];      /* the frame's components: id, sampling (h << 4 | v), table */
static unsigned char ns, sid[3], stab[3];               /* the scan's: id, tables (dc << 4 | ac) */
static unsigned char hseen, qseen;      /* the Huffman, quantisation tables read (bits) */

/* AAN's scales (libjpeg's aanscales, 14 bits) in zigzag order */
static const unsigned int aanz[64] = {
    16384, 22725, 22725, 21407, 31521, 21407, 19266, 29692, 29692, 19266, 16384, 26722, 27969, 26722, 16384,
    12873, 22725, 25172, 25172, 22725, 12873, 8867, 17855, 21407, 22654, 21407, 17855, 8867, 4520, 12299,
    16819, 19266, 19266, 16819, 12299, 4520, 6270, 11585, 15137, 16384, 15137, 11585, 6270, 5906, 10426,
    12873, 12873, 10426, 5906, 5315, 8867, 10114, 8867, 5315, 4520, 6967, 6967, 4520, 3552, 4799, 3552,
    2446, 2446, 1247 };

static unsigned char rawb(void)
{
    unsigned char v = ln[jidx];
    if (!++jidx)
        jfill();
    return v;
}

static unsigned int be16(void)
{
    unsigned int v = (unsigned int)rawb() << 8;
    return v | rawb();
}

static unsigned int n;                  /* the segment's bytes left */
static unsigned char cnt[16];           /* (dht: the codes of each length) */

#ifdef JPG_FASTHUF
/* (V321) an AC table's lookup of the next 8 bits (jsx.fast, jpegcore.s's
   fta, ftb): for a code of l <= 8 bits whose value's s bits fit too
   (l + s <= 8), the run << 4 | l + s and the value (extended, a signed
   byte); for another code of l <= 8 bits, l << 4 and the symbol; 0 for
   the first 8 bits of a longer code. tb holds the table (51 on: the
   symbols); ft its lookup on the way to jsx. */
static unsigned char ft[512];
static void __fastcall__ fast(unsigned char t, unsigned int total)
{
    unsigned char l, i, sym, s, sh, e, k;
    unsigned int code, j, span, v;
    memset(ft, 0, sizeof ft);
    code = 0;
    k = 0;
    for (l = 1; l <= 8; ++l) {
        for (i = 0; i < cnt[l - 1] && k < total; ++i, ++code, ++k) {
            sym = tb[51 + k];
            s = sym & 15;
            sh = 8 - l;
            span = 1u << sh;
            for (j = 0; j < span; ++j) {
                e = (unsigned char)((code << sh) + j);
                if (s && l + s <= 8) {
                    v = (j >> (sh - s)) & ((1u << s) - 1);
                    if (v < (1u << (s - 1)))
                        v -= (1u << s) - 1;
                    ft[e] = (sym & 0xF0) | (l + s);
                    ft[256 + e] = (unsigned char)v;
                } else {
                    ft[e] = l << 4;
                    ft[256 + e] = sym;
                }
            }
        }
        code <<= 1;
    }
    TO7(jsx.fast + t * 512, ft, 512);   /* ovl-ok */
}
#endif

/* a DHT's table: 0 or PE_DATA */
static unsigned char dht(void)
{
    unsigned char t, i, k;
    unsigned int code, lim, total, o;
    t = rawb();
    if ((t & 0xEE) || n < 17)           /* (class 0-1, table 0-1) */
        return PE_DATA;
    for (i = 0, total = 0; i < 16; ++i)
        total += cnt[i] = rawb();
    n -= 17 + total;
    if (total > (t & 16 ? 256 : 16) || n > 0xFF00u)
        return PE_DATA;
    code = 0;
    k = 0;
    for (i = 0; i < 16; ++i) {          /* lim[l] (l = i + 1): the first code past length l */
        lim = code + cnt[i];
        if (i < 15 ? lim > (1u << (i + 1)) - 1 : lim < code)
            return PE_DATA;
        tb[i + 1] = (unsigned char)lim;
        tb[i + 18] = lim >> 8;
        tb[i + 35] = (unsigned char)(k - code);
        k += cnt[i];
        code = lim << 1;
    }
    for (code = 0; code < total; ++code)
        tb[51 + code] = rawb();
    o = t & 16 ? HT_AC0 + (t & 1) * 307 : (t & 1) * HT_DC1;
    TO7(jsx.htab + o, tb, 51 + total);    /* ovl-ok: TO7 copies into its bank */
#ifdef JPG_FASTHUF
    if (t & 16)
        fast(t & 1, total);
#endif
    hseen |= 1 << ((t >> 3) | (t & 1)); /* (bits: DC 0, 1, AC 0, 1) */
    return 0;
}

#ifdef JPG_EXIF
unsigned char jorient;

/* (V322) an APP1 segment: EXIF's orientation (IFD0's tag 0x0112, a SHORT)
   into jorient; n the bytes it read less */
static unsigned int __fastcall__ ex16(unsigned char mm)
{
    unsigned int v = rawb();
    n -= 2;
    return mm ? v << 8 | rawb() : v | (unsigned int)rawb() << 8;
}
#ifdef JPG_INFO
/* (V452) IFD0's Make (0x010F), Model (0x0110), DateTime (0x0132), ASCII:
   up to 23 characters each (a value of 4 bytes or fewer in its entry,
   else at its offset, read as the segment streams past it) */
char jmake[24], jmodel[24], jdate[24];
static char *const jstr[3] = { jmake, jmodel, jdate };
static unsigned int soff[3], scnt[3];
#endif
static void exif(void)
{
    static const unsigned char sig[6] = { 0x45, 0x78, 0x69, 0x66, 0, 0 };   /* "Exif" */
    unsigned char i, mm;
    unsigned int k, tag, typ, v, off;
#ifdef JPG_INFO
    unsigned int cnt, v2, at, c;
    unsigned char j, b, os = 0;
    char *d;
    soff[0] = soff[1] = soff[2] = 0;
#endif
    for (i = 0; i < 6; ++i, --n)
        if (rawb() != sig[i])
            return;
    i = rawb();                         /* "II" or "MM" */
    rawb();
    n -= 2;
    mm = i == 0x4D;
    if (!mm && i != 0x49)
        return;
    if (ex16(mm) != 42)
        return;
    off = ex16(mm);                     /* IFD0's offset (32 bits: its high half first for MM) */
    v = ex16(mm);
    if (mm) {
        if (off)
            return;
        off = v;
    } else if (v)
        return;
    if (off < 8 || off - 8 > n)
        return;
    for (k = off - 8; k; --k, --n)
        rawb();
    if (n < 2)
        return;
#ifndef JPG_INFO
    for (k = ex16(mm); k && n >= 12; --k) {
        tag = ex16(mm);
        typ = ex16(mm);
        ex16(mm);                       /* (the count) */
        ex16(mm);
        v = ex16(mm);                   /* (a SHORT's value: the first two bytes) */
        ex16(mm);
        if (tag == 0x0112 && typ == 3 && v >= 1 && v <= 8) {
            jorient = (unsigned char)v;
            return;
        }
    }
#else
    at = off + 2;                       /* (the place in the TIFF data after the entries' count) */
    for (k = ex16(mm); k && n >= 12; --k) {
        tag = ex16(mm);
        typ = ex16(mm);
        cnt = ex16(mm);                 /* (the count, 32 bits: II its low half first) */
        v2 = ex16(mm);
        if (mm ? cnt : v2)
            cnt = 0xFFFF;               /* (64 K or more: not wanted) */
        else if (mm)
            cnt = v2;
        v = ex16(mm);
        v2 = ex16(mm);
        at += 12;
        if (tag == 0x0112 && typ == 3 && v >= 1 && v <= 8 && !os) {
            jorient = (unsigned char)v;
            os = 1;
        }
        j = tag == 0x010F ? 0 : tag == 0x0110 ? 1 : tag == 0x0132 ? 2 : 3;
        if (j < 3 && typ == 2 && cnt && cnt != 0xFFFF) {
            if (cnt <= 4) {             /* (the value in the entry: its 4 bytes) */
                d = jstr[j];
                d[0] = mm ? v >> 8 : (char)v;
                d[1] = mm ? (char)v : v >> 8;
                d[2] = mm ? v2 >> 8 : (char)v2;
                d[3] = mm ? (char)v2 : v2 >> 8;
                d[cnt > 4 ? 4 : cnt] = 0;
            } else {
                soff[j] = mm ? v2 : v;  /* (an offset of 64 KB or more: not read) */
                if (mm ? v : v2)
                    soff[j] = 0;
                scnt[j] = cnt;
            }
        }
    }
    /* the strings past the entries, in the order they come */
    for (;;) {
        for (j = 3, i = 0; i < 3; ++i)
            if (soff[i] >= at && (j == 3 || soff[i] < soff[j]))
                j = i;
        if (j == 3)
            return;
        for (; at < soff[j] && n; ++at, --n)
            rawb();
        d = jstr[j];
        for (c = 0; c < scnt[j] && n; ++c, ++at, --n) {
            b = rawb();
            if (c < 23)
                d[c] = b;
        }
        d[c < 23 ? c : 23] = 0;
        soff[j] = 0;
    }
#endif
}
#endif

/* the header up to the scan's data: 0, or PE_* */
unsigned char jpg_open(void)
{
    unsigned char m, i, t;
    unsigned long q;
    jeof = 0;
    jidx = 0;
    perr = 0;
    hseen = qseen = 0;
    jc.dri = 0;
    nc = 0;
#ifdef JPG_EXIF
    jorient = 1;
#endif
#ifdef JPG_INFO
    jmake[0] = jmodel[0] = jdate[0] = 0;
    jsamp = 0;
#endif
#ifdef JPG_PROG
    jprog = jal = 0;
#endif
    jfill();
    if (rawb() != 0xFF || rawb() != 0xD8)
        return PE_NOTPNG;
    for (;;) {
        do
            m = rawb();
        while (m != 0xFF && !jeof);
        while (m == 0xFF && !jeof)
            m = rawb();
        if (jeof)
            return PE_DATA;
        if (m == 0xD8 || m == 0x01 || (m & 0xF8) == 0xD0)
            continue;
        if (m == 0xD9)
            return PE_DATA;
        n = be16() - 2;
        if (n > 0xFF00u)
            return PE_DATA;
        if (m == 0xDB) {                /* the quantisation tables */
            while (n >= 65) {
                t = rawb();
                if (t & 0xEC)
                    return PE_DATA;
                for (i = 0; i < 64; ++i) {
                    q = t & 16 ? be16() : rawb();
                    q = (q * aanz[i] + 2048) >> 12;
                    tb[i] = (unsigned char)q;
                    tb[64 + i] = (unsigned char)(q >> 8);
                }
                TO7(jsx.qlo + ((t & 3) << 6), tb, 64);    /* ovl-ok */
                TO7(jsx.qhi + ((t & 3) << 6), tb + 64, 64);   /* ovl-ok */
                qseen |= 1 << (t & 3);
                n -= t & 16 ? 129 : 65;
            }
        } else if (m == 0xC4) {
            while (n >= 17)
                if (dht())
                    return PE_DATA;
        } else if (m == 0xDD) {
            jc.dri = be16();
            n -= 2;
#ifdef JPG_EXIF
        } else if (m == 0xE1 && n >= 20) {
            exif();
#endif
#ifdef JPG_PROG
        } else if (m == 0xC0 || m == 0xC1 || m == 0xC2) {
            jprog = m == 0xC2;          /* (V453: progressive, Huffman-coded) */
#else
        } else if (m == 0xC0 || m == 0xC1) {
#endif
            if (rawb() != 8)
                return PE_BIG;
            jh = be16();
            jw = be16();
            nc = rawb();
            n -= 6;
            if (nc != 1 && nc != 3)
                return PE_BIG;
            for (i = 0; i < nc; ++i) {
                cid[i] = rawb();
                csamp[i] = rawb();
                ctq[i] = rawb() & 3;
                n -= 3;
            }
        } else if (m >= 0xC2 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC)
            return PE_PROG;
        else if (m == 0xDA) {
            ns = rawb();
            if (!nc || ns != nc)
                return nc ? PE_BIG : PE_DATA;
            for (i = 0; i < ns; ++i) {
                sid[i] = rawb();
                stab[i] = rawb();
            }
#ifdef JPG_PROG
            if (jprog) {                /* (V453) the first scan: all the DC, interleaved, its top bits */
                i = rawb();             /* Ss, Se: 0, 0 */
                t = rawb();
                m = rawb();             /* Ah 0, Al */
                if (i || t || (m & 0xF0))
                    return PE_PROG;
                jal = m & 15;
                break;
            }
#endif
            rawb();                     /* (Ss, Se, Ah Al) */
            rawb();
            rawb();
            break;
        }
        while (n-- && !jeof)
            rawb();
    }
    if (!jw || !jh)
        return PE_DATA;
    if (nc == 3) {
        t = csamp[0];
        if (csamp[1] != 0x11 || csamp[2] != 0x11 || (unsigned char)((t >> 4) - 1) > 1
            || (unsigned char)((t & 15) - 1) > 1)
            return PE_BIG;
    }
    if (jw > JPG_MAXW * 8u)
        return PE_BIG;
    pw = jw;
    ph = jh;
    pmode = nc == 1 ? PM_GRAY : PM_COLOUR;
#ifdef JPG_INFO
    jsamp = nc == 1 ? 0 : csamp[0];
#endif
    return 0;
}

/* (after jpg_open, and pow_ and poh set) the size decoded, the planes,
   the MCU's blocks: jsx.c */
void jpg_start(void)
{
    unsigned char i, k, c, h, v, bx, by, b, bs, hmax, vmax;
    unsigned int ys;
#ifdef JPG_SCALED
    /* (V321) the largest reduction whose size is still the size shown or
       more: 1/8 (the DC alone), 1/4 and 1/2 (the reduced transforms) */
    for (k = 3, bs = 1; k; --k, bs <<= 1)
        if ((jw + (1u << k) - 1) >> k >= pow_ && (jh + (1u << k) - 1) >> k >= poh)
            break;
#ifdef JPG_PROG
    if (jprog) {                        /* (V453) its DC alone: 1/8 */
        k = 3;
        bs = 1;
    }
#endif
    jc.bs = bs;
    pw = (jw + (1u << k) - 1) >> k;
    ph = (jh + (1u << k) - 1) >> k;
#else
    bs = (jw + 7) >> 3 >= pow_ && (jh + 7) >> 3 >= poh ? 1 : 8;
    jc.bs = bs;
    pw = bs == 1 ? (jw + 7) >> 3 : jw;
    ph = bs == 1 ? (jh + 7) >> 3 : jh;
#endif
    hmax = nc == 1 ? 1 : csamp[0] >> 4;
    vmax = nc == 1 ? 1 : csamp[0] & 15;
    jc.hmax = hmax;
    jc.gray = nc == 1;
    jc.vmask = vmax - 1;
    jc.mcux = (jw + 8 * hmax - 1) / (8 * hmax);
    jc.ystride = ys = jc.mcux * hmax * bs;
    jc.yrows = vmax * bs;
    jc.cbase = ys * jc.yrows;
    jc.cstride = jc.mcux * bs * 2;
    if (pw > JPG_MAXW || (unsigned long)ys * jc.yrows + (nc == 3 ? (unsigned long)jc.cstride * bs : 0) > JPG_PLANES)
        perr = PE_BIG;
    b = 0;
    for (i = 0; i < ns; ++i) {          /* the MCU's blocks in the scan's order */
        for (c = 0; c < nc && cid[c] != sid[i]; ++c)
            ;
        k = stab[i];
        if (c == nc || (k & 0xEE) || !(hseen & (1 << (k >> 4)))
#ifdef JPG_PROG
            || (!jprog && !(hseen & (4 << (k & 1))))       /* (a DC scan: no AC table) */
#else
            || !(hseen & (4 << (k & 1)))
#endif
            || !(qseen & (1 << ctq[c])))
            perr = PE_DATA;
        h = nc == 1 ? 1 : csamp[c] >> 4;
        v = nc == 1 ? 1 : csamp[c] & 15;
        for (by = 0; by < v; ++by)
            for (bx = 0; bx < h; ++bx, ++b) {
                jc.bt[b] = c;
                jc.bq[b] = ctq[c];
                jc.bdc[b] = (unsigned int)jsx.htab + (k >> 4 & 1) * HT_DC1;    /* ovl-ok: an address */
                jc.bac[b] = (unsigned int)jsx.htab + HT_AC0 + (k & 1) * 307;  /* ovl-ok */
#ifdef JPG_FASTHUF
                jc.bfa[b] = (unsigned int)jsx.fast + (k & 1) * 512;     /* ovl-ok */
#endif
                if (!c) {
                    jc.bd0[b] = by * bs * ys + bx * bs;
                    jc.bstep[b] = hmax * bs;
                    jc.binc[b] = 0x10;
                    jc.bstr[b] = ys;
                } else {
                    jc.bd0[b] = jc.cbase + (c == 2);
                    jc.bstep[b] = bs * 2;
                    jc.binc[b] = 0x20;
                    jc.bstr[b] = jc.cstride;
                }
            }
    }
#ifdef JPG_CROP
    /* (V451) the window's MCUs (one more each side): input pixel x of
       output column ox is floor(ox pw / pow_), an MCU hmax bs pixels
       across and yrows down */
    if (pc_on) {
        unsigned int a;
        a = (unsigned int)((unsigned long)pc_x * pw / pow_) / (hmax * bs);
        jmx0 = a ? a - 1 : 0;
        jmx1 = (unsigned int)((unsigned long)(pc_x + pc_w - 1) * pw / pow_) / (hmax * bs) + 1;
        a = (unsigned int)((unsigned long)pc_y * ph / poh) / jc.yrows;
        jmy0 = a ? a - 1 : 0;
        jmy1 = (unsigned int)((unsigned long)(pc_y1 - 1) * ph / poh) / jc.yrows + 1;
    }
#endif
    jc.nblk = b;                        /* (at most 4 + 1 + 1: the samplings are checked) */
    TO7(&jsx.c, &jc, sizeof jc);                       /* ovl-ok */
}
