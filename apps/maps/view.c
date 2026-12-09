/* Veranda Maps (DECISIONS V441, V442): the view, in main RAM.

   The map is the canvas's rows 16-215 (MAP_Y0, MAP_H); the world at zoom
   z is 256 << z pixels each way (Web Mercator, OpenStreetMap's tiles of
   256 x 256), the view's top left at world pixel (vx, vy). The tiles it
   shows (at most 3 x 2) are the live ones (lv): each is drawn from its
   file in the cache (/VERANDA/.SYSTEM/MAPS, the tile's colours and its
   rows of indices, PackBits) through its LUT, made the first time it is
   drawn: each colour it uses gets a palette entry of the map's (21-255)
   with the same colour when one has it, else a free one (its colour set),
   else the nearest one in use (the palette's cells, refs and colours in
   bank gbank). An entry is free again when no live tile uses it.

   Panning moves the canvas's bytes (io.s's vshift) and draws only what
   comes into view; zooming draws all again. A tile not in the cache yet
   shows the ground (entry 16) until net.c has fetched it (tile_done).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "maps.h"

unsigned char z = 12, maxz = 19;
unsigned long cx, cy;
long vx, vy;
struct live lv[NLIVE];
unsigned char nlive;
unsigned char row[256];
unsigned char lut[256];
unsigned char pkb[264];
unsigned int tpal[256];
unsigned char tused[32];
unsigned char pan_fill;                 /* (a drag) what comes into view gets the ground */
static unsigned char hdr[32];

#define CELL ((unsigned char *)0xA000)
#define GREF ((unsigned char *)0xB000)
#define GCOL ((unsigned int *)0xB100)
#define LUTS ((unsigned char *)0xA000)
#define GUSE ((unsigned char *)0xB000)

static const unsigned char bit[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };

/*---------------------------------------------------------------- the cache's names */
static const char srvch[NSRV] = { 'o', 't', 'c' };
void __fastcall__ tname(unsigned char tz, unsigned long tx, unsigned long ty)
{
    char *p = kbuf;
    *p++ = srvch[srv];
    p = dec(p, tz);
    *p++ = '-';
    p = dec(p, tx);
    *p++ = '-';
    p = dec(p, ty);
    strcpy(p, ".vmt");
}

/*---------------------------------------------------------------- the palette */
static unsigned char gu[32];            /* the live tile's entries in use (its refs) */

static void vpal(unsigned char e, unsigned int c)
{
    unsigned int a = 0xFA00 + (e << 1);
    *(volatile unsigned char *)0x9F25 = 0;
    *(volatile unsigned char *)0x9F20 = (unsigned char)a;
    *(volatile unsigned char *)0x9F21 = a >> 8;
    *(volatile unsigned char *)0x9F22 = 0x11;
    *(volatile unsigned char *)0x9F23 = (unsigned char)c;
    *(volatile unsigned char *)0x9F23 = c >> 8;
}

/* (gbank mapped) colour c's entry, its ref taken for gu */
static unsigned char __fastcall__ gal(unsigned int c)
{
    static unsigned char e, best, dr, dg, db;
    static unsigned int d, bd, k;
    e = CELL[c];
    if (!e) {
        for (e = G_FIRST; e && GREF[e]; ++e)
            ;
        if (e) {
            CELL[c] = e;
            GCOL[e] = c;
            vpal(e, c);
        } else {
            /* (the palette full) the nearest entry, 3 R, 4 G, 2 B */
            bd = 0xFFFF;
            best = G_FIRST;
            e = G_FIRST;
            do {
                k = GCOL[e];
                dr = (unsigned char)(k >> 8) - (unsigned char)(c >> 8);
                if (dr & 0x80)
                    dr = -dr;
                dg = ((unsigned char)k >> 4) - ((unsigned char)c >> 4);
                if (dg & 0x80)
                    dg = -dg;
                db = ((unsigned char)k & 15) - ((unsigned char)c & 15);
                if (db & 0x80)
                    db = -db;
                d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
                if (d < bd) {
                    bd = d;
                    best = e;
                }
            } while (++e);
            e = best;
        }
    }
    if (!(gu[e >> 3] & bit[e & 7])) {
        gu[e >> 3] |= bit[e & 7];
        ++GREF[e];
    }
    return e;
}

