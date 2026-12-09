/* Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
   DECISIONS V300, V310): GIF, the first frame.

     the file      GIF87a and GIF89a through main RAM's ln (picconf.h's
                   PIC_READ); the global and local palettes; a graphic
                   control extension's transparent colour; the other
                   extensions skipped; the first image only
     LZW           giflzw.s (V310: assembly): codes of 3-12 bits, least
                   significant first, across the data's sub-blocks;
                   Clear, the end; the table full at 4,096 (kept until a
                   Clear); prefix, suffix and its stack in two RAM banks,
                   picconf.h's PIC_LZWBANK and the one after it
     the rows      each image row to the scaler as it comes (picscale.c's
                   ps_at: an interlaced image's passes need no frame
                   store; rows not shown are decoded and passed over)
     the picture   the logical screen's size: outside the first image, and
                   its transparent colour, white (as png.c lays alpha over
                   white); PM_COLOUR

   A damaged stream, a code past the table, or data that ends before the
   image does: PE_DATA; a scale picscale.c refuses: PE_BIG; picconf.h's
   PIC_ROWHOOK() (if defined) after each image row, nonzero: stopped
   (PE_STOP).

   MIT licence (see LICENSE). */
#include <string.h>
#include "picconf.h"
#include "pixsink.h"

/* (V324, PIC_GIFOVL: gif.c in an overlay) what giflzw.s reads while it
   maps its banks in main RAM: initialised, in DATA (compiled without
   --data-name), the palette the program's */
unsigned int gif_ip = 0, gif_il = 0;    /* ln's place, its bytes (giflzw.s goes on from them) */
unsigned char gif_min = 0;              /* (giflzw.s) the LZW minimum code size */
unsigned int gif_put = 0, gif_left = 0; /* (giflzw.s) the image row's pixels shown, its pixels to come */
unsigned char gif_lzwbank = 0;          /* (giflzw.s) its banks */
#ifdef PIC_GIFOVL
extern unsigned char gif_pr[256], gif_pg[256], gif_pb[256];
#else
unsigned char gif_pr[256], gif_pg[256], gif_pb[256];   /* the palette (giflzw.s's) */
#endif
static unsigned char eof;
static unsigned int gx, gy, gw, gh;     /* the first image's place, size */
static unsigned int trans;              /* its transparent index, 256 none */
static unsigned char inter;
unsigned char gif_run_lzw(void);        /* giflzw.s: 1 done, PE_DATA, PE_STOP */

unsigned int gif_fill(void)
{
    gif_ip = 0;
    gif_il = PIC_READ(256);
    if (!gif_il)
        eof = 1;
    return gif_il;
}

static unsigned char rawb(void)
{
    if (gif_ip == gif_il && !gif_fill())
        return 0;
    return ln[gif_ip++];
}

static unsigned int le16(void)
{
    unsigned int v = rawb();
    return v | (unsigned int)rawb() << 8;
}

/* a palette of 2 << (flags & 7) colours */
static void __fastcall__ palette(unsigned char flags)
{
    unsigned int i, n = 2u << (flags & 7);
    for (i = 0; i < n; ++i) {
        gif_pr[i] = rawb();
        gif_pg[i] = rawb();
        gif_pb[i] = rawb();
    }
}

/* the sub-blocks to their end */
static void skip_blocks(void)
{
    unsigned char n;
    while ((n = rawb()) != 0 && !eof)
        while (n--)
            rawb();
}

