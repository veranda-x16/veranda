/* Veranda Shop: the window's body (overlay 3; DECISIONS V485): sysui's
   window in Veranda's look, light and dark with the theme.

   The toolbar   the tabs: All, each category of the catalogue,
                 Installed; Refresh at the right
   The list      a tab's programs, two lines each: the name, the version,
                 the size, what the card has (a coloured badge:
                 Installed, Update, Partly installed, Not installed),
                 and the first line of what it is; 11 to a page (the
                 arrow keys or < > turn them)
   A page        a program's name and version, by whom, its category and
                 size, what it is, what it needs, what the card has, its
                 files; Install (or Update), Remove..., Back; for an
                 installed program with settings or examples, the box
                 "Also remove its settings and documents"; while it
                 comes, the progress; (V502) its picture at the bottom
                 right, once it has come (not while it is installed)

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <theme.h>
#include "shop.h"

#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVL3RO")      /* (its strings go to sysui, which copies them) */
#pragma bss-name ("OVL3BSS")


#define Y_HEAD  (BODY_TOP + 4)
#define Y_ROW0  (BODY_TOP + 24)         /* (72: on a card's edge, so the badges' colours fit) */
#define ROW_H   32
#define NROWS   11
#define Y_PAGER (Y_ROW0 + NROWS * ROW_H)
#define X_VER   264
#define X_SIZE  336
#define X_BADGE 432                     /* (card 54) */

#define Y_NAME  (BODY_TOP + 8)
#define Y_BY    (Y_NAME + 20)
#define Y_ABOUT (Y_BY + 24)
#define Y_TICK  (BODY_TOP + 272)        /* (320) */
#define Y_BTN   (Y_TICK + 40)
#define Y_BAR   (Y_BTN + 40)
#define Y_PTXT  (Y_BAR + 16)
#define X_VAL   128
#define X_SHOT  464                     /* (V502) the picture: 160 x 120, right of the box and the buttons */
#define Y_SHOT  Y_TICK
static unsigned int Y_CARD, Y_FILES;    /* (after what it is and what it needs: as many lines as they have) */

static char v[108];
static unsigned char rowprog[NROWS], nrows, nshown, row_;

extern struct btn tools[NCAT + 3];
extern unsigned char ntools;

/* program i in the tab shown (P: program i after) */
unsigned char __fastcall__ shown(unsigned char i)
{
    prog_get(i);
    if (!tab)
        return 1;
    if (tab <= ncat)
        return P.cat == tab - 1;
    return P.st == PS_OK || P.st == PS_UPD || P.st == PS_PART;
}

/* the state of P in words, and its badge's colour */
static const char *__fastcall__ state(unsigned char *c)
{
    switch (P.st) {
    case PS_NONE: *c = 0; return "Not installed";
    case PS_PART: *c = ORANGE; return "Partly installed";
    case PS_OK:   *c = GREEN; return "Installed";
    case PS_UPD:  *c = YELLOW; return "Update ready";
    }
    *c = 0;
    return "...";
}

static void __fastcall__ badge(unsigned int y, unsigned char c)
{
    if (!theme_none())
        theme_rect(X_BADGE >> 3, 18, y >> 3, 2, c);
}

/*---------------------------------------------------------------- the toolbar */
void ui_tools_o(void)
{
    unsigned char i, x = 1, w;
    const char *t;
    ntools = 0;
    for (i = 0; i < ncat + 2; ++i) {
        t = !i ? "All" : i <= ncat ? catname[i - 1] : "Installed";
        if (i && i <= ncat)
            tools[ntools].t = catname[i - 1];
        else
            tools[ntools].t = !i ? "All" : "Installed";
        w = (unsigned char)(ui_width(t, 1) >> 3) + 3;
        if (x + w > 66)
            break;
        tools[ntools].x = x;
        tools[ntools].w = w;
        ++ntools;
        x += w + 1;
    }
    tools[ntools].x = 69;
    tools[ntools].w = 10;
    tools[ntools].t = "Refresh";
    ++ntools;
    if (tab >= ntools - 1)
        tab = 0;
    ui_toolbar(tools, ntools, tab);
}

