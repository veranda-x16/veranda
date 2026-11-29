/*
 * init.c -- Veranda Composer's start (overlay 16, with fwrite.c and imp.c: co.h), run once: the
 * kernel's two fonts taken for the fast text (ft.s, DECISIONS V219).
 *
 * Each glyph of each font (the UI font, then the system font), characters
 * 32-126, is drawn alone by the kernel itself on the screen before the
 * program draws anything, and its rows are read back from VRAM into the
 * fonts' bank (ft.s has its layout), with the widths the kernel gives
 * (GetCharWidth). So the fast text is the kernel's own letters, whatever
 * the kernel's fonts are. (cc65 got `g &= <an expression>` wrong here: the masks are made in
 * steps.)
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"

#pragma code-name ("OVERLAY16")
#pragma rodata-name ("OVL16RO")
#pragma data-name ("OVL16DATA")
#pragma bss-name ("OVL16BSS")

#define VADDR_L (*(volatile unsigned char *)0x9F20)
#define VADDR_M (*(volatile unsigned char *)0x9F21)
#define VADDR_H (*(volatile unsigned char *)0x9F22)
#define VDATA0  (*(volatile unsigned char *)0x9F23)
#define VCTRL   (*(volatile unsigned char *)0x9F25)
#define CAP_Y   200

static unsigned char wid[96];

/* 3 bytes of the bitmap's row y from byte b, into vb */
static unsigned char vb[3];
static void vread3(unsigned int y, unsigned char b)
{
    unsigned int a = y * 80 + b;
    asm("php");
    asm("sei");
    VCTRL = 0;
    VADDR_L = (unsigned char)a;
    VADDR_M = (unsigned char)(a >> 8);
    VADDR_H = 0x10;                     /* (VRAM 0, step 1) */
    vb[0] = VDATA0;
    vb[1] = VDATA0;
    vb[2] = VDATA0;
    asm("plp");
}

static void capture(unsigned char f)
{
    unsigned char c, h, r, n, base;
    unsigned int off, g, m;
    unsigned char *const fbase = (unsigned char *)(f ? 0xAC00 : 0xA000);
    if (f)
        UseSystemFont();
    else
        UseFont(FONT_UI);
    h = curHeight;
    base = baselineOffset;
    for (c = 0; c < 96; ++c)
        wid[c] = c < 95 ? GetCharWidth(c + 32) : wid['?' - 32];
    /* the header: the widths, the height, the baseline; the glyphs' offsets */
    memcpy(fbuf, wid, 96);
    fbuf[0x60] = h;
    fbuf[0x61] = base;
    bk_put(ft_bank, fbase, fbuf, 0x80);
    for (c = 0; c < 96; ++c) {
        off = 0x140 + (unsigned int)c * h * 2;
        fbuf[c] = (unsigned char)off;
        fbuf[0x60 + c] = (unsigned char)(off >> 8);
    }
    bk_put(ft_bank, fbase + 0x80, fbuf, 0xC0);
    /* each glyph drawn alone by the kernel at x = 16 and read back: h bytes
       (each row's left 8 pixels), then h (the next 8), left aligned, cut to its width less its last column (the
       spacing: blank in both fonts; drawn alone, the kernel leaves a stray
       pixel there on %, @ and W that its strings do not show) */
    SetPattern(0);
    currentMode = 0;
    fname[1] = 0;
    for (c = 0; c < 96; ++c) {
        fname[0] = c < 95 ? c + 32 : '?';
        WRectangle(0, CAP_Y, 63, CAP_Y + 15);
        WPutString(fname, 16, CAP_Y + base);
        m = 0xFFFFu;
        if (wid[c] < 17)
            m <<= 17 - wid[c];
        for (r = 0; r < h; ++r) {
            vread3(CAP_Y + r, 2);
            g = (unsigned int)vb[0] << 8 | vb[1];
            g = g & m;
            fbuf[r] = (unsigned char)(g >> 8);
            fbuf[h + r] = (unsigned char)g;
        }
        n = h + h;
        bk_put(ft_bank, fbase + 0x140 + (unsigned int)c * h * 2, fbuf, n);
    }
    WRectangle(0, CAP_Y, 639, CAP_Y + 15);
    UseSystemFont();
}

void ft_capture(void)
{
    dispBufferOn = ST_WR_FORE;
    capture(0);
    capture(1);
}

