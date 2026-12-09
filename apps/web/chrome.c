/* Veranda Web: the window's chrome (overlay 5; DECISIONS V360).

   veranda-dist/web-design/mock.py's web_chrome, made exact
   (tests/web_look.py's title_band, toolbar, sheet, scrollbar,
   status_bar), drawn with typekit:
     card rows 2-3   the title band (TITLE): the page's title, bold, centred
                     (cut with "..." past 540 pixels), the square close box;
     4-6             the toolbar (CHROME): square buttons of 3 x 3 cards with a
                     shadow: Back (1), Forward (4) (dimmed with nowhere to go),
                     Reload (7, Stop on RED while a page comes), Home (10); the
                     address field (14-53: a padlock for https, an open one for
                     http, the host in bold, the rest cut with "..."); Simplify
                     (54, the leaf); the search field (58-73); the bookmark star
                     (75);
     7-57            the page: a sheet of PAPER (cards 11-66) with an edge and a
                     shadow on a CHROME desk; the scroll bar (78-79: arrows,
                     the thumb on SELECT);
     58-59           the status bar (CHROME): what is happening in the system
                     font; while a page comes 16 cards of progress turning
                     GREEN; at the right the lines shown, or "Esc stops".
   The palette: Veranda's Look 2 (theme.h), light or dark (the settings',
   or View > Dark mode): a swap of entries 0-15, nothing drawn again. The
   menus in the Veranda look (uiLook: the bar, the highlight colour).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <theme.h>
#include <vrser.h>
#include "web.h"
#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVL5RO")
#pragma bss-name ("OVL5BSS")

#define TITLEW 540
#define HOSTW  250

/* typekit's pictures */
#define P_BACK   TP_BACK
#define P_FWD    TP_FWD
#define P_RELOAD TP_RELOAD
#define P_STOP   TP_STOP
#define P_HOME   TP_HOME
#define P_STAR   TP_STAR
#define P_LOCK   TP_LOCK
#define P_OPEN   TP_OPEN
#define P_FIND   TP_FIND
#define P_LEAF   TP_LEAF
#define P_CLOSE  TP_CLOSE

/*---------------------------------------------------------------- drawing */
static void __fastcall__ fill(unsigned int x0, unsigned int y0, unsigned int x1, unsigned int y1)
{
    tkp.x = x0;
    tkp.y = y0;
    tkp.x1 = x1;
    tkp.y1 = y1;
    tkp.f = 0;
    tk(TK_FILL);
}

static void __fastcall__ hline(unsigned int x0, unsigned int x1, unsigned int y)
{
    fill(x0, y, x1, y);
}

static void __fastcall__ box(unsigned int x0, unsigned int y0, unsigned int x1, unsigned int y1)
{
    hline(x0, x1, y0);
    hline(x0, x1, y1);
    fill(x0, y0, x0, y1);
    fill(x1, y0, x1, y1);
}

static void __fastcall__ papers(unsigned char cx, unsigned char n, unsigned char cy, unsigned char h, unsigned char c)
{
    tkp.x = cx;
    tkp.n = n;
    tkp.y = cy;
    tkp.y1 = cy + h;
    tkp.c = c;
    tk(TK_MAP);
}

/* no ink: byte columns c0 .. c1 - 1, pixel rows y0 .. y1 - 1 */
static void __fastcall__ clear(unsigned char c0, unsigned char c1, unsigned int y0, unsigned int y1)
{
    tkp.x = c0;
    tkp.x1 = c1;
    tkp.y = y0;
    tkp.y1 = y1;
    tk(TK_CLEAR);
}

/* the bookmark star filled (mock.py's starfull; typekit's picture 128 and
   more: tkp.s's 32 bytes) */
