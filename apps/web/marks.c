/* Veranda Web: the bookmarks (overlay 11; DECISIONS V374).

   The Bookmarks page (veranda-dist/web-design/mock.py's scr_places, the
   approved mock-up web-bookmarks; tests/web_look.py's marks_page is
   this): on the CHROME desk "Bookmarks" at double size, a line of help,
   the bookmarks as tiles of 21 x 9 cards in 3 columns (a coloured head
   band with a picture and the name in bold, the address without its
   scheme, a note in the system font; a frame and a shadow), and Recent:
   the pages of the history, the newest first, each its title underlined
   and its host (a page through FrogFind's reader: "host via FrogFind").
   A click on a tile or a recent page opens it. The bookmarks:
   /VERANDA/.SYSTEM/WEB.MARKS, a line each (address, name, note, picture,
   colour, tab apart); without it the six of the plan (FrogFind, 68k.news,
   NPR text, CNN Lite, wiby, Veranda help). Ctrl+D or the star adds the
   page shown, or takes it away; 9 at most.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrpath.h>
#include <theme.h>
#include "web.h"
#pragma code-name ("OVERLAY11")
#pragma rodata-name ("OVL11RO")
#pragma bss-name ("OVL11BSS")
#pragma data-name ("OVL11DATA")

#define MMAX  9
#define URLM  224
struct mark {
    char url[URLM];
    char name[32];
    char note[40];
    unsigned char icon, col, pad[2];
};
/* the bookmarks are kept in the cache's banks, the last 1,536 bytes of
   each page's 16 KB (nav.c's CMARKS): 5 in the first, 4 in the second */
static struct mark M;
extern unsigned char bOv11;

static unsigned int __fastcall__ mat(unsigned char i)
{
    return 0xA000 + 0x2000 - 1536 + (i % 5) * sizeof(struct mark);
}

static void __fastcall__ mget(unsigned char i)
{
    BankCopy((void *)mat(i), &M, sizeof M, doc_bank + CACHEB + 2 * (i / 5) + 1, bOv11);
}

static void __fastcall__ mput(unsigned char i)
{
    BankCopy(&M, (void *)mat(i), sizeof M, bOv11, doc_bank + CACHEB + 2 * (i / 5) + 1);
}
static unsigned char nmk;
static char nbuf_[64];

/* the tiles' pictures: 0 the leaf (typekit's), then these (mock.py's S16) */
static const unsigned char pics[6][32] = {
    { 0 },
    { 0x00, 0x00, 0xFF, 0xFC, 0x80, 0x04, 0xBE, 0xF4, 0xA2, 0x04, 0xA2, 0xF4, 0xBE, 0x04, 0x80, 0xF4, 0xBF, 0xFA, 0x80, 0x04,
      0xBF, 0xFA, 0xFF, 0xFC },        /* news */
    { 0x00, 0x00, 0x00, 0x80, 0x01, 0x00, 0x02, 0x00, 0x7F, 0xFE, 0x40, 0x02, 0x5E, 0x32, 0x40, 0x4A, 0x5E, 0x4A, 0x40, 0x32,
      0x7F, 0xFE },                    /* a radio set */
    { 0x00, 0x00, 0x7F, 0xFE, 0x40, 0x02, 0x5E, 0x04, 0x40, 0x02, 0x5F, 0xE4, 0x40, 0x02, 0x5F, 0x84, 0x7F, 0xFE, 0x01, 0x80,
      0x07, 0xE0 },                    /* a screen */
    { 0x00, 0x00, 0x01, 0x00, 0x03, 0x80, 0x05, 0x40, 0x01, 0x00, 0x03, 0x80, 0x02, 0x80, 0x04, 0x40, 0x04, 0x40, 0x08, 0x20,
      0x08, 0x20, 0x1F, 0xF0 },        /* a tower */
    { 0x00, 0x00, 0x3F, 0xE0, 0x20, 0x30, 0x2F, 0x28, 0x20, 0x3C, 0x2F, 0xC4, 0x20, 0x04, 0x2F, 0xC4, 0x20, 0x04, 0x2F, 0x84,
      0x20, 0x04, 0x3F, 0xFC },        /* a page */
};
#define PI_PAGE 5
static const unsigned char cols[6] = { GREEN, ORANGE, SKY2, RED, PURPLE, YELLOW };

