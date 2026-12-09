/* Pixel Editor (DECISIONS V743): a program's icons in its .cvt, overlay 3.

   The colour icon packed as tools/mkicons3.py's pack() packs it (658
   bytes: the tiles n, 3, the map of 16 cards, the ink 32 x 4, 16 tiles
   of 32 bytes; a card of only '.' and 'K' none, equal cards, flipped or
   not, one tile) and the small icon (165 bytes: the tiles n, the map of 4
   cards, the ink 16 x 2, 4 tiles); written into a program as
   tools/vpack.py's add_icon3() writes them (docs/APPFORMAT.md: the small
   icon, then the colour icon at the file's end, "I3" and the colour
   icon's offset at byte 225, flags bits 3 and 5 in the info block, VRND),
   so the file is byte for byte what vpack.py --icon3 icon.txt --icon16
   small.txt makes. The GEOS icon (24 x 21) goes into the info block too
   when it was drawn or opened (monoset).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "pixel.h"
#pragma rodata-name ("OVL3RO")

#define ICON_LEN 658
#define SM_LEN   165

/* (pix is the work area here: the current part is stored first and
   loaded again at the end) */
#define G     pix               /* a part's pixels, n x n */
#define OUT3  (pix + 1024)      /* the colour icon packed */
#define OUT16 (pix + 1024 + ICON_LEN)
#define B0    (pix + 2048)      /* the file's first block (254 bytes) */
#define INFO  (pix + 2048 + 256)   /* its info block (254: info[2..255]) */

#pragma bss-name (push, "OVL3BSS")
static unsigned char tl[16][64];        /* the tiles found */
static unsigned char t[64];             /* a card */
#pragma bss-name (pop)
static unsigned char ntl;

/*---------------------------------------------------------------
  packing (mkicons3.pack)
 ---------------------------------------------------------------*/
/* tile j is card t flipped by fl (bit 4 across, bit 5 down) */
static unsigned char __fastcall__ same(unsigned char j, unsigned char fl)
{
    unsigned char y, x, sy, sx, *a = tl[j];
    for (y = 0; y < 8; ++y) {
        sy = fl & 0x20 ? 7 - y : y;
        for (x = 0; x < 8; ++x) {
            sx = fl & 0x10 ? 7 - x : x;
            if (a[y * 8 + x] != t[sy * 8 + sx])
                return 0;
        }
    }
    return 1;
}

/* G (n x n) packed into out: ICON_LEN or SM_LEN bytes */
static void __fastcall__ pack(unsigned char n, unsigned char *out)
{
    unsigned char cards = n / 8, cx, cy, x, y, v, any, fl, j, k = 0, *mp, *ink, *td;
    memset(out, 0, n == 32 ? ICON_LEN : SM_LEN);
    mp = out + (n == 32 ? 2 : 1);
    ink = mp + cards * cards;
    td = ink + n * cards;
    ntl = 0;
    for (cy = 0; cy < cards; ++cy)
        for (cx = 0; cx < cards; ++cx, ++k) {
            any = 0;
            for (y = 0; y < 8; ++y)
                for (x = 0; x < 8; ++x) {
                    v = G[(cy * 8 + y) * n + cx * 8 + x];
                    if (v == IKC)
                        v = 0;
                    t[y * 8 + x] = v;
                    any |= v;
                }
            if (!any) {
                mp[k] = 0x80;
                continue;
            }
            for (fl = 0; fl <= 0x30; fl += 0x10) {
                for (j = 0; j < ntl; ++j)
                    if (same(j, fl))
                        break;
                if (j < ntl)
                    break;
            }
            if (fl <= 0x30) {
                mp[k] = j | fl;
                continue;
            }
            memcpy(tl[ntl], t, 64);
            mp[k] = ntl++;
        }
    for (y = 0; y < n; ++y)
        for (x = 0; x < n; ++x)
            if (G[y * n + x] == IKC)
                ink[y * cards + x / 8] |= 0x80 >> (x & 7);
    for (j = 0; j < ntl; ++j)
        for (k = 0; k < 64; k += 2)
            *td++ = tl[j][k] << 4 | tl[j][k + 1];
    out[0] = ntl;
    if (n == 32)
        out[1] = 3;
}

