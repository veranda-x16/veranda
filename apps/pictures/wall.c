/* Veranda Pictures (DECISIONS V457): Use as wallpaper, "halftone tiles"
   (the plan's 3.3 and 6, stage P4), in overlay 4 (beside gif.c and
   anim.c; ui.c calls it through main.c's call4).

   The desktop's picture is a wallpaper file (docs/APPFORMAT.md,
   "Wallpapers"): version 3, 80 x 60 cards of 8 x 8 pixels in 4 bpp tiles,
   palette rows 2-10 of up to 10 colours each. A photograph cannot be cut
   into 4,800 tiles of its own, so each card shows a halftone of two
   colours of one row out of a fixed set of 124 tiles (gate tile's limit:
   fewer than 150, so the shell's colour icons keep theirs):

     the cards     the picture as shown (the store), cropped to 4:3 in its
                   middle; each card the mean of 4 x 4 samples of it
                   (main.c's wall_means)
     the rows      median cut (quant.c's wall_cut) over the cards' colours:
                   9 boxes are the rows, each row's box cut again into 9 of
                   its own colours (entries 1-9; 10-15 the shell's)
     a card        its row: the box its colour is in; a the nearest of the
                   row's colours, b the nearest to the colour as far past
                   it as a is short of it (2 m - a); b's share the
                   projection of m - a on b - a, in quarters: 0 a's solid
                   tile, 4 b's, else a 4 x 4 ordered dither of the two (b
                   where the Bayer matrix is below 4 k)
     the tiles     16 solid (tile c: every pixel c, the file format's),
                   then each pair of colours i < j (36) at a quarter, a
                   half and three quarters of j: 124
     dark mode     the same tiles and map, the rows' colours darker (9/16)

   The file goes to /VERANDA/WALLPAPERS (named after the picture: 16
   characters at most), and the shell's WALLPAPER.CFG (sdk wallcfg.h) in
   /VERANDA/.SYSTEM names it: the desktop shows it when the shell starts
   again. tests/pic_model.py's wall is the same steps.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <wallcfg.h>
#include "picconf.h"
#include "pixsink.h"
#include "pictures.h"
#pragma code-name ("OVERLAY12")
#pragma rodata-name ("OVL12RO")
#pragma data-name ("OVL12DATA")
#pragma bss-name ("OVL12BSS")

void __fastcall__ store_row(unsigned char y);   /* (main.c: the store's row y into orow) */
void __fastcall__ hcount(unsigned int c);       /* (main.c: a cell counted in the histogram) */
void wall_hist(void);                   /* (main.c: the histogram cleared) */
void qwall(void);                       /* (main.c: quant.c's wall_cut) */

#define NT 124                          /* the tiles */
#ifdef PICS_TEST
void pt_clock0(void);
void __fastcall__ pt_clock(const char *what);
#define CLOCK0() pt_clock0()
#define CLOCK(w) pt_clock(w)
#else
#define CLOCK0()
#define CLOCK(w)
#endif
static const unsigned char bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static unsigned char nr, nc[9], box[54];
unsigned char wr[81], wg[81], wb[81];   /* (wallasm.s's wall_near reads them) */
static unsigned int col[81];
/* wallasm.s's */
extern unsigned char wsxl[320], wsxh[320], wsrl[80], wsrh[80], wsgl[80], wsgh[80], wsbl[80], wsbh[80];
extern unsigned char wsql[256], wsqh[256], wm0, wm1, wm2, wn0, wnn;
void wall_row(void);
unsigned char wall_near(void);
static unsigned int wx0, wy0, wcw, wch;
static unsigned char means[240];        /* a card row's colours (r, g, b) */

/* the cards: the picture (the store, dw x dh) cropped to 4:3 in its middle
   (wx0, wy0, wcw x wch); card (cx, cy) of 80 x 60 the mean of its 4 x 4
   samples, sample (X, Y) of 320 x 240 the store's pixel (wx0 + X wcw / 320,
   wy0 + Y wch / 240): card row cy's 80 into means ((sum + 8) / 16 a
   channel); count: each one's cell counted in the histogram */
/* the samples' columns: their bytes in a store row (wsxl, wsxh) */
static void cols(void)
{
    unsigned int acc = 0, x = wx0, k;
    for (k = 0; k < 320; ++k) {
        wsxl[k] = (unsigned char)(x * 2);
        wsxh[k] = (x * 2) >> 8;
        acc += wcw;
        while (acc >= 320) {
            acc -= 320;
            ++x;
        }
    }
}

