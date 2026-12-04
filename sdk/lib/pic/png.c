/* Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
   DECISIONS V300): PNG, Veranda Gemini's (V125: overlay 5 there), the
   header and the steps in C; pngcore.s does inflate and the rows.

   A PNG file decoded a slice at a time from the program's main loop, each
   output row handed to the sink (pixsink.h):

     the file      read through main RAM's ln (256 bytes, picconf.h's
                   PIC_READ); the chunks walked (IHDR, PLTE, tRNS; IDAT's
                   bytes to inflate; the others and the CRCs skipped)
     inflate       RFC 1951, after Commander Calc's inflate.c (Marcin
                   Spoczynski, MIT: src/import/inflate.c, reused with its
                   canonical Huffman decoder and tables), its 32 KB window
                   in the work area (pixsink.inc: VRAM, by default the back
                   screen from $09600) through VERA's two data ports: a
                   literal is one store, a match a run of loads and stores
     unfilter      the five filters, a row at a time, the row in VRAM
                   (PIC_ROW: by default $11600-$128FF, 4,864 bytes, up to
                   1,216 pixels of RGBA) rewritten in place (the row above
                   read, this one written)
     pixels        1-16 bits (16-bit samples by their high byte), every
                   colour type; alpha (and a palette's tRNS) over white
     scaling       to pow_ x poh, never more than twice: across, a box
                   filter (the mean of the pixels of each column of the
                   picture); down, the nearest row (rows not shown are only
                   unfiltered)
     colours       pmode: a palette of up to 16 colours its indices
                   (PM_DIRECT, ppal its colours), a grey picture (or a
                   palette of greys) PM_GRAY, any other PM_COLOUR

   PNG_PAL256 (V443): a palette of 256 colours counted in a word (without
   it a byte, 0 for 256: such a picture is refused, PE_DATA; 19 bytes).

   Interlaced (Adam7) pictures are refused (PE_INTERLACE). Compiled for the
   host too (PNG_HOST: tests/png_host.c, with tests/png_model.c in place of
   pngcore.s) against Python's reference.

   Segments: the command line's (cl65 --code-name, --rodata-name,
   --bss-name: Gemini's overlay 5).

   MIT licence (see LICENSE). */
#include <string.h>
#ifdef PNG_HOST
#include "png_host.h"
#else
#include "picconf.h"
#include "pixsink.h"
#define VCTRL  (*(volatile unsigned char *)0x9F25)
#define VAL    (*(volatile unsigned char *)0x9F20)
#define VAM    (*(volatile unsigned char *)0x9F21)
#define VAH    (*(volatile unsigned char *)0x9F22)
#define VD0    (*(volatile unsigned char *)0x9F23)
#define VD1    (*(volatile unsigned char *)0x9F24)
#endif

unsigned char pch, bpp, psb;              /* channels, filter bytes a pixel, bytes a sample (pngcore.s reads them) */
unsigned int rowb;                      /* bytes a row */
unsigned char pr[256], pg[256], pb[256];        /* the palette over white */
#ifdef PNG_PAL256
static unsigned int npal;               /* (V443, Veranda Maps: a palette of 256 colours, which a byte counts as 0: PE_DATA) */
#else
static unsigned char npal;
#endif
static unsigned char pbits;             /* bits a pixel */
#ifdef PNG_ADAM7
unsigned char pinter;                   /* (V323) the picture is interlaced */
unsigned int prows, psw;                /* the pass's rows and pixels (the picture's when not) */
unsigned int aq0, ar0, aqd, ard;        /* (pngcore.s's place) */
static unsigned char pass, pdone;
#endif

/* a row of w pixels' bytes */
static unsigned int __fastcall__ rowbytes(unsigned int w)
{
    unsigned char a = pbits;
    return a >= 8 ? w * (a >> 3) : (w >> 3) * a + (((w & 7) * a + 7) >> 3);
}

/*---------------------------------------------------------------- the file */
unsigned int ip, il;                    /* ln: the next byte, the bytes in it */
unsigned long clen;                     /* the chunk's bytes left (IDAT) */

/* clen - 1 (no 32-bit sums: cc65's helpers for them are in main RAM) */
static void cdec(void)
{
    unsigned char *p = (unsigned char *)&clen;
    if (!p[0]--)
        if (!p[1]--)
            if (!p[2]--)
                --p[3];
}
static unsigned char eof;

static unsigned char rawb(void)
{
    if (ip == il) {
        il = PIC_READ(256);
        ip = 0;
        if (!il) {
            eof = 1;
            return 0;
        }
    }
    return ln[ip++];
}