/* a packed icon (n x n) back into G */
static void __fastcall__ unpack(unsigned char n, const unsigned char *in)
{
    unsigned char cards = n / 8, k, e, y, x, sy, sx, b;
    const unsigned char *mp = in + (n == 32 ? 2 : 1), *ink = mp + cards * cards, *td = ink + n * cards, *tp;
    memset(G, 0, n * n);
    for (k = 0; k < cards * cards; ++k) {
        e = mp[k];
        if (e & 0x80 || (e & 15) >= in[0])
            continue;
        tp = td + (e & 15) * 32;
        for (y = 0; y < 8; ++y)
            for (x = 0; x < 8; ++x) {
                sx = e & 0x10 ? 7 - x : x;
                sy = e & 0x20 ? 7 - y : y;
                b = tp[sy * 4 + sx / 2];
                G[((k / cards) * 8 + y) * n + (k % cards) * 8 + x] = sx & 1 ? b & 15 : b >> 4;
            }
    }
    for (y = 0; y < n; ++y)
        for (x = 0; x < n; ++x)
            if (ink[y * cards + x / 8] & (0x80 >> (x & 7)))
                G[y * n + x] = IKC;
}

/*---------------------------------------------------------------
  the small icon from the large (mkicons3.reduce)
 ---------------------------------------------------------------*/
#pragma bss-name (push, "OVL3BSS")
static unsigned char sm[256];
#define lg (pix + 1024)          /* (main RAM: fr_get maps the frames' banks over $A000) */
#pragma bss-name (pop)

static void reduce_from(const unsigned char *big)
{
    unsigned char x, y, i, j, nk, nz, c, best, bc, px[4], cnt;
    for (y = 0; y < 16; ++y)
        for (x = 0; x < 16; ++x) {
            px[0] = big[(2 * y) * 32 + 2 * x];
            px[1] = big[(2 * y) * 32 + 2 * x + 1];
            px[2] = big[(2 * y + 1) * 32 + 2 * x];
            px[3] = big[(2 * y + 1) * 32 + 2 * x + 1];
            nk = nz = 0;
            for (i = 0; i < 4; ++i) {
                nk += px[i] == IKC;
                nz += px[i] == 0;
            }
            if (nk >= 2)
                c = IKC;
            else if (nz >= 3)
                c = 0;
            else {
                best = 0;
                bc = IKC;
                for (i = 0; i < 4; ++i) {      /* the commonest colour, the first of a tie */
                    if (px[i] == 0 || px[i] == IKC)
                        continue;
                    cnt = 0;
                    for (j = 0; j < 4; ++j)
                        cnt += px[j] == px[i];
                    if (cnt > best) {
                        best = cnt;
                        bc = px[i];
                    }
                }
                c = bc;
            }
            sm[y * 16 + x] = c;
        }
    for (y = 0; y < 16; ++y)
        for (x = 0; x < 16; ++x) {
            c = sm[y * 16 + x];
            if (c == 0 || c == IKC)
                continue;
            if (x == 0 || x == 15 || y == 0 || y == 15 || !sm[y * 16 + x - 1] || !sm[y * 16 + x + 1]
                || !sm[(y - 1) * 16 + x] || !sm[(y + 1) * 16 + x])
                G[y * 16 + x] = IKC;
            else
                G[y * 16 + x] = c;
        }
    for (y = 0; y < 16; ++y)
        for (x = 0; x < 16; ++x)
            if (sm[y * 16 + x] == 0 || sm[y * 16 + x] == IKC)
                G[y * 16 + x] = sm[y * 16 + x];
}

/* the small icon (pix, the current part) from the large one */
unsigned char i_reduce(void)
{
    fr_get(P_LARGE, 0, lg, 1024);
    reduce_from(lg);
    return 0;
}

/*---------------------------------------------------------------
  the program's file
 ---------------------------------------------------------------*/
static const char sig[] = "PRG formatted GEOS file";
static unsigned char sh, dh;
static unsigned long off3;              /* the old colour icon's offset (0: none) */
static unsigned char flags;

static unsigned char __fastcall__ rd(unsigned char *p, unsigned int n)
{
    return FRead(sh, p, n) == n;
}

/* the first two blocks read and checked: 0, else the message given */
static unsigned char head(void)
{
    sh = vr_fopen(namebuf, 'r');
    if (!sh)
        return vr_ferr ? vr_ferr : DOS_ERROR;
    if (!rd(B0, 254) || !rd(INFO, 254) || memcmp(B0 + 30, sig, sizeof sig - 1)) {
        FClose(sh);
        omsg("This is not a GEOS file (.cvt)", "of a program.");
        return FE_SHOWN;
    }
    flags = INFO[143 - 2];
    off3 = 0;
    if (flags & 0x08 && B0[225] == 'I' && B0[226] == '3')
        off3 = B0[227] | (unsigned int)B0[228] << 8 | (unsigned long)B0[229] << 16;
    return 0;
}

static unsigned char __fastcall__ skip(unsigned long n)
{
    unsigned int k;
    while (n) {
        k = n > 256 ? 256 : (unsigned int)n;
        if (!rd(iobuf, k))
            return 0;
        n -= k;
    }
    return 1;
}

