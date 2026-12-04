/* Veranda Console (DECISIONS V403): the console's text, as the runtime's
   (vbio.s con_putc, con_newline): CON_H rows of CON_W characters, a ring
   in the runtime's bank cbank (ctop its first row), the cursor at (ccy,
   ccol), a row's dirty flag in cdirty, a pending scroll in cscroll; main.c's
   con_flush draws them. A row that scrolls off the top goes to the
   scrollback (vbcon.s's ring: con_sb, con_sbh, con_sbp, con_sbn), as the
   runtime's own lines do. The view back (PgUp, the wheel) draws rows of
   the scrollback and the screen; a selection is whole rows of the view.

   MIT licence (LICENSE). */
#include <string.h>
#include <theme.h>
#include <vrwin.h>
#include <scrap.h>
#include "con.h"

static const struct vrwin win = { 0, 2, 80, 58, 0, 2, 0 };
unsigned char anc_y, vofs, sel_on, sel_a, sel_b, cur_x, cur_y, cur_on;
static unsigned char drag;
unsigned char nolog;                    /* (the test build: rows not logged while the line is drawn) */
static unsigned char rb[W + 2];         /* a row (main RAM: the kernel reads it) */

/* row y of the screen in cbank */
static unsigned char *rowa(unsigned char y)
{
    unsigned char r = ctop + y;
    if (r >= H)
        r -= H;
    return (unsigned char *)0xA000 + r * W;
}

#ifdef IDE_TEST
#define EMU_OUT (*(volatile unsigned char *)0x9FBB)
/* (the test build) a finished line to the emulator's console, as the
   runtime's (vbload.s _vb_logline): "VB| " and its ccol characters */
static void log_row(void)
{
    unsigned char i, *p;
    EMU_OUT = 'V';
    EMU_OUT = 'B';
    EMU_OUT = '|';
    EMU_OUT = ' ';
    RAMBANK = cbank;
    p = rowa(ccy);
    for (i = 0; i < ccol; ++i)
        EMU_OUT = p[i];
    RAMBANK = appBank;
    EMU_OUT = 10;
}
#endif

#ifdef IDE_TEST
static void out(const char *s)
{
    while (*s)
        EMU_OUT = *s++;
}

static void outn(unsigned char n)
{
    if (n >= 100)
        EMU_OUT = '0' + n / 100;
    if (n >= 10)
        EMU_OUT = '0' + n / 10 % 10;
    EMU_OUT = '0' + n % 10;
}

static void view_row(unsigned char y);
/* (the test build: the player's 'L' n) the state, then the rows shown */
void __fastcall__ con_log(unsigned char n)
{
    unsigned char y, k;
    out("CON STATE ");
    outn(n);
    out(" ");
    out(cwd);
    out(" |");
    out(ln);
    out("| ");
    outn(ln_c);
    out(" ");
    outn(vofs);
    out(" ");
    outn(sel_on);
    out(" ");
    outn(busy);
    EMU_OUT = 10;
    for (y = 0; y < H; ++y) {
        view_row(y);
        for (k = W; k && rb[k - 1] == ' '; --k)
            ;
        if (!k)
            continue;
        out("CON ROW ");
        outn(y);
        EMU_OUT = ' ';
        rb[k] = 0;
        out((char *)rb);
        EMU_OUT = 10;
    }
    out("CON END\n");
}
#endif

void __fastcall__ scr_put(unsigned char c)
{
    if (ccol >= W)
        scr_nl();
    RAMBANK = cbank;
    rowa(ccy)[ccol] = c;
    RAMBANK = appBank;
    cdirty[ccy] = 1;
    ++ccol;
}

void __fastcall__ scr_puts(const char *s)
{
    while (*s)
        scr_put(*s++);
}

void __fastcall__ scr_line(const char *s)
{
    scr_puts(s);
    scr_nl();
}

void scr_endl(void)
{
    if (ccol)
        scr_nl();
}

/* the top row into the scrollback (vbcon.s con_sbrow's way) */
static void sb_push(unsigned char y)
{
    if (!con_sb)
        return;
    RAMBANK = cbank;
    memcpy(rb, rowa(y), W);
    RAMBANK = con_sb;
    memcpy(con_sbp, rb, W);
    RAMBANK = appBank;
    if (con_sbn < SBROWS)
        ++con_sbn;
    if (++con_sbh == SBROWS) {
        con_sbh = 0;
        con_sbp = (unsigned char *)0xA000;
    } else
        con_sbp += W;
}

void scr_nl(void)
{
#ifdef IDE_TEST
    if (!nolog)
        log_row();
#endif
    ccol = 0;
    if (ccy < H - 1) {
        ++ccy;
        return;
    }
    sb_push(0);
    if (anc_y)
        --anc_y;
    if (sel_on) {
        if (sel_a) --sel_a;
        if (sel_b) --sel_b;
    }
    if (++ctop == H)
        ctop = 0;
    if (cscroll < H)
        ++cscroll;
    memmove(cdirty, cdirty + 1, H - 1);
    cdirty[H - 1] = 1;
    RAMBANK = cbank;
    memset(rowa(H - 1), ' ', W);
    RAMBANK = appBank;
}