/*---------------------------------------------------------------- the list */
static void __fastcall__ row(unsigned char r)
{
    unsigned int y = Y_ROW0 + r * ROW_H;
    unsigned char c;
    const char *s;
    SetPattern(0);
    WRectangle(0, y, 639, y + ROW_H - 1);
    prog_get(rowprog[r]);
    ui_text(16, y, P.name, 1);
    ui_text(X_VER, y, P.ver, 0);
    ui_size(v, P.size);
    ui_text(X_SIZE, y, v, 0);
    s = state(&c);
    badge(y, c);
    ui_text(X_BADGE + 8, y, s, P.st == PS_UPD);
    ui_text(32, y + 15, txt_get(P.about, 0), 0);
    WHorizontalLine(0xAA, 16, 623, y + ROW_H - 1);
    ui_hot_add(0, y, 639, y + ROW_H - 2, HOT_ROW + r);
}

static void list(void)
{
    unsigned char i, n = 0;
    nrows = nshown = 0;
    for (i = 0; i < nprog; ++i) {
        if (!shown(i))
            continue;
        if (nshown >= top && nrows < NROWS)
            rowprog[nrows++] = i;
        ++nshown;
        ++n;
    }
    strcpy(v, !tab ? "All programs" : tab <= ncat ? catname[tab - 1] : "Installed");
    strcat(v, ": ");
    ui_num(v + strlen(v), n);
    strcat(v, n == 1 ? " program" : " programs");
    ui_text(16, Y_HEAD, v, 1);
    if (ldate[0]) {
        strcpy(v, online == 2 ? "offline; " : "");
        strcat(v, lfrom == 1 && online != 1 ? "the list that came with Veranda, " : "the list of ");
        strcat(v, ldate);
        ui_text(624 - ui_width(v, 0), Y_HEAD, v, 0);
        SHLOG("SHOP HEAD ", v);
    }
    if (!nprog) {
        ui_text(16, Y_ROW0, online == 2 ? "No list of programs: Refresh fetches it when the Wi-Fi card is there."
                : "Asking for the list of programs ...", 0);
        return;
    }
    if (!n)
        ui_text(16, Y_ROW0, tab == ncat + 1 ? "None of the Shop's programs is on this card." : "None.", 0);
    for (i = 0; i < nrows; ++i)
        row(i);
    if (nshown > NROWS) {
        strcpy(v, "Programs ");
        ui_num(v + strlen(v), top + 1);
        strcat(v, " to ");
        ui_num(v + strlen(v), top + nrows);
        strcat(v, " of ");
        ui_num(v + strlen(v), nshown);
        ui_text(16, Y_PAGER, v, 0);
        if (top)
            ui_button(440, Y_PAGER, "< Previous", HOT_PREV);
        if (top + NROWS < nshown)
            ui_button(544, Y_PAGER, "Next >", HOT_NEXT);
    }
}

/*---------------------------------------------------------------- a page */
static void __fastcall__ lines(unsigned int y, const char *label, unsigned int at, unsigned char n, const char *none)
{
    unsigned char i;
    ui_text(16, y, label, 1);
    if (!n)
        ui_text(X_VAL, y, none, 0);
    for (i = 0; i < n; ++i)
        ui_text(X_VAL, y + i * 16, txt_get(at, i), 0);
}

static void card_line(void)
{
    unsigned char c;
    SetPattern(0);
    WRectangle(0, Y_CARD, 639, Y_CARD + 15);
    ui_text(16, Y_CARD, "On this card", 1);
    switch (P.st) {
    case PS_NONE: strcpy(v, "Not installed."); break;
    case PS_PART: strcpy(v, "Partly installed: Install puts back what is missing, Remove takes the rest away."); break;
    case PS_OK:   strcpy(v, "Installed, the same as the list's."); break;
    case PS_UPD:
        strcpy(v, "Installed; an update is ready: ");
        ui_num(v + strlen(v), P.nchg);
        strcat(v, P.nchg == 1 ? " file to fetch, " : " files to fetch, ");
        ui_size(v + strlen(v), P.tchg);
        strcat(v, ".");
        break;
    default:      strcpy(v, "Looking at the card ...");
    }
    ui_text(X_VAL, Y_CARD, v, 0);
    state(&c);
    (void)c;
}

