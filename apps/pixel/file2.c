/* Pixel Editor (DECISIONS V803, V811): the game files, overlay 11.
   docs/PIXELFMT.md describes them:
     name.map   VERA's tile map: 2 bytes a cell, row by row, the map's
                width x height (32, 64, 128 or 256 each way)
     name.mhd   the map's size, the tiles' format, the attributes' names
                (text: "map 64 32", "tiles 8 8 4", "attribute 1 solid")
     name.att   the attributes: a byte a cell, the map's order
     name.mtl   the metatiles: 8 bytes each (4 map entries: top left, top
                right, bottom left, bottom right)
     name.ani   the sprite's format, hitbox and animations (text: "sprite
                16 16 4 0", "hitbox 2 1 12 15", "anim walk 0 3 8 loop")
   A .map without its .mhd: the old 64 x 64 pixel preview's size (put in
   the top left corner of a map of 32 x 32), else a square map.
   f_vload streams a file into VRAM (Try it). MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "pixel.h"
#include "fileio.h"
#pragma rodata-name ("OVL11RO")

#define ANAMES 0xA100           /* the attributes' names in sbank (map.c) */
#define META   0xA200           /* the metatiles in sbank */
extern unsigned char nmeta;

static unsigned char __fastcall__ log2v(unsigned int v)
{
    unsigned char l = 5;
    while (l < 8 && (1u << l) < v)
        ++l;
    return l;
}

static void __fastcall__ w_num(unsigned int n)
{
    char b[6];
    unsigned char i = 0;
    do {
        b[i++] = '0' + n % 10;
        n /= 10;
    } while (n);
    while (i)
        w_byte(b[--i]);
}

static void __fastcall__ w_nums(const char *what, unsigned char n, unsigned int a, unsigned int b,
                                unsigned int c, unsigned int d)
{
    w_str(what);
    w_byte(' ');
    w_num(a);
    w_byte(' ');
    w_num(b);
    if (n > 2) {
        w_byte(' ');
        w_num(c);
    }
    if (n > 3) {
        w_byte(' ');
        w_num(d);
    }
}

/*---------------------------------------------------------------
  the words of a line (line)
 ---------------------------------------------------------------*/
static char *lp;

static char *word(void)
{
    char *w;
    while (*lp == ' ' || *lp == '\t')
        ++lp;
    w = lp;
    while (*lp && *lp != ' ' && *lp != '\t')
        ++lp;
    if (*lp)
        *lp++ = 0;
    return w;
}

static unsigned int number(void)
{
    char *w = word();
    unsigned int v = 0;
    while (*w >= '0' && *w <= '9')
        v = v * 10 + *w++ - '0';
    return v;
}

/* the next line's first word (0: the end) */
static char *next_line(void)
{
    for (;;) {
        if (r_line() < 0)
            return 0;
        lp = line;
        if (line[0] != '#')
            return word();
    }
}

/*---------------------------------------------------------------
  saving (namebuf: the .til's or .spr's name; pix free, given back)
 ---------------------------------------------------------------*/
static unsigned char __fastcall__ save_rows(unsigned char att)
{
    unsigned char y = 0, e = w_open();
    unsigned int i, n = att ? MW : MW * 2;
    if (e)
        return e;
    w_hdr();
    do {
        mxfer(att, y, 0, pix, n, 0);
        for (i = 0; i < n; ++i)
            w_byte(pix[i]);
    } while (++y != (unsigned char)MH);
    return w_end(cname);
}

unsigned char f2_savemap(void)
{
    unsigned char e, i;
    companion(namebuf, ".map");
    e = save_rows(0);
    if (!e) {
        companion(namebuf, ".att");
        e = save_rows(1);
    }
    if (!e) {
        companion(namebuf, ".mhd");
        e = w_open();
    }
    if (!e) {
        w_str("# Pixel Editor's tile map (docs/PIXELFMT.md): .map VERA's entries, .att a byte a cell\n");
        w_nums("map", 2, MW, MH, 0, 0);
        w_nums("\ntiles", 3, fw, fh, bpp, 0);
        w_byte('\n');
        for (i = 0; i < 16; ++i) {
            BankCopy((void *)(ANAMES + i * 12), mbuf + 80, 12, sbank, 0);
            if (mbuf[80]) {
                w_str("attribute ");
                w_num(i);
                w_byte(' ');
                w_str((char *)mbuf + 80);
                w_byte('\n');
            }
        }
        e = w_end(cname);
    }
    companion(namebuf, ".mtl");
    if (!e && nmeta) {
        e = w_open();
        if (!e) {
            for (i = 0; i < nmeta * 8; ++i) {
                BankCopy((void *)(META + i), mbuf + 80, 1, sbank, 0);
                w_byte(mbuf[80]);
            }
            e = w_end(cname);
        }
    } else if (!e)
        FDelete(cname);                 /* (an old one: none now; no error if none) */
    fr_load(cur);
    return e;
}

