/* Colour Paint, stage 5 (overlay 7; DECISIONS V172): the picture out of
   Colour Paint: a black and white picture for Paint (its format, "Paint
   Image V1.0", version 1), a BMP file (8 bits a pixel, the palette) and a
   print (the kernel's PDF writer). tests/check_cpaint.py has the dither:
   change them together.

   The dither: a pixel becomes 2 x 2 dots, as many of them ink as its
   colour is dark: L = ((45 - (R + G + B)) * 4 + 22) / 45 of 4, in the
   order top left, bottom right, top right, bottom left. For Paint the
   picture's 296 x 232 at the top left (592 x 464 dots, Paint's drawing
   area); for a print all of it (640 x 480 dots).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include <vrcanvas.h>
#include "cpaint.h"
#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVL7RO")
#pragma data-name ("OVL7DATA")
#pragma bss-name ("OVL7BSS")

/* (V524: from cpaint.c, main RAM had no room in the test build) the
   info block of a document (SaveFile reads it from rowbuf) */
#define hdr rowbuf
static const char dclass[] = "PaintColour V1.0";
static const char pclass[] = "ColourPaint V1.0";
static const char ddesc[] = "A colour picture from Colour Paint.";

/* the info block: kind 0 Colour Paint's picture (docname), 1 a black
   and white picture for Paint (expname: V172) */
static const char oclass[] = "Paint Image V1.0";
static const char opclass[] = "Paint       V1.0";
static const char odesc[] = "A picture for Paint, from Colour Paint.";

void make_hdr(unsigned char kind)
{
    unsigned char i;
    const char *nm = kind ? expname : docname;
    memset(hdr, 0, 256);
    hdr[0] = (unsigned int)nm & 255;
    hdr[1] = (unsigned int)nm >> 8;
    hdr[2] = 3;
    hdr[3] = 21;
    hdr[4] = 0xBF;
    for (i = 0; i < 21; ++i) {          /* the icon: a page with a blot */
        unsigned char *p = hdr + 5 + i * 3;
        if (i == 0 || i == 20) {
            p[0] = 0x7F; p[1] = 0xFF; p[2] = 0xFE;
        } else {
            p[0] = 0x40; p[1] = 0; p[2] = 0x02;
        }
        if (i >= 6 && i <= 14) {
            p[0] |= 0x01; p[1] |= 0xFF; p[2] |= 0x80;
        }
    }
    hdr[68] = 0x83;
    hdr[69] = APPL_DATA;
    hdr[70] = 1;                        /* VLIR */
    memcpy(hdr + O_GH_AUTHOR, "Veranda", 8);
    if (kind) {
        memcpy(hdr + O_GHFNAME, oclass, sizeof oclass);
        memcpy(hdr + O_GHP_FNAME, opclass, sizeof opclass);
        memcpy(hdr + O_GHINFO_TXT, odesc, sizeof odesc);
        return;
    }
    memcpy(hdr + O_GHFNAME, dclass, sizeof dclass);
    memcpy(hdr + O_GHP_FNAME, pclass, sizeof pclass);
    memcpy(hdr + O_GHINFO_TXT, ddesc, sizeof ddesc);
}

#undef hdr

static unsigned char lvl[256];          /* each entry's ink dots of 4 */

static void levels(void)
{
    unsigned int i, v, s;
    for (i = 0; i < 256; ++i) {
        v = pal[i];
        s = (v >> 8 & 15) + (v >> 4 & 15) + (v & 15);
        lvl[i] = ((45 - s) * 4 + 22) / 45;
    }
}

/* picture row y's first n pixels as two rows of dots: mbuf (row A, the
   top) and mbuf + 80 (row B) */
static void dither(unsigned char y, unsigned int n)
{
    unsigned int x, d;
    unsigned char l, m, *a = mbuf, *b = mbuf + 80;
    pa_y = y;
    pa_x = 0;
    pa_n = n;
    row_get();
    memset(mbuf, 0, 160);
    for (x = 0; x < n; ++x) {
        l = lvl[rowbuf[x]];
        if (!l)
            continue;
        d = x >> 2;                     /* 2 dots a pixel: 4 pixels a byte */
        m = 0x80 >> ((x & 3) * 2);
        a[d] |= m;                      /* top left */
        if (l >= 2)
            b[d] |= m >> 1;             /* bottom right */
        if (l >= 3)
            a[d] |= m >> 1;             /* top right */
        if (l >= 4)
            b[d] |= m;                  /* bottom left */
    }
}

