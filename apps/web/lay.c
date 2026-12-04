/* Veranda Web: the rows (overlay 8; DECISIONS V362).

   The reader's layout (veranda-dist/web-design/mock.py's Layout, made
   exact: tests/web_look.py's layout() is this, rule for rule). The page is
   card rows of 8 pixels: a line of text 2 (16 pixels), a heading at
   double size 4, a line with a form's field 3, a preformatted line 1;
   the page's first card row is blank. Each block of the stream:
     P   its text wrapped to the column (pixels 128-495, 367 wide less the
         indent: lists deep x 16 + quotes deep x 24), centred when the block
         is; a blank row after;
     H   bold, a blank row before (not the page's first block) and after;
         h1 at double size when that fits on one line;
     L   16 pixels further in (the marker there), no blank row after
         unless the next block is not a list item;
     R   a band, its lines (the ROM's 8 x 8 cells, a card row each: the
         line breaks at its start and its end left out), a band, a blank
         row;
     T   the rule, 2 rows;
     I   (a picture: stage W4, V391) a blank row, the picture's row (RT_IMG:
         6 card rows until pic.c knows its size; its C_IMG at off),
         its alternative text centred in the system font, or a caption
         pic.c makes (its kind and size: RT_I with m 1, 2 card rows), a
         blank row.
   Wrapping (mock.py's): a line's tokens are words, spaces, fields; a word
   or a field that does not fit begins a new line (the spaces at the
   line's end dropped; a space never begins one); a word wider than the
   column is cut where the line is full; a line break ends a line, an
   empty one too. Widths: the UI font's (the system font's for <small>),
   a pixel more a character in bold, twice at double size; a text field
   min(size, 40) x 6 + 8, a button its label + 20, a radio button or a
   check box 14.

   A row (doc.c's, 12 bytes): its top (the page's card row), its first
   token's place in the stream, its x, the link and the style there, the
   block's flags and mark, its kind, height and first, last and double
   size flags. Laid out as the blocks end (a block has ended when the
   next one's header is written: html.c's h_last), so a page is shown as
   it comes.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "web.h"
#pragma code-name ("OVERLAY8")
#pragma rodata-name ("OVL8RO")
#pragma bss-name ("OVL8BSS")

#define AVAIL   367
#define FIELDMAX 40

static unsigned char wui[256], wsy[256];
static unsigned int loff, ly;
static unsigned char prevk, prevt;
static unsigned int wbase, wlen;        /* ln: the stream's bytes from wbase */
#define R RW                            /* (main RAM's: row_put copies from it) */
static unsigned char rpend;             /* R holds a row not written yet */

static unsigned char __fastcall__ at(unsigned int o)
{
    if (o < wbase || o >= wbase + wlen) {
        wbase = o;
        wlen = doc_len - o < 256 ? doc_len - o : 256;
        doc_get(o, ln, wlen);
    }
    return ln[o - wbase];
}

void __fastcall__ lay_widths_o(unsigned char sys)
{
    memcpy(sys ? wsy : wui, ln, 256);
}

void lay_start_o(void)
{
    lay_end = loff = 0;
    ly = 1;
    prevk = prevt = 0;
    wbase = wlen = 0;
    doc_tot = 1;
    rpend = 0;
}

static void flushrow(void)
{
    if (rpend && doc_rows < ROWMAX)
        row_put(doc_rows++, &R);
    rpend = 0;
}

/* the end of the block whose body starts at a; its tabs (V460) */
static unsigned char tabs;
static unsigned int __fastcall__ bend_of(unsigned int o)
{
    unsigned char c;
    tabs = 0;
    while (o < doc_len) {
        c = at(o);
        if (c == C_BLK)
            break;
        if (c == C_STY)
            o += 2;
        else if (c == C_LNK || c == C_IMG)
            o += 3;
        else if (c == C_WID) {
            for (o += 3; o < doc_len && at(o) != C_WEND; ++o)
                ;
            ++o;
        } else {
            if (c == C_TAB)
                ++tabs;
            ++o;
        }
    }
    return o;
}

/*---------------------------------------------------------------- a block's text */
static unsigned int x0, avail, e, wsofar, wns, lofs, eoff;
static unsigned int rx, ravail, colw;   /* (V460) the row's start, its room; a table's column */
static unsigned char cell, hmax, samel;
static unsigned char scale, small, bold, cent, k, f, m, st, est, lst, hasw, nline, first, second, rt;
static unsigned int link, elink, llink;

static unsigned char __fastcall__ cw(unsigned char c, unsigned char s)
{
    return ((s & ST_SMALL) || small ? wsy[c] : wui[c]) + (bold || (s & ST_BOLD) ? 1 : 0);
}