static const char *const defs[6][3] = {
    { "", "FrogFind", "Search; any page simplified" },
    { "news", "68k.news", "Headlines in plain HTML" },
    { "https://text.npr.org/", "NPR text", "News, text only (https)" },
    { "https://lite.cnn.com/", "CNN Lite", "Opened simplified: 650 KB pages" },
    { "http://wiby.me/", "wiby", "Search the classic web" },
    { "veranda:help", "Veranda help", "On the card, no network" },
};

static const char fname[] = "WEB.MARKS";

/*---------------------------------------------------------------- the file */
static void defaults(void)
{
    unsigned char i;
    struct mark *m = &M;
    for (i = 0; i < 6; ++i) {
        if (i < 2) {
            strcpy(m->url, ffbase);
            strcat(m->url, defs[i][0]);
        } else
            strcpy(m->url, defs[i][0]);
        strcpy(m->name, defs[i][1]);
        strcpy(m->note, defs[i][2]);
        m->icon = i;
        m->col = cols[i];
        mput(i);
    }
    nmk = 6;
}

static unsigned char __fastcall__ field_(char **p, char *d, unsigned int cap)
{
    unsigned int n = 0;
    char c;
    while ((c = **p) != 0 && c != '\t' && c != '\n') {
        if (n < cap - 1 && c != '\r')
            d[n++] = c;
        ++*p;
    }
    d[n] = 0;
    if (c == '\t')
        ++*p;
    return c;
}

static void load(void)
{
    unsigned char h, n;
    unsigned int k;
    char *p, *e, num[4];
    struct mark *m = &M;
    vr_cd(VR_DATA);
    strcpy(line, fname);
    h = FOpen(line, 'r');
    if (h < 2 || h > 4) {
        defaults();
        return;
    }
    nmk = 0;
    n = 0;
    for (;;) {                          /* (a line at a time through rel) */
        k = FRead(h, rel + n, URLMAX - 1 - n);
        n += k;
        rel[n] = 0;
        e = strchr(rel, '\n');
        if (!e && !k && !n)
            break;
        if (!e)
            e = rel + n;
        *e = 0;
        p = rel;
        if (*p && nmk < MMAX) {
            field_(&p, m->url, URLM);
            field_(&p, m->name, sizeof m->name);
            field_(&p, m->note, sizeof m->note);
            field_(&p, num, 4);
            m->icon = num[0] >= '0' && num[0] <= '5' ? num[0] - '0' : PI_PAGE;
            field_(&p, num, 4);
            m->col = num[0] - '0';
            if (num[1])
                m->col = m->col * 10 + num[1] - '0';
            m->col &= 15;
            mput(nmk++);
        }
        if (e == rel + n)
            break;
        n -= e + 1 - rel;
        memmove(rel, e + 1, n);
    }
    FClose(h);
}

static void save(void)
{
    unsigned char h, i;
    struct mark *m = &M;
    vr_cd(VR_DATA);
    strcpy(line, fname);
    h = FOpen(line, 'w');
    if (h < 2 || h > 4)
        return;
    for (i = 0; i < nmk; ++i) {
        mget(i);
        strcpy(rel, m->url);
        strcat(rel, "\t");
        strcat(rel, m->name);
        strcat(rel, "\t");
        strcat(rel, m->note);
        strcat(rel, "\t0\t");
        rel[strlen(rel) - 2] = '0' + m->icon;
        unum(rel + strlen(rel), m->col);
        strcat(rel, "\n");
        FWrite(h, rel, strlen(rel));
    }
    FClose(h);
}