/* PackBits of n bytes at s into rowbuf: the length */
static unsigned int pack(const unsigned char *s, unsigned char n)
{
    unsigned char i = 0, j, k, *o = rowbuf;
    while (i < n) {
        for (j = i + 1; j < n && j - i < 128 && s[j] == s[i]; ++j)
            ;
        if (j - i >= 3) {
            *o++ = 257 - (j - i);
            *o++ = s[i];
            i = j;
            continue;
        }
        for (j = i; j < n && j - i < 128; ++j)
            if (j + 2 < n && s[j] == s[j + 1] && s[j] == s[j + 2])
                break;
        k = j - i;
        *o++ = k - 1;
        memcpy(o, s + i, k);
        o += k;
        i = j;
    }
    return o - rowbuf;
}

/* the black and white picture for Paint, named expname: 0, or an error */
unsigned char x7_paint(void)
{
    unsigned char e, r, b, k;
    unsigned int off, n;
    levels();
    make_hdr(1);
    if ((e = SaveFile(rowbuf, 0)) != 0)
        return e;
    if ((e = OpenRecordFile(expname)) != 0)
        return e;
    mbuf[0] = 'V', mbuf[1] = 'P', mbuf[2] = 'N', mbuf[3] = 'T';
    mbuf[4] = 1;                        /* version 1: no colours */
    mbuf[5] = 74, mbuf[6] = 16, mbuf[7] = 29;
    if ((e = AppendRecord()) || (e = WriteRecord(mbuf, 8)))
        goto out;
    for (b = 0; b < 29; ++b) {
        off = 0;
        for (r = 0; r < 8; ++r) {
            dither(b * 8 + r, 296);
            for (k = 0; k < 2; ++k) {
                n = pack(mbuf + k * 80, 74);
                clip_move(sbank, off, n, 1);
                off += n;
            }
        }
        if ((e = AppendRecord()) || (e = rec_write(off)))
            break;
    }
out:
    r = CloseRecordFile();
    return e ? e : r;
}

/* a BMP file named expname: 0, or an error */
unsigned char x7_bmp(void)
{
    unsigned char h, i, k, e;
    unsigned int v;
    static const unsigned char head[54] = {
        'B', 'M', 0x36, 0x30, 0x01, 0, 0, 0, 0, 0, 0x36, 4, 0, 0,     /* 77,878 bytes; the pixels at 1078 */
        40, 0, 0, 0, 0x40, 1, 0, 0, 240, 0, 0, 0, 1, 0, 8, 0,         /* 320 x 240, 8 bits */
        0, 0, 0, 0, 0, 0x2C, 1, 0, 0x13, 0x0B, 0, 0, 0x13, 0x0B, 0, 0, /* 76,800 bytes, 72 dpi */
        0, 1, 0, 0, 0, 0, 0, 0                                         /* 256 colours */
    };
    h = vr_fopen(expname, 'w');
    if (!h)
        return vr_ferr;
    memcpy(mbuf, head, 54);
    e = FWrite(h, mbuf, 54);            /* (V646: every write's error, and the close's) */
    for (i = 0; i < 16; ++i) {          /* the palette: B, G, R, 0 */
        for (k = 0; k < 16; ++k) {
            v = pal[i * 16 + k];
            mbuf[k * 4] = (v & 15) * 17;
            mbuf[k * 4 + 1] = (v >> 4 & 15) * 17;
            mbuf[k * 4 + 2] = (v >> 8 & 15) * 17;
            mbuf[k * 4 + 3] = 0;
        }
        e |= FWrite(h, mbuf, 64);
    }
    pa_x = 0;
    pa_n = PW;
    for (i = PH; i-- && !e; ) {         /* the rows bottom up */
        pa_y = i;
        row_get();
        e = FWrite(h, rowbuf, PW);
    }
    if (FClose(h) && !e)
        e = DOS_ERROR;
    return e;
}

/* a print (a PDF named expname, A4 at 150 dpi): the picture dithered to
   640 x 480 dots at the page's top left (4.3 x 3.2 inches) */
unsigned char x7_print(void)
{
    unsigned char e, y, r, k;
    unsigned int rb;
    levels();
    if ((e = PrintOpen(expname, 0)) != 0)
        return e;
    rb = r1;                            /* the page's bytes a row (A4, 150 dpi: 155) */
    for (y = 0; y < PH && !e; ++y) {
        dither(y, PW);
        for (k = 0; k < 2 && !e; ++k) { /* a row of dots, the rest of the page's paper */
            memcpy(rowbuf, mbuf + k * 80, 80);
            memset(rowbuf + 80, 0, rb - 80);
            e = PrintBand(rowbuf, 1);
        }
    }
    r = PrintClose();
    return e ? e : r;
}
