/* Pixel Editor (DECISIONS V741): the operations on the frame, overlay 5:
   the fill, flips, rotation, shifts; the format changed for every frame.
   They work on pix (main RAM, fw x fh). MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "pixel.h"

/* the fill: a scanline flood fill of the colour at (x, y) with col (the
   eraser's 0 is the fill's colour only through col); its seeds in the
   overlay's bank */
#define SEEDS 2000
#pragma bss-name (push, "OVL5BSS")
static unsigned char sx[SEEDS], sy[SEEDS];
#pragma bss-name (pop)

void __fastcall__ o_fill(unsigned char x, unsigned char y)
{
    unsigned int n = 0;
    unsigned char old = pix[y * fw + x], l, r, up, dn, *p;
    if (old == col)
        return;
    sx[n] = x;
    sy[n++] = y;
    while (n) {
        --n;
        x = sx[n];
        y = sy[n];
        p = pix + y * fw;
        if (p[x] != old)
            continue;
        l = x;
        while (l && p[l - 1] == old)
            --l;
        r = x;
        while (r + 1 < fw && p[r + 1] == old)
            ++r;
        up = dn = 0;
        for (x = l; ; ++x) {
            p[x] = col;
            if (y && p[x - fw] == old) {
                if (!up && n < SEEDS) {
                    sx[n] = x;
                    sy[n++] = y - 1;
                }
                up = 1;
            } else
                up = 0;
            if (y + 1 < fh && p[x + fw] == old) {
                if (!dn && n < SEEDS) {
                    sx[n] = x;
                    sy[n++] = y + 1;
                }
                dn = 1;
            } else
                dn = 0;
            if (x == r)
                break;
        }
    }
}

unsigned char o_flip(void)
{
    unsigned char x, y, t, *a, *b, vert = ga;
    if (vert) {
        for (y = 0; y < fh / 2; ++y) {
            a = pix + y * fw;
            b = pix + (fh - 1 - y) * fw;
            for (x = 0; x < fw; ++x) {
                t = a[x];
                a[x] = b[x];
                b[x] = t;
            }
        }
        return 0;
    }
    for (y = 0; y < fh; ++y) {
        a = pix + y * fw;
        b = a + fw - 1;
        while (a < b) {
            t = *a;
            *a++ = *b;
            *b-- = t;
        }
    }
    return 0;
}

/* a quarter turn clockwise (a square frame): four cells at a time */
unsigned char o_rotate(void)
{
    unsigned char n = fw, x, y, t;
    for (y = 0; y < n / 2; ++y)
        for (x = y; x < n - 1 - y; ++x) {
            t = pix[y * n + x];
            pix[y * n + x] = pix[(n - 1 - x) * n + y];
            pix[(n - 1 - x) * n + y] = pix[(n - 1 - y) * n + n - 1 - x];
            pix[(n - 1 - y) * n + n - 1 - x] = pix[x * n + n - 1 - y];
            pix[x * n + n - 1 - y] = t;
        }
    return 0;
}

/* the frame moved a pixel, round (what leaves one side comes in at the other) */
unsigned char o_shift(void)
{
    signed char dx = (signed char)ga, dy = (signed char)gb;
    unsigned char y, t, *p;
    static unsigned char rowt[64];
    if (dx) {
        for (y = 0; y < fh; ++y) {
            p = pix + y * fw;
            if (dx > 0) {
                t = p[fw - 1];
                memmove(p + 1, p, fw - 1);
                p[0] = t;
            } else {
                t = p[0];
                memmove(p, p + 1, fw - 1);
                p[fw - 1] = t;
            }
        }
        return 0;
    }
    if (dy > 0) {
        memcpy(rowt, pix + (fh - 1) * fw, fw);
        memmove(pix + fw, pix, (fh - 1) * fw);
        memcpy(pix, rowt, fw);
    } else {
        memcpy(rowt, pix, fw);
        memmove(pix, pix + fw, (fh - 1) * fw);
        memcpy(pix + (fh - 1) * fw, rowt, fw);
    }
    return 0;
}

/* every frame to w x h at b bpp (kept at the top left, the rest 0; values
   over the new bits' reach cut to them): 1 if frames were left out */
unsigned char o_format(void)
{
    unsigned char w = ga, h = gb, b = gc;
    unsigned char ow = fw, oh = fh, k, y, cut = 0, m;
    unsigned int ofs = fsz, nfs = w * h, i, n;
    int step;
    unsigned char first, last;
    fr_store(cur);
    n = (unsigned int)((frbanks * 8192UL) / nfs);
    if (n > 255)
        n = 255;
    if (nfr > n) {
        nfr = n;
        cut = 1;
    }
    if (cur >= nfr)
        cur = nfr - 1;
    m = b == 8 ? 0xFF : (1 << b) - 1;
    /* growing slots: the last frame first; shrinking: the first first */
    if (nfs >= ofs) {
        first = nfr - 1;
        last = 0;
        step = -1;
    } else {
        first = 0;
        last = nfr - 1;
        step = 1;
    }
    for (k = first; ; k += step) {
        fsz = ofs;
        fw = ow;
        fh = oh;
        fr_get(k, 0, pix, ow * oh);
        if (w <= ow) {
            for (y = 0; y < oh && y < h; ++y)
                memmove(pix + y * w, pix + y * ow, w);
        } else {
            for (y = (oh < h ? oh : h); y--; ) {
                memmove(pix + y * w, pix + y * ow, ow);
                memset(pix + y * w + ow, 0, w - ow);
            }
        }
        if (h > oh)
            memset(pix + oh * w, 0, (h - oh) * w);
        for (i = 0; i < nfs; ++i)
            if (pix[i] > m)
                pix[i] &= m;
        fsz = nfs;
        fw = w;
        fh = h;
        fr_put(k, 0, pix, nfs);
        if (k == last)
            break;
    }
    fsz = nfs;
    fw = w;
    fh = h;
    bpp = b;
    fr_load(cur);
    return cut;
}