static unsigned long be32(void)
{
    static unsigned long v;              /* (no shifts of 32 bits: cc65's helpers are in main RAM) */
    unsigned char i;
    for (i = 4; i--; )
        ((unsigned char *)&v)[i] = rawb();
    return v;
}

static char ctype[5];

/* the next chunk's length and type (ctype) */
static void next_chunk(void)
{
    unsigned char i;
    clen = be32();
    for (i = 0; i < 4; ++i)
        ctype[i] = rawb();
}

static void __fastcall__ skip(unsigned char n)
{
    while (n-- && !eof)
        rawb();
}

/* x / 255 for x < 65535 */
#define DIV255(x) ((unsigned char)(((x) + 1 + ((x) >> 8)) >> 8))

/* c with alpha a over white */
#ifndef PNG_BG
static unsigned char __fastcall__ over(unsigned char c, unsigned char a)
{
    unsigned int x = (unsigned int)c * a + 255u * (unsigned char)(255 - a);
    return DIV255(x);
}
#endif

#ifdef PNG_BG
unsigned char png_bg[3] = { 255, 255, 255 };    /* (V323) the background under alpha: the program's */

/* c with alpha a over the background's k */
static unsigned char overk(unsigned char c, unsigned char a, unsigned char k)
{
    unsigned int x = (unsigned int)c * a + (unsigned int)png_bg[k] * (unsigned char)(255 - a);
    return DIV255(x);
}
#define OVER(c, a, k) overk(c, a, k)
#else
#define OVER(c, a, k) over(c, a)
#endif

/*---------------------------------------------------------------- VERA's ports */
#ifndef PNG_HOST
static void __fastcall__ vset(unsigned char port, unsigned long a)
{
    VCTRL = port;
    VAL = (unsigned char)a;
    VAM = (unsigned char)(a >> 8);
    VAH = 0x10 | (unsigned char)(a >> 16);
}
#define VW(b) (VD0 = (b))
#define VR() VD1
static unsigned char keepa[6];
static void keep_ports(void)
{
    VCTRL = 0;
    keepa[0] = VAL; keepa[1] = VAM; keepa[2] = VAH;
    VCTRL = 1;
    keepa[3] = VAL; keepa[4] = VAM; keepa[5] = VAH;
}
static void back_ports(void)
{
    VCTRL = 0;
    VAL = keepa[0]; VAM = keepa[1]; VAH = keepa[2];
    VCTRL = 1;
    VAL = keepa[3]; VAM = keepa[4]; VAH = keepa[5];
}
#endif

/* IDAT's next byte (the chunks crossed; the ports kept over a read) */
unsigned char inb(void)
{
    if (!clen || ip == il) {
        keep_ports();
        while (!clen) {
            skip(4);                    /* (the CRC) */
            next_chunk();
            if (eof || memcmp(ctype, "IDAT", 4)) {
                perr = PE_DATA;
                clen = 1;
                ip = il = 0;
                ln[0] = 0;
                break;
            }
        }
        if (ip == il) {
            rawb();
            --ip;
        }
        back_ports();
    }
    cdec();
    return ln[ip++];
}

#ifdef PNG_HOST                 /* (tests/png_model.c, after this file: pngcore.s's steps in C) */
static unsigned int iy, oy;
static unsigned int inflate(void);
static void unfilter(unsigned int n);
static void core_init(void);
#else
extern unsigned int iy, oy;              /* (pngcore.s: the rows done, the rows shown) */
unsigned int inflate(void);
void __fastcall__ unfilter(unsigned char n);
void core_init(void);
#endif

/*---------------------------------------------------------------- the start */