unsigned char i_fromcvt(void)
{
    unsigned char e, k;
    unsigned int m;
    fr_store(cur);
    if ((e = head()) != 0) {
        fr_load(cur);
        return e;
    }
    if (!off3) {
        FClose(sh);
        fr_load(cur);
        omsg("This program has no colour icon:", "draw one and give it with File.");
        return FE_SHOWN;
    }
    mode = M_ICON;
    nfr = 3;
    cur = P_LARGE;
    set_mode(M_ICON);
    for (k = 0; k < 3; ++k)
        fr_clear(k);
    /* the GEOS icon from the info block (3 x 21, 63 bytes after $BF) */
    if (INFO[0] == 3 && INFO[1] == 21) {
        for (m = 0; m < 21 * 24; ++m)
            G[m] = INFO[3 + m / 8] & (0x80 >> (m & 7)) ? IKC : 0;
        fr_put(P_MONO, 0, G, 21 * 24);
        monoset = 1;
    }
    e = 0;
    if (flags & 0x20) {
        if (!skip(off3 - SM_LEN - 508) || !rd(OUT16, SM_LEN))
            e = INCOMPATIBLE;
    } else if (!skip(off3 - 508))
        e = INCOMPATIBLE;
    if (!e && !rd(OUT3, ICON_LEN))
        e = INCOMPATIBLE;
    FClose(sh);
    if (e) {
        fr_load(cur);
        return e;
    }
    unpack(32, OUT3);
    fr_put(P_LARGE, 0, G, 1024);
    if (flags & 0x20)
        unpack(16, OUT16);
    else {
        memcpy(lg, G, 1024);
        reduce_from(lg);
    }
    fr_put(P_SMALL, 0, G, 256);
    fr_load(cur);
    docname[0] = 0;
    dirty = 0x80;                       /* (not saved as icon.txt yet) */
    return 0;
}

static unsigned char __fastcall__ wr(const unsigned char *p, unsigned int n)
{
    return FWrite(dh, (void *)p, n);
}

/* the icons into the program namebuf: the file written as TMPNAME, then
   given the program's name */
unsigned char i_apply(void)
{
    unsigned char e, k, x, y;
    unsigned long end, n;
    unsigned int m;
    fr_store(cur);
    if ((e = head()) != 0)
        goto out;
    /* its contents' end: before the old icons, else the file's end */
    if (off3)
        end = off3 - (flags & 0x20 ? SM_LEN : 0);
    else {
        end = 508;
        while ((m = FRead(sh, iobuf, 256)) != 0 && m <= 256)
            end += m;
        FClose(sh);
        if ((e = head()) != 0)
            goto out;
    }
    /* the icons packed */
    fr_get(P_LARGE, 0, G, 1024);
    pack(32, OUT3);
    fr_get(P_SMALL, 0, G, 256);
    pack(16, OUT16);
    /* the first block: I3 and the colour icon's offset */
    n = end + SM_LEN;
    B0[225] = 'I';
    B0[226] = '3';
    B0[227] = (unsigned char)n;
    B0[228] = (unsigned char)(n >> 8);
    B0[229] = (unsigned char)(n >> 16);
    /* the info block: VRND, the flags */
    if (memcmp(INFO + 137 - 2, "VRND", 4)) {
        memcpy(INFO + 137 - 2, "VRND", 4);
        INFO[143 - 2] = 0;
    }
    INFO[143 - 2] |= 0x08 | 0x20;
    if (monoset) {                      /* the GEOS icon: 3 bytes a row, bit 7 the left pixel */
        fr_get(P_MONO, 0, G, 21 * 24);
        INFO[0] = 3;
        INFO[1] = 21;
        INFO[2] = 0xBF;
        for (y = 0; y < 21; ++y)
            for (k = 0; k < 3; ++k) {
                e = 0;
                for (x = 0; x < 8; ++x)
                    if (G[y * 24 + k * 8 + x])
                        e |= 0x80 >> x;
                INFO[3 + y * 3 + k] = e;
            }
    }
    dh = vr_fopen(TMPNAME, 'w');
    if (!dh) {
        FClose(sh);
        e = vr_ferr ? vr_ferr : DOS_ERROR;
        goto out;
    }
    e = wr(B0, 254);
    if (!e)
        e = wr(INFO, 254);
    for (n = end - 508; !e && n; n -= m) {
        m = n > 256 ? 256 : (unsigned int)n;
        if (!rd(iobuf, m))
            e = INCOMPATIBLE;
        else
            e = wr(iobuf, m);
    }
    if (!e)
        e = wr(OUT16, SM_LEN);
    if (!e)
        e = wr(OUT3, ICON_LEN);
    FClose(sh);
    FClose(dh);
    if (e)
        FDelete(TMPNAME);
    else
        e = commit(namebuf);
out:
    fr_load(cur);
    return e;
}
