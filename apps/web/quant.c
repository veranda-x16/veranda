/* Veranda Web: a picture's 15 colours (overlay 13 with qpx.s; stage W4,
   DECISIONS V392). The plan's way for the reader's pictures in the
   kernel's tile mode (veranda-dist/VERANDA_WEB_PLAN.md 3.4 and 5.2): a
   palette of each picture's own in one palette row (entries 1-15; 0 shows
   the paper), from a first pass over its pixels (qpx.s's histogram):
     - 15 colours or fewer (12 bits each: a logo, a drawing): those, in the
       order they came, each pixel its own (no diffusion);
     - more: median cut of the 512 cells' histogram (3 bits a channel) to
       15 boxes: from the box of the cells used, the box with the most
       pixels (of those of more than one cell; the first of equals) cut on
       its longest side (green, red, blue first when equal) after the
       first plane whose count with those before reaches half its pixels,
       both halves made the box of their cells used; each box's colour the
       mean of its cells' centres (c * 255 / 7, rounded) by their counts,
       to 4 bits (v * 15 + 127) / 255; a cell's entry (qmap) the colour
       nearest its centre (the sum of the squares of the halved
       differences; the first of equals); then the second pass diffuses
       (qpx.s).
   tests/web_look.py's quant() is the same rules.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "web.h"
#pragma code-name ("OVERLAY13")
#pragma rodata-name ("OVL13RO")
#pragma bss-name ("OVL13BSS")

extern unsigned char hlo[512], hhi[512], er[372], qmap[512], qlo[16], qhi[16], p8r[16], p8g[16], p8b[16];
extern unsigned char orow[184], w7[241], w3[241], w5[241], w1[241];
extern unsigned char qmode, ncol, qnew;
extern unsigned int qw;

#define VCTRL  (*(volatile unsigned char *)0x9F25)
#define VAL    (*(volatile unsigned char *)0x9F20)
#define VAM    (*(volatile unsigned char *)0x9F21)
#define VAH    (*(volatile unsigned char *)0x9F22)
#define VD0    (*(volatile unsigned char *)0x9F23)

static const unsigned char v3[8] = { 0, 36, 73, 109, 146, 182, 219, 255 };     /* a cell's centre */

/* a box of cells: lo and hi a channel (red, green, blue), its pixels */
#define NB 15
static unsigned char blo[NB][3], bhi[NB][3];
static unsigned int bn[NB];
static unsigned char nb;
static unsigned int pl[8];              /* (a box's planes' counts) */

static unsigned int __fastcall__ cnt(unsigned int c)
{
    return hlo[c] | (unsigned int)hhi[c] << 8;
}

/* box i made the box of its cells used (its count in bn[i]) */
static void __fastcall__ shrink(unsigned char i)
{
    unsigned char r, g, b, lw0 = 7, lw1 = 7, lw2 = 7, hw0 = 0, hw1 = 0, hw2 = 0;
    unsigned int n = 0, k;
    for (r = blo[i][0]; r <= bhi[i][0]; ++r)
        for (g = blo[i][1]; g <= bhi[i][1]; ++g)
            for (b = blo[i][2]; b <= bhi[i][2]; ++b) {
                k = cnt(r * 64 + g * 8 + b);
                if (k) {
                    n += k;
                    if (r < lw0) lw0 = r;
                    if (r > hw0) hw0 = r;
                    if (g < lw1) lw1 = g;
                    if (g > hw1) hw1 = g;
                    if (b < lw2) lw2 = b;
                    if (b > hw2) hw2 = b;
                }
            }
    blo[i][0] = lw0;
    blo[i][1] = lw1;
    blo[i][2] = lw2;
    bhi[i][0] = hw0;
    bhi[i][1] = hw1;
    bhi[i][2] = hw2;
    bn[i] = n;
}

/* box i's planes along axis a into pl */
static void __fastcall__ planes(unsigned char i, unsigned char a)
{
    unsigned char c[3], r, g, b;
    memset(pl, 0, sizeof pl);
    for (r = blo[i][0]; r <= bhi[i][0]; ++r)
        for (g = blo[i][1]; g <= bhi[i][1]; ++g)
            for (b = blo[i][2]; b <= bhi[i][2]; ++b) {
                c[0] = r;
                c[1] = g;
                c[2] = b;
                pl[c[a]] += cnt(r * 64 + g * 8 + b);
            }
}

/* box i's planes along each axis into pl3 */
static unsigned int pl3[3][8];
static void __fastcall__ planes3(unsigned char i)
{
    unsigned char r, g, b;
    unsigned int k;
    memset(pl3, 0, sizeof pl3);
    for (r = blo[i][0]; r <= bhi[i][0]; ++r)
        for (g = blo[i][1]; g <= bhi[i][1]; ++g)
            for (b = blo[i][2]; b <= bhi[i][2]; ++b) {
                k = cnt(r * 64 + g * 8 + b);
                if (k) {
                    pl3[0][r] += k;
                    pl3[1][g] += k;
                    pl3[2][b] += k;
                }
            }
}