/* the box and its line: also its settings and documents */
static void tick_line(void)
{
    unsigned char i, k, ex = 0;
    SetPattern(0);
    WRectangle(0, Y_TICK, 639, Y_TICK + 31);
    for (k = P.f0; k < P.f0 + P.nf; ++k) {
        fent_get(k);
        if (F.kind == K_DOC && F.st == FS_SKIP)
            ex = 1;
    }
    prog_get(sel);
    if ((P.st != PS_OK && P.st != PS_UPD && P.st != PS_PART) || (!P.ndata && !ex))
        return;
    SetPattern(0);
    WRectangle(X_VAL, Y_TICK + 3, X_VAL + 10, Y_TICK + 13);
    ui_rframe(X_VAL, Y_TICK + 3, X_VAL + 10, Y_TICK + 13);
    if (tick_all) {
        WHorizontalLine(0xFF, X_VAL + 3, X_VAL + 7, Y_TICK + 6);
        SetPattern(1);
        WRectangle(X_VAL + 3, Y_TICK + 6, X_VAL + 7, Y_TICK + 10);
    }
    ui_text(X_VAL + 18, Y_TICK, "Also remove its settings and documents when removing it", 0);
    ui_hot_add(X_VAL, Y_TICK, 600, Y_TICK + 15, HOT_TICK);
    v[0] = 0;
    for (i = 0; i < P.ndata; ++i) {
        if (i)
            strcat(v, ", ");
        strncat(v, txt_get(P.data, i), 100 - strlen(v));
    }
    if (ex)
        strncat(v, v[0] ? ", the examples in DOCUMENTS" : "the examples in DOCUMENTS", 100 - strlen(v));
    if (strlen(v) > 54)                 /* (V502: left of the picture) */
        strcpy(v + 51, "...");
    ui_text(X_VAL + 18, Y_TICK + 16, v, 0);
}

static void buttons(void)
{
    unsigned int x = X_VAL;
    SetPattern(0);
    WRectangle(0, Y_BTN, 639, Y_BTN + 15);
    prog_get(sel);
    if (job == J_DL && wprog == sel) {
        ui_text(X_VAL, Y_BTN, "Esc stops: nothing on the card changes until every file has come.", 0);
        return;
    }
    if (P.st == PS_NONE || P.st == PS_PART)
        x = ui_button(x, Y_BTN, "Install", HOT_INST) + 12;
    else if (P.st == PS_UPD)
        x = ui_button(x, Y_BTN, "Update", HOT_INST) + 12;
    if (P.st == PS_OK || P.st == PS_UPD || P.st == PS_PART)
        x = ui_button(x, Y_BTN, "Remove...", HOT_REM) + 12;
    x = ui_button(x, Y_BTN, "Back", HOT_BACK) + 16;
    if (online == 2 && P.st != PS_OK)
        ui_text(x, Y_BTN, "Offline: Install and Update need the network.", 0);
}

/* (V502) the page's picture (P: the page's program), once it has come
   whole into sbank: its rows unpacked (tools/mkshot.py's VSH1: n < 128
   then n + 1 bytes, else one byte n - 126 times), in dark mode inverted
   (its paper stays light); else what it waits for */
static unsigned int sat;
static unsigned char sn, sp;
/* (V688) a row: iobuf's last SHOT_W bytes (main RAM, for WriteRow), not
   line, which holds what the status bar says next (an install's "... is
   installed" came out as a row of the picture: question marks) */
#define SROW (iobuf + IOBUF - SHOT_W)

static unsigned char sbyte(void)
{
    unsigned int n;
    if (sp == sn) {
        n = P.ssize - sat;              /* (iobuf: main RAM, where BankCopy writes) */
        if (n > IOBUF - SHOT_W)
            n = IOBUF - SHOT_W;
        if (!n)
            return 0;
        BankCopy(BANKMEM + sat, iobuf, n, sbank, 0);
        sat += n;
        sn = (unsigned char)n;
        sp = 0;
    }
    return iobuf[sp++];
}