static void __fastcall__ wall_means(unsigned char cy, unsigned char count)
{
    unsigned char j, c;
    unsigned int k;
    memset(wsrl, 0, 480);               /* (the six arrays, one after another) */
    for (j = 0; j < 4; ++j) {
        store_row((unsigned char)(wy0 + (unsigned int)((unsigned long)(cy * 4 + j) * wch / 240)));
        wall_row();
    }
    for (c = 0, k = 0; c < 80; ++c, k += 3) {
        means[k] = (unsigned char)((wsrl[c] + (wsrh[c] << 8) + 8) >> 4);
        means[k + 1] = (unsigned char)((wsgl[c] + (wsgh[c] << 8) + 8) >> 4);
        means[k + 2] = (unsigned char)((wsbl[c] + (wsbh[c] << 8) + 8) >> 4);
    }
    if (count)
        for (k = 0; k < 240; k += 3)
            hcount((unsigned int)t_q[means[k]] << 8 | t_q16[means[k + 1]] | t_q[means[k + 2]]);
}
static unsigned char wname[24];
static const char sig[] = "PRG formatted GEOS file V1.0";
static const char wclass[] = "Wallpaper   V3.0";
static const char wdesc[] = "A desktop picture from Veranda Pictures.";

/* the nearest of row r's colours to wm0-wm2 (the first of equals: the
   distance a channel's square / 4) */
static unsigned char __fastcall__ near_(unsigned char r)
{
    wn0 = r * 9;
    wnn = nc[r];
    return wall_near();
}

static unsigned char far_(unsigned char m, unsigned char a)
{
    int v = 2 * m - a;
    return v < 0 ? 0 : v > 255 ? 255 : v;
}

/* a card's map entry (2 bytes into p) from its colour at q (r, g, b) */
static int qd(unsigned char m, unsigned char c)
{
    return ((m - c + 1024) >> 2) - 256;
}

static void __fastcall__ card(unsigned char *p, const unsigned char *q)
{
    static unsigned char r, a, b, i, j, k, t, q0, q1, q2, *bp;
    static int num, den, d0, d1, d2;
    unsigned int n4;
    q0 = t_q[q[0]];
    q1 = t_q[q[1]];
    q2 = t_q[q[2]];
    for (r = 0, bp = box; r < nr; ++r, bp += 6)        /* (its row: the box its colour is in) */
        if (q0 >= bp[0] && q0 <= bp[1] && q1 >= bp[2] && q1 <= bp[3] && q2 >= bp[4] && q2 <= bp[5])
            break;
    if (r == nr)
        r = 0;
    wm0 = q[0];
    wm1 = q[1];
    wm2 = q[2];
    a = near_(r);
    wm0 = far_(q[0], wr[a]);
    wm1 = far_(q[1], wg[a]);
    wm2 = far_(q[2], wb[a]);
    b = near_(r);
    k = 0;
    if (a != b) {                       /* (in quarters of the steps: 16-bit sums) */
        d0 = qd(wr[b], wr[a]);
        d1 = qd(wg[b], wg[a]);
        d2 = qd(wb[b], wb[a]);
        num = qd(q[0], wr[a]) * d0 + qd(q[1], wg[a]) * d1 + qd(q[2], wb[a]) * d2;
        den = d0 * d0 + d1 * d1 + d2 * d2;
        if (num > 0) {
            n4 = (unsigned int)num * 4 + (unsigned int)den / 2;
            k = n4 >= (unsigned int)den * 4 ? 4 : (unsigned char)(n4 / (unsigned int)den);
        }
    }
    i = a - r * 9;                      /* (the row's colour: entry i + 1) */
    j = b - r * 9;
    if (!k)
        t = i + 1;
    else if (k == 4)
        t = j + 1;
    else {
        if (i > j) {
            t = i;
            i = j;
            j = t;
            k = 4 - k;
        }
        t = 16 + (8 * i - i * (i - 1) / 2 + (j - i - 1)) * 3 + k - 1;
    }
    p[0] = t;
    p[1] = (2 + r) << 4;
}