static const unsigned char starfull[32] = {
    0x00, 0x00, 0x01, 0x00, 0x03, 0x80, 0x03, 0x80, 0xFF, 0xFE, 0x7F, 0xFC, 0x3F, 0xF8, 0x1F, 0xF0, 0x1F, 0xF0, 0x3D, 0xE0,
    0x70, 0x70, 0x60, 0x0C
};
#define P_STARF 0x80
/* (V465) the panels' pictures: ptext.c's (overlay 11; the test build's 18) */
extern const char pt_text[];
extern const unsigned char pt_pics[3][32];
#ifdef WEB_TEST
extern unsigned char bOv18;
#define PT_BANK bOv18
#else
#define PT_BANK bOv11
#endif
#define P_WIFI   0x81
#define P_SCREEN 0x82
#define P_PAGE   0x83

/* picture p at x, y; dim: every other pixel ((x + y) odd) left out */
static void __fastcall__ pic(unsigned int x, unsigned int y, unsigned char p, unsigned char dim)
{
    if (p > P_STARF)
        BankCopy((void *)pt_pics[p - P_WIFI], ln, 32, PT_BANK, 0);   /* (BankCopy: ovl-ok) */
    else if (p == P_STARF)
        memcpy(ln, starfull, 32);
    tkp.s = ln;
    tkp.x = x;
    tkp.y = y;
    tkp.n = p;
    tkp.f = dim ? TF_DIM : 0;
    tk(TK_ICON);
}

/* line's n bytes: drawn (f TF_*) at x, top row y, or measured (TF_MEAS):
   the pen after */
static unsigned int __fastcall__ text(unsigned int x, unsigned int y, unsigned char n, unsigned char f)
{
    tkp.x = x;
    tkp.y = y;
    tkp.s = (unsigned char *)line;
    tkp.n = n;
    tkp.f = f;
    tk(TK_TEXT);
    return tkp.x;
}

static unsigned int __fastcall__ width(unsigned char n, unsigned char f)
{
    return text(0, 0, n, f | TF_MEAS);
}

/* line's first n bytes cut with "..." to lim pixels: its length */
static unsigned char __fastcall__ cut(unsigned char n, unsigned char f, unsigned int lim)
{
    unsigned int e, w;
    unsigned char k;
    if (width(n, f) <= lim)
        return n;
    memcpy(line + 190, "...", 3);
    tkp.s = (unsigned char *)line + 190;
    tkp.x = 0;
    tkp.n = 3;
    tkp.f = f | TF_MEAS;
    tk(TK_TEXT);
    e = tkp.x;
    for (k = w = 0; k < n; ++k) {
        tkp.s = (unsigned char *)line + k;
        tkp.x = w;
        tkp.n = 1;
        tk(TK_TEXT);
        if (tkp.x + e > lim)
            break;
        w = tkp.x;
    }
    memcpy(line + k, "...", 3);
    return k + 3;
}

static void __fastcall__ button(unsigned char x, unsigned char p, unsigned char paper, unsigned char dim)
{
    unsigned int X0 = x * 8 + 1, X1 = (x + 3) * 8 - 2;
    papers(x, 3, 4, 3, paper);
    box(X0, 33, X1, 54);
    hline(X0 + 1, X1, 55);
    fill(X1 + 1, 34, X1 + 1, 55);
    pic(((X0 + X1 + 1) >> 1) - 8, 37, p, dim);
}

static void __fastcall__ field(unsigned char x, unsigned char w)
{
    papers(x, w, 4, 3, PAPER);
    box(x * 8 + 1, 33, (x + w) * 8 - 2, 54);
}

/*---------------------------------------------------------------- the parts */

void c_title_o(void)
{
    unsigned char n;
    papers(0, 80, 2, 2, TITLE);
    clear(0, 80, 16, 32);
    if (title[0])
        n = strlen(strcpy(line, title));
    else if (host[0] && fbusy && !fpic)
        n = strlen(strcat(strcat(strcpy(line, "Reading "), host), "..."));
    else
        n = strlen(strcpy(line, "Veranda Web"));
    n = cut(n, TF_BOLD, TITLEW);
    text(320 - (width(n, TF_BOLD) >> 1), 18, n, TF_BOLD);
    pic(626, 19, P_CLOSE, 0);
    hline(0, 639, 31);
}