/* the header's chunks up to the first IDAT: 0, or PE_* */
unsigned char png_open(void)
{
    static const unsigned char sig[8] = { 137, 'P', 'N', 'G', 13, 10, 26, 10 };
    unsigned char i, inter = 0, a, t[13];
    ip = il = 0;
    eof = perr = 0;
    npal = 0;
    for (i = 0; i < 8; ++i)
        if (rawb() != sig[i])
            return PE_NOTPNG;
    for (;;) {
        next_chunk();
        if (eof)
            return PE_DATA;
        if (!memcmp(ctype, "IHDR", 4) && clen == 13) {
            for (i = 0; i < 13; ++i)
                t[i] = rawb();
            if (t[0] || t[1] || t[4] || t[5])
                return PE_BIG;
            pw = (t[2] << 8) | t[3];
            ph = (t[6] << 8) | t[7];
            pdepth = t[8];
            pctype = t[9];
            inter = t[12];
            clen = 0;
        } else if (!memcmp(ctype, "PLTE", 4)) {
            for (i = 0; clen >= 3; ++i, cdec(), cdec(), cdec()) {
                pr[i] = rawb();
                pg[i] = rawb();
                pb[i] = rawb();
                npal = i + 1;
            }
        } else if (!memcmp(ctype, "tRNS", 4) && pctype == 3) {
            for (i = 0; clen; ++i, cdec()) {
                a = rawb();
                pr[i] = OVER(pr[i], a, 0);
                pg[i] = OVER(pg[i], a, 1);
                pb[i] = OVER(pb[i], a, 2);
            }
        } else if (!memcmp(ctype, "IDAT", 4))
            break;
        else if (!memcmp(ctype, "IEND", 4))
            return PE_DATA;
        while (clen && !eof) {
            rawb();
            cdec();
        }
        skip(4);
    }
#ifdef PNG_ADAM7
    pinter = inter;
#else
    if (inter)
        return PE_INTERLACE;
#endif
    switch (pctype) {
    case 0: pch = 1; break;
    case 2: pch = 3; break;
    case 3: pch = 1; break;
    case 4: pch = 2; break;
    case 6: pch = 4; break;
    default: return PE_DATA;
    }
    if (pdepth == 16)
        psb = 2;
    else if (pdepth == 8 || ((pctype == 0 || pctype == 3) && (pdepth == 1 || pdepth == 2 || pdepth == 4)))
        psb = 1;
    else
        return PE_DATA;
    if (pctype == 3 && !npal)
        return PE_DATA;
    bpp = pdepth < 8 ? 1 : pch * psb;
    a = pch * pdepth;                   /* (bits a pixel; 16-bit sums: see be32) */
    pbits = a;
    if (pw > PNG_ROWMAX)
        return PE_BIG;
    rowb = rowbytes(pw);
    if (!pw || !ph || rowb > PNG_ROWMAX)
        return PE_BIG;
    /* the colours: grey pictures (and palettes of greys) 16 greys; a
       palette of up to 16 its own (ppal); others the fixed 16 */
    pmode = pctype == 0 || pctype == 4 ? PM_GRAY : PM_COLOUR;
    if (pctype == 3) {
#ifdef PNG_PAL256
        unsigned int k;
        for (k = 0; k < npal && pr[k] == pg[k] && pg[k] == pb[k]; ++k)
            ;
        pmode = npal <= 16 ? PM_DIRECT : k == npal ? PM_GRAY : PM_COLOUR;
#else
        for (i = 0; i < npal && pr[i] == pg[i] && pg[i] == pb[i]; ++i)
            ;
        pmode = npal <= 16 ? PM_DIRECT : i == npal ? PM_GRAY : PM_COLOUR;
#endif
        for (i = 0; i < 16; ++i)
            ppal[i] = i < npal ? ((pr[i] + 8) / 17 << 8) + ((pg[i] + 8) / 17 << 4) + (pb[i] + 8) / 17 : 0xFFF;
    }
    return 0;
}

/* (after png_open, and pow_ and poh set) the decoder's start: the row
   above the first zeros, zlib's header */
#ifdef PNG_ADAM7
/*---------------------------------------------------------------- (V323) Adam7
   The passes one after another, each its own rows (rowb, the row above
   zeros at its start); pngcore.s puts each pixel of a pass's shown row at
   its output columns (png_put), the nearest across as the rows are down:
   an interlaced picture made smaller takes a pixel, not the mean. */
static const unsigned char a7xs[7] = { 0, 4, 0, 2, 0, 1, 0 }, a7ys[7] = { 0, 0, 4, 0, 2, 0, 1 };
static const unsigned char a7dx[7] = { 8, 8, 4, 4, 2, 2, 1 }, a7dy[7] = { 8, 8, 8, 4, 4, 2, 2 };

/* the next pass with pixels from pass p: 0, or 1 none */
static unsigned char __fastcall__ pass_at(unsigned char p)
{
    unsigned int i;
    unsigned char xs, ys;
    for (; p < 7; ++p) {
        xs = a7xs[p];
        ys = a7ys[p];
        if (pw > xs && ph > ys)
            break;
    }
    if (p == 7)
        return 1;
    pass = p;
    psw = (pw - xs + a7dx[p] - 1) / a7dx[p];
    prows = (ph - ys + a7dy[p] - 1) / a7dy[p];
    rowb = rowbytes(psw);
    aq0 = (unsigned int)((unsigned long)xs * pow_ / pw);
    ar0 = (unsigned int)((unsigned long)xs * pow_ % pw);
    aqd = (unsigned int)((unsigned long)a7dx[p] * pow_ / pw);
    ard = (unsigned int)((unsigned long)a7dx[p] * pow_ % pw);
    iy = 0;
    vset(0, PIC_ROW);
    for (i = 0; i < rowb; ++i)
        VW(0);
    return 0;
}

