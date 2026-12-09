/* Veranda Web: pictures in pages, drawn (overlay 16 with png.c and
   pngcore.s; stage W4, DECISIONS V391, V394). draw.c's walk hands a
   picture's row (RT_IMG) and a caption made (RT_I, m 1) here through main
   RAM's pdraw; pic.c (overlay 12) the full view and a picture's kind and
   size. The pictures' table is crcbank's (pic.c's), a copy of an entry
   read here.

   A picture shown: its map entries (its tiles, its palette row) over its
   card rows in the clip. Else its placeholder, centred in the reader's
   column: its footprint (its own tw x th cards once its size is known,
   else 24 cards across by its row's height) on CHROME, a frame, a hatch
   ((x + the page's pixel row) % 6 == 0: it moves with the page), and,
   when it is 4 card rows or more and 18 cards across or more, a band 20
   pixels high in its middle with the picture symbol and two lines in the
   system font: what it is ("JPEG, 210 x 60", "Picture", "2.3 of 2.4 KB")
   and what happens ("Loading picture...", "Click to show it", ...). A
   caption made: the picture's kind and size, or "Picture", centred.
   tests/web_look.py's pictures are the same.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <theme.h>
#include "web.h"
#pragma code-name ("OVERLAY16")
#pragma rodata-name ("OVL16RO")
#pragma bss-name ("OVL16BSS")

#define VCTRL  (*(volatile unsigned char *)0x9F25)
#define VAL    (*(volatile unsigned char *)0x9F20)
#define VAM    (*(volatile unsigned char *)0x9F21)
#define VAH    (*(volatile unsigned char *)0x9F22)
#define VD0    (*(volatile unsigned char *)0x9F23)
#define VD1    (*(volatile unsigned char *)0x9F24)

extern unsigned char crcbank, bOv16;

static struct pic P;
unsigned int ppal[16];                  /* (pixsink.h's: png.c's, beside it here) */

static void __fastcall__ pget(unsigned char i)
{
    BankCopy((void *)(CB_PIC + i * sizeof P), &P, sizeof P, crcbank, bOv16);
}

/* its footprint across: the size known, or 24 cards */
static unsigned char fw(void)
{
    return P.sz ? P.tw : 24;
}

static unsigned char __fastcall__ find_row(unsigned int r)
{
    unsigned char i;
    for (i = 0; i < pnp; ++i) {
        pget(i);
        if (P.row == r)
            return i;
    }
    return 0xFF;
}

static unsigned char __fastcall__ find_link(unsigned int l)
{
    unsigned char i;
    for (i = 0; i < pnp; ++i) {
        pget(i);
        if (P.link == l)
            return i;
    }
    return 0xFF;
}

/*---------------------------------------------------------------- drawing */
static void __fastcall__ papers(unsigned char cx, unsigned char n, unsigned int cy, unsigned char h, unsigned char c)
{
    tkp.x = cx;
    tkp.n = n;
    tkp.y = cy;
    tkp.y1 = cy + h;
    tkp.c = c;
    tk(TK_MAP);
}

static void __fastcall__ hl(unsigned int x0, unsigned int x1, unsigned int y)
{
    tkp.x = x0;
    tkp.x1 = x1;
    tkp.y = y;
    tkp.f = 0;
    tk(TK_HLINE);
}

static void __fastcall__ vl(unsigned int x, unsigned int y0, unsigned int y1)
{
    tkp.x = tkp.x1 = x;
    tkp.y = y0;
    tkp.y1 = y1;
    tkp.f = 0;
    tk(TK_FILL);
}

/* line's letters in the system font at x, y; its width (meas: not drawn) */
static unsigned int __fastcall__ stext(unsigned int x, unsigned int y, unsigned char meas)
{
    tkp.x = x;
    tkp.y = y;
    tkp.s = (unsigned char *)line;
    tkp.n = strlen(line);
    tkp.f = meas ? TF_SYS | TF_MEAS : TF_SYS;
    tk(TK_TEXT);
    return tkp.x - x;
}

