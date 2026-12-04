/* Veranda PDF on the X16: the view (main RAM: it reads the pages' text
   in the pool's banks; DECISIONS V555). A page's text wrapped at 78
   columns (words kept whole when they fit; its paragraphs are already
   whole lines, lex.c), drawn in 8 x 8 cells of the ROM's font with
   ISO-8859-16's upper half (as Veranda Edit, V143: Polish shown), the
   match of Find reversed, the scroll bar (vr_scroll) at the right, "Page
   n of m" in the status bar. Up, Down, Page Up and Page Down go on into
   the page before or after.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <vrwin.h>
#include <string.h>
#include <stdlib.h>
#include "pdf.h"
#include "ui.h"

#pragma static-locals (on)
#pragma code-name ("OVERLAY1")
#pragma rodata-name ("OVL1RO")

unsigned char font[2048];
u16 cur;
struct pc *cp;
u16 nlines, top;
u16 mat;
u8 mlen;
char pat[32];
static unsigned char row[TCOLS + 2];

/*---------------------------------------------------------------
  the font: the ROM's (bank 6), ISO-8859-16's upper half
 ---------------------------------------------------------------*/
static const unsigned char sig0[8] = { 0xC3, 0x99, 0x91, 0x91, 0x91, 0x9F, 0xC1, 0xFF };
static const unsigned char sigA[8] = { 0x18, 0x3C, 0x24, 0x66, 0x7E, 0x66, 0x66, 0x00 };
static const unsigned char sigL10[8] = { 0x18, 0x3C, 0x24, 0x66, 0x7E, 0x66, 0x0C, 0x06 };

void font_load8(void)
{
    unsigned char keep, ok = 0;
    unsigned int a;
    asm("sei");
    keep = *(unsigned char *)1;
    *(unsigned char *)1 = 6;
    for (a = 0xC000; a; a += 0x800)
        if (!memcmp((void *)a, sig0, 8) && !memcmp((void *)(a + 0x41 * 8), sigA, 8)) {
            memcpy(font, (void *)a, 2048);
            ok = 1;
            break;
        }
    if (!ok)
        memcpy(font, (void *)0xC800, 2048);
    for (a = 0xC008; a; a += 8)
        if (*(unsigned char *)a == 0x18 && !memcmp((void *)a, sigL10, 8)) {
            memcpy(font + 0xA0 * 8, (void *)(a - 8), 96 * 8);
            break;
        }
    *(unsigned char *)1 = keep;
    asm("cli");
}

/*---------------------------------------------------------------
  the lines
 ---------------------------------------------------------------*/
static const struct vrwin win = { 0, 2, 80, 58, 0, 2, 0 };

/* a byte of the page shown */
#define TB(i) pb(cp->off + (i))

extern unsigned char iobuf[256];        /* (inflate's: free while the page is shown) */

static void wrap(void)
{
    u16 s = 0, brk = 0, i = 0, n = cp->len, b0 = 0, bn = 0;
    u8 col = 0, c;
    nlines = 0;
    if (!n)
        return;
    ls_set(nlines++, 0);
    while (i < n && nlines < MAXL) {
        if (i - b0 >= bn) {             /* (V587: the text 256 bytes at a time, not a call a byte) */
            b0 = i;
            bn = n - i > 256 ? 256 : n - i;
            pcopy(cp->off + i, iobuf, bn);
        }
        c = iobuf[i - b0];
        if (c == '\n') {
            ++i;
            s = i;
            col = 0;
            brk = 0;
            if (s < n)
                ls_set(nlines++, s);
            continue;
        }
        if (col + 1 > TCOLS) {
            if (c == ' ') {             /* the space at the end goes */
                ++i;
                s = i;
            } else if (brk > s)         /* after the last space */
                s = brk;
            else
                s = i;
            col = i - s;
            if (s < n)
                ls_set(nlines++, s);
            brk = 0;
            continue;
        }
        ++col;
        ++i;
        if (c == ' ')
            brk = i;
    }
    ls_set(nlines, n);
}

static u16 maxtop(void)
{
    return nlines > ROWS ? nlines - ROWS : 0;
}

