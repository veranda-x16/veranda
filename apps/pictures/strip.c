/* Veranda Pictures (DECISIONS V458): the filmstrip, in overlay 4 (ui.c
   calls it through main.c's call4).

   F shows a strip over the picture's bottom (canvas rows 176-215, above
   the bottom bar): seven slots of 40 x 30, the folder's pictures around
   the one shown (no wrapping), the one chosen framed in the ink (Left,
   Right; Return opens it; F or Esc closes the strip, the picture drawn
   again from the store). A thumbnail is the picture at the largest size
   that fits 40 x 30 (twice its size when that fits, as the screen's own
   fit), in the picture's palette (its map: no dithering):

     a quick copy  when the picture has one (its key the listing's): its
                   canvas, the nearest pixel, each entry by its own
                   palette's colour through this picture's map (a second
                   or so: no decoding)
     decoded       else by its decoder at that size (a JPEG at 1/8, its DC
                   alone; the others made smaller as they come) into the
                   histogram's bank, then through the map onto the canvas
                   (pics.s's dither_run, none)

   They come one at a time between keys (ui.c's poll; a key stops the one
   being decoded: it is tried again); the test build makes them all at
   once. A PNG's decode uses the canvas as its window: the picture above
   the strip is drawn again after it (its rows: the diffusion is the same
   down to them).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "picconf.h"
#include "pixsink.h"
#include "pictures.h"
#include <vrcanvas.h>
#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")
#pragma data-name ("OVL4DATA")
#pragma bss-name ("OVL4BSS")

extern unsigned char thumbing, st_first, st_sel, st_todo, amap[256];
extern unsigned char pq_addr[3];
void __fastcall__ dither_top(unsigned char n);  /* (main.c) */
unsigned char decode(void);

#define SY      176                     /* the strip's rows: 176-215 */
#define TY      181                     /* the slots' */
#define SX(k)   (6 + (k) * 44)

/* the shown picture's numbers, kept round a thumbnail's decode */
static struct {
    unsigned int pw, ph, pow_, poh, dw, dh, pc_x, pc_y, pc_w, pc_h, pc_y1, dtime, pq_w;
    unsigned char pdepth, pctype, pmode, porient, pc_on, kind, have, pint, jprog, jsamp, nframes, pq_h;
    unsigned char pq_addr[3];
    unsigned long fsize;
    char cur[64];
    unsigned char cmeta[10];
} keep;
static char exk[72];
static unsigned char tw, th, top_bad;

static void save(void)
{
    keep.pw = pw; keep.ph = ph; keep.pow_ = pow_; keep.poh = poh; keep.dw = dw; keep.dh = dh;
    keep.pc_x = pc_x; keep.pc_y = pc_y; keep.pc_w = pc_w; keep.pc_h = pc_h; keep.pc_y1 = pc_y1;
    keep.dtime = dtime; keep.pq_w = pq_w; keep.pq_h = pq_h;
    keep.pdepth = pdepth; keep.pctype = pctype; keep.pmode = pmode; keep.porient = porient; keep.pc_on = pc_on;
    keep.kind = kind; keep.have = have; keep.pint = pint; keep.jprog = jprog; keep.jsamp = jsamp;
    keep.nframes = nframes; keep.fsize = fsize;
    memcpy(keep.pq_addr, pq_addr, 3);
    strcpy(keep.cur, cur);
    memcpy(keep.cmeta, cmeta, 10);
    BankCopy(jmake, exk, 24, ov5bank, ov4bank);         /* ovl-ok: EXIF's strings, overlay 5's */
    BankCopy(jmodel, exk + 24, 24, ov5bank, ov4bank);   /* ovl-ok */
    BankCopy(jdate, exk + 48, 24, ov5bank, ov4bank);    /* ovl-ok */
}