/* (pngcore.s: a pass's last row done) the next pass: 0, or 1 the picture done */
unsigned char png_pass(void)
{
    if (!pinter || pass_at(pass + 1))
        return pdone = 1;
    return 0;
}

/* (pngcore.s: a row's start) interlaced: png_show and oy, its output rows: 1; else 0 */
extern unsigned char png_show;
unsigned char png_arow(void)
{
    unsigned long y;
    if (!pinter)
        return 0;
    y = a7ys[pass] + (unsigned long)iy * a7dy[pass];
    oy = (unsigned int)(y * poh / ph);
    png_show = (unsigned char)((y + 1) * poh / ph - oy);
    return 1;
}
#endif

#ifdef PNG_ZTAB
/*---------------------------------------------------------------- (V323) inflate.s
   The program's table inflate (inflate.s) through picconf.h's PIC_ZSTART,
   PIC_ZFEED(b, n), PIC_ZRUN() (the count in pic_zn, the bytes in ln: its
   iobuf): IDAT's bytes fed a read of ln at a time, all of them before it
   runs (its output overwrites ln); after IDAT's last, zeros. */
static unsigned char hb[12], hn, idat_end, zeros;

static void zfeed(void)
{
    unsigned int n;
    if (ip == il) {
        if (idat_end) {
            ++zeros;
            memset(ln, 0, 256);
            PIC_ZFEED(ln, 256);
            return;
        }
        il = PIC_READ(256);
        ip = 0;
        if (!il) {
            idat_end = 1;
            return;
        }
    }
    while (ip < il) {
        if (clen) {
            n = il - ip;
            if (clen < n)
                n = (unsigned int)clen;
            PIC_ZFEED(ln + ip, n);
            ip += n;
            clen -= n;
        } else {
            hb[hn++] = ln[ip++];        /* (the CRC, the next chunk's length and type) */
            if (hn == 12) {
                hn = 0;
                clen = (unsigned long)hb[4] << 24 | (unsigned long)hb[5] << 16 | (unsigned int)hb[6] << 8 | hb[7];
                if (memcmp(hb + 8, "IDAT", 4)) {
                    idat_end = 1;
                    ip = il;
                }
            }
        }
    }
}
#endif

void png_start(void)
{
    unsigned int i;
    core_init();
#ifdef PNG_ADAM7
    pdone = 0;
    psw = pw;
    prows = ph;
    if (pinter)
        pass_at(0);
#endif
    vset(0, PIC_ROW);
    for (i = 0; i < rowb; ++i)
        VW(0);
    if ((inb() & 15) != 8)              /* (CMF: deflate; FLG) */
        perr = PE_DATA;
    inb();
#ifdef PNG_ZTAB
    hn = idat_end = zeros = 0;
    PIC_ZSTART();
    zfeed();
#endif
}

/* about frames' worth of decoding: 0 more to come, 1 done, PE_* */
unsigned char __fastcall__ png_step(unsigned char frames)
{
#ifdef PNG_ZTAB
    unsigned int t0 = PIC_NOW();
    unsigned char r;
    do {
        r = PIC_ZRUN();
        if (pic_zn)
            unfilter((unsigned char)pic_zn);    /* (256: 0) */
        if (perr)
            return perr;
#ifdef PNG_ADAM7
        if (pdone)
#else
        if (iy >= ph)
#endif
            return 1;
        if (r >= 2 || zeros > 3)
            return PE_DATA;             /* (the data ended before the picture, or not deflate) */
        if (!r)
            zfeed();
    } while ((unsigned int)(PIC_NOW() - t0) < frames);
    return 0;
#else
    unsigned int n, t0 = PIC_NOW();
    do {
        n = inflate();
        if (n)
            unfilter(n);
        if (perr)
            return perr;
        if (iy >= ph)
            return 1;
        if (!n)
            return PE_DATA;             /* (the data ended before the picture) */
    } while ((unsigned int)(PIC_NOW() - t0) < frames);
    return 0;
#endif
}
