/* Pixel Editor (DECISIONS V745): sprites and tiles as text for programs,
   overlay 4: a C array for cc65 (name[] the VERA data, name_pal[] the
   palette's bytes) or BASIC DATA lines (line 1000 on, 16 bytes a line),
   the same bytes the .spr (.til) and .pal files hold: the data, then the
   palette (8 bpp: its 256 entries; fewer bits: the 16 of its row).
   Tiles (V806): then the map (VERA's 2-byte entries, row by row), its
   attributes (a byte a cell) and the metatiles (8 bytes each); a sprite
   (V815): its hitbox (x, y, w, h) and animations (4 bytes each). BASIC:
   REM lines 30 on say what follows; the DATA lines step by 1 when steps
   of 10 would pass line 63999. docs/PIXELFMT.md. MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "pixel.h"
#pragma rodata-name ("OVL4RO")

static unsigned char wh, wn, werr, basic, col16;
static unsigned int lno, lstep;
static char id[40];
static unsigned char row[64], packed[64];

static void __fastcall__ w_byte(unsigned char c)
{
    if (basic && c >= 'a' && c <= 'z')
        c -= 32;                        /* (BASIC: capitals, as the X16 shows them) */
    iobuf[wn] = c;
    if (++wn == 0 && !werr)
        werr = FWrite(wh, iobuf, 256);
}

