/* Veranda PDF on the PC (tests; DECISIONS V556, V588): the same parser,
   fonts, CMaps, filters and lexer as the X16's (walk.c, doc.c, obj.c,
   font.c, cmap.c, filt.c, lex.c; vrcsnear.c, the SDK's cs_near), the
   platform's part here (the file through stdio, the RAM banks' tables
   and the area as arrays, inflate with zlib), so that tools/gate_pdf.sh
   compares the X16's text with this one's, page by page.

     cc -DPDF_HOST -o pdfhost host.c walk.c doc.c obj.c font.c cmap.c filt.c lex.c vrcsnear.c -lz
     pdfhost <file.pdf>     each page's text, UTF-8, after a line
                            "=== page n of m"; or "ERROR n" (d_err)

   MIT licence (see LICENSE). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "pdf.h"

static FILE *fp;
u8 rbuf[256];
u16 rpos, rlen;
u32 rat, fsize;

/* the area (V581) */
static u8 area[SCSIZE];
u8 rsrc;
static u16 rsat, rslen;

int rd_fill(void)
{
    rat += rlen;
    rpos = 0;
    if (rsrc) {
        rlen = 0;
        if (rat < rslen) {
            rlen = rslen - rat > 256 ? 256 : rslen - rat;
            memcpy(rbuf, area + rsat + rat, rlen);
        }
    } else {
        if (rat >= 0xFFFFFF00UL)
            return -1;
        rlen = fread(rbuf, 1, sizeof rbuf, fp);
    }
    if (!rlen)
        return -1;
    return rbuf[rpos++];
}

void rd_area(u16 a, u16 n)
{
    rsrc = 1;
    rsat = a;
    rslen = n;
    rat = 0;
    rpos = rlen = 0;
}

void rd_file(void)
{
    if (rsrc) {
        rsrc = 0;
        rat = 0xFFFFFF00UL;
        rpos = rlen = 0;
    }
}

void sc_write(u16 a, const u8 *b, u16 n)
{
    if ((u32)a + n > SCSIZE) {
        fprintf(stderr, "pdfhost: the area overflows\n");
        exit(3);
    }
    memcpy(area + a, b, n);
}

void rd_seek(u32 off)
{
    if (off >= rat && off <= rat + rlen) {
        rpos = off - rat;
        return;
    }
    if (rsrc) {
        rat = off;
        rpos = rlen = 0;
        return;
    }
    fseek(fp, off, SEEK_SET);
    rat = off;
    rpos = rlen = 0;
}

static u32 ot[MAXOBJ + 1];
void ot_set(u16 n, u32 off) { ot[n] = off; }
u32 ot_get(u16 n) { return ot[n]; }
void ot_clear(void) { memset(ot, 0, sizeof ot); }
static u16 pl[2][MAXPAGES + 1];
void pl_set(u8 l, u16 i, u16 v) { pl[l][i] = v; }
u16 pl_get(u8 l, u16 i) { return pl[l][i]; }
static u8 fmaps[NFC][512];
void fm_put(u8 slot) { memcpy(fmaps[slot], fmap, 256); memcpy(fmaps[slot] + 256, fwid, 256); }
void fm_get(u8 slot) { cfp = fmaps[slot]; cfb = 0xFF; }
void font_load_x(u8 slot) { font_load(slot); }
void repair(void);
void repair_x(void) { repair(); }
void busy(void) { }
u8 sc_load(u16 obj, u32 base);
u8 font_find(const char *nm);
u8 xo_find(const char *nm);
struct fnt cfnt;
u8 font_find_x(const char *nm) { return font_find(nm); }
u8 xo_find_x(const char *nm) { return xo_find(nm); }
u8 objstm_open(u16 n, u16 stm);
void cmap(u8 i);
u8 objstm_x(u16 n, u16 stm) { return objstm_open(n, stm); }
u8 sc_load_x(u16 obj, u32 base) { return sc_load(obj, base); }
void cmap_x(u8 i) { cmap(i); }
u8 dbank, bOv11, bOv12, bOv13;
u8 door(u8 (*f)(void)) { return f(); }

/* the Type0 fonts' tables (V584) */
static u8 cts[NCT][2048];
u16 ctn[NCT], ctobj[NCT];
u8 ctdw[NCT];
void ct_put(u8 k, const u8 *t) { memcpy(cts[k], t, 2048); }
void ct_get(u8 k) { cfp = cts[k]; cfb = 0xFF; }

static u8 page[PAGEMAX + 16];
u16 px_len;
void px_put(u8 c) { page[px_len++] = c; }
void px_putn(const u8 *s, u8 n) { memcpy(page + px_len, s, n); px_len += n; }
u8 px_last(void) { return px_len ? page[px_len - 1] : 0; }
void px_back(void) { if (px_len) --px_len; }

