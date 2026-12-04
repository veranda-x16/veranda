/* Veranda Pictures: a picture viewer (DECISIONS V310; the plan
   veranda-dist/VERANDA_WEB_PLAN.md, section 3, stages P1-P4).

   The screen is the kernel's canvas mode (V166): 320 x 240, a byte a
   pixel, the 1 bpp screen over it for the bars' text. A picture is
   decoded by the SDK's shared decoders (src/pic: GIF's first frame, BMP;
   V324: JPEG at 1/2, 1/4 or 1/8 when that is still the size shown or
   more, turned by its EXIF orientation; PNG with Adam7 and alpha over the
   theatre) and scaled as it comes to the largest
   size that fits 320 x 240 (a small one at its size, or twice it when that
   fits) into the store, RGB565 in RAM banks; then a palette of its own
   (quant.c: median cut, 236 entries, or 235 and the theatre) and onto the
   canvas through error diffusion (pics.s: Floyd-Steinberg, serpentine),
   ordered 4 x 4 or none (D changes it); none when its colours all fit.

   (V450) This file is what must be in main RAM: what the decoders call
   back (the progress, Esc, inflate's calls), what maps the decoders'
   overlays (the opening, the palette, the drawing), the kernel's
   vectors (which map overlay 10, ui.c: the bars, the folder, the keys,
   P3's and P4's extras), the strings the kernel reads (kbuf).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include <vrcanvas.h>
#include <vrchoose.h>
#include <vrpath.h>
#include "picconf.h"
#include "pixsink.h"
#include "pictures.h"
#include <theme.h>

unsigned char ln[256];
unsigned char pic_fh;
unsigned char sbank, hbank, qbank, lbank, nbank;
static unsigned char ovbank;
unsigned char ov10bank;

char cur[64];                           /* the picture's name */
char tmp[64];
char kbuf[80];                          /* (V450) a string for the kernel (below $A000) */
unsigned char order[MAXN], nnames, idx;
unsigned char have, kind, dmode, emode, barson, slide, dirty, pend, ubase, sbase;
unsigned char left, top, sopts;
volatile unsigned int frames;
unsigned int mark, shown_at, rows_in, lastmx, lastmy;
char right[24], status[40];
unsigned char ov2bank, ov3bank, ov4bank;  /* overlay 2: quant.c; 3: bmp.c; 4: gif.c */
unsigned char ov5bank, ov6bank, ov9bank;        /* (V324) 5: jpghdr.c; 6, 7: jpegcore.s; 8: png.c, pngcore.s; 9: inflate.s */
static unsigned char ov7bank, ov8bank;
unsigned int dw, dh;                    /* the picture as shown (turned: pow_ and poh the other way) */
unsigned int pic_zn;
extern unsigned char jpg_rbank, png_bg[3], jorient;
extern unsigned int iy, joy;
unsigned int pal12[256];
unsigned long fsize;                    /* (V452) the info: the file's bytes, the time it took */
unsigned int dtime;
unsigned char pint;                     /* (png.c's pinter) */
unsigned char nframes;                  /* (V454) a GIF's frames (1: not animated) */
extern unsigned char pinter;

unsigned char qfull, qn;
unsigned char info_on;                  /* (V452) the info's box is open */
unsigned char inkpart;                  /* (V455) the bars' ink wanted from overlay 11 */

void ui_start(void);                    /* (ui.c, overlay 10) */
void ui_keys(void);
void ui_press(void);
void ui_poll(void);

#ifdef PICS_TEST
void pt_clock0(void);
void __fastcall__ pt_clock(const char *what);
#define CLOCK0() pt_clock0()
#define CLOCK(w) pt_clock(w)
#else
#define CLOCK0()
#define CLOCK(w)
#endif

unsigned char gif_open(void);
unsigned char gif_run(void);
unsigned char bmp_open(void);
unsigned char bmp_run(void);
void jrinit(void);

/* (V324) inflate.s (overlay 9) for png.c (overlay 8): its output in ln */
void pic_zstart(void)
{
    unsigned char k = RAMBANK;
    RAMBANK = ov9bank;
    z_start(0xFFFFFFFFUL);
    RAMBANK = k;
}