/*---------------------------------------------------------------- drawing */
static void __fastcall__ papers(unsigned char cx, unsigned char n, unsigned char cy, unsigned char h, unsigned char c)
{
    tkp.x = cx;
    tkp.n = n;
    tkp.y = cy;
    tkp.y1 = cy + h;
    tkp.c = c;
    tk(TK_MAP);
}

static void __fastcall__ fill(unsigned int x0, unsigned int y0, unsigned int x1, unsigned int y1)
{
    tkp.x = x0;
    tkp.y = y0;
    tkp.x1 = x1;
    tkp.y1 = y1;
    tkp.f = 0;
    tk(TK_FILL);
}

static void __fastcall__ pic(unsigned int x, unsigned int y, unsigned char p)
{
    tkp.x = x;
    tkp.y = y;
    tkp.f = 0;
    if (p) {
        memcpy(ln, pics[p], 32);
        tkp.s = ln;
        tkp.n = 0x80;
    } else
        tkp.n = TP_LEAF;
    tk(TK_ICON);
}

/* line's n bytes at x, top row y (f TF_*): the pen after */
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

static unsigned int __fastcall__ meas(unsigned char *s, unsigned char n, unsigned char f)
{
    tkp.x = 0;
    tkp.s = s;
    tkp.n = n;
    tkp.f = f | TF_MEAS;
    tk(TK_TEXT);
    return tkp.x;
}

/* s into line, cut to lim pixels (with "..." when dots: tests/web_look.py's cut) */
static unsigned char __fastcall__ fit(const char *s, unsigned int lim, unsigned char f, unsigned char dots)
{
    unsigned char n;
    line[120] = 0;
    n = strlen(strncpy(line, s, 120));
    if (meas((unsigned char *)line, n, f) <= lim)
        return n;
    if (dots) {
        memcpy(line + 190, "...", 3);
        lim -= meas((unsigned char *)line + 190, 3, f);
    }
    while (n && meas((unsigned char *)line, n, f) > lim)
        --n;
    if (dots) {
        memcpy(line + n, "...", 3);
        n += 3;
    }
    return n;
}

/* u without its scheme and its last "/"; FrogFind's reader "host via FrogFind" */
static void __fastcall__ shown(const char *u, char *d)
{
    const char *p = strstr(u, "://"), *a;
    char *o = d, c;
    unsigned char n = 0, hx;
    d[0] = 0;
    if (!strncmp(u, "veranda:help", 12)) {
        strcpy(d, "Help: Veranda Web");
        return;
    }
    if (!p)
        return;
    if (!strncmp(u, ffbase, strlen(ffbase)) && ((a = strstr(u, "read?a=")) != 0 || (a = strstr(u, "news?a=")) != 0)) {
        for (a += 7; *a && *a != '&' && n < 60; ++a) {     /* (its address, percent-decoded) */
            c = *a;
            if (c == '%' && a[1] && a[2]) {
                hx = (a[1] <= '9' ? a[1] - '0' : (a[1] | 32) - 'a' + 10) << 4;
                c = hx | (a[2] <= '9' ? a[2] - '0' : (a[2] | 32) - 'a' + 10);
                a += 2;
            }
            nbuf_[n++] = c;
        }
        nbuf_[n] = 0;
        p = strstr(nbuf_, "://");
        if (p) {
            for (p += 3; *p && *p != '/' && *p != ':' && *p != '?' && o < d + 40; )
                *o++ = *p++;
            strcpy(o, " via FrogFind");
            return;
        }
        p = strstr(u, "://");
    }
    for (p += 3; *p && o < d + 60; )
        *o++ = *p++;
    *o = 0;
    if (o > d && o[-1] == '/')
        o[-1] = 0;
}

/* history entry i's address into hurl (ui.c's) */
static void __fastcall__ hist_get(unsigned char i)
{
    BankCopy(HADDR(i), hurl, URLMAX, HBANK(i), 0);
}

static void __fastcall__ hist_title(unsigned char i, char *t)
{
    BankCopy((char *)HADDR(i) + URLMAX, t, TITLEMAX, HBANK(i), 0);
}