static void FASTCALL draw_line(u8 r)
{
    u16 k = top + r, s, e;
    u8 col = 0, c, h0 = 0xFF, h1 = 0, t;
    if (k < nlines) {
        s = ls_get(k);
        e = ls_get(k + 1);
        if (e - s > TCOLS + 1)
            e = s + TCOLS + 1;
        if (e > s)
            pcopy(cp->off + s, iobuf, e - s);
        k = s;                          /* (iobuf[0] is the byte at k) */
        while (s < e && col < TCOLS) {
            c = iobuf[s - k];
            if (c == '\n')
                break;
            if (mlen && s >= mat && s < mat + mlen) {
                if (h0 == 0xFF)
                    h0 = col;
                h1 = col + 1;
            }
            if (c == '\t') {            /* (V593: the contents' page numbers, at the right) */
                t = TCOLS + 2 - (e - s);
                while (col < t)
                    row[col++] = ' ';
                ++s;
                continue;
            }
            row[col++] = c < 32 ? ' ' : c;
            ++s;
        }
    } else if (!nlines && r == 1) {
        strcpy((char *)row, cp->pics ? "  [This page has only pictures.]" : "  [This page has no text.]");
        col = strlen((char *)row);
    }
    memset(row + col, ' ', TCOLS - col);
    PutCards(row, font, 0, TCOLS, AREAY + 8 * r, 0);
    if (h0 != 0xFF)
        PutCards(row + h0, font, h0, h1 - h0, AREAY + 8 * r, 1);
}

static struct vrscroll sbar = { 78, 4, 54, 1 };

void draw_text(void)
{
    u8 r;
    dispBufferOn = ST_WR_FORE;          /* (the back screen is inflate's window) */
    for (r = 0; r < ROWS; ++r)
        draw_line(r);
    sbar.first = top;
    sbar.shown = ROWS;
    sbar.total = nlines;
    vr_scroll(&sbar);
    ColorRect(78, 2, 6, 50, 0);
    page_status();
}

void blank(void)
{
    dispBufferOn = ST_WR_FORE;
    ColorRect(0, 0, 0, 0, 0xFF);
    SetPattern(0);
    WRectangle(0, AREAY, 639, AREAY + 8 * ROWS - 1);
}

/*---------------------------------------------------------------
  the status bar
 ---------------------------------------------------------------*/
char line[100];

void status(const char *s)
{
    vr_win_status(&win, s, 0);
}

void page_status(void)
{
    if (!docname[0]) {
        status("File > Open shows a PDF.");
        return;
    }
    if (toc) {
        status("Contents: Return goes to the page, Esc goes back.");
        return;
    }
    strcpy(line, "Page ");
    utoa(cur + 1, line + strlen(line), 10);
    strcat(line, " of ");
    utoa(npages, line + strlen(line), 10);
    if (cp->note & (LN_CID | LN_FILTER))
        strcat(line, "   (some text not shown: see the page's end)");
    else if (cp->note & LN_LONG)
        strcat(line, "   (the page's text is cut at 16,000 characters)");
    status(line);
}

/*---------------------------------------------------------------
  moving
 ---------------------------------------------------------------*/
void FASTCALL show_page(u16 k, u8 atend)
{
    if (k >= npages)
        return;
    if (k != cur || !cp || toc)
        mlen = 0;
    toc = 0;
    cp = get_page(k);
    cur = k;
    wrap();
    top = atend ? maxtop() : 0;
    draw_text();
}

/* to line t of the page (before its first: the page before, at its end;
   past its last: the next page) */
void FASTCALL go_line(int t)
{
    if (t < 0) {
        if (top)
            t = 0;
        else {
            if (cur)
                show_page(cur - 1, 1);
            return;
        }
    }
    if (t > (int)maxtop()) {
        if (top == maxtop()) {
            if (cur + 1 < npages)
                show_page(cur + 1, 0);
            return;
        }
        t = maxtop();
    }
    top = t;
    draw_text();
}

/*---------------------------------------------------------------
  the contents (V593): outl.c's lines (one an item) and pages in the
  pool's last bank, shown as a page whose line tsel is reversed
 ---------------------------------------------------------------*/
#pragma data-name (push, "OVL1DATA")
u8 toc = 0;                             /* the contents shown (overlay 1's: with a value) */
u16 tsel = 0;                           /* the item chosen */
static struct pc tocpc = { 0 };
#pragma data-name (pop)

/* item i's page (0xFFFF: none) */
static u16 FASTCALL toc_page(u16 i)
{
    u16 v;
    pcopy(psize + 2 * i, (u8 *)&v, 2);
    return v;
}

