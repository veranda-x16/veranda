/* gate picdec (DECISIONS V300): the SDK's shared picture decoders
   (sdk/lib/pic) on the X16's own runtime (cc65's cx16 target, x16emu with
   ROM R49, no Veranda), one build a decoder (PD_PNG, PD_JPG, PD_GIF,
   PD_BMP, PD_GZ), with a sink that keeps the scaled rows as they come.

   PD.CFG, a line: "<w> <h> <flags> <file> [size]": the size to scale to
   (0 0: the picture's own, as decoded), flags bit 0 PM_COLOUR forced
   (PNG: means of all three colours), bit 1 VERA FX's multiplier not used
   (JPEG); size the file's (gzip). The output: from RAM bank 128 on at
   $A000, each output row's pixels as they came, r g b (and the index for
   PM_DIRECT); gzip the inflated bytes. The console ($9FBB): "PD OK pw ph
   ow oh mode rows bytes cycles" (gzip: "PD OK n crc"), or "PD ERR n";
   then jmp $FFFF (x16emu -dump B: the banks for tests/check_picdec.py).
   The frame store (bmp.c's RLE row): banks 1-100; inflate's tables bank
   101, CRC-32's 102; giflzw.s's tables 103 and 104. (V310) GIF's and
   BMP's rows go to their place (ps_oy), as they may come in any order.

   MIT licence (see LICENSE). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "picconf.h"
#include "pixsink.h"
#ifdef PD_JPG
#include "jpeg.h"
#endif

#define RAM_BANK (*(volatile unsigned char *)0x00)
#define OUTBANK 128

unsigned char ln[256];
FILE *pic_f;
static unsigned char cfg[64];
static unsigned char obank, okeep;
static unsigned char *op;
#ifndef PD_GZ
static unsigned long obytes;
static unsigned int orows, rn;
static unsigned char rowbuf[4 * 1300];
#else
unsigned char iobuf[512];               /* (inflate.s's output) */
#endif

static void out(const char *s)
{
    while (*s)
        *(volatile unsigned char *)0x9FBB = *s++;
}

static void num(unsigned long v)
{
    char t[12];
    unsigned char n = 0;
    do {
        t[n++] = '0' + (unsigned char)(v % 10);
        v /= 10;
    } while (v);
    *(volatile unsigned char *)0x9FBB = ' ';
    while (n)
        *(volatile unsigned char *)0x9FBB = t[--n];
}

static unsigned long clk(void)
{
    unsigned long v;
    ((unsigned char *)&v)[0] = *(volatile unsigned char *)0x9FB8;
    ((unsigned char *)&v)[1] = *(volatile unsigned char *)0x9FB9;
    ((unsigned char *)&v)[2] = *(volatile unsigned char *)0x9FBA;
    ((unsigned char *)&v)[3] = *(volatile unsigned char *)0x9FBB;
    return v;
}

/* n bytes of b to the output banks */
static void __fastcall__ emit(const unsigned char *b, unsigned int n)
{
    okeep = RAM_BANK;
    RAM_BANK = obank;
    while (n--) {
        *op++ = *b++;
        if (op == (unsigned char *)0xC000) {
            op = (unsigned char *)0xA000;
            RAM_BANK = ++obank;
        }
    }
    RAM_BANK = okeep;
}

#ifndef PD_GZ
/*---------------------------------------------------------------- the sink */
void ps_rowgo(void)
{
    rn = 0;
}

void ps_px(void)
{
    if (rn > sizeof rowbuf - 4)
        return;
    rowbuf[rn++] = ps_r;                /* (PM_GRAY: red alone is the grey) */
    rowbuf[rn++] = pmode == PM_GRAY ? ps_r : ps_g;
    rowbuf[rn++] = pmode == PM_GRAY ? ps_r : ps_b;
    if (pmode == PM_DIRECT)
        rowbuf[rn++] = ps_i;
}

void ps_row(void)
{
#if defined(PD_GIF) || defined(PD_BMP)
    {                                   /* (V310: rows in any order: at ps_oy) */
        unsigned long o = (unsigned long)ps_oy * rn;
        obank = OUTBANK + (unsigned char)(o >> 13);
        op = (unsigned char *)0xA000 + ((unsigned int)o & 0x1FFF);
    }
#endif
    emit(rowbuf, rn);
    obytes += rn;
    ++orows;
}
#endif

#ifdef PD_PNG
/* (V323) inflate.s (bank 101's tables) for png.c, and an interlaced pass's
   pixel at its place: rows oy to oy + png_show - 1, columns png_ox to
   png_ox + png_nx - 1 */
unsigned int pic_zn;
unsigned char pd_zrun(void)
{
    unsigned char r;
    RAM_BANK = 101;
    r = z_run();
    pic_zn = zcount;
    return r;
}
extern unsigned int png_ox, oy;
extern unsigned char png_nx, png_show, pinter, png_bg[3];
void ps_put7(void)
{
    unsigned char r, c, k, v[4], n = pmode == PM_DIRECT ? 4 : 3;
    unsigned long o;
    v[0] = ps_r;
    v[1] = pmode == PM_GRAY ? ps_r : ps_g;
    v[2] = pmode == PM_GRAY ? ps_r : ps_b;
    v[3] = ps_i;
    okeep = RAM_BANK;
    for (r = 0; r < png_show; ++r)
        for (c = 0; c < png_nx; ++c) {
            o = ((unsigned long)(oy + r) * pow_ + png_ox + c) * n;
            for (k = 0; k < n; ++k, ++o) {
                RAM_BANK = OUTBANK + (unsigned char)(o >> 13);
                *(unsigned char *)(0xA000 + ((unsigned int)o & 0x1FFF)) = v[k];
            }
        }
    RAM_BANK = okeep;
}
#endif