void scr_cls(void)
{
    unsigned char y;
    for (y = 0; y < ccy; ++y)           /* (what was there: into the scrollback) */
        sb_push(y);
    RAMBANK = cbank;
    for (y = 0; y < H; ++y)
        memset((unsigned char *)0xA000 + y * W, ' ', W);
    RAMBANK = appBank;
    ctop = ccy = ccol = 0;
    cscroll = 0;
    memset(cdirty, 1, H);
    sel_on = 0;
}

/* screen row y of the view (vofs rows back) into rb */
static void view_row(unsigned char y)
{
    unsigned int g = con_sbn - vofs + y;
    int r;
    if (g < con_sbn) {
        r = (int)con_sbh - (int)con_sbn + (int)g;
        if (r < 0)
            r += SBROWS;
        RAMBANK = con_sb;
        memcpy(rb, (unsigned char *)0xA000 + r * W, W);
    } else {
        RAMBANK = cbank;
        memcpy(rb, rowa((unsigned char)(g - con_sbn)), W);
    }
    RAMBANK = appBank;
}

static unsigned char in_sel(unsigned char y)
{
    unsigned char lo = sel_a, hi = sel_b;
    if (lo > hi) {
        lo = sel_b;
        hi = sel_a;
    }
    return sel_on && y >= lo && y <= hi;
}

static void put_row(unsigned char y, unsigned char inv)
{
    unsigned char keep = dispBufferOn;
    dispBufferOn = ST_WR_FORE;
    PutCards(rb, vb_font, X0, W, (Y0 + y) * 8, inv);
    dispBufferOn = keep;
}

void scr_show(void)
{
    unsigned char y, c;
    if (vofs)
        return;
    con_flush();
    if (sel_on)
        for (y = 0; y < H; ++y)
            if (in_sel(y)) {
                view_row(y);
                put_row(y, 1);
                cdirty[y] = 1;
            }
    if (cur_on && cur_x < W && cur_y < H && !in_sel(cur_y)) {
        RAMBANK = cbank;
        c = rowa(cur_y)[cur_x];
        RAMBANK = appBank;
        rb[0] = c;
        dispBufferOn = ST_WR_FORE;
        PutCards(rb, vb_font, X0 + cur_x, 1, (Y0 + cur_y) * 8, 1);
        cdirty[cur_y] = 1;
    }
}

void scr_all(void)
{
    cscroll = 0;
    memset(cdirty, 1, H);
    scr_show();
}

static char sline[48];
void __fastcall__ scr_view(int d)
{
    int v = (int)vofs + d;
    unsigned char y;
    if (v < 0 || !d)
        v = 0;
    if (v > con_sbn)
        v = con_sbn;
    if (v == vofs && d)
        return;
    vofs = (unsigned char)v;
    sel_on = 0;
    if (!vofs) {
        scr_status(0);
        scr_all();
        return;
    }
    for (y = 0; y < H; ++y) {
        view_row(y);
        put_row(y, 0);
    }
    strcpy(sline, "Back ");
    y = strlen(sline);
    rb[0] = 0;
    {
        unsigned char n = vofs, i = 0;
        char t[4];
        do {
            t[i++] = '0' + n % 10;
            n /= 10;
        } while (n);
        while (i)
            sline[y++] = t[--i];
        sline[y] = 0;
    }
    strcat(sline, " lines: PgDn or End goes back");
    scr_status(sline);
}

/*---------------------------------------------------------------
  the window, its menus and status bar
 ---------------------------------------------------------------*/
struct item { const char *text; unsigned char type; void *p; };
struct menu3 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[3]; };
void m_about(void), m_help(void), m_quit(void), m_copy(void), m_paste(void), m_cls(void);
void m_run(void), m_list(void), m_new(void);
static struct menu3 mcon = { 16, 16 + 3 * 16, 0, 0, VERTICAL | 3, {
    { "About Veranda Console", MENU_ACTION, m_about }, { "Help\tF1", MENU_ACTION, m_help },
    { "\x1f" "Quit\tCtrl Q", MENU_ACTION, m_quit } } };
static struct menu3 medit = { 16, 16 + 3 * 16, 0, 0, VERTICAL | 3, {
    { "Copy\tCtrl C", MENU_ACTION, m_copy }, { "Paste\tCtrl V", MENU_ACTION, m_paste },
    { "\x1f" "Clear screen\tCtrl L", MENU_ACTION, m_cls } } };
static struct menu3 mprog = { 16, 16 + 3 * 16, 0, 0, VERTICAL | 3, {
    { "Run\tCtrl R", MENU_ACTION, m_run }, { "List", MENU_ACTION, m_list },
    { "\x1f" "New", MENU_ACTION, m_new } } };
static struct menu3 mbar = { 0, 15, 0, 0, HORIZONTAL | UN_CONSTRAINED | 3, {
    { "Console", SUB_MENU, &mcon }, { "Edit", SUB_MENU, &medit }, { "Program", SUB_MENU, &mprog } } };
static unsigned char laid;