/* live tile i's LUT from tpal and tused: made (its entries taken) or
   read back */
static void lut_get(unsigned char i)
{
    unsigned char b = RAMBANK, k;
    if (lv[i].lut) {
        RAMBANK = lbank;
        memcpy(lut, LUTS + (i << 8), 256);
        RAMBANK = b;
        return;
    }
    memset(gu, 0, 32);
    memset(lut, C_GROUND, 256);
    RAMBANK = gbank;
    k = 0;
    do {
        if (tused[k >> 3] & bit[k & 7])
            lut[k] = gal(tpal[k] & 0xFFF);
    } while (++k);
    RAMBANK = lbank;
    memcpy(LUTS + (i << 8), lut, 256);
    memcpy(GUSE + (i << 5), gu, 32);
    RAMBANK = b;
    lv[i].lut = 1;
#ifdef MAPS_TEST
    {
        char *p;
        strcpy(tmp, "MAPS LUT ");
        p = dec(tmp + 9, z);
        *p++ = ' ';
        p = dec(p, lv[i].tx);
        *p++ = ' ';
        p = dec(p, lv[i].ty);
        *p++ = ' ';
        dec(p, srv);
        mt_log(tmp);
    }
#endif
}

/* live tile i's entries given back */
void __fastcall__ lut_free(unsigned char i)
{
    unsigned char b = RAMBANK, e;
    if (!lv[i].lut)
        return;
    lv[i].lut = 0;
    RAMBANK = lbank;
    memcpy(gu, GUSE + (i << 5), 32);
    RAMBANK = gbank;
    e = 0;
    do {
        if ((gu[e >> 3] & bit[e & 7]) && !--GREF[e] && CELL[GCOL[e]] == e)
            CELL[GCOL[e]] = 0;
    } while (++e);
    RAMBANK = b;
}

void pal_reset(void)
{
    unsigned char b = RAMBANK;
    vpal(C_GROUND, 0xEED);              /* (the ground: OpenStreetMap's land, nearly) */
    RAMBANK = gbank;
    memset(CELL, 0, 0x1000);
    memset(GREF, 0, 256);
    RAMBANK = b;
    TLOG("MAPS PALRESET");
}

/* (after Alt+Tab: vr_canvas_back) the map's entries in VERA again */
void pal_again(void)
{
    unsigned char b = RAMBANK, e = G_FIRST;
    vpal(C_GROUND, 0xEED);
    RAMBANK = gbank;
    do
        if (GREF[e])
            vpal(e, GCOL[e]);
    while (++e);
    RAMBANK = b;
}

void __fastcall__ live_drop(unsigned char i)
{
#ifdef MAPS_TEST
    char *p;
    if (lv[i].lut) {
        strcpy(tmp, "MAPS DROP ");
        p = dec(tmp + 10, z);
        *p++ = ' ';
        p = dec(p, lv[i].tx);
        *p++ = ' ';
        dec(p, lv[i].ty);
        mt_log(tmp);
    }
#endif
    lut_free(i);
    lv[i].st = T_EMPTY;
}

void live_reset(void)
{
    unsigned char i;
    for (i = 0; i < NLIVE; ++i)
        live_drop(i);
    pal_reset();
}

/*---------------------------------------------------------------- the view's tiles */
static unsigned long tx0, ty0, tx1, ty1;

void view_set(void)
{
    unsigned long w = 256UL << z;
    unsigned long tx, ty;
    unsigned char i, f;
    vx = (long)cx - MAP_W / 2;
    vy = (long)cy - MAP_H / 2;
    if (vx < 0)
        vx = 0;
    if (vy < 0)
        vy = 0;
    if ((unsigned long)vx > w - MAP_W)
        vx = w - MAP_W;
    if ((unsigned long)vy > w - MAP_H)
        vy = w - MAP_H;
    cx = vx + MAP_W / 2;
    cy = vy + MAP_H / 2;
    tx0 = (unsigned long)vx >> 8;
    ty0 = (unsigned long)vy >> 8;
    tx1 = ((unsigned long)vx + MAP_W - 1) >> 8;
    ty1 = ((unsigned long)vy + MAP_H - 1) >> 8;
    for (i = 0; i < NLIVE; ++i)
        if (lv[i].st != T_EMPTY && (lv[i].tx < tx0 || lv[i].tx > tx1 || lv[i].ty < ty0 || lv[i].ty > ty1))
            live_drop(i);
    for (ty = ty0; ty <= ty1; ++ty)
        for (tx = tx0; tx <= tx1; ++tx) {
            f = NLIVE;
            for (i = 0; i < NLIVE; ++i) {
                if (lv[i].st != T_EMPTY && lv[i].tx == tx && lv[i].ty == ty)
                    break;
                if (lv[i].st == T_EMPTY && f == NLIVE)
                    f = i;
            }
            if (i == NLIVE && f != NLIVE) {
                lv[f].st = T_DRAWN;         /* (tried in the cache when drawn) */
                lv[f].lut = 0;
                lv[f].tx = tx;
                lv[f].ty = ty;
            }
        }
}