static const char *const kname[5] = { "Picture", "GIF", "JPEG", "PNG", "BMP" };

/* "2.3": n bytes in KB to a tenth, after line's text at p */
static void __fastcall__ kb(char *p, unsigned long n)
{
    n = (n * 10 + 512) >> 10;
    p = unum(p + strlen(p), n / 10);
    *p++ = '.';
    *p++ = '0' + (unsigned char)(n % 10);
    *p = 0;
}

/* its kind and size into line: "JPEG, 210 x 60" */
static void ksize(void)
{
    strcpy(line, kname[P.kind]);
    strcat(line, ", ");
    unum(line + strlen(line), P.w);
    strcat(line, " x ");
    unum(line + strlen(line), P.h);
}

/* the placeholder's two lines: line and line + 100 */
static void texts(void)
{
    const char *b;
    line[0] = 0;
    switch (P.st) {
    case PI_LOAD:
        kb(line, fout);
        if (hlen != 0xFFFFFFFFUL) {
            strcat(line, " of ");
            kb(line, hlen);
        }
        strcat(line, " KB");
        b = "Loading picture...";
        break;
    case PI_DEC:
        ksize();
        b = "Drawing picture...";
        break;
    case PI_MISS:
        strcpy(line, "Picture missing");
        b = P.why == 1 ? "Not a picture" : P.why == 2 ? "Damaged" : P.why == 3 ? "Not loaded"
            : P.why == 4 ? "Its kind is not read" : P.why == 5 ? "Over 16,384 pixels" : "Status ";   /* (4, 5: V468) */
        break;
    case PI_BIG:
        if (P.kind && P.w)
            ksize();
        else {
            strcpy(line, "Picture");
            if (P.n) {
                strcat(line, ", ");
                kb(line, P.n);
                strcat(line, " KB");
            }
        }
        b = "Click to show it";
        break;
    case PI_PROG:
        strcpy(line, P.kind == K_PNG ? "Interlaced PNG" : "Progressive JPEG");
        b = "Not shown here";
        break;
    default:
        if (P.kind && P.w)
            ksize();
        else
            strcpy(line, "Picture");
        b = P.st == PI_STOP ? "Stopped: click to load" : "Waiting...";
    }
    strcpy(line + 100, b);
    if (P.st == PI_MISS && !P.why)
        unum(line + 107, P.w);
}

/* P's placeholder (its row in RW) at screen pixel row sy, in the clip */
static void __fastcall__ holder(unsigned int sy)
{
    unsigned char w = fw(), h = RW.m, cx = 39 - (w >> 1), c, m, b, band;
    unsigned int x0 = cx << 3, x1 = ((cx + w) << 3) - 1, y1 = sy + (h << 3) - 1, mid = sy + (h << 2), y, yp, a;
    unsigned int ra = sy, rb = y1 + 1;
    if (ra < tkp.ct)
        ra = tkp.ct;
    if (rb > tkp.cb)
        rb = tkp.cb;
    if (ra >= rb)
        return;
    papers(cx, w, ra >> 3, (rb - ra) >> 3, CHROME);
    band = h >= 4 && w >= 18;
    VCTRL &= 0xFE;
    for (y = ra; y < rb; ++y) {         /* the hatch: (x + the page's pixel row) % 6 == 0; the band */
        if (y == sy || y == y1)
            continue;
        yp = y - BODYY + (v_top << 3);
        a = y * 80 + cx;
        VAL = (unsigned char)a;
        VAM = a >> 8;
        VAH = 0x10;
        m = (unsigned char)((x0 + yp) % 6);
        for (c = 0; c < w; ++c) {
            if (band && y + 10 >= mid && y < mid + 10 && c && c + 1 < w)
                b = 0;
            else {
                b = m ? 0x80 >> (6 - m) : 0x82;
                if (m == 5)
                    b |= 0x01;
                if (!c)
                    b &= 0x7F;
                if (c + 1 == w)
                    b &= 0xFE;
            }
            VD0 = b;
            m += 2;
            if (m >= 6)
                m -= 6;
        }
    }
    hl(x0, x1, sy);
    hl(x0, x1, y1);
    vl(x0, sy, y1);
    vl(x1, sy, y1);
    if (!band)
        return;
    tkp.x = x0 + 12;
    tkp.y = mid - 8;
    tkp.n = TP_PICTURE;
    tkp.f = 0;
    tk(TK_ICON);
    texts();
    stext(x0 + 32, mid - 9, 0);
    strcpy(line, line + 100);
    stext(x0 + 32, mid + 1, 0);
}