/* a line ended: its width without the spaces at its end lw */
static void __fastcall__ emit(unsigned int lw)
{
    unsigned char h = hasw ? 3 : scale << 1;
    int d;
    flushrow();
    R.y = ly;
    if (nline) {
        R.off = lofs;
        R.st = lst;
        R.link = llink;
    } else {
        R.off = eoff;
        R.st = est;
        R.link = elink;
    }
    d = 0;
    if (cent) {
        d = (int)avail - (int)lw;
        d = d < 0 ? -((1 - d) >> 1) : d >> 1;  /* (Python's floor) */
    }
    R.x = rx + d;
    R.f = f;
    R.m = m | (rt == RT_H && m == 1 && scale == 1 && second ? 0x80 : 0);  /* (the accent tab's second 2 rows) */
    second = first;
    R.t = rt | (h - 1) << 3 | (scale == 2 ? RT_X2 : 0) | (first ? RT_FIRST : 0);
    first = 0;
    rpend = 1;
    if (h > hmax)
        hmax = h;
    if (!samel) {                       /* (a table's cell on the same line: the line goes on) */
        ly += hmax;
        hmax = 0;
    }
    nline = hasw = 0;
    wsofar = wns = 0;
}

#define T_WORD  0
#define T_SPACE 1
#define T_WID   2

static void __fastcall__ row1(unsigned int off, unsigned char t);

static void __fastcall__ para(unsigned int a, unsigned int ind)
{
    unsigned int o, j, tw, ts, te, ww;
    unsigned char c, ty, n;
    rx = x0 = COLX + ind;
    ravail = avail = AVAIL - ind;
    cell = hmax = 0;
    if (tabs)
        colw = avail / (tabs + 1);
    st = est = 0;
    link = elink = 0;
    eoff = a;
    nline = hasw = 0;
    wsofar = wns = 0;
    first = 1;
    second = 0;
    for (o = a; o < e;) {
        c = at(o);
        switch (c) {
        case C_STY:
            st = at(o + 1);
            o += 2;
            continue;
        case C_LNK:
            link = 1 + (at(o + 1) | (unsigned int)at(o + 2) << 8);
            o += 3;
            continue;
        case C_LEND:
            link = 0;
            ++o;
            continue;
        case C_IMG:
            o += 3;
            continue;
        case C_WEND:
            ++o;
            continue;
        case C_NL:
            emit(wns);
            ++o;
            eoff = o;
            est = st;
            elink = link;
            continue;
        }
        if (c == C_TAB && tabs) {          /* (V460) a table's cell: at its stop, on this line when it is free */
            ++o;
            j = x0 + ++cell * colw;
            if (nline) {
                samel = rx + wns + 4 <= j;
                emit(wns);
                samel = 0;
            }
            rx = j;
            ravail = x0 + avail - j;
            continue;
        }
        if (c < ' ' && c != C_WID && c != C_TAB) { /* (no other code is written) */
            ++o;
            continue;
        }
        ts = o;
        if (c == C_TAB) {                  /* (a tab not in a table's row: a gap, as a space) */
            ty = T_SPACE;
            tw = 12;
            te = o + 1;
        } else if (c == C_WID) {
            ty = T_WID;
            n = at(o + 1);
            if (n == 'T') {
                c = at(o + 2);
                tw = (c > FIELDMAX ? FIELDMAX : c) * 6 + 8;
            } else if (n == 'S')
                tw = 20;
            else
                tw = 14;
            for (o += 3; o < e && (c = at(o)) != C_WEND; ++o)
                if (n == 'S')
                    tw += wui[c];
            te = o + 1;
        } else if (c == ' ') {
            ty = T_SPACE;
            tw = cw(' ', st) * scale;
            te = o + 1;
        } else {
            ty = T_WORD;
            tw = 0;
            for (j = o; j < e && (c = at(j)) > ' '; ++j)
                tw += cw(c, st);
            tw *= scale;
            te = j;
        }
        o = te;
        if (ty == T_SPACE && !nline)
            continue;
        if (wsofar + tw > ravail && nline && ty != T_SPACE)
            emit(wns);
        if (ty == T_WORD && !nline && tw > ravail) {
            /* a word wider than the column: as much as fits */
            ww = 0;
            for (j = ts; j < te; ++j) {
                c = cw(at(j), st) * scale;
                if (j > ts && ww + c > ravail)
                    break;
                ww += c;
            }
            if (j < te) {
                nline = 1;
                lofs = ts;
                lst = st;
                llink = link;
                emit(ww);
                o = j;
                continue;
            }
        }
        if (!nline) {
            lofs = ts;
            lst = st;
            llink = link;
        }
        nline = 1;
        wsofar += tw;
        if (ty != T_SPACE)
            wns = wsofar;
        if (ty == T_WID)
            hasw = 1;
    }
    if (nline)
        emit(wns);
    else if (hmax) {                    /* (a table's row whose last cells are empty) */
        ly += hmax;
        hmax = 0;
    } else if (k == 'I' && first) {       /* (a picture with no text: a caption made, pic.c's) */
        row1(a, RT_I | RT_FIRST | 1 << 3);
        R.m = 1;
        ly += 2;
    }
}