/* the ground over the map's screen rectangle */
void ground(int x, int y, int w, int h)
{
    vr[0] = (unsigned char)x;
    vr[1] = x >> 8;
    vr[2] = (unsigned char)y;
    vr[3] = (unsigned char)w;
    vr[4] = w >> 8;
    vr[5] = (unsigned char)h;
    vr[6] = C_GROUND;
    vfill();
}

/* live tile i's part x0..x1, y0..y1 (its own pixels) from its file: 1,
   or 0 when the cache has none (then its state T_NEED) */
unsigned char __fastcall__ tile_draw(unsigned char i, int x0, int y0, int x1, int y1)
{
    static unsigned char fh;
    static unsigned int r;
    static long sx, a;
    static unsigned int age;
    tname(z, lv[i].tx, lv[i].ty);
    fh = kopen(kbuf, 'r');
    if (!fh) {
        lv[i].st = T_NEED;
        return 0;
    }
    if (FRead(fh, hdr, 32) != 32 || hdr[0] != 'V' || hdr[1] != 'M' || hdr[2] != 'T' || FRead(fh, tpal, 512) != 512
        || FRead(fh, tused, 32) != 32) {
        FClose(fh);
        lv[i].st = T_NEED;
        return 0;
    }
    /* (V444) older than the days kept: shown, and fetched again */
    age = daynum() - (hdr[14] | hdr[15] << 8);
    if (lv[i].st == T_DRAWN && age > keepdays && age < 0x8000)
        lv[i].st = T_STALE;
    lut_get(i);
    sx = (long)(lv[i].tx << 8) - vx;
    a = 0x2800L + ((long)(lv[i].ty << 8) - vy + MAP_Y0 + y0) * 320 + sx + x0;
    ufh = fh;
    ui = un = 0;
    vn = (unsigned char)(x1 - x0);
    for (r = 0; r < (unsigned int)y1; ++r) {
        if (!unpack())
            break;
        if (r >= (unsigned int)y0) {
            va[0] = (unsigned char)a;
            va[1] = (unsigned char)(a >> 8);
            va[2] = (unsigned char)(a >> 16);
            vblit(row + x0);
            a += 320;
        }
    }
    FClose(fh);
    return 1;
}

/* the screen's rectangle x, y (map rows from 0), w x h drawn again */
void __fastcall__ view_draw(int x, int y, int w, int h)
{
    static unsigned char i;
    static long sx, sy;
    static int ax, ay, bx, by;
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > MAP_W)
        w = MAP_W - x;
    if (y + h > MAP_H)
        h = MAP_H - y;
    if (w <= 0 || h <= 0)
        return;
    for (i = 0; i < NLIVE; ++i) {
        if (lv[i].st == T_EMPTY)
            continue;
        sx = (long)(lv[i].tx << 8) - vx;
        sy = (long)(lv[i].ty << 8) - vy;
        ax = sx > x ? (int)sx : x;
        ay = sy > y ? (int)sy : y;
        bx = sx + 256 < x + w ? (int)(sx + 256) : x + w;
        by = sy + 256 < y + h ? (int)(sy + 256) : y + h;
        if (ax >= bx || ay >= by)
            continue;
        if (lv[i].st == T_NEED || lv[i].st == T_FAIL
            || !tile_draw(i, ax - (int)sx, ay - (int)sy, bx - (int)sx, by - (int)sy))
            ground(ax, ay + MAP_Y0, bx - ax, by - ay);
    }
}

void view_all(void)
{
    view_set();
    view_draw(0, 0, MAP_W, MAP_H);
}