static void back(void)
{
    unsigned int i;
    pw = keep.pw; ph = keep.ph; pow_ = keep.pow_; poh = keep.poh; dw = keep.dw; dh = keep.dh;
    pc_x = keep.pc_x; pc_y = keep.pc_y; pc_w = keep.pc_w; pc_h = keep.pc_h; pc_y1 = keep.pc_y1;
    dtime = keep.dtime; pq_w = keep.pq_w; pq_h = keep.pq_h;
    pdepth = keep.pdepth; pctype = keep.pctype; pmode = keep.pmode; porient = keep.porient; pc_on = keep.pc_on;
    kind = keep.kind; have = keep.have; pint = keep.pint; jprog = keep.jprog; jsamp = keep.jsamp;
    nframes = keep.nframes; fsize = keep.fsize;
    memcpy(pq_addr, keep.pq_addr, 3);
    strcpy(cur, keep.cur);
    memcpy(cmeta, keep.cmeta, 10);
    BankCopy(exk, jmake, 24, ov4bank, ov5bank);         /* ovl-ok: back into overlay 5 */
    BankCopy(exk + 24, jmodel, 24, ov4bank, ov5bank);   /* ovl-ok */
    BankCopy(exk + 48, jdate, 24, ov4bank, ov5bank);    /* ovl-ok */
    rows_at();                          /* (the store's rows: the picture's) */
    for (i = 16; i < 256; ++i) {        /* (a GIF's palette was pics.s's pr8, pg8, pb8) */
        pr8[i] = (pal12[i] >> 8) * 17;
        pg8[i] = (pal12[i] >> 4 & 15) * 17;
        pb8[i] = (pal12[i] & 15) * 17;
    }
}

/* the strip: its chrome, the slots (the chosen one's frame in the ink) */
/* slot k's frame (a pixel round it) in c */
static void __fastcall__ frame(unsigned char k, unsigned char c)
{
    crect(SX(k) - 1, TY - 1, 42, 1, c);
    crect(SX(k) - 1, TY + 30, 42, 1, c);
    crect(SX(k) - 1, TY, 1, 30, c);
    crect(SX(k) + 40, TY, 1, 30, c);
}

/* the chosen one moved within the strip (from slot st_prev to st_sel's):
   the frames alone */
unsigned char strip_move(void)
{
    frame(st_prev, C_PAPER);
    frame(st_sel - st_first, C_INK);
    return 0;
}

unsigned char strip_draw(void)
{
    unsigned char k;
    crect(0, SY, 320, 40, C_CHROME);
    crect(0, SY, 320, 1, C_INK);
    for (k = 0; k < 7; ++k)
        if (st_first + k < nnames) {
            crect(SX(k) - 1, TY - 1, 42, 32, st_first + k == st_sel ? C_INK : C_PAPER);
            crect(SX(k), TY, 40, 30, THEATRE);
        }
    ink_clear(SY, 215);
    st_todo = 0x7F;
    return 0;
}

static unsigned long at(unsigned char k)
{
    return 0x2800UL + (unsigned long)(TY + (30 - th) / 2) * 320 + SX(k) + (40 - tw) / 2;
}

/* the largest that fits 40 x 30 of w x h (fit's rules: none larger than
   twice) */
static void tfit(unsigned int w, unsigned int h)
{
    if ((unsigned long)w * 30 >= (unsigned long)h * 40) {
        tw = w < 40 ? w : 40;
        th = (unsigned char)((unsigned long)h * tw / w);
    } else {
        th = h < 30 ? h : 30;
        tw = (unsigned char)((unsigned long)w * th / h);
    }
    if (!tw)
        tw = 1;
    if (!th)
        th = 1;
}

/* slot k's thumbnail from the picture's quick copy (files.c's format: the
   key, then record 0's palette, the bands), if it has one whose key is
   the picture's: its canvas's picture (dw x dh in the middle) the nearest
   pixel, each entry by its own palette's colour through this picture's
   map (main.c's qt_trans into amap). 1 done */