static const unsigned short l10[96] = {
    0x00A0, 0x0104, 0x0105, 0x0141, 0x20AC, 0x201E, 0x0160, 0x00A7, 0x0161, 0x00A9, 0x0218, 0x00AB, 0x0179,
    0x00AD, 0x017A, 0x017B, 0x00B0, 0x00B1, 0x010C, 0x0142, 0x017D, 0x201D, 0x00B6, 0x00B7, 0x017E, 0x010D,
    0x0219, 0x00BB, 0x0152, 0x0153, 0x0178, 0x017C, 0x00C0, 0x00C1, 0x00C2, 0x0102, 0x00C4, 0x0106, 0x00C6,
    0x00C7, 0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF, 0x0110, 0x0143, 0x00D2, 0x00D3,
    0x00D4, 0x0150, 0x00D6, 0x015A, 0x0170, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x0118, 0x021A, 0x00DF, 0x00E0,
    0x00E1, 0x00E2, 0x0103, 0x00E4, 0x0107, 0x00E6, 0x00E7, 0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED,
    0x00EE, 0x00EF, 0x0111, 0x0144, 0x00F2, 0x00F3, 0x00F4, 0x0151, 0x00F6, 0x015B, 0x0171, 0x00F9, 0x00FA,
    0x00FB, 0x00FC, 0x0119, 0x021B, 0x00FF };
/* (0xF8: u with a double acute, U+0171) */

unsigned char cs_byte(unsigned int u)
{
    int i;
    if (u < 0x80)
        return u;
    for (i = 0; i < 96; ++i)
        if (l10[i] == u)
            return 0xA0 + i;
    return 0;
}


/* the streams: filt.c's rs_run, as on the X16; inflate by zlib (raw:
   the two header bytes skipped as on the X16) */
u8 sbuf[256];
void (*sink)(const u8 *b, u16 n) = lex_feed;
u8 rs_run(u32 off, u32 len);
void emit(const u8 *b, u16 n);
u8 run_stream(u32 off, u32 len) { return rs_run(off, len); }

void f_seek(u32 off)
{
    fseek(fp, off, SEEK_SET);
}

u16 f_read(void *d, u16 n, u32 at)
{
    if (at >= fsize)
        return 0;
    if (fsize - at < n)
        n = fsize - at;
    return fread(d, 1, n, fp);
}

static z_stream z;
static u8 zon;
void z_begin(u32 zsize)
{
    (void)zsize;
    if (zon)
        inflateEnd(&z);
    memset(&z, 0, sizeof z);
    inflateInit2(&z, -15);
    zon = 1;
}

u8 z_step(const u8 *b, u16 n)
{
    static u8 out[256];
    int r;
    z.next_in = (u8 *)b;
    z.avail_in = n;
    do {
        z.next_out = out;
        z.avail_out = sizeof out;
        r = inflate(&z, Z_NO_FLUSH);
        if (sizeof out - z.avail_out)
            emit(out, sizeof out - z.avail_out);
        if (r == Z_STREAM_END)
            return 2;
        if (r != Z_OK && r != Z_BUF_ERROR)
            return 3;
    } while ((z.avail_in || !z.avail_out) && !lx_stop);
    return 0;
}

static void utf8(u8 c)
{
    unsigned int u = c < 0xA0 ? c : l10[c - 0xA0];
    if (u < 0x80)
        putchar(u);
    else if (u < 0x800) {
        putchar(0xC0 | u >> 6);
        putchar(0x80 | (u & 63));
    } else {
        putchar(0xE0 | u >> 12);
        putchar(0x80 | (u >> 6 & 63));
        putchar(0x80 | (u & 63));
    }
}

/* the contents (outl.c, V593): its lines and pages */
static u8 oltext[8192];
static u16 olpg[256];
void ol_out(const u8 *s, u8 n, u16 at) { memcpy(oltext + at, s, n); }
void ol_pg(u8 i, u16 pg) { olpg[i] = pg; }
u8 ol_build(void);
extern u16 ol_len;

int main(int argc, char **argv)
{
    u16 k, i;
    u8 e, toc = 0, raw = 0;
    while (argc > 2 && argv[1][0] == '-') {
        if (!strcmp(argv[1], "-t"))
            toc = 1;                    /* the contents: its lines (UTF-8), then its pages */
        else if (!strcmp(argv[1], "-T"))
            toc = raw = 1;              /* the same in the set's bytes (the X16 test's TOC.TXT) */
        ++argv;
        --argc;
    }
    if (argc < 2 || !(fp = fopen(argv[1], "rb"))) {
        fprintf(stderr, "usage: pdfhost [-t | -T] <file.pdf>\n");
        return 2;
    }
    fseek(fp, 0, SEEK_END);
    fsize = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    rat = 0;
    rpos = rlen = 0;
    e = doc_open();
    if (e) {
        printf("ERROR %d\n", e);
        return 0;
    }
    if (toc) {
        e = ol_build();
        for (i = 0; i < ol_len; ++i)
            if (raw)
                putchar(oltext[i]);
            else
                utf8(oltext[i]);
        printf("PAGES");
        for (k = 0; k < e; ++k)
            printf(" %d", olpg[k] == 0xFFFF ? 0 : olpg[k] + 1);
        printf("\n");
        return 0;
    }
    for (k = 0; k < npages; ++k) {
        px_len = 0;
        page_text(k);
        printf("=== page %u of %u\n", k + 1, npages);
        for (i = 0; i < px_len; ++i)
            utf8(page[i]);
    }
    return 0;
}