/* the recent pages: the history's, the newest first */
#define RMAX 9
static unsigned char rmax, nrec, rhi[RMAX];
static unsigned char toprow;            /* Recent's card row */

static void recent(void)
{
    signed char i;
    unsigned char j, rows = (nmk + 2) / 3;
    toprow = BROW + 9 + 11 * rows + 1;
    rmax = toprow + 3 <= BROW + SHOWN ? (BROW + SHOWN - toprow - 1) / 2 : 0;
    if (rmax > RMAX)
        rmax = RMAX;
    nrec = 0;
    for (i = hn - 1; i >= 0 && nrec < rmax; --i) {
        if (i > hpos)
            continue;
        hist_get(i);
        if (!strncmp(hurl, "veranda:", 8))
            continue;
        for (j = 0; j < nrec; ++j) {
            hist_get(rhi[j]);
            strcpy(line, hurl);
            hist_get(i);
            if (!strcmp(line, hurl))
                break;
        }
        if (j == nrec)
            rhi[nrec++] = i;
    }
    strcpy(hurl, cur);
}

static void draw(void)
{
    unsigned char i, n, cx, cy;
    unsigned int x, y;
    struct mark *m = &M;
    tkp.ct = BODYY;
    tkp.cb = BODYY + SHOWN * 8;
    papers(0, 78, BROW, SHOWN, CHROME);
    papers(78, 2, BROW, SHOWN, PAPER);
    tkp.x = 0;
    tkp.x1 = 80;
    tkp.y = BODYY;
    tkp.y1 = BODYY + SHOWN * 8;
    tk(TK_CLEAR);
    strcpy(line, "Bookmarks");
    text(48, (BROW + 2) * 8 + 2, 9, TF_BOLD | TF_X2);
    strcpy(line, "Home is FrogFind. Ctrl+D or the star adds the page shown, or takes it away.");
    text(48, (BROW + 6) * 8 + 2, strlen(line), 0);
    for (i = 0; i < nmk; ++i) {
        mget(i);
        cx = 6 + (i % 3) * 23;
        cy = BROW + 9 + (i / 3) * 11;
        x = cx * 8;
        y = cy * 8;
        papers(cx, 21, cy, 9, PAPER);
        papers(cx, 21, cy, 3, m->col);
        fill(x, y, x + 167, y);
        fill(x, y + 71, x + 167, y + 71);
        fill(x, y, x, y + 71);
        fill(x + 167, y, x + 167, y + 71);
        fill(x + 2, y + 72, x + 168, y + 72);
        fill(x + 168, y + 2, x + 168, y + 72);
        fill(x, y + 24, x + 167, y + 24);
        pic(x + 6, y + 4, m->icon);
        n = fit(m->name, 136, TF_BOLD, 0);
        text(x + 28, y + 6, n, TF_BOLD);
        shown(m->url, rel);
        n = fit(rel, 152, 0, 0);
        text(x + 8, y + 34, n, 0);
        n = fit(m->note, 152, TF_SYS, 0);
        text(x + 8, y + 51, n, TF_SYS);
    }
    recent();
    if (rmax) {
        y = toprow * 8;
        strcpy(line, "Recent");
        text(48, y + 2, 6, TF_BOLD);
        fill(48, y + 15, 576, y + 15);
        for (i = 0; i < nrec; ++i) {
            y = (toprow + 2 + 2 * i) * 8 + 2;
            pic(48, y - 2, PI_PAGE);
            hist_title(rhi[i], rel);
            if (!rel[0])
                strcpy(rel, "(no title)");
            n = fit(rel, 380, 0, 1);
            x = text(68, y, n, 0);
            fill(68, y + 11, x - 1, y + 11);
            hist_get(rhi[i]);
            shown(hurl, rel);
            n = fit(rel, 600 - x, TF_SYS, 0);
            text(x + 10, y + 2, n, TF_SYS);
        }
        strcpy(hurl, cur);
    }
    tkp.ct = 0;
    tkp.cb = 480;
}