/* the address field's text: the address (host bold, the rest), or what is
   typed (in line, n bytes; ui.c's: its cursor after it) */
void __fastcall__ c_field_o(unsigned char typed)
{
    const char *u = fbusy && !fpic ? hurl : cur, *p, *q;
    unsigned int x, x0;
    unsigned char n, https;
    clear(15, 53, 34, 54);
    papers(14, 40, 4, 3, PAPER);
    box(113, 33, 430, 54);
    if (typed) {
        n = strlen(line);
        x = 134;
        while (n && width(n, 0) > 290) {        /* (the end shown: the cursor's) */
            memmove(line, line + 1, n);
            --n;
        }
        x = text(x, 38, n, 0);
        fill(x + 1, 37, x + 1, 50);
        return;
    }
    https = !strncmp(u, "https:", 6) || !strncmp(u, "veranda:", 8);
    pic(116, 36, https ? P_LOCK : P_OPEN, 0);
    p = strstr(u, "://");
    if (!p) {
        if (u[0] != 'v')
            return;
        p = u + 8;                      /* (a page of ours: its name, as a host) */
    } else
        p += 3;
    q = strchr(p, '/');
    n = q ? q - p : strlen(p);
    if (n > 150)
        n = 150;
    memcpy(line, p, n);
    n = cut(n, TF_BOLD, HOSTW);
    x = text(134, 38, n, TF_BOLD);
    if (!q)
        return;
    /* the rest: two characters at a time off its end until it fits, then "..." */
    x0 = strlen(q);                     /* (at most 180, its length's parity kept: two at a time come off) */
    n = x0 > 180 ? 180 - ((x0 ^ 180) & 1) : x0;
    memcpy(line, q, n);
    if (n > 2 && width(n, 0) > 422 - x) {
        do
            n -= 2;
        while (width(n, 0) > 422 - x && n > 2);
        memcpy(line + n - 1, "...", 3);
        n += 2;
    }
    text(x, 38, n, 0);
}

void c_tool_o(void)
{
    papers(0, 80, 4, 3, CHROME);
    clear(0, 80, 32, 56);
    button(1, P_BACK, PAPER, !hpos);
    button(4, P_FWD, PAPER, hpos + 1 >= hn);
    button(7, fbusy || pbusy ? P_STOP : P_RELOAD, fbusy || pbusy ? RED : PAPER, 0);
    button(10, P_HOME, PAPER, 0);
    c_field_o(0);
    button(54, P_LEAF, PAPER, 0);
    c_search_o();
    button(75, v_star ? P_STARF : P_STAR, v_star ? YELLOW : PAPER, 0);
    hline(0, 639, 55);
}

/* the search field (V372): "Search", or its words (their end shown) and,
   typed into, a cursor */
void c_search_o(void)
{
    unsigned char n;
    unsigned int x;
    clear(59, 74, 34, 54);
    field(58, 16);
    pic(468, 36, P_FIND, 0);
    if (!sbuf[0] && !v_sedit) {
        text(486, 38, strlen(strcpy(line, "Search")), 0);
        return;
    }
    n = strlen(strcpy(line, sbuf));
    while (n && width(n, 0) > 96) {
        memmove(line, line + 1, n);
        --n;
    }
    x = text(486, 38, n, 0);
    if (v_sedit)
        fill(x + 1, 37, x + 1, 50);
}

void c_sheet_o(void)
{
    papers(0, 78, BROW, SHOWN, CHROME);
    papers(11, 56, BROW, SHOWN, PAPER);
    clear(0, 78, BODYY, BODYY + SHOWN * 8);
    fill(88, BODYY, 88, BODYY + SHOWN * 8 - 1);
    fill(535, BODYY, 535, BODYY + SHOWN * 8 - 1);
    fill(536, BODYY + 2, 536, BODYY + SHOWN * 8 - 1);
}

static unsigned int tha, thb;           /* the thumb drawn */