static void __fastcall__ w_str(const char *s)
{
    while (*s)
        w_byte(*s++);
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

static void __fastcall__ w_long(unsigned long n)
{
    if (n >= 10)
        w_long(n / 10);
    w_byte('0' + n % 10);
}

static const char hexs[] = "0123456789ABCDEF";

/* one byte of the data: "0x1F, " (12 a line) or ",31" (16 a DATA line) */
static void __fastcall__ w_val(unsigned char v)
{
    if (basic) {
        if (!col16) {
            w_num(lno);
            lno += lstep;
            w_str(" DATA ");
        } else
            w_byte(',');
        w_num(v);
        if (++col16 == 16) {
            w_byte('\n');
            col16 = 0;
        }
        return;
    }
    if (!col16)
        w_str("    ");
    w_str("0x");
    w_byte(hexs[v >> 4]);
    w_byte(hexs[v & 15]);
    w_str(", ");
    if (++col16 == 12) {
        w_byte('\n');
        col16 = 0;
    }
}

static void end_block(void)
{
    if (col16)
        w_byte('\n');
    col16 = 0;
}

/* the C name: the file's name without its folder and extension, letters,
   digits and _ (lower case), not starting with a digit */
static void make_id(void)
{
    const char *s = strrchr(namebuf, '/');
    char *d = id, c;
    s = s ? s + 1 : namebuf;
    if (*s >= '0' && *s <= '9')
        *d++ = '_';
    for (; *s && *s != '.' && d < id + sizeof id - 1; ++s) {
        c = *s;
        if (c >= 'A' && c <= 'Z')
            c += 32;
        *d++ = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? c : '_';
    }
    if (d == id)
        *d++ = 'p';
    *d = 0;
}

static void what(void)
{
    w_num(nfr);
    w_str(mode == M_SPRITE ? " frame(s) of " : " tile(s) of ");
    w_num(fw);
    w_str(" x ");
    w_num(fh);
    w_str(", ");
    w_num(bpp);
    w_str(" bpp");
}

/* the map's (attributes') bytes from the banks */
static void __fastcall__ map_out(unsigned char att)
{
    unsigned int y, o, w = att ? MW : MW * 2;
    unsigned char i, n;
    for (y = 0; y < MH; ++y)
        for (o = 0; o < w; o += n) {
            n = w - o > 64 ? 64 : w - o;
            mxfer(att, y, o, row, n, 0);
            for (i = 0; i < n; ++i)
                w_val(row[i]);
        }
}

/* C: a block's start, after its comment */
static void __fastcall__ c_open(const char *what, unsigned long n, const char *about)
{
    if (basic)
        return;
    w_str("\n/* ");
    w_str(about);
    w_str(" */\nconst unsigned char ");
    w_str(id);
    w_byte('_');
    w_str(what);
    w_byte('[');
    w_long(n);
    w_str("] = {\n");
}

static void c_close(void)
{
    end_block();
    if (!basic)
        w_str("};\n");
}

/* BASIC: "<n> REM THEN <s>" */
static unsigned int rno;
static void __fastcall__ rem(const char *s)
{
    w_num(rno);
    rno += 10;
    w_str(" REM THEN ");
    w_str(s);
}

/* BASIC: the lines saying what follows the palette */
static void rems(void)
{
    unsigned char i;
    rno = 30;
    if (mode == M_TILE) {
        rem("THE MAP: ");
        w_num(MW);
        w_str(" X ");
        w_num(MH);
        w_str(" CELLS OF 2 BYTES, ROW BY ROW\n");
        rem("ITS ATTRIBUTES, A BYTE A CELL\n");
        if (nmeta) {
            rem("");
            w_num(nmeta);
            w_str(" METATILE(S) OF 8 BYTES\n");
        }
        return;
    }
    if (hbw)
        rem("THE HITBOX: X, Y, W, H\n");
    if (nanim) {
        rem("");
        w_num(nanim);
        w_str(" ANIMATION(S): FIRST, LAST, FPS, HOW (0 LOOP 1 PING-PONG 2 ONCE):");
        for (i = 0; i < nanim; ++i) {
            w_byte(' ');
            w_str(anims[i].name);
        }
        w_byte('\n');
    }
}

/* the map, its attributes and metatiles; the hitbox and animations */
static void extras(void)
{
    unsigned char i, j;
    struct anim *a;
    if (mode == M_TILE) {
        if (!basic) {
            w_str("\nenum { ");
            w_str(id);
            w_str("_map_w = ");
            w_num(MW);
            w_str(", ");
            w_str(id);
            w_str("_map_h = ");
            w_num(MH);
            w_str(" };\n");
        }
        c_open("map", (unsigned long)MW * MH * 2,
               "the map: VERA's tile map, 2 bytes a cell (the tile's bits 0-7; then bits 0-1 the tile's\n"
               "   bits 8-9, bit 2 flipped across, bit 3 flipped down, bits 4-7 the palette offset), row by row");
        map_out(0);
        c_close();
        c_open("att", (unsigned long)MW * MH,
               "the attributes: a byte a cell, the map's order (0 empty, 1 solid, 2 ladder, 3 hurt, 4 water)");
        map_out(1);
        c_close();
        if (nmeta) {
            c_open("meta", nmeta * 8, "the metatiles: 4 cells of 2 bytes each (top left, top right, bottom left, bottom right)");
            for (i = 0; i < nmeta; ++i) {
                BankCopy((void *)(0xA200 + i * 8), row, 8, sbank, 0);
                for (j = 0; j < 8; ++j)
                    w_val(row[j]);
            }
            c_close();
        }
        return;
    }
    if (hbw) {
        c_open("hitbox", 4, "the hitbox: x, y, width, height in the frame's pixels");
        w_val(hbx);
        w_val(hby);
        w_val(hbw);
        w_val(hbh);
        c_close();
    }
    if (nanim) {
        c_open("anim", nanim * 4, "the animations, 4 bytes each: the first frame, the last, frames a second, how\n"
               "   (0 loop, 1 ping-pong, 2 once)");
        if (!basic) {
            w_str("    /* in this order:");
            for (i = 0; i < nanim; ++i) {
                w_byte(' ');
                w_str(anims[i].name);
            }
            w_str(" */\n");
        }
        for (i = 0; i < nanim; ++i) {
            a = anims + i;
            w_val(a->first);
            w_val(a->last);
            w_val(a->fps);
            w_val(a->how);
        }
        c_close();
    }
}

/* (V832) the name offered: the document's with .c or .bas (hero.spr:
   hero.c), "data" for Untitled */
unsigned char x_name(void)
{
    char *d;
    strcpy(namebuf, docname[0] ? docname : "data");
    if ((d = strrchr(namebuf, '.')) != 0)
        *d = 0;
    namebuf[59] = 0;
    strcat(namebuf, ga ? ".bas" : ".c");
    return 0;
}

unsigned char x_export(void)
{
    unsigned char b = ga;
    unsigned char k, y, i, n = fw * bpp / 8, e;
    unsigned int bytes = nfr * fh * n, pn = bpp == 8 ? 256 : 16, first = bpp == 8 ? 0 : prow * 16, p;
    basic = b;
    col16 = 0;
    lno = 1000;
    {
        unsigned long t = bytes + pn * 2 + 64;
        if (mode == M_TILE)
            t += (unsigned long)MW * MH * 3 + nmeta * 8;
        else
            t += 4 + nanim * 4;
        lstep = 1000 + t / 16 * 10 > 63999UL ? 1 : 10;
    }
    fr_store(cur);
    wn = werr = 0;
    wh = vr_fopen(TMPNAME, 'w');
    if (!wh)
        return vr_ferr ? vr_ferr : DOS_ERROR;
    make_id();
    if (basic) {
        w_str("10 REM ");
        w_str(id);
        w_str(": ");
        what();
        w_str(", FROM PIXEL EDITOR\n20 REM ");
        w_num(bytes);
        w_str(" BYTES OF VERA DATA FROM LINE 1000, THEN ");
        w_num(pn * 2);
        w_str(" OF PALETTE\n");
        rems();
    } else {
        w_str("/* ");
        w_str(id);
        w_str(": ");
        what();
        w_str(" (VERA ");
        w_str(mode == M_SPRITE ? "sprite" : "tile");
        w_str(" data), from Pixel Editor */\nconst unsigned char ");
        w_str(id);
        w_byte('[');
        w_num(bytes);
        w_str("] = {\n");
    }
    for (k = 0; k < nfr; ++k)
        for (y = 0; y < fh; ++y) {
            fr_get(k, y * fw, row, fw);
            pack_row(row, packed);
            for (i = 0; i < n; ++i)
                w_val(packed[i]);
        }
    end_block();
    if (!basic) {
        w_str("};\n\n/* the palette: ");
        w_num(pn);
        w_str(" entries of VERA's 2 bytes (GB, 0R)");
        if (pn == 16) {
            w_str(", row ");
            w_num(prow);
            w_str(" (VRAM $1FA00 + ");
            w_num(prow * 32);
            w_byte(')');
        }
        w_str(" */\nconst unsigned char ");
        w_str(id);
        w_str("_pal[");
        w_num(pn * 2);
        w_str("] = {\n");
    }
    for (p = first; p < first + pn; ++p) {
        w_val(pal[p] & 255);
        w_val(pal[p] >> 8);
    }
    c_close();
    extras();
    if (wn && !werr)
        werr = FWrite(wh, iobuf, wn);
    FClose(wh);
    if (werr) {
        FDelete(TMPNAME);
        return werr;
    }
    e = commit(namebuf);
    return e;
}