static unsigned char hit(void)
{
    unsigned int x = nv_a;
    unsigned char r = nv_k, i, cx, cy;
    for (i = 0; i < nmk; ++i) {
        cx = 6 + (i % 3) * 23;
        cy = BROW + 9 + (i / 3) * 11;
        if (x >= cx * 8 && x < (cx + 21) * 8 && r >= cy && r < cy + 9) {
            mget(i);
            strcpy(hurl, M.url);
            return 1;
        }
    }
    recent();
    if (r >= toprow + 2 && x >= 48 && x < 600) {
        i = (r - toprow - 2) >> 1;
        if (i < nrec) {
            hist_get(rhi[i]);
            return 1;
        }
    }
    return 0;
}

static unsigned char __fastcall__ find_(void)
{
    unsigned char i;
    for (i = 0; i < nmk; ++i) {
        mget(i);
        if (!strcmp(M.url, cur))
            return i;
    }
    return 0xFF;
}

static void toggle(void)
{
    unsigned char i = find_(), j;
    struct mark *m = &M;
    if (!cur[0] || !strcmp(cur, MARKS_URL))
        return;
    if (i != 0xFF) {
        for (j = i; j + 1 < nmk; ++j) {
            mget(j + 1);
            mput(j);
        }
        --nmk;
        strcpy(msg, "The bookmark was taken away.");
    } else if (strlen(cur) >= URLM)
        strcpy(msg, "This address is too long to keep as a bookmark.");
    else if (nmk == MMAX)
        strcpy(msg, "Nine bookmarks at most: take one away first.");
    else {
        strcpy(m->url, cur);
        strncpy(m->name, title[0] ? title : cur, sizeof m->name - 1);
        m->name[sizeof m->name - 1] = 0;
        strcpy(m->note, "Added from the page");
        m->icon = PI_PAGE;
        m->col = cols[nmk % 6];
        mput(nmk++);
        strcpy(msg, "Bookmarked: Bookmarks (Ctrl+B) shows it.");
    }
    save();
}

#ifdef WEB_TEST
/* (the test's) the bookmarks and the recent pages for the state file (t_fh) */
static void dump(void)
{
    unsigned char i;
    for (i = 0; i < nmk; ++i) {
        mget(i);
        strcpy(rel, "bm=");
        strcat(rel, M.url);
        strcat(rel, "\t");
        strcat(rel, M.name);
        strcat(rel, "\t");
        strcat(rel, M.note);
        strcat(rel, "\t");
        unum(rel + strlen(rel), M.icon);
        strcat(rel, "\t");
        unum(rel + strlen(rel), M.col);
        strcat(rel, "\n");
        FWrite(t_fh, rel, strlen(rel));
    }
    recent();
    for (i = 0; i < nrec; ++i) {
        strcpy(rel, "rc=");
        hist_title(rhi[i], rel + 3);
        strcat(rel, "\t");
        hist_get(rhi[i]);
        strcat(rel, hurl);
        strcat(rel, "\n");
        FWrite(t_fh, rel, strlen(rel));
    }
    strcpy(hurl, cur);
}
#endif

/*---------------------------------------------------------------- the door */
unsigned char __fastcall__ mk_o(unsigned char op)
{
    unsigned char r = 0;
    switch (op) {
    case MK_LOAD:
        load();
        break;
    case MK_DRAW:
        draw();
        break;
    case MK_HIT:
        r = hit();
        break;
    case MK_STAR:
        v_star = find_() != 0xFF;
        break;
    case MK_TOGGLE:
        toggle();
        v_star = find_() != 0xFF;
        break;
#ifdef WEB_TEST
    case MK_DUMP:
        dump();
        break;
#endif
    case MK_COUNT:
        recent();
        strcpy(msg, "");
        unum(msg, nmk);
        strcat(msg, nmk == 1 ? " bookmark, " : " bookmarks, ");
        unum(msg + strlen(msg), nrec);
        strcat(msg, nrec == 1 ? " recent page" : " recent pages");
        break;
    }
    return r;
}