void __fastcall__ pic_zfeed(const unsigned char *b, unsigned int n)
{
    unsigned char k = RAMBANK;
    RAMBANK = ov9bank;
    z_feed(b, n);
    RAMBANK = k;
}

unsigned char pic_zrun(void)
{
    unsigned char r, k = RAMBANK;
    RAMBANK = ov9bank;
    r = z_run();
    pic_zn = zcount;
    RAMBANK = k;
    return r;
}

/* a message box (two lines and OK): r5, r6 */
static const struct {
    unsigned char pos;
    unsigned char t1, x1, y1, reg1;
    unsigned char t2, x2, y2, reg2;
    unsigned char ok, xo, yo;
    unsigned char end;
} msgbox = {
    DEF_DB_POS | 1,
    DBVARSTR, TXT_LN_X, TXT_LN_2_Y, 0x0C,
    DBVARSTR, TXT_LN_X, TXT_LN_3_Y, 0x0E,
    OK, DBI_X_0, DBI_Y_2,
    0
};

static void tick(void)
{
    ++frames;
}

/* the tables pics.s uses (once; the diffusion's weights in bank qbank:
   TP7 ... for a difference d of 0-255 at $B800, TN7 ... for d of -256..-1
   at $BC00, by d's low byte: (w e + 8) >> 4 of e, d clamped to -120..120) */
static void q_tables(void)
{
    unsigned char *tp = (unsigned char *)0xB800, *tn = tp + 1024;
    static const unsigned char wt[4] = { 7, 5, 3, 1 };
    unsigned char b = RAMBANK;
    unsigned int i;
    unsigned char k;
    int e, v;
    RAMBANK = qbank;
    for (i = 0; i < 256; ++i) {
        t_r8[i] = (unsigned char)(((i >> 3) << 3) | (i >> 5));
        t_b8[i] = (unsigned char)(((i & 31) << 3) | ((i & 31) >> 2));
        t_q[i] = (unsigned char)((i * 15u + 127) / 255);
        t_q16[i] = t_q[i] << 4;
        for (k = 0; k < 4; ++k) {
            e = i > 120 ? 120 : (int)i;
#define W(t, e) v = wt[k] * (e) + 8; t[k * 256 + i] = (unsigned char)(v >= 0 ? v >> 4 : -((15 - v) >> 4))
            W(tp, e);
            e = (int)i - 256;
            if (e < -120)
                e = -120;
            W(tn, e);
        }
    }
    for (i = 0; i < 256; ++i) {         /* (green: g6 = (hi & 7) << 3 | lo >> 5, g6 << 2 | g6 >> 4) */
        t_gh[i] = (unsigned char)(((i & 7) << 5) | ((i & 7) >> 1));
        t_gl[i] = (unsigned char)((i >> 5) << 2);
    }
    RAMBANK = b;
}

/*---------------------------------------------------------------- the kernel's strings */
/* (V450) the kernel reads strings below $A000: overlay 10's through kbuf */
void __fastcall__ kput(const char *s, unsigned int x, unsigned char y)
{
    strcpy(kbuf, s);
    PutString(kbuf, x, y);
}

void __fastcall__ klog(const char *s)
{
    strcpy(kbuf, s);
    LogText(kbuf);
}

static char kb2[48];
void __fastcall__ kmsg(const char *a, const char *b)
{
    strcpy(kbuf, a);
    strcpy(kb2, b);
    r5 = (unsigned int)kbuf;
    r6 = (unsigned int)kb2;
    DoDlgBox((void *)&msgbox);
}

/*---------------------------------------------------------------- the bars' status */
void crect(unsigned int x, unsigned char y, unsigned int w, unsigned char h, unsigned char c)
{
    cr[0] = (unsigned char)x;
    cr[1] = x >> 8;
    cr[2] = y;
    cr[3] = (unsigned char)w;
    cr[4] = w >> 8;
    cr[5] = h;
    cr[6] = c;
    canvas_rect();
}

void __fastcall__ ink_clear(unsigned char t, unsigned char b)
{
    SetPattern(0);
    WRectangle(0, t, 319, b);
}

void bar_status(void)
{
    if (!barson)
        return;
    SetPattern(0);
    WRectangle(190, 219, 319, 237);
    UseSystemFont();
    currentMode = SET_PLAINTEXT;
    PutString(status, 196, 223 + sbase);
}

