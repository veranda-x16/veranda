/* Veranda Pictures (DECISIONS V454): an animated GIF played, in overlay 4
   beside gif.c (ui.c calls it through main.c's call4).

   The first frame is shown as any picture (gif.c, the store, its own
   palette, the dithering); anim_scan counts the frames. Played, each frame
   is composed at the picture's size into the frame (fb.s: the store's
   banks, a byte a pixel: the canvas entry of each GIF colour by the
   picture's map, amap) as GIF says:

     the frame     its image at its place over what was there; its
                   transparent colour leaves it; a local palette or the
                   global one
     disposal      after it is shown, before the next: 2 its place to the
                   background (white, as gif.c shows a first frame's
                   margin), 3 back to what was there before it (kept in
                   VRAM's save-under room while it is shown; one of more
                   than 28 KB as 2), 0 and 1 left
     delays        its graphic control's, in 1/100 s (under 2: 10, as the
                   browsers); the loop forever (the NETSCAPE block's count
                   is not kept: the viewer plays until a key)

   then put on the canvas the size shown, the nearest pixel (fb_blit; the
   rows under the bars left alone while they are shown). When the frames
   all fit in the store's banks beside the frame (each in whole banks) they
   are kept as they are composed and the next rounds copy them (no
   decoding); else each round decodes them again.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "picconf.h"
#include "pixsink.h"
#include "pictures.h"
#include <vr.h>
#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")
#pragma data-name ("OVL4DATA")
#pragma bss-name ("OVL4BSS")

/* gif.c's and giflzw.s's */
extern unsigned int gif_ip, gif_il, gif_put, gif_left;
extern unsigned char gif_min, gif_lzwbank, gif_anim;
extern unsigned char *gif_ap;
#pragma zpsym ("gif_ap")
extern unsigned char gif_pr[256], gif_pg[256], gif_pb[256];
unsigned int gif_fill(void);
unsigned char gif_run_lzw(void);
void gif_lzw_end(void);
/* fb.s's */
extern unsigned char fb_bank, fb_v, fb_clip, amap[256];
extern unsigned int fb_y, fb_x, fb_n, fb_tr;
void __fastcall__ fb_seg(unsigned char op);
void fb_blit(void);
void amap_make(void);                   /* (main.c: amap by the map, qbank) */
extern unsigned int adelay;             /* (main.c) the frame's delay, frames */

#define VERA ((volatile unsigned char *)0x9F20)
#define SAVE 0x17C00UL                  /* (disposal 3: the save-under room) */

static unsigned char eof, dl[STOREBANKS];      /* (dl: the kept frames' delays) */
#define GPAL 0x15600UL                  /* (the global palette: VRAM the canvas mode leaves free) */

static void vat(void)
{
    VERA[5] = 0;
    VERA[0] = (unsigned char)GPAL;
    VERA[1] = (unsigned char)(GPAL >> 8);
    VERA[2] = 0x10 | (unsigned char)(GPAL >> 16);
}
static unsigned int fx, fy, fw, fh, row, done;
static unsigned char inter, pass;
static unsigned char disp, pdisp, nb, slots, fidx, round2;
static unsigned int px0, py0, pw0, ph0;

static unsigned char rb(void)
{
    if (gif_ip == gif_il && !gif_fill()) {
        eof = 1;
        return 0;
    }
    return ln[gif_ip++];
}

static unsigned int le16(void)
{
    unsigned int v = rb();
    return v | (unsigned int)rb() << 8;
}

static void skip(void)
{
    unsigned char n;
    while ((n = rb()) != 0 && !eof)
        while (n--)
            rb();
}

/* the header: the logical screen, the global palette (into VRAM at GPAL,
   zeros past its colours); 0 good */
static unsigned char header(void)
{
    unsigned char f, i;
    unsigned int n, k;
    gif_ip = gif_il = 0;
    eof = 0;
    for (i = 0; i < 6; ++i)
        rb();
    le16();
    le16();
    f = rb();
    rb();
    rb();
    n = f & 0x80 ? 3 * (2u << (f & 7)) : 0;
    vat();
    for (k = 0; k < 768; ++k)
        VERA[3] = k < n ? rb() : 0;
    return eof;
}

/* to the next image's descriptor (disp, fb_tr, adelay from its graphic
   control): 1 there, 0 the end (the trailer, or the file's end) */
static unsigned char next_image(void)
{
    unsigned char t, f;
    unsigned int d;
    disp = 0;
    fb_tr = 256;
    adelay = 6;
    for (;;) {
        t = rb();
        if (eof || t == 0x3B)
            return 0;
        if (t == 0x2C)
            return 1;
        if (t != 0x21)
            return 0;
        t = rb();
        if (t == 0xF9 && rb() == 4) {   /* the graphic control */
            f = rb();
            d = le16();
            t = rb();
            disp = (f >> 2) & 7;
            if (f & 1)
                fb_tr = t;
            if (d < 2)
                d = 10;
            if (d > 425)
                d = 425;
            adelay = (d * 3 + 2) / 5;   /* (1/100 s to frames: 60 a second) */
        }
        skip();
    }
}

/* (V454) the frames: nframes (gif.c showed the first); 0 */
unsigned char anim_scan(void)
{
    unsigned char n = 0;
    pic_fh = vr_fopen(cur, 'r');
    if (!pic_fh)
        return 1;
    if (!header())
        while (n < 255 && next_image()) {
            unsigned char f;
            le16(); le16(); le16(); le16();
            f = rb();
            if (f & 0x80) {
                unsigned int k = 3 * (2u << (f & 7));
                while (k-- && !eof)
                    rb();
            }
            rb();
            skip();
            ++n;
            if (eof)
                break;
        }
    FClose(pic_fh);
    nframes = n ? n : 1;
    return 0;
}