static unsigned int strw(const char *s)
{
    unsigned int w = 0;
    unsigned char c;
    while ((c = *s++) != 0)
        if (c == 9)
            w += 24;
        else if (c != 0x1F)
            w += GetCharWidth(c);
    return w;
}

/* (the IDE's cmd_layout) each menu under its name, as wide as its items */
static void layout(void)
{
    static struct menu3 *const subs[3] = { &mcon, &medit, &mprog };
    unsigned int x = 0, w, m;
    unsigned char i, k;
    UseFont(FONT_UI);
    for (i = 0; i < 3; ++i) {
        m = 0;
        for (k = 0; k < 3; ++k)
            if ((w = strw(subs[i]->i[k].text)) > m)
                m = w;
        subs[i]->left = x;
        subs[i]->right = x + m + 8;
        x += strw(mbar.i[i].text) + 8;
    }
    mbar.right = x + 64;
    UseSystemFont();
    laid = 1;
}

void scr_window(void)
{
    dispBufferOn = ST_WR_FORE | ST_WR_BACK;
    clipOn = 0;
    theme_palette();
    theme_menus();
    uiLook |= LOOK_OWNKEYS;             /* (V520) Ctrl C copies or stops a job: the keys are con_key's */
    if (!laid)
        layout();
    DoMenu((void *)&mbar, 0);
    vr_win(&win, "Veranda Console");
    vofs = 0;
    scr_status(0);
    scr_all();
}

/* the bar again (after a run: the runtime's bar was there) */
void scr_bar(void)
{
    dispBufferOn = ST_WR_FORE | ST_WR_BACK;
    theme_menus();
    uiLook |= LOOK_OWNKEYS;
    DoMenu((void *)&mbar, 0);
}

void __fastcall__ scr_status(const char *right)
{
    static char l[PATHMAX + 12];
    unsigned char keep = dispBufferOn;
    strcpy(l, "Folder: ");
    strcat(l, cwd);
    dispBufferOn = ST_WR_FORE | ST_WR_BACK;
    vr_win_status(&win, l, right ? right : (busy ? "Busy (Ctrl+C stops it)" : "Ready"));
    dispBufferOn = keep;
}

/*---------------------------------------------------------------
  the selection: whole rows, by the pointer; Copy
 ---------------------------------------------------------------*/
static unsigned char row_at(void)
{
    int y = (int)(mouseYPosW >> 3) - Y0;
    if (y < 0)
        y = 0;
    if (y >= H)
        y = H - 1;
    return (unsigned char)y;
}

void scr_press(void)
{
    unsigned int y = mouseYPosW;
    if (mouseData & 0x80) {             /* released */
        drag = 0;
        return;
    }
    if (y < Y0 * 8 || y >= (Y0 + H) * 8 || running)
        return;
    if (sel_on)
        memset(cdirty, 1, H);
    sel_on = 1;
    sel_a = sel_b = row_at();
    drag = 1;
    if (vofs) {
        unsigned char r;
        for (r = 0; r < H; ++r) {
            view_row(r);
            put_row(r, in_sel(r));
        }
    } else
        scr_show();
}

void scr_drag(void)
{
    unsigned char y, lo, hi;
    if (!drag)
        return;
    if (!(mouseButtons & 1)) {
        drag = 0;
        return;
    }
    y = row_at();
    if (y == sel_b)
        return;
    lo = y < sel_b ? y : sel_b;
    hi = y < sel_b ? sel_b : y;
    sel_b = y;
    if (vofs) {
        for (y = 0; y < H; ++y) {
            view_row(y);
            put_row(y, in_sel(y));
        }
        return;
    }
    memset(cdirty + lo, 1, hi - lo + 1);
    scr_show();
}

void scr_copy(void)
{
    char *buf = (char *)dynbase;        /* (main RAM's room for names: free now) */
    unsigned int n = 0;
    unsigned char y, lo = sel_a, hi = sel_b, k;
    if (!sel_on)
        return;
    if (lo > hi) {
        lo = sel_b;
        hi = sel_a;
    }
    for (y = lo; y <= hi; ++y) {
        view_row(y);
        for (k = W; k && rb[k - 1] == ' '; --k)
            ;
        if (n + k + 1 >= 2000)
            break;
        memcpy(buf + n, rb, k);
        n += k;
        buf[n++] = 13;
    }
    if (n)
        --n;                            /* (no paragraph's end after the last) */
    scrap_put_text(buf, n);
    sel_on = 0;
    if (vofs) {
        for (y = 0; y < H; ++y) {
            view_row(y);
            put_row(y, 0);
        }
    } else
        scr_all();
}

/* (DIR's sizes) n in decimal, with commas when asked */
void __fastcall__ scr_putu(unsigned long n, unsigned char commas)
{
    char t[16];
    unsigned char i = 0, d = 0;
    do {
        if (commas && d == 3) {
            t[i++] = ',';
            d = 0;
        }
        t[i++] = '0' + (unsigned char)(n % 10);
        n /= 10;
        ++d;
    } while (n);
    while (i)
        scr_put(t[--i]);
}