#define KEYAT 0xC8
void qt_trans(void);                    /* (main.c) */
static unsigned char qc_thumb(unsigned char k)
{
    static const char sig[] = "PRG formatted GEOS file V1.0";
    unsigned char ok = 0, b, r, y, ty, x;
    unsigned int n, qdw, qdh, ql, qt, sy, acc, sx;
    unsigned long a;
    if (!cmeta[0] && !cmeta[1] && !cmeta[2] && !cmeta[3])
        return 0;
    strcpy(kbuf, ".PICS");
    if (ChDir(kbuf))
        return 0;
    if (strlen(cur) > LONG_MAX - 4)
        goto out;
    strcpy(kbuf, cur);
    strcat(kbuf, ".cvt");
    qh = FOpen(kbuf, 'r');
    if (qh < 2 || qh > 9)
        goto out;
    if (FRead(qh, ln, 254) != 254 || memcmp(ln + 30, sig, sizeof sig - 1)
        || FRead(qh, ln + 2, 254) != 254 || memcmp(ln + KEYAT, cmeta, 10))
        goto shut;
    qdw = ln[KEYAT + 24] | ln[KEYAT + 25] << 8;   /* (the key's dw, dh: files.c's struct qkey) */
    qdh = ln[KEYAT + 26] | ln[KEYAT + 27] << 8;
    if (!qdw || !qdh || qdw > 320 || qdh > 240)
        goto shut;
    ql = (320 - qdw) / 2;
    qt = (240 - qdh) / 2;
    tfit(qdw, qdh);
    if (FRead(qh, orow, 254) != 254 || orow[0] != 3 || bank_io(0, 0, 762) != 762)
        goto shut;
    memcpy(orow + 400, orow, 24);       /* (the table's sizes kept: orow is the rows') */
    qt_trans();
    ty = 0;
    sy = qt;
    for (b = 0; b < 10 && ty < th; ++b) {
        n = orow[400 + 2 + b * 2] * 254;
        if (!n || n > 8192 || bank_io(0, 0, n) != n)
            goto shut;
        up = (unsigned char *)0xA000;
        uend = up + n - 254 + orow[400 + 3 + b * 2] - 1;
        for (r = 0; r < 24 && ty < th; ++r) {
            y = b * 24 + r;
            if (!unpack_row())
                goto shut;
            while (ty < th && y == sy) {        /* (thumbnail row ty: canvas row qt + ty qdh / th) */
                a = 0x2800UL + (unsigned long)(TY + (30 - th) / 2 + ty) * 320 + SX(k) + (40 - tw) / 2;
                *(volatile unsigned char *)0x9F25 = 0;
                *(volatile unsigned char *)0x9F20 = (unsigned char)a;
                *(volatile unsigned char *)0x9F21 = (unsigned char)(a >> 8);
                *(volatile unsigned char *)0x9F22 = 0x10 | (unsigned char)(a >> 16);
                for (x = 0, sx = ql, acc = 0; x < tw; ++x) {
                    *(volatile unsigned char *)0x9F23 = amap[orow[sx]];
                    acc += qdw;
                    while (acc >= tw) {
                        acc -= tw;
                        ++sx;
                    }
                }
                ++ty;
                sy = qt + (unsigned int)((unsigned long)ty * qdh / th);
            }
        }
    }
    ok = ty == th;
shut:
    FClose(qh);
out:
    if (curDirName[0])
        ChDir(curDirName);
    else {
        strcpy(kbuf, "/");
        ChDir(kbuf);
    }
#ifdef PICS_TEST
    if (ok) {
        strcpy(kbuf, "PICS THUMB QUICK ");
        strcat(kbuf, cur);
        LogText(kbuf);
    }
#endif
    return ok;
}

/* slot k's thumbnail: 1 done (or none to do), 0 stopped by a key */
static unsigned char thumb(unsigned char k)
{
    unsigned char r, b;
    unsigned long a;
    save();
    name_at(st_first + k);
    call11(kind11);
    r = 1;
    if (kind != K_NONE) {
        if (qc_thumb(k)) {              /* (its quick copy) */
            r = 1;
            goto out;
        }
        thumbing = 1;                   /* (ui_fit: the thumbnail's size) */
        b = sbank;
        sbank = hbank;                  /* (the store: the histogram's bank) */
        r = decode();
        sbank = b;
        thumbing = 0;
        tw = (unsigned char)dw;
        th = (unsigned char)dh;
        if (kind == K_PNG)
            top_bad = 1;
        if (r == PE_STOP) {
            r = 0;
            goto out;
        }
        if (!r) {
            a = at(k);
            pq_addr[0] = (unsigned char)a;
            pq_addr[1] = (unsigned char)(a >> 8);
            pq_addr[2] = (unsigned char)(a >> 16);
            pq_w = tw;
            pq_h = th;
            dither_top(0);              /* (no dithering: the map's entries) */
#ifdef PICS_TEST
            strcpy(kbuf, "PICS THUMB ");
            strcat(kbuf, cur);
            LogText(kbuf);
#endif
        }
        r = 1;
    }
out:
    back();
    return r;
}

/* the next thumbnail to come (st_todo's bits): 0, or 1 when the picture
   above the strip must be drawn again (a PNG's) */
unsigned char strip_next(void)
{
    unsigned char k;
    top_bad = 0;
    for (k = 0; k < 7; ++k)
        if (st_todo & (1 << k)) {
            if (st_first + k >= nnames || thumb(k))
                st_todo &= ~(1 << k);
            break;
        }
    return top_bad;
}