static void toc_draw(void)
{
    mat = ls_get(tsel);
    mlen = ls_get(tsel + 1) - mat - 1;
    if (tsel < top)
        top = tsel;
    else if (tsel >= top + ROWS)
        top = tsel - (ROWS - 1);
    draw_text();
}

/* the contents shown, the item of the page being read chosen */
void toc_show(void)
{
    u16 p;
    tocpc.off = psize + 512;
    tocpc.len = ol_len;
    toc = 1;
    cp = &tocpc;
    wrap();
    for (tsel = top = 0, p = 1; p < nlines; ++p)
        if (toc_page(p) <= cur)
            tsel = p;
    toc_draw();
}

/* its item's page shown (none: a beep) */
static void toc_go(void)
{
    u16 p = toc_page(tsel);
    if (p == 0xFFFF) {
        Beep();
        return;
    }
    show_page(p, 0);
}

void FASTCALL toc_key(u8 k)
{
    int t = tsel;
    if (k == 13) {                      /* (Return) */
        toc_go();
        return;
    }
    if (k == KEY_ESC) {
        show_page(cur, 0);
        return;
    }
    if (k == KEY_DOWN) ++t;
    else if (k == KEY_UP) --t;
    else if (k == KEY_PGDN || k == ' ') t += ROWS - 1;
    else if (k == KEY_PGUP) t -= ROWS - 1;
    else if (k == KEY_HOME) t = 0;
    else if (k == KEY_END) t = nlines;
    if (t >= (int)nlines)
        t = nlines - 1;
    if (t < 0)
        t = 0;
    tsel = t;
    toc_draw();
}

/* a click on row r of the text: its item's page */
void FASTCALL toc_click(u8 r)
{
    if (top + r < nlines) {
        tsel = top + r;
        toc_go();
    }
}

/*---------------------------------------------------------------
  Find: case ignored (ASCII and the set's letters)
 ---------------------------------------------------------------*/
static u8 FASTCALL lower(u8 c)
{
    if (c >= 'A' && c <= 'Z')
        return c + 32;
    if (c >= 0xC0 && c <= 0xDE)
        return c + 32;
    switch (c) {
    case 0xA1: return 0xA2;
    case 0xA3: return 0xB3;
    case 0xA6: return 0xA8;
    case 0xAA: return 0xBA;
    case 0xAC: return 0xAE;
    case 0xAF: return 0xBF;
    case 0xB2: return 0xB9;
    case 0xB4: return 0xB8;
    case 0xBC: return 0xBD;
    case 0xBE: return 0xFF;
    }
    return c;
}

/* pat in the page shown from offset from: its offset, or 0xFFFF */
static u16 FASTCALL inpage(u16 from)
{
    u8 n = strlen(pat), i, f = lower(pat[0]);
    u16 j, end = cp->len;
    if (end < n)
        return 0xFFFF;
    for (j = from; j + n <= end; ++j) {
        if (lower(TB(j)) != f)
            continue;
        for (i = 1; i < n && lower(TB(j + i)) == lower(pat[i]); ++i)
            ;
        if (i == n)
            return j;
    }
    return 0xFFFF;
}

static void FASTCALL found(u16 at)
{
    u16 lo = 0, hi;
    mat = at;
    mlen = strlen(pat);
    hi = nlines ? nlines - 1 : 0;
    while (lo < hi) {                   /* the line that holds it */
        u16 mid = (lo + hi + 1) >> 1;
        if (ls_get(mid) <= at)
            lo = mid;
        else
            hi = mid - 1;
    }
    if (lo < top || lo >= top + ROWS)
        top = lo > maxtop() ? maxtop() : lo;
}

u8 find_next(void)
{
    u16 at, k, start = cur, n;
    if (!pat[0] || !cp)
        return 0;
    at = inpage(mlen ? mat + 1 : ls_get(top));
    if (at != 0xFFFF) {
        found(at);
        draw_text();
        return 1;
    }
    for (n = 1; n <= npages; ++n) {
        k = (start + n) % npages;
        strcpy(line, "Looking on page ");
        utoa(k + 1, line + strlen(line), 10);
        strcat(line, " ...");
        status(line);
        cp = get_page(k);
        cur = k;
        at = inpage(0);
        if (at != 0xFFFF || k == start) {
            wrap();
            if (at == 0xFFFF) {
                mlen = 0;
                top = 0;
                draw_text();
                return 0;
            }
            top = 0;
            found(at);
            draw_text();
            return 1;
        }
    }
    return 0;
}