/* the scroll bar: whole (all), else its thumb if it moved */
void __fastcall__ c_scroll_o(unsigned char all)
{
    unsigned int a, b, y;
    unsigned char i, r;
    a = (BROW + 2) * 8 + 2;
    b = (BROW + SHOWN - 2) * 8 - 3;
    if (doc_tot > SHOWN) {
        y = b - a;
        b = a + (unsigned int)((unsigned long)y * (v_top + SHOWN) / doc_tot);
        a += (unsigned int)((unsigned long)y * v_top / doc_tot);
        if (b < a + 12)
            b = a + 12;
    }
    if (!all) {
        if (a == tha && b == thb)
            return;
        /* the track between the arrows again */
        papers(78, 2, BROW + 2, SHOWN - 4, CHROME);
        clear(78, 80, (BROW + 2) * 8, (BROW + SHOWN - 2) * 8);
        fill(624, (BROW + 2) * 8, 624, (BROW + SHOWN - 2) * 8 - 1);
        goto thumb;
    }
    papers(78, 2, BROW, SHOWN, CHROME);
    clear(78, 80, BODYY, BODYY + SHOWN * 8);
    fill(624, BODYY, 624, BODYY + SHOWN * 8 - 1);
    for (r = 0; r < 2; ++r) {
        y = (r ? BROW + SHOWN - 2 : BROW) * 8;
        box(625, y + 1, 638, y + 14);
        for (i = 0; i < 4; ++i)
            hline(631 - i, 631 + i, y + (r ? 10 - i : 5 + i));
    }
thumb:
    tha = a;
    thb = b;
    papers(78, 2, a >> 3, ((b - a) >> 3) + 1, SELECT);
    box(626, a, 637, b);
    for (y = ((a + b) >> 1) - 2; y <= ((a + b) >> 1) + 2; y += 2)
        hline(629, 634, y);
}

void c_status_o(void)
{
    unsigned char n, on;
    papers(0, 80, 58, 2, CHROME);
    clear(0, 80, 464, 480);
    hline(0, 639, 464);
    text(6, 468, strlen(strcpy(line, msg)), TF_SYS);
    if (fbusy && fpage && hlen != 0xFFFFFFFFUL && hlen) {
        on = (unsigned char)((32 * (hrx < hlen ? hrx : hlen) + hlen) / (2 * hlen));
        if (on)
            papers(44, on, 58, 2, GREEN);
        box(352, 466, 479, 477);
    }
    n = strlen(strcpy(line, right));
    if (n)
        text(634 - width(n, TF_SYS), 468, n, TF_SYS);
}

void c_all_o(void)
{
    c_title_o();
    c_tool_o();
    c_sheet_o();
    c_scroll_o(1);
    c_status_o();
}

/*---------------------------------------------------------------- the palette, the menus */
static const unsigned int look[2][16] = {
    { 0x0FFF, 0x0223, 0x0DDE, 0x0EEF, 0x09CF, 0x0ACE, 0x0FD5, 0x0F87,
      0x08D9, 0x0B9F, 0x0FA5, 0x06CE, 0x036A, 0x08BE, 0x07A8, 0x0DAC },
    { 0x0334, 0x0EEF, 0x0223, 0x0223, 0x0357, 0x0346, 0x0A82, 0x0A44,
      0x0385, 0x0649, 0x0A62, 0x0278, 0x0124, 0x0247, 0x0343, 0x0535 },
};
static const unsigned char hilites[4] = { SELECT, 0, CHROME, GREEN };
static unsigned int paper0, ink0;

#define VCTRL  (*(volatile unsigned char *)0x9F25)
#define VAL    (*(volatile unsigned char *)0x9F20)
#define VAM    (*(volatile unsigned char *)0x9F21)
#define VAH    (*(volatile unsigned char *)0x9F22)
#define VD0    (*(volatile unsigned char *)0x9F23)