unsigned char gif_open(void)
{
    unsigned char f, t, havepal;
    gif_ip = gif_il = 0;
    eof = perr = 0;
    trans = 256;
    memset(gif_pr, 0, 256);
    memset(gif_pg, 0, 256);
    memset(gif_pb, 0, 256);
    if (rawb() != 'G' || rawb() != 'I' || rawb() != 'F' || rawb() != '8')
        return PE_NOTPNG;
    t = rawb();
    if ((t != '7' && t != '9') || rawb() != 'a')
        return PE_NOTPNG;
    pw = le16();
    ph = le16();
    f = rawb();
    rawb();                             /* (the background, the aspect) */
    rawb();
    havepal = f & 0x80;
    if (havepal)
        palette(f);
    for (;;) {
        t = rawb();
        if (eof || t == 0x3B)
            return PE_DATA;
        if (t == 0x21) {                /* an extension */
            t = rawb();
            if (t == 0xF9) {            /* the graphic control: its transparent colour */
                if (rawb() != 4)
                    return PE_DATA;
                f = rawb();
                le16();
                t = rawb();
                if (f & 1)
                    trans = t;
            }
            skip_blocks();
            continue;
        }
        if (t != 0x2C)
            return PE_DATA;
        gx = le16();
        gy = le16();
        gw = le16();
        gh = le16();
        f = rawb();
        if (f & 0x80) {
            palette(f);
            havepal = 1;
        }
        inter = f & 0x40;
        gif_min = rawb();
        break;
    }
    if (eof || !havepal || gif_min < 2 || gif_min > 8)
        return PE_DATA;
    if (!pw || !ph)
        return PE_DATA;
    pmode = PM_COLOUR;
    pdepth = 8;
    pctype = 3;
    return 0;
}

/*---------------------------------------------------------------- the rows */
static unsigned int row, done;          /* the image row, the rows done */
static unsigned char pass, shown;
static unsigned int rmar;               /* the row's white pixels after the image's */

static void white(void)
{
    ps_r = ps_g = ps_b = 255;
}

/* logical row y, all white */
static void __fastcall__ white_row(unsigned int y)
{
    unsigned char n = ps_at(y);
    ps_in(n);
    if (n) {
        white();
        ps_fill(pw);
    }
    ps_end();
}

/* (giflzw.s) an image row ends (not before the first), the next starts:
   gif_put, gif_left set; 1 when the image is done or stopped */
#ifdef GIF_ANIM
extern unsigned char gif_anim;
unsigned char anim_row(void);           /* (V454: the program's, beside this one) */
#endif
unsigned char gif_row(void)
{
    static const unsigned char start[4] = { 0, 4, 2, 1 }, step[4] = { 8, 8, 4, 2 };
    unsigned int y;
    unsigned char n;
#ifdef GIF_ANIM
    if (gif_anim)
        return anim_row();
#endif
    if (done) {
        if (shown && rmar) {
            white();
            ps_fill(rmar);
        }
        ps_end();
#ifdef PIC_ROWHOOK
        if (PIC_ROWHOOK()) {
            perr = PE_STOP;
            return 1;
        }
#endif
        if (!inter)
            ++row;
        else {
            row += step[pass];
            while (row >= gh && pass < 3)
                row = start[++pass];
        }
    }
    if (done++ == gh)
        return 1;
    y = gy + row;
    n = y < ph ? ps_at(y) : 0;
    ps_in(n);
    shown = n;
    gif_put = 0;
    rmar = 0;
    if (n) {
        white();
        if (gx >= pw)
            ps_fill(pw);
        else {
            ps_fill(gx);
            gif_put = pw - gx;
            if (gif_put > gw) {
                rmar = gif_put - gw;
                gif_put = gw;
            }
        }
    }
    gif_left = gw;
    return 0;
}

unsigned char gif_run(void)
{
    unsigned int y;
    unsigned char r;
    r = ps_start();
    if (r)
        return r;
    if (trans < 256)
        gif_pr[trans] = gif_pg[trans] = gif_pb[trans] = 255;
    /* the logical screen's rows outside the image: white */
    for (y = 0; y < ph; ++y)
        if (y < gy || y - gy >= gh || !gw)
            white_row(y);
    if (!gw || !gh)
        return 1;
    row = done = 0;
    pass = 0;
    gif_lzwbank = PIC_LZWBANK;
    r = gif_run_lzw();
    if (perr == PE_STOP)
        return PE_STOP;
    return r;
}