char *__fastcall__ dec(char *p, unsigned int v)
{
    char t[6];
    unsigned char n = 0;
    do {
        t[n++] = '0' + v % 10;
        v /= 10;
    } while (v);
    while (n)
        *p++ = t[--n];
    *p = 0;
    return p;
}

/*---------------------------------------------------------------- the folder's names */
unsigned char dent[128];                /* (a directory entry: the kernel writes it) */

static unsigned char low(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

/* (nbank mapped) name a against name b, case ignored, then by bytes */
static signed char cmp(const char *a, const char *b)
{
    unsigned char x, y;
    const char *sa = a, *sb = b;
    do {
        x = low(*a++);
        y = low(*b++);
    } while (x && x == y);
    if (x != y)
        return x < y ? -1 : 1;
    return strcmp(sa, sb) < 0 ? -1 : strcmp(sa, sb) > 0;
}

/* (V455) each name's key for its quick copy (its size and date, from the
   folder's long listing: 10 bytes, after the names in bank nbank) and the
   picture's */
#define METAS ((unsigned char *)0xA000 + MAXN * 64)
unsigned char cmeta[10];

/* name n (main RAM) and its key ln[0-9] into the names (bank nbank),
   order[] by name */
void __fastcall__ nb_add(const char *n)
{
    unsigned char a, z, m, b = RAMBANK;
    RAMBANK = nbank;
    strncpy(NAMES + nnames * 64, n, 63);
    NAMES[nnames * 64 + 63] = 0;
    memcpy(METAS + nnames * 10, ln, 10);
    for (a = 0, z = nnames; a < z;) {
        m = (a + z) >> 1;
        if (cmp(NAMES + nnames * 64, NAMES + order[m] * 64) < 0)
            z = m;
        else
            a = m + 1;
    }
    memmove(order + a + 1, order + a, nnames - a);
    order[a] = nnames;
    RAMBANK = b;
    ++nnames;
}

/* the place of name n in order (0 if not there) */
unsigned char __fastcall__ nb_find(const char *n)
{
    unsigned char a, i = 0, b = RAMBANK;
    strcpy(kbuf, n);
    RAMBANK = nbank;
    for (a = 0; a < nnames; ++a)
        if (!strcmp(NAMES + order[a] * 64, kbuf))
            i = a;
    memset(cmeta, 0, 10);
    if (nnames && !strcmp(NAMES + order[i] * 64, kbuf))
        memcpy(cmeta, METAS + order[i] * 10, 10);
    RAMBANK = b;
    return i;
}

void __fastcall__ name_at(unsigned char i)
{
    unsigned char b = RAMBANK;
    RAMBANK = nbank;
    strcpy(cur, NAMES + order[i] * 64);
    memcpy(cmeta, METAS + order[i] * 10, 10);
    RAMBANK = b;
}

/*---------------------------------------------------------------- overlay 11 */
/* (V455) a call into overlay 11 (files.c) from overlay 10 */
unsigned char ov11bank;
unsigned char __fastcall__ callb(unsigned char k, unsigned char (*f)(void));
unsigned char __fastcall__ call11(unsigned char (*f)(void))
{
    return callb(ov11bank, f);
}

/* (V454) a call into overlay 4 (gif.c, anim.c) or (V457) 12 (wall.c)
   from overlay 10 */
static unsigned char ov12bank;
unsigned char __fastcall__ callb(unsigned char k, unsigned char (*f)(void))
{
    unsigned char r, b = RAMBANK;
    RAMBANK = k;
    r = f();
    RAMBANK = b;
    return r;
}

unsigned char __fastcall__ call4(unsigned char (*f)(void))
{
    return callb(ov4bank, f);
}

unsigned char __fastcall__ call12(unsigned char (*f)(void))
{
    return callb(ov12bank, f);
}

unsigned char __fastcall__ call2(unsigned char (*f)(void))
{
    return callb(ov2bank, f);
}

/* (V454) an animation's frame's colours: each GIF index's canvas entry by
   the picture's map (bank qbank: the cell's entry), its delay */
extern unsigned char amap[256], gif_pr[256], gif_pg[256], gif_pb[256];
unsigned int adelay;
void amap_make(void)
{
    unsigned char b = RAMBANK, i = 0;
    RAMBANK = qbank;
    do
        amap[i] = *((unsigned char *)0xA000 + ((unsigned int)t_q[gif_pr[i]] << 8 | t_q16[gif_pg[i]] | t_q[gif_pb[i]]));
    while (++i);
    RAMBANK = b;
}

static void clear_bank(unsigned char bank);

/* (V458) the filmstrip: n 0, a thumbnail (pq_*: the map's entries, no
   dithering); else the picture's rows above canvas row n again (its
   dithering: the same rows as all of it gives); the bank kept */
void __fastcall__ dither_top(unsigned char n)
{
    unsigned char b = RAMBANK, h = pq_h;
    unsigned long a;
    if (!n)
        dither_run(DM_NONE);
    else if (top < n) {
        crect(0, 16, 320, n - 16, THEATRE);
        a = 0x2800UL + (unsigned long)top * 320 + left;
        pq_addr[0] = (unsigned char)a;
        pq_addr[1] = (unsigned char)(a >> 8);
        pq_addr[2] = (unsigned char)(a >> 16);
        pq_w = dw;
        pq_h = top + dh < n ? (unsigned char)dh : n - top;
        dither_run(emode);
        pq_h = h;
    }
    RAMBANK = b;
}

/* (V458) a quick copy's palette (its record 0 in bank hbank) to this
   picture's entries through its map (bank qbank): amap */
void qt_trans(void)
{
    unsigned char b = RAMBANK, e = 0, *m = (unsigned char *)0xA000;
    unsigned int c;
    do {
        RAMBANK = hbank;
        c = (m[7 + 2 * e] | m[8 + 2 * e] << 8) & 0xFFF;
        RAMBANK = qbank;
        amap[e] = m[c];
    } while (++e);
    RAMBANK = b;
}

/* (V457) the wallpaper's: the store's row y into orow (dw pixels); a
   cell counted in the histogram (bank hbank: lo at $A000, hi at $B000;
   65,535 the most) */
void __fastcall__ store_row(unsigned char y)
{
    unsigned char b = RAMBANK;
    RAMBANK = rowbank[y];
    memcpy(orow, (void *)((unsigned int)rowhi[y] << 8 | rowlo[y]), dw * 2);
    RAMBANK = b;
}

void __fastcall__ hcount(unsigned int c)
{
    unsigned char b = RAMBANK, *p = (unsigned char *)0xA000 + c;
    RAMBANK = hbank;
    if (++p[0] == 0 && ++p[0x1000] == 0) {
        p[0] = 0xFF;
        p[0x1000] = 0xFF;
    }
    RAMBANK = b;
}

void wall_hist(void)
{
    clear_bank(hbank);
}

/* (V457) quant.c's wall_cut (overlay 2) */
void wall_cut(void);
void qwall(void)
{
    unsigned char b = RAMBANK;
    RAMBANK = ov2bank;
    wall_cut();
    RAMBANK = b;
}

/* (V455) the files' bank (hbank: the histogram's, free once a picture is
   shown) and stream qh: n bytes read into it (0) or written from it (1)
   from $A000 + o */
unsigned char qh;
unsigned int __fastcall__ bank_io(unsigned char w, unsigned int o, unsigned int n)
{
    unsigned char b = RAMBANK;
    RAMBANK = hbank;
    n = w ? FWrite(qh, (void *)(0xA000 + o), n) : FRead(qh, (void *)(0xA000 + o), n);
    RAMBANK = b;
    return n;
}

/* record 0 of a Colour Paint document into the files' bank: 1, 320, 240,
   the colours 1 and 0, the palette as VERA has it, zeros to 762 (its 3
   blocks); (back) its palette into pal12 */
void __fastcall__ rec0(unsigned char back)
{
    unsigned char b = RAMBANK;
    unsigned int i;
    unsigned char *p = (unsigned char *)0xA000;
    RAMBANK = hbank;
    if (back)
        memcpy(pal12, p + 7, 512);
    else {
        memset(p, 0, 762);
        p[0] = 1;
        p[1] = 320 & 255;
        p[2] = 320 >> 8;
        p[3] = 240;
        p[5] = 1;
        *(volatile unsigned char *)0x9F25 = 0;
        *(volatile unsigned char *)0x9F20 = 0x00;
        *(volatile unsigned char *)0x9F21 = 0xFA;
        *(volatile unsigned char *)0x9F22 = 0x11;
        for (i = 0; i < 512; ++i)
            p[7 + i] = *(volatile unsigned char *)0x9F23;
    }
    RAMBANK = b;
}

/* the files' bank from o to its next whole block (of 254) zeroed: the end */
unsigned int __fastcall__ bank_pad(unsigned int o)
{
    unsigned char b = RAMBANK;
    unsigned int e = (o + 253) / 254 * 254;
    RAMBANK = hbank;
    memset((void *)(0xA000 + o), 0, e - o);
    RAMBANK = b;
    return e;
}

/*---------------------------------------------------------------- opening */
/* (V458) the filmstrip: a thumbnail being decoded (any key stops it), its
   first slot's picture, the chosen one, the slots still to come (bits) */
unsigned char thumbing, st_first, st_sel, st_todo, st_prev;

/* the progress: "Opening n%" (n of 100) */
static unsigned char lastp;             /* (V459) the percent shown: drawn again only when it changes */
static void progress(unsigned int p)
{
    if (thumbing)
        return;
    if (p > 100)
        p = 100;
    if (p == lastp)
        return;
    lastp = (unsigned char)p;
    strcpy(status, "Opening ");
    strcpy(dec(status + 8, p), "%");
    bar_status();
}

/* Esc: 1 (a key else kept) */
static unsigned char esc(void)
{
    unsigned char k = GetNextChar();
    if (k && thumbing) {                /* (V458: any key stops a thumbnail; it is kept) */
        if (!pend)
            pend = k;
        return 1;
    }
    if (k == KEY_ESC)
        return 1;
    if (k && !pend)
        pend = k;
    return 0;
}

/* (picconf.h) after each input row: the progress, Esc */
unsigned char pic_hook(void)
{
    ++rows_in;
    if (!(rows_in & 15))
        progress((unsigned int)((unsigned long)rows_in * 100 / ph));
    return esc();
}

/* the store's rows (dw x dh): not across banks */
void rows_at(void)
{
    unsigned int rb = dw * 2, per = 8192 / rb, y;
    unsigned char k = 0;
    unsigned int a = 0;
    unsigned char b = sbank;
    for (y = 0; y < dh; ++y) {
        if (k == per) {
            k = 0;
            a = 0;
            ++b;
        }
        rowbank[y] = b;
        rowlo[y] = (unsigned char)(0xA000 + a);
        rowhi[y] = (0xA000 + a) >> 8;
        a += rb;
        ++k;
    }
}

/* (V451) the size shown and the decoders' pow_ x poh, the zoom's window:
   ui.c's ui_fit */
void ui_fit(void);
static void fit(void)
{
    unsigned char b = RAMBANK;
    RAMBANK = ov10bank;
    ui_fit();
    RAMBANK = b;
}

static void clear_bank(unsigned char bank)
{
    unsigned char b = RAMBANK;
    RAMBANK = bank;
    memset((void *)0xA000, 0, 0x2000);
    RAMBANK = b;
}

/* (V450) the canvas under the bars kept (0) or put back (1): the bank
   mapped as it was (pics.s maps lbank) */
void __fastcall__ bars_put(unsigned char back)
{
    unsigned char b = RAMBANK;
    if (back)
        bars_back();
    else
        bars_keep();
    RAMBANK = b;
}

/* the store's picture onto the canvas (the palette, the map: quantised) */
void draw(void)
{
    unsigned long a;
    unsigned char b = RAMBANK;
    canvas_fill(THEATRE);
    ink_clear(16, 215);                 /* (a panel's text) */
    vr_canvas_palette(pal12 + 16, 16, 240);
    a = 0x2800UL + (unsigned long)top * 320 + left;
    pq_addr[0] = (unsigned char)a;
    pq_addr[1] = (unsigned char)(a >> 8);
    pq_addr[2] = (unsigned char)(a >> 16);
    CLOCK0();
    dither_run(emode);
    CLOCK("dither");
    bars_keep();
    RAMBANK = b;
}

/* the store's picture: its palette (then draw) */
void quant(void)
{
    unsigned char ob = RAMBANK;
    qfull = dw == 320 && dh == 240;
    left = (unsigned char)((320 - dw) >> 1);
    top = (unsigned char)((240 - dh) >> 1);
    pq_w = dw;
    pq_h = (unsigned char)dh;
    dmax = qfull ? 236 : 235;
    ndist = 0;
    collide = 0;
    clear_bank(hbank);
    clear_bank(lbank);                  /* (the colours seen) */
    CLOCK0();
    hist_run();
    CLOCK("histogram");
    RAMBANK = ov2bank;
    quantise();
    RAMBANK = ob;
    CLOCK("median cut");
    emode = collide ? dmode : DM_NONE;
}

/* (V324) a JPEG: jpghdr.c's header (overlay 5), its EXIF orientation;
   jpegcore.s (6, 7) a slice at a time: the progress, Esc. 0, or PE_* */
static unsigned char open_jpg(void)
{
    unsigned char r, ob = RAMBANK;
    RAMBANK = ov5bank;
    r = jpg_open();
    porient = jorient;
    if (!r) {
        fit();
        rows_at();
        jpg_start();                    /* (pw, ph: the size decoded) */
        r = perr;
    }
    if (!r) {
        RAMBANK = ov6bank;
        jinit();
        RAMBANK = ov7bank;
        jrinit();                       /* (after jinit: VERA FX's or not) */
        RAMBANK = ov6bank;
        while (!(r = jstep(4))) {
            progress((unsigned int)((unsigned long)joy * 100 / poh));
            if (esc()) {
                r = PE_STOP;
                break;
            }
        }
        if (r == 1)
            r = 0;
    }
    RAMBANK = ob;
    return r;
}

/* (V324) VERA's layer 0 (the canvas) on or off: PNG's window is over it */
static void layer0(unsigned char on)
{
    unsigned char c = *(volatile unsigned char *)0x9F25;
    *(volatile unsigned char *)0x9F25 = c & 0x81;       /* (DCSEL 0) */
    /* (V350: the layers as the program has them, under the screen saver
       too: screenSaver's bits 4-5; one turned on ends the saver) */
    if (on)
        *(volatile unsigned char *)0x9F29 = (*(volatile unsigned char *)0x9F29 | screenSaver | 0x10) & 0x7F;
    else
        *(volatile unsigned char *)0x9F29 = (*(volatile unsigned char *)0x9F29 | screenSaver) & 0x6F;
    *(volatile unsigned char *)0x9F25 = c;
}

/* (V324) a PNG: png.c (overlay 8) with inflate.s (9), in colour, alpha
   over the theatre; the canvas hidden while its window is there. 0, or
   PE_* */
static unsigned char open_png(void)
{
    unsigned char r, ob = RAMBANK;
    RAMBANK = ov8bank;
    png_bg[0] = 0x22;                   /* (the theatre, $223) */
    png_bg[1] = 0x22;
    png_bg[2] = 0x33;
    r = png_open();
    pint = pinter;
    if (!r) {
        pmode = PM_COLOUR;
        fit();
        rows_at();
        have = 0;
        layer0(0);
        png_start();
        while (!(r = png_step(4))) {
            progress((unsigned int)((unsigned long)iy * 100 / ph));
            if (esc()) {
                r = PE_STOP;
                break;
            }
        }
        if (r == 1)
            r = 0;
        canvas_fill(THEATRE);           /* (the window's bytes gone, then shown again) */
        bars_keep();
        layer0(1);
    }
    RAMBANK = ob;
    return r;
}

/* (V450) the picture cur of kind kind decoded into the store: 0, PE_*,
   or 0xFF (the file not opened) */
unsigned char decode(void)
{
    unsigned char r, ob;
    pic_fh = vr_fopen(cur, 'r');
    if (!pic_fh)
        return 0xFF;
    FSize(pic_fh);
    fsize = r0 | (unsigned long)r1 << 16;
    dtime = frames;
    CLOCK0();
    porient = 1;
    rows_in = 0;
    lastp = 0xFF;
    if (kind == K_JPG)
        r = open_jpg();
    else if (kind == K_PNG)
        r = open_png();
    else {
        ob = RAMBANK;
        RAMBANK = kind == K_GIF ? ov4bank : ov3bank;
        r = kind == K_GIF ? gif_open() : bmp_open();
        if (!r) {
            fit();
            rows_at();
            r = kind == K_GIF ? gif_run() : bmp_run();
            if (r == 1)
                r = 0;
        }
        RAMBANK = ob;
    }
    FClose(pic_fh);
    CLOCK("decode");
    dtime = frames - dtime;
    return r;
}

static const char ptypes[] = "Pictures:JPG JPEG PNG GIF BMP";

unsigned char choose(void)
{
    unsigned char r, b = RAMBANK;
    vr_file_types = ptypes;
    dirty = 0;
    RAMBANK = ovbank;
    r = vr_file(VRF_OPEN, "Open a picture", tmp);
    RAMBANK = b;
    if (!r || !tmp[0])
        return 0;
    strcpy(cur, tmp);
    return 1;
}

/* (V456) the Save dialog: the name in tmp (it starts with it): 1, or 0
   cancelled */
static const char stitle[] = "Save as a Veranda picture";
unsigned char choose_save(void)
{
    unsigned char r, b = RAMBANK;
    vr_file_types = 0;
    dirty = 0;
    RAMBANK = ovbank;
    r = vr_file(VRF_SAVE, stitle, tmp);
    RAMBANK = b;
    return r && tmp[0];
}

void quit(void)
{
#ifdef PICS_TEST
    void pt_quit(void);
    pt_quit();
#endif
    vr_set_irq(0);
    vr_canvas_off();
    EnterDeskTop();
}

/* (the kernel's cover routine: menus and boxes over the canvas) its cards
   are zero: drawn again after the box */
static void repaint(void)
{
    dirty = 1;
}

/*---------------------------------------------------------------- the kernel's vectors */
/* (V450) each maps overlay 10 (ui.c) round its call */
static void keys(void)
{
    unsigned char b = RAMBANK;
    RAMBANK = ov10bank;
    ui_keys();
    RAMBANK = b;
}

static void press(void)
{
    unsigned char b = RAMBANK;
    RAMBANK = ov10bank;
    ui_press();
    RAMBANK = b;
}

static void poll(void)
{
    unsigned char b = RAMBANK;
    RAMBANK = ov10bank;
    ui_poll();
    RAMBANK = b;
}

int main(void)
{
    unsigned char opts = r0L;
    longNames = LONG_NAMES;
    LoadOverlay(1, 0);
    ovbank = r1L;
    LoadOverlay(2, 0);
    ov2bank = r1L;
    LoadOverlay(3, 0);
    ov3bank = r1L;
    LoadOverlay(4, 0);
    ov4bank = r1L;
    LoadOverlay(5, 0);
    ov5bank = r1L;
    LoadOverlay(6, 0);
    ov6bank = r1L;
    LoadOverlay(7, 0);
    ov7bank = jpg_rbank = r1L;
    LoadOverlay(8, 0);
    ov8bank = r1L;
    LoadOverlay(9, 0);
    ov9bank = r1L;
    LoadOverlay(10, 0);
    ov10bank = r1L;
    LoadOverlay(11, 0);
    ov11bank = r1L;
    LoadOverlay(12, 0);
    ov12bank = r1L;
    sbank = BankAlloc(STOREBANKS);
    hbank = BankAlloc(1);
    qbank = BankAlloc(1);
    lbank = BankAlloc(2);
    nbank = BankAlloc(1);
    if (!sbank || !hbank || !qbank || !lbank || !nbank) {
        r5 = (unsigned int)"Veranda Pictures needs 25";
        r6 = (unsigned int)"free RAM banks.";
        DoDlgBox((void *)&msgbox);
        EnterDeskTop();
    }
    vr_home(opts);
    q_tables();
    FontInfo(FONT_UI, 0);
    ubase = r1H;
    FontInfo(0, 0);
    sbase = r1H;
    dispBufferOn = ST_WR_FORE;          /* (the back screen is the picture's room) */
    if (vr_canvas_on(repaint))
        EnterDeskTop();
    theme_load();
    theme_palette();                    /* (entries 2-15: Look 2's, light or dark; the bars' CHROME) */
    lastmx = mouseXPos;
    lastmy = mouseYPosW;
    vr_set_irq(tick);
    otherPressVec = VR_FN(press);
    appMain = VR_FN(poll);
    keyVector = VR_FN(keys);
    LogText("PICS RUNNING");
    sopts = opts;
    RAMBANK = ov10bank;
    ui_start();
    return 0;
}