/* palette entries 0-15: Look 2's, light (the settings' paper and ink) or dark */
void c_palette_o(void)
{
    unsigned char i;
    unsigned int v;
    VCTRL = 0;
    VAL = 0;
    VAM = 0xFA;
    VAH = 0x11;
    for (i = 0; i < 16; ++i) {
        v = i > 1 || v_dark ? look[v_dark][i] : i ? ink0 : paper0;
        VD0 = v & 255;
        VD0 = v >> 8;
    }
    tk(TK_ROW15);                       /* (a covered card: the paper, V101) */
}

/* the settings' theme (theme.h's theme_load): dark mode, the menus' highlight */
void c_theme_o(void)
{
    unsigned char *p = ln, h;
    SysPrefs(PREFS_GET, p);
    paper0 = p[0] | p[1] << 8;
    ink0 = p[2] | p[3] << 8;
    v_dark = p[PREFS_LOOK] & LOOK_DARK;
    if (!(p[PREFS_THEME] & THEME_SET))
        h = TITLE;                      /* (Sunroom, V132) */
    else if (p[PREFS_LOOK] & LOOK_V2)
        h = p[PREFS_HILITE] & 15;
    else if ((p[PREFS_THEME] & 7) < 4)
        h = hilites[p[PREFS_THEME] & 7];
    else
        h = SELECT;
    uiLook = LOOK_BAR | h;
    uiFont = FONT_UI;
}

/*---------------------------------------------------------------- the status bar's texts */
static char *__fastcall__ kb(char *p, unsigned long n)
{
    p = unum(p, n / 1024);
    *p++ = '.';
    p = unum(p, n * 10 / 1024 % 10);
    return strcpy(p, " KB") + 3;
}

/* (ui.c's, overlay 1's room) the status bar's texts: e 0xFF the progress
   while a page comes (msg: the host, the bytes, the speed; right "Esc
   stops"), else a page's end (H_*, t its frames) */
void __fastcall__ d_msg_o(unsigned char e, unsigned int t)
{
    char *p;
    unsigned int f;
    if (e == 0xFF) {
        strcpy(msg, fpage ? "" : "Asking ");
        strncat(msg, host, 50);
        if (fpage) {
            strcat(msg, ": ");
            p = kb(msg + strlen(msg), hrx);
            if (hlen != 0xFFFFFFFFUL) {
                strcpy(p, " of ");
                p = kb(p + 4, hlen);
            }
            f = ser_now() - ft0;
            strcpy(p, ", ");
            strcpy(kb(p + 2, f ? hrx * 60 / f : 0), "/s");
        } else
            strcat(msg, " ...");
        strcpy(right, "Esc stops");
        return;
    }
    strcpy(msg, host);
    strcat(msg, ": ");
    p = kb(msg + strlen(msg), fout);
    if (hgzip) {
        strcpy(p, " (");
        p = kb(p + 2, hrx);
        strcpy(p, " sent compressed)");
        p += 17;
    }
    strcpy(p, ", ");
    p = unum(p + 2, doc_links);
    strcpy(p, " links, ");
    p = unum(p + 8, (t + 30) / 60);
    strcpy(p, " s");
    if (hstatus != 200) {
        strcat(msg, ", status ");
        unum(msg + strlen(msg), hstatus);
    }
    if (doc_full)
        strcat(msg, ", cut (too long)");
    if (fgzbad)
        strcat(msg, ", gzip damaged");
    if (hdown)
        strcat(msg, ", not encrypted");
    if (e == H_ECANCEL)
        strcat(msg, ", stopped");     /* (a drop, a timeout: the panel says so, V465) */
}

/*---------------------------------------------------------------- a failed fetch's panel (V465) */
/* veranda-dist/web-design/mock.py's panel and button (the mock-ups
   web-error and web-offline): cards 18-59 by 14-33 on PAPER, its head
   (3 card rows: YELLOW, RED for no modem) with a picture and its words in
   bold, its lines, three buttons (the first on SELECT; mock.py's widths:
   the label's + 46 pixels, in cards) at card row 30; its shadow on cards
   60 and 34; the ink there cleared first (tests/web_look.py's panel is
   the same). Its words and pictures are ptext.c's (overlay 11), copied
   into rel (free while a panel is drawn) and ln. */
