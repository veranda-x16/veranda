/* Veranda Maps (DECISIONS V443): a fetched tile into the cache's file,
   in main RAM (it maps bank tbank).

   The tile's file (.vmt, "VMT" 1): 32 bytes (the mark, the zoom, the
   server's letter, x and y, the day it came, the colours, its source),
   the tile's 256 colours ($0RGB words: index to colour), the indices its
   pixels use (32 bytes, a bit each), then its 256 rows of 256 indices,
   each PackBits. Written as TILE.TMP and renamed when whole.

   From the modem (AT+VPIC's T4 reply, V410; 1.1's form 2, V470): each
   tile row's 32 tiles (1,024 bytes) come into bank tbank ($A400), then
   become 8 rows of indices: a pixel's index is its palette's number times
   16 and its entry (1-15), its palette the reply's for that tile (form 2:
   the table at $A000; 1.0: 0). From the X16's decoder: sink.s's rows.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "maps.h"

#define TPALS ((unsigned char *)0xA000)  /* (tbank) each tile's palette, 1,024 */
#define TROW  ((unsigned char *)0xA400)  /* (tbank) a tile row's bytes, 1,024 */
#define TOUT  ((unsigned char *)0xA800)  /* (tbank) its 8 rows of indices, 2,048 */

unsigned char cfo;                      /* TILE.TMP */
unsigned int cfill;                     /* the tile row's bytes so far */
unsigned char ctrow;                    /* the tile rows done */
unsigned char cform2;
unsigned long cadded;                   /* (V444) bytes written to the cache since its last look */
static unsigned char hd[32];
static const unsigned char bit[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };
static const char tmpname[] = "TILE.TMP";

#ifdef MAPS_TEST
/* a test's line: s and a number */
void __fastcall__ tnum(const char *s, unsigned long v)
{
    char *p;
    strcpy(kb2, s);
    p = kb2 + strlen(kb2);
    *p++ = ' ';
    dec(p, v);
    mt_log(kb2);
}
#endif

/* TILE.TMP started: its header's room (written at the end): 1 ok */
unsigned char conv_open(void)
{
    cfo = kopen(tmpname, 'w');
    if (!cfo)
        return 0;
    memset(tused, 0, 32);
    memset(hd, 0, 32);
    FWrite(cfo, hd, 32);
    FWrite(cfo, tpal, 512);
    FWrite(cfo, tused, 32);
    cfill = 0;
    ctrow = 0;
    return 1;
}

/* row's indices into the file */
void prow(void)
{
    unsigned char i = 0;
    unsigned int n;
    do
        tused[row[i] >> 3] |= bit[row[i] & 7];
    while (++i);
    n = pack();
    FWrite(cfo, pkb, n);
    cadded += n;
}

/* (tbank mapped) TROW's tile row into 8 rows, each to the file */
static void t4_rows(void)
{
    static unsigned char t, y, b, p, *s, *d;
    for (t = 0; t < 32; ++t) {
        p = cform2 ? TPALS[(ctrow << 5) + t] << 4 : 0;
        s = TROW + (t << 5);
        d = TOUT + (t << 3);
        for (y = 0; y < 8; ++y) {
            b = s[0];
            d[0] = p | b >> 4;
            d[1] = p | (b & 15);
            b = s[1];
            d[2] = p | b >> 4;
            d[3] = p | (b & 15);
            b = s[2];
            d[4] = p | b >> 4;
            d[5] = p | (b & 15);
            b = s[3];
            d[6] = p | b >> 4;
            d[7] = p | (b & 15);
            s += 4;
            d += 256;
        }
    }
}

/* n bytes of the reply's tiles (main RAM) */
void __fastcall__ conv_tiles(const unsigned char *b, unsigned int n)
{
    static unsigned int k;
    static unsigned char y, kb;
    while (n) {
        k = 1024 - cfill;
        if (k > n)
            k = n;
        kb = RAMBANK;
        RAMBANK = tbank;
        memcpy(TROW + cfill, b, k);
        RAMBANK = kb;
        b += k;
        n -= k;
        cfill += k;
        if (cfill == 1024) {
            cfill = 0;
            RAMBANK = tbank;
            t4_rows();
            RAMBANK = kb;
            for (y = 0; y < 8; ++y) {
                RAMBANK = tbank;
                memcpy(row, TOUT + (y << 8), 256);
                RAMBANK = kb;
                prow();
            }
            ++ctrow;
        }
    }
}

/* n bytes of form 2's tile palettes (from offset o) */
void __fastcall__ conv_tpals(const unsigned char *b, unsigned int o, unsigned int n)
{
    unsigned char kb = RAMBANK;
    RAMBANK = tbank;
    memcpy(TPALS + o, b, n);
    RAMBANK = kb;
}

/* the file's end: its header (src 0 the X16's, 1 VPIC 1.0, 2 VPIC 1.1),
   renamed to the tile's name: 1 ok */
unsigned char conv_close(unsigned char tz, unsigned long tx, unsigned long ty, unsigned char src, unsigned char ok)
{
    unsigned int d;
    if (!cfo)
        return 0;
    if (ok) {
        hd[0] = 'V';
        hd[1] = 'M';
        hd[2] = 'T';
        hd[3] = 1;
        hd[4] = tz;
        hd[5] = srv;
        memcpy(hd + 6, &tx, 4);
        memcpy(hd + 10, &ty, 4);
        d = daynum();
        hd[14] = (unsigned char)d;
        hd[15] = d >> 8;
        hd[18] = src;
        FSeek(cfo, 0, 0);
        FWrite(cfo, hd, 32);
        FWrite(cfo, tpal, 512);
        FWrite(cfo, tused, 32);
    }
    FClose(cfo);
    cfo = 0;
    if (!ok) {
        FDelete((void *)tmpname);
        return 0;
    }
    tname(tz, tx, ty);
    FDelete(kbuf);
    strcpy(kb2, tmpname);
    FRename(kb2, kbuf);
#ifdef MAPS_TEST
    {
        char *p;
        strcpy(kb2, "MAPS GOT ");
        p = dec(kb2 + 9, tz);
        *p++ = ' ';
        p = dec(p, tx);
        *p++ = ' ';
        p = dec(p, ty);
        *p++ = ' ';
        p = dec(p, src);
        *p++ = ' ';
        dec(p, srv);
        mt_log(kb2);
    }
#endif
    return 1;
}