/* the bold width of a heading's text (its fields' texts left out) */
static unsigned int __fastcall__ head_w(unsigned int o)
{
    unsigned int w = 0;
    unsigned char c;
    while (o < e) {
        c = at(o);
        if (c == C_STY)
            o += 2;
        else if (c == C_LNK || c == C_IMG)
            o += 3;
        else if (c == C_WID) {
            for (o += 3; o < e && at(o) != C_WEND; ++o)
                ;
            ++o;
        } else {
            if (c >= ' ')
                w += wui[c] + 1;
            ++o;
        }
    }
    return w;
}

static void __fastcall__ row1(unsigned int off, unsigned char t)
{
    flushrow();
    R.y = ly;
    R.off = off;
    R.x = COLX;
    R.st = 0;
    R.link = 0;
    R.f = f;
    R.m = 0;
    R.t = t;
    rpend = 1;
}

/* a preformatted block: a band, its lines, a band, a blank row */
static void __fastcall__ pre(unsigned int a)
{
    unsigned int o, fst = 0xFFFF, lst_ = 0, p;
    unsigned char c;
    for (o = a; o < e;) {
        c = at(o);
        if (c == C_STY)
            o += 2;
        else if (c == C_LNK || c == C_IMG)
            o += 3;
        else if (c == C_WID) {
            for (o += 3; o < e && at(o) != C_WEND; ++o)
                ;
            ++o;
        } else {
            if (c >= ' ') {
                if (fst == 0xFFFF)
                    fst = o;
                lst_ = o;
            }
            ++o;
        }
    }
    row1(a, RT_BAND | RT_FIRST);
    ++ly;
    if (fst == 0xFFFF) {
        row1(a, RT_PRE);
        ++ly;
    } else {
        for (p = fst; p > a && at(p - 1) != C_NL; --p)
            ;
        row1(p, RT_PRE);
        ++ly;
        for (o = p; o <= lst_;) {
            c = at(o);
            if (c == C_STY)
                o += 2;
            else if (c == C_LNK || c == C_IMG)
                o += 3;
            else if (c == C_WID) {
                for (o += 3; o < e && at(o) != C_WEND; ++o)
                    ;
                ++o;
            } else {
                if (c == C_NL) {
                    row1(o + 1, RT_PRE);
                    ++ly;
                }
                ++o;
            }
        }
    }
    row1(a, RT_BAND | RT_LAST);
    ly += 2;
}

/* the block at s (its header) */
static unsigned int __fastcall__ block(unsigned int s)
{
    unsigned int ind, a = s + 4;
    unsigned char q, d;
    k = at(s + 1);
    f = at(s + 2);
    m = at(s + 3);
    e = bend_of(a);
    if (k != 'P' || tabs > 3)           /* (V460) a paragraph with 2-4 cells: a table's row on tab stops, */
        tabs = 0;                       /*   the rows one after another, a blank row after the last */
    q = f & 3;
    d = (f >> 4) & 7;
    ind = d * 16 + q * 24;
    cent = (f & 4) != 0 && !tabs;
    if ((prevk == 'L' && k != 'L') || (prevt && !tabs))
        ++ly;
    prevt = tabs;
    scale = 1;
    small = bold = 0;
    if (k == 'R')
        pre(a);
    else if (k == 'T') {
        row1(a, RT_RULE | RT_FIRST | RT_LAST | 1 << 3);
        ly += 2;
    } else {
        rt = k == 'H' ? RT_H : k == 'L' ? RT_L : k == 'I' ? RT_I : RT_P;
        bold = k == 'H';
        small = k == 'I';
        if ((k == 'H' && prevk) || k == 'I')
            ++ly;
        if (k == 'I') {
            cent = 1;
            if (at(a) == C_IMG) {       /* (the picture's row: pic.c reads its address there) */
                row1(a, RT_IMG | RT_FIRST);
                R.m = 6;
                ly += 6;
            }
        }
        if (k == 'H' && m == 1 && 2 * head_w(a) <= AVAIL - ind)
            scale = 2;
        if (k == 'L') {
            ind += 16;
            cent = 0;
        }
        para(a, ind);
        if (rpend)
            R.t |= RT_LAST;
        if ((k == 'H' || k == 'P' || k == 'I') && !tabs)
            ++ly;
    }
    flushrow();
    prevk = k;
    return e;
}

void lay_run_o(void)
{
    wlen = 0;
    while (doc_rows < ROWMAX && loff < doc_len && (loff < h_last || doc_done)) {
        lay_end = loff = block(loff);
        doc_tot = ly;
    }
}