static void shot(void)
{
    unsigned char y, x, c, k = 0, rep = 0, b = 0, inv = theme.dark ? 0xFF : 0;
    ui_rframe(X_SHOT - 2, Y_SHOT - 2, X_SHOT + 8 * SHOT_W + 1, Y_SHOT + SHOT_H + 1);
    if (shot_of != sel || shot_st != SH_OK) {
        ui_text(X_SHOT + 8, Y_SHOT + 52, shot_of == sel && shot_st == SH_FAIL ? "Its picture did not come."
                : "Fetching its picture ...", 0);
        return;
    }
    sat = 8;
    sn = sp = 0;
    for (y = 0; y < SHOT_H; ++y) {
        for (x = 0; x < SHOT_W; ++x) {
            if (!k) {
                c = sbyte();
                rep = c >= 128;
                k = rep ? c - 126 : c + 1;
                if (rep)
                    b = sbyte();
            }
            SROW[x] = (rep ? b : sbyte()) ^ inv;
            --k;
        }
        WriteRow(SROW, X_SHOT >> 3, SHOT_W, Y_SHOT + y);
    }
}

static void page(void)
{
    unsigned char c, k;
    unsigned int x;
    const char *s;
    prog_get(sel);
    x = ui_text(16, Y_NAME, P.name, 1);
    strcpy(v, "version ");
    strcat(v, P.ver);
    ui_text(16 + x + 12, Y_NAME, v, 0);
    s = state(&c);
    badge(Y_NAME, c);
    ui_text(X_BADGE + 8, Y_NAME, s, 1);
    strcpy(v, "by ");
    strcat(v, P.by);
    if (P.cat < ncat) {
        strcat(v, ", in ");
        strcat(v, catname[P.cat]);
    }
    strcat(v, "; ");
    ui_size(v + strlen(v), P.size);
    strcat(v, ", ");
    ui_num(v + strlen(v), P.nf);
    strcat(v, P.nf == 1 ? " file" : " files");
    ui_text(16, Y_BY, v, 0);
    lines(Y_ABOUT, "What it is", P.about, P.nabout, "");
    Y_CARD = Y_ABOUT + (P.nabout ? P.nabout : 1) * 16 + 8;
    lines(Y_CARD, "It needs", P.needs, P.nneeds, "Veranda alone.");
    Y_CARD += (P.nneeds ? P.nneeds : 1) * 16 + 8;
    Y_FILES = Y_CARD + 24;
    card_line();
    ui_text(16, Y_FILES, "Its files", 1);
    /* (two lines of them at most, each broken between two paths) */
    v[0] = 0;
    row_ = 0;
    for (k = P.f0; k < P.f0 + P.nf; ++k) {
        fent_get(k);
        if (v[0] && strlen(v) + strlen(F.path) + 2 > 62) {
            if (row_)
                break;
            strcat(v, ",");
            ui_text(X_VAL, Y_FILES, v, 0);
            v[0] = 0;
            row_ = 1;
        } else if (v[0])
            strcat(v, ", ");
        strcat(v, F.path);
    }
    prog_get(sel);
    if (k < P.f0 + P.nf) {
        strcat(v, " and ");
        ui_num(v + strlen(v), P.f0 + P.nf - k);
        strcat(v, " more");
    }
    ui_text(X_VAL, Y_FILES + 16 * row_, v, 0);
    tick_line();
    buttons();
    prog_get(sel);
    if (P.ssize && online == 1 && !(job == J_DL && wprog == sel))
        shot();
}

/*---------------------------------------------------------------- the window */
void ui_body_o(void)
{
    ui_clear(BODY_TOP, BODY_BOT);
    if (!theme_none())
        theme_rect(0, 80, BODY_TOP >> 3, (BODY_BOT + 1 - BODY_TOP) >> 3, 0);
    if (view && sel < nprog)
        page();
    else {
        view = 0;
        list();
    }
}

void ui_all_o(void)
{
    ui_tools_o();
    ui_body_o();
    if (job == J_DL)
        ui_progress_o("");
}

/* program i's state changed: its row, or its page, drawn again */
void __fastcall__ ui_row_o(unsigned char i)
{
    unsigned char r;
    if (view) {
        if (i == sel) {
            prog_get(sel);
            ui_body_o();
        }
        return;
    }
    if (tab == ncat + 1) {              /* (Installed: the list may change) */
        ui_body_o();
        return;
    }
    for (r = 0; r < nrows; ++r)
        if (rowprog[r] == i)
            row(r);
}