/* P's map entries from card column cx, its top at screen pixel row sy (the
   tile rows in the clip) */
static void __fastcall__ entries(unsigned char cx, unsigned int sy)
{
    unsigned char ty, tx;
    unsigned int t, a, y;
    VCTRL &= 0xFE;
    for (ty = 0; ty < P.th; ++ty) {
        y = sy + (ty << 3);
        if (y < tkp.ct || y >= tkp.cb)
            continue;
        t = ty < P.tk ? P.ta + ty * P.tw : P.tb + (ty - P.tk) * P.tw;
        a = 0xAC00 + ((y >> 3) << 8) + (cx << 1);
        if (P.npal > 1) {                 /* (V471: each tile's row from PTAB, port 1) */
            VCTRL |= 1;
            VAL = (unsigned char)t;
            VAM = (PTAB >> 8) + (t >> 8);
            VAH = 0x11;
            VCTRL &= 0xFE;
        }
        VAL = (unsigned char)a;
        VAM = a >> 8;
        VAH = 0x11;
        for (tx = 0; tx < P.tw; ++tx, ++t) {
            VD0 = (unsigned char)t;
            VD0 = ((P.prow + (P.npal > 1 ? VD1 : 0)) << 4) | (t >> 8);
        }
    }
}

/* (draw.c's walk) picture row r (in RW) at screen pixel row sy */
static void __fastcall__ draw_row(unsigned int r, unsigned int sy)
{
    struct row k;
    memcpy(&k, &RW, sizeof k);
    if (find_row(r) == 0xFF) {          /* (not in the table) */
        memset(&P, 0, sizeof P);
        if (doc_done && pnp >= PMAX) {
            P.st = PI_MISS;
            P.why = 3;
        }
    }
    memcpy(&RW, &k, sizeof k);
    if (P.st == PI_DONE && P.prow)
        entries(39 - (P.tw >> 1), sy);
    else
        holder(sy);
}

/* (draw.c's walk) a caption made (RW: its row): its kind and size, or
   "Picture", centred */
static void __fastcall__ draw_cap(unsigned int sy)
{
    unsigned int w;
    unsigned char i = 0xFF;
    doc_get(RW.off, ln, 3);
    if (ln[0] == C_IMG)
        i = find_link(ln[1] | (unsigned int)ln[2] << 8);
    if (i == 0xFF || !P.kind || !P.w)
        strcpy(line, "Picture");
    else
        ksize();
    w = stext(0, 0, 1);
    stext(COLX + ((367 - w) >> 1), sy + 4, 0);
}


/*---------------------------------------------------------------- the door */
unsigned char __fastcall__ pdraw_o(unsigned char op)
{
    switch (op) {
    case PD_ROW:
        draw_row(nv_a, d_off);
        break;
    case PD_CAP:
        draw_cap(d_off);
        break;
    case PD_KS:
        pget((unsigned char)nv_a);
        ksize();
        break;
    case PD_VIEW:                       /* (the full view: picture nv_a, 0xFFFF none yet) */
        papers(0, 78, BROW, SHOWN, CHROME);
        tkp.x = 0;
        tkp.x1 = 78;
        tkp.y = BODYY;
        tkp.y1 = BODYY + SHOWN * 8;
        tk(TK_CLEAR);
        if (nv_a != 0xFFFF) {
            pget((unsigned char)nv_a);
            entries((78 - P.tw) >> 1, BODYY + (((SHOWN - P.th) >> 1) << 3));
        }
        break;
    }
    return 0;
}