static void cut(void)
{
    unsigned char i, j, a, p, s, sa;
    unsigned int best;
    unsigned long sum;
    for (i = 0; i < 3; ++i) {
        blo[0][i] = 0;
        bhi[0][i] = 7;
    }
    shrink(0);
    nb = 1;
    while (nb < NB) {
        best = 0;
        j = 0xFF;
        for (i = 0; i < nb; ++i)
            if ((bhi[i][0] > blo[i][0] || bhi[i][1] > blo[i][1] || bhi[i][2] > blo[i][2]) && bn[i] > best) {
                best = bn[i];
                j = i;
            }
        if (j == 0xFF)
            break;
        a = 1;                          /* (green, red, blue first when equal) */
        sa = bhi[j][1] - blo[j][1];
        if (bhi[j][0] - blo[j][0] > sa) {
            a = 0;
            sa = bhi[j][0] - blo[j][0];
        }
        if (bhi[j][2] - blo[j][2] > sa)
            a = 2;
        planes(j, a);
        sum = 0;
        for (p = blo[j][a]; p < bhi[j][a]; ++p) {
            sum += pl[p];
            if (sum * 2 >= bn[j])
                break;
        }
        if (p == bhi[j][a])
            --p;
        memcpy(blo[nb], blo[j], 3);
        memcpy(bhi[nb], bhi[j], 3);
        bhi[j][a] = p;
        blo[nb][a] = p + 1;
        shrink(j);
        shrink(nb);
        ++nb;
    }
    for (i = 0; i < nb; ++i) {          /* each box's mean (its planes of the 3 channels in one walk) */
        planes3(i);
        for (a = 0; a < 3; ++a) {
            sum = 0;
            for (p = 0; p < 8; ++p)
                sum += (unsigned long)pl3[a][p] * v3[p];
            s = (unsigned char)((sum + bn[i] / 2) / bn[i]);
            s = (unsigned char)(((unsigned int)s * 15 + 127) / 255) * 17;
            if (a == 0)
                p8r[i + 1] = s;
            else if (a == 1)
                p8g[i + 1] = s;
            else
                p8b[i + 1] = s;
        }
    }
}

/* each cell's nearest entry */
static void nearest(void)
{
    unsigned int c, d, bd;
    unsigned char r, g, b, i, k, t;
    for (c = 0; c < 512; ++c) {
        r = v3[c >> 6];
        g = v3[(c >> 3) & 7];
        b = v3[c & 7];
        bd = 0xFFFF;
        k = 1;
        for (i = 1; i <= nb; ++i) {
            t = (r > p8r[i] ? r - p8r[i] : p8r[i] - r) >> 1;
            d = t * t;
            t = (g > p8g[i] ? g - p8g[i] : p8g[i] - g) >> 1;
            d += t * t;
            t = (b > p8b[i] ? b - p8b[i] : p8b[i] - b) >> 1;
            d += t * t;
            if (d < bd) {
                bd = d;
                k = i;
            }
        }
        qmap[c] = k;
    }
}

/* the tables of (w e + 8) >> 4 */
static void tables(void)
{
    unsigned char i;
    unsigned int e, e2, e4;
    for (i = 0; i < 241; ++i) {
        e = i;                          /* (e + 120: w e + 8 + 1920 = w (e + 120) + 8 + (16 - w) 120) */
        e2 = e << 1;
        e4 = e << 2;
        w7[i] = (unsigned char)(((e4 + e2 + e + 8 + 1080) >> 4) - 120);
        w3[i] = (unsigned char)(((e2 + e + 8 + 1560) >> 4) - 120);
        w5[i] = (unsigned char)(((e4 + e + 8 + 1320) >> 4) - 120);
        w1[i] = (unsigned char)(((e + 8 + 1800) >> 4) - 120);
    }
}

/* a pass's start: 0 the first, 1 the second (the mode quantise chose) */
void __fastcall__ q_start(unsigned char pass)
{
    qnew = 1;
    memset(orow, 0, sizeof orow);
    if (!pass) {
        if (!w1[0])
            tables();
        memset(hlo, 0, 1116);
        ncol = 0;
        qmode = 0;
        return;
    }
    memset(er, 0, 1116);
    qmode = ncol <= 15 ? 1 : 2;
}

/* after the first pass: the palette (p8r ...), its entries; 15 or fewer
   colours: the count + 128 (exact), else the boxes' */
unsigned char q_quant(void)
{
    unsigned char i;
    if (ncol <= 15) {
        for (i = 0; i < ncol; ++i) {
            p8r[i + 1] = qhi[i] * 17;
            p8g[i + 1] = (qlo[i] >> 4) * 17;
            p8b[i + 1] = (qlo[i] & 15) * 17;
        }
        return ncol | 128;
    }
    cut();
    nearest();
    return nb;
}

/* the palette into VERA's row a (entries 16 a + 1 ...: n of them) */
void __fastcall__ q_pal(unsigned char a)
{
    unsigned char i;
    VCTRL &= 0xFE;
    VAL = (unsigned char)(a << 5) + 2;
    VAM = 0xFA + (a >> 3);
    VAH = 0x11;
    for (i = 1; i < 16; ++i) {
        VD0 = (p8g[i] & 0xF0) | (p8b[i] >> 4);
        VD0 = p8r[i] >> 4;
    }
}