static const unsigned char pbx[6] = { 20, 33, 49, 20, 33, 46 }, pbw[6] = { 12, 15, 8, 12, 12, 8 };
static const unsigned char pbp[6] = { P_RELOAD, P_LEAF, P_BACK, P_RELOAD, P_STAR, P_PAGE };
static const unsigned char pbt[6] = { 17, 18, 19, 17, 20, 21 };

/* word i of ptext.c's (in rel) */
static const char *__fastcall__ pt(unsigned char i)
{
    const char *p = rel;
    while (i--)
        p += strlen(p) + 1;
    return p;
}

static void __fastcall__ say(unsigned int y, unsigned char i)
{
    text(156, y, strlen(strcpy(line, pt(i))), 0);
}

/* panel v_panel (PK_*) over the page; msg its status text: its head's, or
   no modem's, no card's */
void c_panel_o(void)
{
    unsigned char k = v_panel, o = k == PK_OFF ? 3 : 0, i, x, w;
    unsigned int x0, x1, sx, tw;
    char *p;
    BankCopy((void *)pt_text, rel, PT_TEXT, PT_BANK, 0);    /* (BankCopy: ovl-ok) */
    papers(PANELX, PANELW + 1, PANELY, PANELH + 1, PAPER);
    papers(PANELX, PANELW, PANELY, 3, o ? RED : YELLOW);
    clear(PANELX, PANELX + PANELW + 1, PANELY * 8, (PANELY + PANELH + 1) * 8);
    box(144, 112, 479, 271);
    fill(147, 272, 481, 273);
    fill(480, 115, 481, 273);
    hline(144, 479, 136);
    pic(152, 116, o ? P_WIFI : P_SCREEN, 0);
    if (o)
        strcpy(msg, pt(0));             /* "Not connected" */
    else
        strcat(strcpy(msg, host), pt(k == PK_IDLE ? 2 : k == PK_DROP ? 3 : 1));
    text(174, 118, strlen(strcpy(line, msg)), TF_BOLD);
    if (o) {
        say(146, 4);
        say(162, 5);
        strcpy(msg, pt(ferr == H_ENOCARD ? 6 : 7));
    } else {
        say(146, k == PK_CONN && htls ? 12 : 6 + k);
        if (k >= PK_IDLE && fpage)
            say(162, 13);
        p = strcpy(strcpy(line, pt(14)) + 9, host);    /* "Address: host, port n[, TLS]" */
        p = unum(strcpy(p + strlen(p), pt(15)) + 7, hport);
        if (htls)
            strcpy(p, pt(16));
        text(156, 194, strlen(line), 0);
    }
    for (i = o; i < o + 3; ++i) {       /* the buttons */
        x = pbx[i];
        w = pbw[i];
        papers(x, w, PANELY + PANELH - 4, 3, i == o ? SELECT : PAPER);
        x0 = x * 8 + 1;
        x1 = (x + w) * 8 - 2;
        box(x0, 241, x1, 262);
        hline(x0 + 1, x1, 263);
        fill(x1 + 1, 242, x1 + 1, 263);
        tw = width(strlen(strcpy(line, pt(pbt[i]))), 0);
        sx = ((x0 + x1 + 1) >> 1) - ((tw + 18) >> 1);
        pic(sx, 245, pbp[i], 0);
        text(sx + 18, 247, strlen(line), 0);
    }
}

/* the panel's button at (nv_a, card row nv_k): 1-3, 0 none */
unsigned char c_phit_o(void)
{
    unsigned char i, x = nv_a >> 3, o = v_panel == PK_OFF ? 3 : 0;
    if (nv_k >= PANELY + PANELH - 4 && nv_k < PANELY + PANELH - 1)
        for (i = 0; i < 3; ++i)
            if (x >= pbx[o + i] && x < pbx[o + i] + pbw[o + i])
                return i + 1;
    return 0;
}