/* a tile's 32 bytes into ln: solid c (t < 16), or pair (t - 16) */
static void __fastcall__ tile(unsigned char t)
{
    unsigned char i = 0, j = 0, k = 0, x, y, n, v, w;
    if (t < 16) {
        memset(ln, t << 4 | t, 32);
        return;
    }
    t -= 16;
    k = t % 3 + 1;
    t /= 3;
    for (i = 0, n = 8; t >= n; t -= n, --n)
        ++i;
    j = i + 1 + t;
    for (y = 0; y < 8; ++y)
        for (x = 0; x < 8; x += 2) {
            v = bayer[(y & 3) * 4 + (x & 3)] < 4 * k ? j + 1 : i + 1;
            w = bayer[(y & 3) * 4 + ((x + 1) & 3)] < 4 * k ? j + 1 : i + 1;
            ln[y * 4 + x / 2] = v << 4 | w;
        }
}

static unsigned char __fastcall__ dark(unsigned int c)
{
    return (unsigned char)(((c >> 8) * 9 + 8) >> 4);
}

/* a palette row (light or dark) into ln: 32 bytes */
static void __fastcall__ prow(unsigned char r, unsigned char d)
{
    unsigned char k;
    unsigned int c;
    memset(ln, 0, 32);
    for (k = 0; k < nc[r]; ++k) {
        c = col[r * 9 + k];
        if (d)
            c = (unsigned int)dark(c) << 8 | dark(c << 4 & 0xF00) << 4 | dark(c << 8 & 0xF00);
        ln[2 + 2 * k] = (unsigned char)c;
        ln[3 + 2 * k] = c >> 8;
    }
}

/* the wallpaper's name: the picture's without its extension, 16 characters
   at most, none of / : * ? = " (else _) */
static void namer(void)
{
    unsigned char i;
    char c, *d;
    strncpy((char *)wname, cur, 16);
    wname[16] = 0;
    d = strrchr(cur, '.');
    if (d && d - cur < 16)
        wname[d - cur] = 0;
    for (i = 0; (c = wname[i]) != 0; ++i)
        if (c == '/' || c == ':' || c == '*' || c == '?' || c == '=' || c == '"')
            wname[i] = '_';
    if (!wname[0])
        strcpy((char *)wname, "Picture");
}

static unsigned char put(unsigned int n)
{
    return FWrite(qh, ln, n);
}

static void cd(const char *p, unsigned char make)
{
    strcpy(kbuf, p);
    if (ChDir(kbuf) && make) {
        MkDir(kbuf);
        ChDir(kbuf);
    }
}