/* the background (white: the map's entry) */
static unsigned char white(void)
{
    gif_pr[0] = gif_pg[0] = gif_pb[0] = 255;
    amap_make();
    return amap[0];
}

/* a rectangle of the frame: op 1 filled with fb_v; 4 to the save-under
   room, 5 back from it */
static void __fastcall__ rect(unsigned char op)
{
    unsigned long a = SAVE;
    unsigned int y, i;
    for (y = 0; y < ph0; ++y) {
        fb_y = py0 + y;
        fb_x = px0;
        fb_n = pw0;
        if (op == 1) {
            fb_seg(1);
            continue;
        }
        VERA[5] = 0;
        VERA[0] = (unsigned char)a;
        VERA[1] = (unsigned char)(a >> 8);
        VERA[2] = 0x10 | (unsigned char)(a >> 16);
        if (op == 4) {
            fb_seg(2);
            for (i = 0; i < pw0; ++i)
                VERA[3] = orow[i];
        } else {
            for (i = 0; i < pw0; ++i)
                orow[i] = VERA[3];
            fb_seg(3);
        }
        a += pw0;
    }
}

/* the frame's place within the picture */
static void clip(void)
{
    px0 = fx;
    py0 = fy;
    pw0 = fx >= pw ? 0 : fw > pw - fx ? pw - fx : fw;
    ph0 = fy >= ph ? 0 : fh > ph - fy ? ph - fy : fh;
}

/* the play starts: the file open, the frame white; 0 good */
unsigned char anim_start(void)
{
    unsigned long sz = (unsigned long)pw * ph;
    if (pw > 640 || sz > STOREBANKS * 8192UL)
        return 1;
    nb = (unsigned char)((sz + 8191) >> 13);
    slots = STOREBANKS / nb - 1;
    pic_fh = vr_fopen(cur, 'r');
    if (!pic_fh)
        return 1;
    if (header()) {
        FClose(pic_fh);
        return 1;
    }
    fb_bank = sbank;
    fb_v = white();
    for (fb_y = 0; fb_y < ph; ++fb_y) {
        fb_x = 0;
        fb_n = pw;
        fb_seg(1);
    }
    pdisp = 0;
    fidx = 0;
    round2 = 0;
    return 0;
}

unsigned char anim_stop(void)
{
    if (pic_fh) {
        FClose(pic_fh);
        pic_fh = 0;
    }
    return 0;
}

/* (gif.c's gif_row while gif_anim) a row of the frame done: into the
   frame at its place (interlaced: its pass's); the next; 1 at the end */
unsigned char anim_row(void)
{
    static const unsigned char start[4] = { 0, 4, 2, 1 }, step[4] = { 8, 8, 4, 2 };
    if (done) {
        fb_y = fy + row;
        if (fb_y < ph && fx < pw) {
            fb_x = fx;
            fb_n = pw0;
            fb_seg(0);
        }
        if (!inter)
            ++row;
        else {
            row += step[pass];
            while (row >= fh && pass < 3)
                row = start[++pass];
        }
    }
    if (done++ == fh)
        return 1;
    gif_ap = orow;
    gif_left = fw;
    return 0;
}

/* the next frame onto the canvas (composed, or copied when kept): 0, or 1
   when it could not be read */
unsigned char anim_next(void)
{
    unsigned char f, i, r;
    unsigned int k;
    if (round2 && fidx < nframes) {     /* (the frames kept: copied, no decoding) */
        fb_bank = sbank + nb * (fidx + 1);
        fb_blit();                      /* (fb_bank left there: the frame on the canvas) */
        adelay = dl[fidx];
        ++fidx;
        if (fidx == nframes)
            fidx = 0;
        return 0;
    }
    if (!next_image()) {                /* (the end: round again from the first) */
        if (eof || !fidx)
            return 1;
        round2 = nframes <= slots;
        FClose(pic_fh);
        if (anim_start())
            return 1;
        round2 = nframes <= slots;
        if (round2)
            return anim_next();
        if (!next_image())
            return 1;
    }
    fb_bank = sbank;
    /* the frame before it: its disposal */
    if (pdisp == 2) {
        fb_v = white();
        rect(1);
    } else if (pdisp == 3)
        rect(5);
    fx = le16();
    fy = le16();
    fw = le16();
    fh = le16();
    f = rb();
    if (f & 0x80) {
        k = 2u << (f & 7);
        for (i = 0; k; --k, ++i) {
            gif_pr[i] = rb();
            gif_pg[i] = rb();
            gif_pb[i] = rb();
        }
    } else {
        vat();
        for (k = 0, i = 0; k < 256; ++k, ++i) {
            gif_pr[i] = VERA[3];
            gif_pg[i] = VERA[3];
            gif_pb[i] = VERA[3];
        }
    }
    inter = f & 0x40;
    gif_min = rb();
    if (eof || gif_min < 2 || gif_min > 8 || fw > 640)
        return 1;
    clip();
    pdisp = disp;
    if (disp == 3) {
        if ((unsigned long)pw0 * ph0 > 0x7000)
            pdisp = 2;
        else
            rect(4);
    }
    amap_make();
    row = done = 0;
    pass = 0;
    gif_anim = 1;
    gif_lzwbank = lbank;
    r = gif_run_lzw();
    gif_lzw_end();
    gif_anim = 0;
    if (r != 1)
        return 1;
    fb_blit();
    if (nframes <= slots && fidx < slots) {     /* (kept for the next rounds) */
        for (i = 0; i < nb; ++i)
            BankCopy((void *)0xA000, (void *)0xA000, 8192, sbank + i, sbank + nb * (fidx + 1) + i);
        dl[fidx] = (unsigned char)adelay;
    }
    ++fidx;
    return 0;
}