static unsigned int word(unsigned char **p)
{
    unsigned int v = 0;
    while (**p == ' ')
        ++*p;
    while (**p >= '0' && **p <= '9')
        v = v * 10 + *(*p)++ - '0';
    return v;
}

int main(void)
{
    unsigned char r, flags, *p, *name;
    unsigned int w, h;
    unsigned long t0, t1, fsize;
    static const char rmode[] = { 0x52, 0 }, rbmode[] = { 0x52, 0x42, 0 };      /* ("r", "rb" in PETSCII: cc65's library's) */
    FILE *c = fopen("pd.cfg", rmode);
    obank = OUTBANK;
    op = (unsigned char *)0xA000;
    if (!c || !fgets((char *)cfg, sizeof cfg, c)) {
        out("PD ERR 90\n");
        goto end;
    }
    fclose(c);
    p = cfg;
    w = word(&p);
    h = word(&p);
    flags = (unsigned char)word(&p);
    while (*p == ' ')
        ++p;
    name = p;
    while (*p > ' ')
        ++p;
    *p++ = 0;
    fsize = 0;
    while (*p == ' ')
        ++p;
    while (*p >= '0' && *p <= '9')
        fsize = fsize * 10 + *p++ - '0';
    pic_f = fopen((char *)name, rbmode);
    if (!pic_f) {
        out("PD ERR 91\n");
        goto end;
    }
    t0 = clk();
#ifdef PD_GZ
    {
        static unsigned char b[256];
        static unsigned char tr[8];
        unsigned int n, k, hl = 0;
        unsigned long left, outn = 0, crc;
        crcbank = 102;
        crc_init();
        crc_start();
        gz_start();
        while (gz_state == GZ_HEAD) {   /* the header, a byte at a time */
            n = fread(b, 1, 1, pic_f);
            if (!n)
                break;
            gz_head(b, 1);
            ++hl;
        }
        if (gz_state != GZ_BODY) {
            out("PD ERR 2\n");
            goto end;
        }
        left = fsize - hl - 8;
        RAM_BANK = 101;
        z_start(left);
        r = 0;
        while (left) {
            n = left > 256 ? 256 : (unsigned int)left;
            n = fread(b, 1, n, pic_f);
            if (!n)
                break;
            left -= n;
            RAM_BANK = 101;
            z_feed(b, n);
            do {
                RAM_BANK = 101;
                r = z_run();
                k = zcount;
                if (k) {
                    emit(iobuf, k);
                    crc_add(iobuf, k);
                    outn += k;
                }
            } while (r == 1);
            if (r >= 2)
                break;
        }
        while (r != 2 && r != 3) {      /* (the stream's end with no more input) */
            RAM_BANK = 101;
            r = z_run();
            k = zcount;
            if (k) {
                emit(iobuf, k);
                crc_add(iobuf, k);
                outn += k;
            }
            if (r == 0)
                break;
        }
        crc = crc_end();
        if (r != 2) {
            out("PD ERR");
            num(r);
            out("\n");
            goto end;
        }
        while (left) {                  /* (what the stream did not use: none) */
            fread(b, 1, 1, pic_f);
            --left;
        }
        if (fread(tr, 1, 8, pic_f) != 8 || gz_trail(tr, crc, outn)) {
            out("PD ERR 4\n");
            goto end;
        }
        t1 = clk();
        out("PD OK");
        num(outn);
        num(crc);
        num(t1 - t0);
        out("\n");
        goto end;
    }
#else
#ifdef PD_PNG
    if (flags & 4) {                    /* (V323) alpha over Veranda Pictures' theatre, $223 */
        png_bg[0] = 0x22;
        png_bg[1] = 0x22;
        png_bg[2] = 0x33;
    }
    r = png_open();
#endif
#ifdef PD_JPG
    r = jpg_open();
#endif
#ifdef PD_GIF
    r = gif_open();
#endif
#ifdef PD_BMP
    r = bmp_open();
#endif
    if (r) {
        out("PD ERR");
        num(r);
        out("\n");
        goto end;
    }
    pow_ = w ? w : pw;
    poh = h ? h : ph;
    if (flags & 1)
        pmode = PM_COLOUR;
#ifdef PD_PNG
    png_start();
    do
        r = png_step(255);
    while (!r);
    if (pinter) {                       /* (V323: the rows at their places) */
        orows = poh;
        obytes = (unsigned long)pow_ * poh * (pmode == PM_DIRECT ? 4 : 3);
    }
#endif
#ifdef PD_JPG
    jnofx = (flags & 2) != 0;
    jpg_start();
    if (!w)
        pow_ = pw;                      /* (the size decoded: 1/8 when it is shown so small) */
    if (!h)
        poh = ph;
    w = pw;
    h = ph;
    jinit();
    r = perr ? perr : jstep(1);
    pw = w;
    ph = h;
#endif
#ifdef PD_GIF
    r = gif_run();
#endif
#ifdef PD_BMP
    r = bmp_run();
#endif
    t1 = clk();
    if (r != 1) {
        out("PD ERR");
        num(r);
        out("\n");
        goto end;
    }
    out("PD OK");
    num(pw);
    num(ph);
    num(pow_);
    num(poh);
    num(pmode);
    num(orows);
    num(obytes);
    num(t1 - t0);
#ifdef PD_JPG
    num(jorient);                       /* (V322) EXIF's orientation */
#endif
#ifdef JPEG_PROF
    {                                   /* (jpegcore.s's profile: Huffman, IDCT, the planes, the rows) */
        extern unsigned long prof[4];
        for (r = 0; r < 4; ++r)
            num(prof[r]);
    }
#endif
    out("\n");
#endif
end:
    __asm__("jmp $FFFF");
    return 0;
}