/* W: the wallpaper made and named in WALLPAPER.CFG: 0, else an error */
unsigned char wall_make(void)
{
    unsigned char cy, cx, x, y, v, e, *p;
    unsigned int i;
    for (i = 0; i < 256; ++i) {
        wsql[i] = (unsigned char)((i * i) >> 2);
        wsqh[i] = (unsigned char)((i * i) >> 10);
    }
    /* the cards: the picture cropped to 4:3 */
    if ((unsigned long)dw * 3 > (unsigned long)dh * 4) {
        wch = dh;
        wcw = (unsigned int)((unsigned long)dh * 4 / 3);
    } else {
        wcw = dw;
        wch = (unsigned int)((unsigned long)dw * 3 / 4);
    }
    if (!wcw)
        wcw = 1;
    if (!wch)
        wch = 1;
    wx0 = (dw - wcw) / 2;
    wy0 = (dh - wch) / 2;
    cols();
    CLOCK0();
    wall_hist();
    for (cy = 0; cy < 60; ++cy)
        wall_means(cy, 1);
    CLOCK("wall cards");
    qwall();
    CLOCK("wall rows");
    nr = orow[0];
    memcpy(nc, orow + 1, 9);
    memcpy(box, orow + 16, 54);
    memcpy(col, orow + 80, 162);
    for (v = 0; v < 81; ++v) {
        wr[v] = (col[v] >> 8) * 17;
        wg[v] = (col[v] >> 4 & 15) * 17;
        wb[v] = (col[v] & 15) * 17;
    }
    namer();
    /* the file */
    cd(VR_SYSDIR, 1);
    cd("WALLPAPERS", 1);                /* (one folder at a time: the host's MD makes no parents) */
    strcpy(kbuf, (char *)wname);
    strcat(kbuf, ".cvt");
    qh = FOpen(kbuf, 'w');
    if (qh < 2 || qh > 9)
        return 1;
    memset(ln, 0, 254);                 /* the first block: the entry, the signature */
    ln[0] = 0x83;
    memset(ln + 3, 0xA0, 16);
    memcpy(ln + 3, wname, strlen((char *)wname));
    ln[22] = APPL_DATA;
    ln[23] = year;
    ln[24] = month;
    ln[25] = day;
    ln[26] = hour;
    ln[27] = minutes;
    i = 16 + nr * 64 + WALL_MAP + NT * 32;
    i = 1 + (i + 253) / 254;
    ln[28] = (unsigned char)i;
    ln[29] = i >> 8;
    memcpy(ln + 30, sig, sizeof sig - 1);
    e = put(254);
    /* the info block (its bytes 2-255): the icon, a view of the picture */
    memset(ln, 0, 256);
    ln[2] = 3;
    ln[3] = 21;
    ln[4] = 0xBF;
    for (y = 0; y < 21; ++y) {
        wall_means((unsigned char)(y * 60u / 21), 0);
        for (x = 0; x < 24; ++x) {
            p = means + (x * 80u / 24) * 3;
            v = x == 0 || x == 23 || y == 0 || y == 20
                || bayer[(y & 3) * 4 + (x & 3)] >= (unsigned char)(((unsigned long)p[0] * 77 + (unsigned long)p[1] * 151
                                                                    + (unsigned long)p[2] * 28) >> 12);
            if (v)
                ln[5 + y * 3 + x / 8] |= 0x80 >> (x & 7);
        }
    }
    ln[O_GHCMDR_TYPE] = 0x83;
    ln[O_GHGEOS_TYPE] = APPL_DATA;
    memcpy(ln + O_GHFNAME, wclass, sizeof wclass);
    memcpy(ln + O_GH_AUTHOR, "Veranda", 8);
    memcpy(ln + O_GHINFO_TXT, wdesc, sizeof wdesc);
    e |= FWrite(qh, ln + 2, 254);
    /* the data: the head, the rows (light, dark), the map, the tiles */
    memset(ln, 0, 16);
    memcpy(ln, WALL_MAGIC, 4);
    ln[4] = WALL_VERSION;
    ln[5] = 2;
    ln[6] = 80;
    ln[7] = 60;
    ln[8] = NT;
    ln[10] = 2;
    ln[11] = nr;
    e |= put(16);
    for (v = 0; v < 2; ++v)
        for (y = 0; y < nr; ++y) {
            prow(y, v);
            e |= put(32);
        }
    for (cy = 0; cy < 60 && !e; ++cy) {
        memset(ln, 0, 160);
        if (cy >= 2) {                  /* (rows 0-1: under the menu bar, tile 0) */
            wall_means(cy, 0);
            for (cx = 0; cx < 80; ++cx)
                card(ln + cx * 2, means + cx * 3);
        }
        e = put(160);
    }
    for (v = 0; v < NT && !e; ++v) {
        tile(v);
        e = put(32);
    }
    y = FClose(qh);
    if (!e)
        e = y;
    CLOCK("wall file");
    /* WALLPAPER.CFG names it */
    if (!e) {
        cd(VR_SYSDIR, 1);
        cd(".SYSTEM", 1);
        strcpy(kbuf, WALL_CFG);
        memset(ln, 0, WALL_CFGLEN);
        qh = FOpen(kbuf, 'r');
        if (qh >= 2 && qh <= 9) {
            FRead(qh, ln, WALL_CFGLEN);
            FClose(qh);
        }
        if (ln[0] != 'W' || ln[1] != 'P' || ln[2] != 1)
            memset(ln, 0, WALL_CFGLEN);
        ln[0] = 'W';
        ln[1] = 'P';
        ln[2] = 1;
        ln[WALL_KIND] = WALL_PICTURE;
        memset(ln + WALL_NAME, 0, WALL_NAMELEN + WALL_DIRLEN);
        strcpy((char *)ln + WALL_NAME, (char *)wname);
        strcpy((char *)ln + WALL_DIR, VR_WALLDIR);
        qh = FOpen(kbuf, 'w');
        e = qh < 2 || qh > 9;
        if (!e) {
            e = put(WALL_CFGLEN);
            y = FClose(qh);
            if (!e)
                e = y;
        }
    }
    if (curDirName[0])                  /* (back to the pictures' folder) */
        ChDir(curDirName);
    else {
        strcpy(kbuf, "/");
        ChDir(kbuf);
    }
#ifdef PICS_TEST
    if (!e) {
        strcpy(kbuf, "PICS WALLPAPER ");
        strcat(kbuf, (char *)wname);
        LogText(kbuf);
    }
#endif
    return e;
}