static const char *const hows[3] = { "loop", "ping-pong", "once" };

unsigned char f2_saveani(void)
{
    unsigned char e, i;
    struct anim *a;
    companion(namebuf, ".ani");
    e = w_open();
    if (e)
        return e;
    w_str("# Pixel Editor's animations (docs/PIXELFMT.md)\n");
    w_nums("sprite", 4, fw, fh, bpp, prow);
    if (hbw)
        w_nums("\nhitbox", 4, hbx, hby, hbw, hbh);
    for (i = 0; i < nanim; ++i) {
        a = anims + i;
        w_str("\nanim ");
        w_str(a->name);
        w_nums("", 3, a->first, a->last, a->fps, 0);
        w_byte(' ');
        w_str(hows[a->how]);
    }
    w_byte('\n');
    return w_end(cname);
}

/*---------------------------------------------------------------
  opening
 ---------------------------------------------------------------*/
unsigned char xw, xh, xb, xr;
unsigned long fsz32;           /* a format read (f2_fmt) */

/* namebuf's .mhd (a .til) or .ani (a .spr): the format in it to xw, xh,
   xb (bpp), xr (the sprite's palette row); 1 if there */
unsigned char f2_fmt(void)
{
    char *w;
    unsigned char til = is_ext(namebuf, "til"), ok = 0;
    companion(namebuf, til ? ".mhd" : ".ani");
    if (!r_open(cname))
        return 0;
    while ((w = next_line()) != 0) {
        if (!strcmp(w, til ? "tiles" : "sprite")) {
            xw = number();
            xh = number();
            xb = number();
            xr = number() & 15;
            ok = (xb == 1 || xb == 2 || xb == 4 || xb == 8) && (xw == 8 || xw == 16 || (!til && (xw == 32 || xw == 64)))
                 && (xh == 8 || xh == 16 || (!til && (xh == 32 || xh == 64))) && (til || xb >= 4);
            break;
        }
    }
    FClose(rh);
    return ok;
}

/* namebuf's .ani: the animations and the hitbox */
unsigned char f2_openani(void)
{
    char *w;
    struct anim *a;
    unsigned char i;
    nanim = canim = hbw = 0;
    companion(namebuf, ".ani");
    if (!r_open(cname))
        return 0;
    while ((w = next_line()) != 0) {
        if (!strcmp(w, "hitbox")) {
            hbx = number();
            hby = number();
            hbw = number();
            hbh = number();
        } else if (!strcmp(w, "anim") && nanim < NANIM) {
            a = anims + nanim++;
            strncpy(a->name, word(), 8);
            a->name[8] = 0;
            a->first = number();
            a->last = number();
            a->fps = number();
            if (!a->fps || a->fps > 60)
                a->fps = 8;
            w = word();
            a->how = 0;
            for (i = 0; i < 3; ++i)
                if (!strcmp(w, hows[i]))
                    a->how = i;
        }
    }
    FClose(rh);
    return 0;
}

/* a file's rows into the map (att 0) or the attributes: rows of n bytes
   (the map's width or less), h of them; the 2-byte header skipped */
static void __fastcall__ read_rows(unsigned char att, unsigned int n, unsigned int h, unsigned char hdr)
{
    unsigned int y, i;
    int c;
    if (hdr) {
        r_byte();
        r_byte();
    }
    for (y = 0; y < h; ++y) {
        for (i = 0; i < n; ++i) {
            c = r_byte();
            pix[i] = c < 0 ? 0 : c;
        }
        mxfer(att, (unsigned char)y, 0, pix, n, 1);
    }
}