/* a click in the body (or the list's next page: y $FFFE, previous $FFFD):
   what main.c does then (1 Install, 2 Remove, 3 Back), 0 nothing */
unsigned char __fastcall__ ui_click_o(unsigned int x, unsigned int y)
{
    unsigned char h;
    h = y >= 0xFFF0 ? (y == 0xFFFE ? HOT_NEXT : HOT_PREV) : ui_hot(x, y);
    if (h == 0xFF)
        return 0;
    if (view == 0 && h < HOT_ROW + nrows) {
        sel = rowprog[h - HOT_ROW];
        view = 1;
        tick_all = 0;
        ui_body_o();
        prog_get(sel);
        SHLOG("SHOP PAGE ", P.id);
        return 0;
    }
    switch (h) {
    case HOT_NEXT:
        if (!view && top + NROWS < nshown) {
            top += NROWS;
            ui_body_o();
        }
        return 0;
    case HOT_PREV:
        if (!view && top) {
            top = top > NROWS ? top - NROWS : 0;
            ui_body_o();
        }
        return 0;
    case HOT_TICK:
        tick_all ^= 1;
        prog_get(sel);
        tick_line();
        return 0;
    case HOT_INST:
        return 1;
    case HOT_REM:
        return 2;
    case HOT_BACK:
        return 3;
    }
    return 0;
}

/*---------------------------------------------------------------- the progress */
/* name the file's (all of it drawn, before its connection opens), or 0:
   the bar's new part and the numbers over the old ones, while bytes come
   (nothing wide cleared then: Veranda Update's V130 finding, the UART's
   FIFO) */
static unsigned int barw;
static char pname[24];

/* (job.c's until V502, for overlay 1's room) (V241's, as Veranda Update: ", 5.1 KB/s, 4 min left" from 2 s in) */
static void spd_text(void)
{
    unsigned long bps, left;
    char *p = dl_spd;
    *p = 0;
    if (dl_el < 120 || !tdone)
        return;
    bps = tdone / (dl_el / 6) * 10;
    if (!bps)
        return;
    *p++ = ',';
    *p++ = ' ';
    p = ui_num(p, bps >> 10);
    *p++ = '.';
    *p++ = '0' + (unsigned char)((bps & 1023) * 10 >> 10);
    strcpy(p, " KB/s, ");
    p += 7;
    left = tfetch > tdone ? (tfetch - tdone) / bps : 0;
    if (left >= 120) {
        p = ui_num(p, (left + 30) / 60);
        strcpy(p, " min left");
    } else {
        p = ui_num(p, left);
        strcpy(p, " s left");
    }
}

void __fastcall__ ui_progress_o(const char *name)
{
    unsigned long t = tfetch ? tfetch : 1, d = tdone > t ? t : tdone;
    unsigned int w;
    char *p;
    if (!name)
        spd_text();
    if (!view || sel != wprog)
        return;
    if (t >= 0x10000UL) {
        d >>= 8;
        t >>= 8;
    }
    w = (unsigned int)(d * 604UL / t);
    if (name) {
        SetPattern(0);
        WRectangle(0, Y_BAR - 2, 639, Y_PTXT + 15);
        if (job != J_DL)
            return;
        ui_rframe(16, Y_BAR, 623, Y_BAR + 11);
        barw = 0;
        strncpy(pname, name, sizeof pname - 1);
        pname[sizeof pname - 1] = 0;
        if (strlen(name) > sizeof pname - 1)
            strcpy(pname + sizeof pname - 4, "...");
        buttons();
    }
    if (w > barw) {
        SetPattern(1);
        WRectangle(18 + barw, Y_BAR + 2, 18 + w - 1, Y_BAR + 9);
        barw = w;
    }
    strcpy(v, pname);
    strcat(v, ": ");
    p = ui_size(v + strlen(v), tdone);
    strcpy(p, " of ");
    p = ui_size(p + 4, tfetch);
    strcpy(p, ", file ");
    p = ui_num(p + 7, ifetch);
    strcpy(p, " of ");
    p = ui_num(p + 4, nfetch);
    strcpy(p, dl_spd);
    p += strlen(p);
    strcpy(p, "     ");
    ui_text(16, Y_PTXT, v, 0);
}