/* namebuf (any of the set's names): its .mhd, .map, .att and .mtl */
unsigned char f2_openmap(void)
{
    char *w;
    unsigned int mw = 0, mh = 0, ow = 64 / fw, oh = 64 / fh;
    unsigned long n, e;
    unsigned char k, old = 0;
    fr_store(cur);
    companion(namebuf, ".mhd");
    if (r_open(cname)) {
        while ((w = next_line()) != 0)
            if (!strcmp(w, "map")) {
                mw = number();
                mh = number();
            }
        FClose(rh);
    }
    companion(namebuf, ".map");
    n = fsize(cname);
    if (!mw) {                          /* no .mhd: the size from the file's */
        if (n == ow * oh * 2 || n == ow * oh * 2 + 2) {
            old = 1;
            mw = mh = 32;
        } else
            for (k = 5; k <= 8; ++k) {
                e = 2UL << (2 * k);
                if (n == e || n == e + 2 || k == 8 || n < e) {
                    mw = mh = 1u << k;
                    break;
                }
            }
    }
    ga = log2v(mw);
    gb = log2v(mh);
    if (ovc(ov12, m_size)) {
        fr_load(cur);
        return FE_SHOWN;
    }
    ovc(ov12, m_new);
    companion(namebuf, ".mhd");         /* the attributes' names (after m_new's) */
    if (r_open(cname)) {
        while ((w = next_line()) != 0)
            if (!strcmp(w, "attribute")) {
                k = number() & 15;
                memset(mbuf + 80, 0, 12);
                strncpy((char *)mbuf + 80, word(), 11);
                BankCopy(mbuf + 80, (void *)(ANAMES + k * 12), 12, 0, sbank);
            }
        FClose(rh);
    }
    companion(namebuf, ".map");
    if (n && r_open(cname)) {
        if (old)
            read_rows(0, ow * 2, oh, n & 2);
        else
            read_rows(0, MW * 2, MH, n == 2UL * MW * MH + 2);
        FClose(rh);
    }
    companion(namebuf, ".att");
    n = fsize(cname);
    if (n && r_open(cname)) {
        read_rows(1, MW, MH, n == (unsigned long)MW * MH + 2);
        FClose(rh);
    }
    companion(namebuf, ".mtl");
    n = fsize(cname);
    if (n >= 8 && r_open(cname)) {
        nmeta = n > 256 ? 32 : n / 8;
        for (k = 0; k < nmeta * 8; ++k) {
            mbuf[80] = r_byte();
            BankCopy(mbuf + 80, (void *)(META + k), 1, 0, sbank);
        }
        FClose(rh);
    }
    fr_load(cur);
    return 0;
}

/*---------------------------------------------------------------
  a file into VRAM (Try it): namebuf, from gvskip (after the 2-byte
  header when the size is 2 more than whole units of gvunit), gvmax
  bytes at most at gvaddr; the bytes to fsz32
 ---------------------------------------------------------------*/
unsigned long gvaddr, gvmax;
unsigned int gvskip, gvunit;

unsigned char f_vload(void)
{
    unsigned long n = fsize(namebuf), done = 0;
    unsigned int k, i;
    fsz32 = 0;
    if (!n || !r_open(namebuf))
        return FE_SHOWN;
    k = (n % gvunit == 2) ? 2 : 0;
    for (k += gvskip; k; --k)
        r_byte();
    *(volatile unsigned char *)0x9F25 = 0;
    *(volatile unsigned char *)0x9F20 = gvaddr;
    *(volatile unsigned char *)0x9F21 = gvaddr >> 8;
    *(volatile unsigned char *)0x9F22 = ((gvaddr >> 16) & 1) | 0x10;
    while (done < gvmax) {
        if (rp == rn) {
            rn = FRead(rh, iobuf, 256);
            rp = 0;
            if (!rn || rn > 256)
                break;
            /* (the address again: the kernel's reading may move VERA's) */
            *(volatile unsigned char *)0x9F25 = 0;
            *(volatile unsigned char *)0x9F20 = gvaddr + done;
            *(volatile unsigned char *)0x9F21 = (gvaddr + done) >> 8;
            *(volatile unsigned char *)0x9F22 = (((gvaddr + done) >> 16) & 1) | 0x10;
        }
        i = rn - rp;
        if (i > gvmax - done)
            i = gvmax - done;
        done += i;
        while (i--)
            *(volatile unsigned char *)0x9F23 = iobuf[rp++];
    }
    FClose(rh);
    fsz32 = done;
    return 0;
}
