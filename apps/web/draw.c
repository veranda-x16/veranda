/* Veranda Web: the page drawn (overlay 9; DECISIONS V362).

   A row of lay.c's drawn with typekit (tk, overlay 7): tests/web_look.py's
   paint_row is this, rule for rule (veranda-dist/web-design/mock.py's
   look). Its papers: a preformatted band on CHROME (cards 15-62), the h1's
   accent tab on ORANGE (card 14, the heading's first line), the focused
   link's cards on SELECT, a quote's bar on SKY2 (card 16 + 2 x lists
   deep) beside every row of a quoted block; its ink: the text in the UI
   font (the system font for <small> and a picture's caption), bold, at
   double size for h1; a link underlined at the font's row 11 (8 in the
   system font), the spaces in it too, a visited link's words dotted (not
   its spaces); a list's bullet (a 4 x 4 square) or its number ("3.",
   right-aligned); h2's rule under its last line; the rule (a gap and three
   dots in the middle); a preformatted line in the ROM's 8 x 8 cells, cut
   with "»"; fields drawn: a text field a framed box with a shadow and its
   value, a button a framed box with a shadow, a radio button a circle, a
   check box a square. Text is drawn a run at a time (the characters of one
   font, weight and size together), an underline a stretch at a time.

   Stage W3 (V371, V375): a field drawn as its table says (crcbank's: a
   radio button or a check box as clicked, a text field's value as typed),
   the focused field's cards on SELECT (a button, a radio button, a check
   box) or a text field's caret after its text (the text's end shown, its
   start cut); Find's match's cards on SELECT.

   The same walk finds the link or the field under a click, where a link is
   shown (the test's), the next link or field shown for Tab (a field's place
   among the links is its record's).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrser.h>
#include <theme.h>
#include "web.h"
#pragma code-name ("OVERLAY9")
#pragma rodata-name ("OVL9RO")
#pragma bss-name ("OVL9BSS")

#define X0C     16
#define X1C     61
#define CLIPC   63
#define FIELDMAX 40
#define NONE    0xFFFF

static unsigned char wui[256], wsy[256];
static unsigned int wbase, wlen;
#define R RW
#define R2 RW2

static unsigned char __fastcall__ at(unsigned int o)
{
    if (o < wbase || o >= wbase + wlen) {
        wbase = o;
        wlen = doc_len - o < 256 ? doc_len - o : 256;
        doc_get(o, ln, wlen);
    }
    return ln[o - wbase];
}

void __fastcall__ d_widths_o(unsigned char sys)
{
    memcpy(sys ? wsy : wui, ln, 256);
}

/* typekit's pictures */
#define P_PICTURE TP_PICTURE
#define P_RADIO   TP_RADIO
#define P_CHECK   TP_CHECK

/*---------------------------------------------------------------- typekit's calls */
static void __fastcall__ fill(unsigned int x0, unsigned int y0, unsigned int x1, unsigned int y1)
{
    tkp.x = x0;
    tkp.y = y0;
    tkp.x1 = x1;
    tkp.y1 = y1;
    tkp.f = 0;
    tk(TK_FILL);
}

static void __fastcall__ hline(unsigned int x0, unsigned int x1, unsigned int y, unsigned char f)
{
    tkp.x = x0;
    tkp.x1 = x1;
    tkp.y = y;
    tkp.f = f;
    tk(TK_HLINE);
}

static void __fastcall__ box(unsigned int x0, unsigned int y0, unsigned int x1, unsigned int y1)
{
    hline(x0, x1, y0, 0);
    hline(x0, x1, y1, 0);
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

static void __fastcall__ pic(unsigned int x, unsigned int y, unsigned char p)
{
    tkp.x = x;
    tkp.y = y;
    tkp.n = p;
    tkp.f = 0;
    tk(TK_ICON);
}

static void __fastcall__ text(unsigned int x, unsigned int y, unsigned char n, unsigned char f)
{
    tkp.x = x;
    tkp.y = y;
    tkp.s = (unsigned char *)line;
    tkp.n = n;
    tkp.f = f;
    tk(TK_TEXT);
}

/*---------------------------------------------------------------- a row's walk */
#define W_DRAW 0
#define W_HIT  1                /* the link at hx (+1), 0 none */
#define W_FIND 2                /* link hl's x, NONE */
#define W_SCAN 3                /* the links shown: the next after (or before) hl */
static unsigned char mode;
static unsigned int hx, hl, hres;
static signed char hdir;
static void __fastcall__ scan(unsigned int key);

static unsigned int sy;                 /* the row's top on the screen */
static unsigned char h, kind, scale, small, bold;
/* the text run being gathered in line */
static unsigned char nrun, rfl;
static unsigned int rx, ry;
/* the underline being gathered */
static unsigned char uon, udot;
static unsigned int ux0, ux1, uy;
/* the focused link's cards on this row */
static unsigned char fon, fc0, fc1;

static void runout(void)
{
    if (nrun)
        text(rx, ry, nrun, rfl);
    nrun = 0;
}

static void lineout(void)
{
    if (uon)
        hline(ux0, ux1, uy, udot ? TF_DOT : 0);
    uon = 0;
}

static void __fastcall__ underline(unsigned int x0, unsigned int x1, unsigned int y, unsigned char dot)
{
    if (uon && !dot && !udot && y == uy && x0 == ux1 + 1) {
        ux1 = x1;
        return;
    }
    lineout();
    uon = 1;
    ux0 = x0;
    ux1 = x1;
    uy = y;
    udot = dot;
}

/* the row's bytes (from R.off: rn of them, at most 255) are in ln; a token
   is ln[o] .. ln[te - 1] */
static unsigned char rn;
static unsigned char so, ste, ss, sb, ssys;
static unsigned int sl, sx, stw;

/* a run (ln[so] .. ln[ste - 1]: words and the spaces between them, in
   style ss, link sl) at sx: its width (stw); typekit draws it (or measures
   it) in one call, its width the pen's move */
static void run(void)
{
    static unsigned char fl, c, v, j, k;
    static unsigned int ty, x, w;
    ssys = (ss & ST_SMALL) || small;
    sb = bold || (ss & ST_BOLD);
    ty = sy + (ssys ? 4 : 2) + (scale == 2 ? 4 : 0) + (h == 3 ? 4 : 0);
    fl = (sb ? TF_BOLD : 0) | (scale == 2 ? TF_X2 : 0) | (ssys ? TF_SYS : 0);
    tkp.x = sx;
    tkp.y = ty;
    tkp.s = ln + so;
    tkp.n = ste - so;
    tkp.f = mode == W_DRAW ? fl : fl | TF_MEAS;
    tk(TK_TEXT);
    stw = tkp.x - sx;
    if (mode == W_DRAW && fd1) {        /* Find's match here: its cards on SELECT */
        x = R.off + so;
        w = R.off + ste;
        if (fd0 < w && fd1 > x) {
            j = fd0 > x ? fd0 - x : 0;
            k = fd1 < w ? fd1 - x : ste - so;
            tkp.x = 0;
            tkp.s = ln + so;
            tkp.n = j;
            tkp.f = fl | TF_MEAS;
            tk(TK_TEXT);
            x = sx + tkp.x;
            tkp.x = 0;
            tkp.n = k;
            tk(TK_TEXT);
            w = sx + tkp.x;
            if (w > x)
                papers(x >> 3, ((w - 1) >> 3) - (x >> 3) + 1, sy >> 3, h, SELECT);
        }
    }
    if (!sl)
        return;
    if (mode == W_HIT) {
        if (hx >= sx && hx < sx + stw)
            hres = sl;
        return;
    }
    if (mode == W_FIND) {
        if (sl == hl + 1 && hres == NONE)
            hres = sx;
        return;
    }
    if (mode == W_SCAN) {
        scan(sl - 1);
        return;
    }
    v = link_vis(sl - 1);
    if (scale == 1 && !v)               /* (its words and spaces: one line) */
        underline(sx, sx + stw - 1, ty + (ssys ? 8 : 11), 0);
    else
        for (x = sx, j = so; j < ste; j = k) {  /* a word at a time: dotted (visited), or at double size */
            c = ln[j] == ' ';
            for (k = j + 1; k < ste && (ln[k] == ' ') == c; ++k)
                ;
            tkp.x = x;
            tkp.s = ln + j;
            tkp.n = k - j;
            tkp.f = fl | TF_MEAS;
            tk(TK_TEXT);
            w = tkp.x - x;
            if (!c)
                underline(x, x + w - 1, ty + (ssys ? 8 : 11) * scale + (scale == 2 ? 1 : 0), v);
            else if (!v)
                underline(x, x + w - 1, ty + (ssys ? 8 : 11), 0);
            x += w;
        }
    if (sl == v_focus) {
        c = sx >> 3;
        if (!fon || c < fc0)
            fc0 = c;
        c = (sx + stw - 1) >> 3;
        if (!fon || c > fc1)
            fc1 = c;
        fon = 1;
    }
}

/* a candidate for Tab: key (a link's number, a field's record's) */
static void __fastcall__ scan(unsigned int key)
{
    if (hdir > 0 ? (hl == NONE || key > hl) && (hres == NONE || key < hres)
                 : (hl == NONE || key < hl) && (hres == NONE || key > hres))
        hres = key;
}

/* a form's field at sx (its $06 at so, its $07 at ste - 1): its width (stw) */
static void field(void)
{
    unsigned char k = ln[so + 1], a = ln[so + 2], n = 0, c, j, fi, foc;
    unsigned int w, o = R.off + so;
    if (k == 'T')
        stw = (a > FIELDMAX ? FIELDMAX : a) * 6 + 8;
    else if (k == 'S') {
        stw = 20;
        for (j = so + 3; j + 1 < ste; ++j)
            stw += wui[ln[j]];
    } else
        stw = 14;
    fi = nfld ? fld_find(o) : 0xFF;
    if (mode == W_HIT) {
        if (fi != 0xFF && hx >= sx && hx < sx + stw) {
            hres = NONE;
            d_off = o;
        }
        return;
    }
    if (mode == W_SCAN) {
        if (fi != 0xFF) {
            scan(FL.rec);
            if (hres == FL.rec)
                d_off = o;
        }
        return;
    }
    if (mode != W_DRAW)
        return;
    runout();
    lineout();
    for (j = so + 3; j + 1 < ste && n < 100; ++j)
        line[n++] = ln[j];
    foc = fi != 0xFF && v_fld == fi + 1;
    if (fi != 0xFF) {
        a = k == 'T' ? a : FL.s & 1;
        if (FL.s >> 4) {
            cbx(CB_EDIT + ((FL.s >> 4) - 1) * EDITLEN, line, EDITLEN, 0);
            n = line[0];
            memmove(line, line + 1, n);
        }
    }
    if (k == 'T') {
        w = (a > FIELDMAX ? FIELDMAX : a) * 6 + 4;
        box(sx, sy + 3, sx + w, sy + 20);
        hline(sx + 1, sx + w, sy + 21, 0);
        for (;;) {
            for (w = 0, c = 0; c < n; ++c)
                w += wui[(unsigned char)line[c]];
            if (!n || w <= (a > FIELDMAX ? FIELDMAX : a) * 6 - 6)
                break;
            if (foc)
                memmove(line, line + 1, n);     /* (typed into: its end shown) */
            --n;
        }
        tkp.x = sx + 5;
        if (n)
            text(sx + 5, sy + 7, n, 0);
        if (foc)
            fill(tkp.x + 1, sy + 6, tkp.x + 1, sy + 19);
        foc = 0;
    } else if (k == 'S') {
        w = stw - 6;
        box(sx, sy + 3, sx + w, sy + 20);
        hline(sx + 1, sx + w + 1, sy + 21, 0);
        fill(sx + w + 1, sy + 4, sx + w + 1, sy + 21);
        text(sx + 7, sy + 7, n, 0);
    } else {
        pic(sx + 1, sy + 3, k == 'R' ? P_RADIO : P_CHECK);
        if (a)
            fill(sx + 4, sy + 6, sx + 7, sy + 9);
    }
    if (foc)
        papers(sx >> 3, ((sx + stw - 1) >> 3) - (sx >> 3) + 1, sy >> 3, h, SELECT);
}

/* the end of the block from o on */
static unsigned int __fastcall__ bend(unsigned int o)
{
    unsigned char c;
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
        } else
            ++o;
    }
    return o;
}

/* the row's tokens (ln: its rn bytes): its spaces at its start and its end
   left out, the rest a run at a time (a run ends where a code is) */
static void tokens(void)
{
    static unsigned char o, c, first, last;
    sx = R.x;
    sl = R.link;
    ss = R.st;
    first = 0xFF;
    last = 0;
    for (o = 0; o < rn;) {              /* the first and the last of its words and fields */
        c = ln[o];
        if (c == C_STY)
            o += 2;
        else if (c == C_LNK || c == C_IMG)
            o += 3;
        else if (c == C_WID) {
            if (first == 0xFF)
                first = o;
            for (o += 3; o < rn && ln[o] != C_WEND; ++o)
                ;
            last = ++o;
        } else {
            if (c > ' ') {
                if (first == 0xFF)
                    first = o;
                last = o + 1;
            }
            ++o;
        }
    }
    for (o = 0; o < last;) {
        c = ln[o];
        if (c == C_STY) {
            ss = ln[o + 1];
            o += 2;
        } else if (c == C_LNK) {
            sl = 1 + (ln[o + 1] | (unsigned int)ln[o + 2] << 8);
            o += 3;
        } else if (c == C_LEND) {
            sl = 0;
            ++o;
        } else if (c == C_IMG)
            o += 3;
        else if (c == C_WID) {
            so = o;
            for (o += 3; o < rn && ln[o] != C_WEND; ++o)
                ;
            ste = ++o;
            field();
            sx += stw;
        } else if (c == C_TAB && o > first) {  /* (V460: a tab not in a table's row: lay.c's gap) */
            sx += 12;
            ++o;
        } else if (c < ' ' || o < first)
            ++o;
        else {
            for (so = o++; o < last && ln[o] >= ' '; ++o)
                ;
            ste = o;
            run();
            sx += stw;
        }
    }
}

static void __fastcall__ marker(unsigned int ind)
{
    unsigned char n, i;
    unsigned int w = 0;
    unsigned int x = COLX + ind + 4;
    if (!R.m) {
        fill(x + 2, sy + 7, x + 5, sy + 10);
        return;
    }
    n = unum(line, R.m) - line;
    line[n++] = '.';
    for (i = 0; i < n; ++i)
        w += wui[(unsigned char)line[i]];
    text(COLX + ind + 13 - w, sy + 2, n, 0);
}

/* the row's card rows (a picture's: m) */
static unsigned char rh(void)
{
    return (R.t & RT_KIND) == RT_IMG ? R.m : ((R.t >> 3) & 3) + 1;
}

/* row i (in R), its top at pixel row y (the clip set); got2: row i + 1 is in R2 */
static unsigned char got2;
static void __fastcall__ walk(unsigned int i, unsigned int y)
{
    unsigned int e, ind, mid;
    unsigned char q, d, n, c;
    got2 = 0;
    if (!(R.t & RT_LAST) && i + 1 < doc_rows) {  /* (the block goes on: to the next row) */
        row_get(i + 1, &R2);
        got2 = 1;
        e = R2.off;
    } else
        e = bend(R.off);
    if ((R.t & RT_KIND) < RT_PRE) {     /* (its bytes into ln) */
        rn = e - R.off > 255 ? 255 : e - R.off;
        doc_get(R.off, ln, rn);
        wlen = 0;
    }
    sy = y;
    kind = R.t & RT_KIND;
    h = rh();
    if (kind == RT_IMG || (kind == RT_I && R.m == 1)) {        /* (a picture, a caption made: pic.c's, V391) */
        if (mode == W_DRAW) {
            nv_a = i;
            d_off = y;
            pdraw(kind == RT_IMG ? PD_ROW : PD_CAP);
            wlen = 0;
        } else if (mode == W_HIT && kind == RT_IMG) {
            hres = 0xFFFE;
            d_off = i;
        }
        return;
    }
    scale = R.t & RT_X2 ? 2 : 1;
    small = kind == RT_I;
    bold = kind == RT_H;
    q = R.f & 3;
    d = (R.f >> 4) & 7;
    ind = d * 16 + q * 24;
    if (mode != W_DRAW) {
        if (kind < RT_PRE)
            tokens();
        return;
    }
    nrun = uon = fon = 0;
    if (kind == RT_BAND)
        papers(X0C - 1, X1C - X0C + 3, y >> 3, 1, CHROME);
    else if (kind == RT_PRE) {
        papers(X0C - 1, X1C - X0C + 3, y >> 3, 1, CHROME);
        for (n = 0; R.off < doc_len && n < 47;) {
            c = at(R.off);
            if (c == C_BLK || c == C_NL)
                break;
            if (c == C_STY)
                R.off += 2;
            else if (c == C_LNK || c == C_IMG)
                R.off += 3;
            else if (c == C_WID) {
                for (R.off += 3; R.off < doc_len && at(R.off) != C_WEND; ++R.off)
                    ;
                ++R.off;
            } else {
                if (c >= ' ')
                    line[n++] = c;
                ++R.off;
            }
        }
        tkp.x = X0C;
        tkp.y = y;
        tkp.s = (unsigned char *)line;
        tkp.n = n > X1C - X0C + 1 ? X1C - X0C + 1 : n;
        tk(TK_CELLS);
        if (n > X1C - X0C + 1) {
            line[0] = 0xBB;             /* » */
            tkp.x = X1C + 1;
            tkp.n = 1;
            tk(TK_CELLS);
        }
    } else if (kind == RT_RULE) {
        y += 7;
        mid = (X0C * 8 + X1C * 8 + 7) >> 1;
        hline(X0C * 8 + 24, mid - 10, y, 0);
        hline(mid + 10, X1C * 8 - 17, y, 0);
        fill(mid - 6, y - 1, mid - 5, y);
        fill(mid - 1, y - 1, mid, y);
        fill(mid + 4, y - 1, mid + 5, y);
    } else {
        if (kind == RT_H && (R.m & 0x7F) == 1 && ((R.t & RT_FIRST) || (R.m & 0x80)))
            papers(X0C - 2, 1, y >> 3, h, ORANGE);
        if ((R.t & RT_FIRST) && kind == RT_L)
            marker(ind);
        tokens();
        runout();
        lineout();
        if (fon)
            papers(fc0, fc1 - fc0 + 1, y >> 3, h, SELECT);
        if ((R.t & RT_LAST) && kind == RT_H && R.m == 2)
            hline(X0C * 8, X1C * 8 + 7, y + h * 8 - 2, 0);
    }
    if (q && kind != RT_I)
        papers(X0C + d * 2, 1, y >> 3, h, SKY2);
}

/* the first row whose card rows reach r (or doc_rows) */
static unsigned int __fastcall__ find(unsigned int r)
{
    unsigned int a = 0, b = doc_rows, c;
    while (a < b) {
        c = (a + b) >> 1;
        row_get(c, &R);
        if (R.y + rh() <= r)
            a = c + 1;
        else
            b = c;
    }
    return a;
}

/* the page's rows ra .. rb - 1 (the page's card rows; shown: v_top ..
   v_top + SHOWN - 1) drawn again: the sheet's paper and no ink there,
   then the rows */
void __fastcall__ d_page_o(unsigned int ra, unsigned int rb)
{
    unsigned int i, y0, y1;
    if (ra < v_top)
        ra = v_top;
    if (rb > v_top + SHOWN)
        rb = v_top + SHOWN;
    if (ra >= rb)
        return;
    wlen = 0;
    mode = W_DRAW;
    y0 = (BROW + ra - v_top) << 3;
    y1 = (BROW + rb - v_top) << 3;
    tkp.ct = y0;
    tkp.cb = y1;
    tkp.cx = 80;
    papers(X0C - 2, X1C - X0C + 4, y0 >> 3, (y1 - y0) >> 3, PAPER);
    tkp.x = X0C;
    tkp.x1 = CLIPC;
    tkp.y = y0;
    tkp.y1 = y1;
    tk(TK_CLEAR);
    tkp.cx = CLIPC;
    got2 = 0;
    for (i = find(ra); i < doc_rows; ++i) {
        if (got2)
            memcpy(&R, &R2, sizeof R);
        else
            row_get(i, &R);
        if (R.y >= rb)
            break;
        walk(i, (BROW + R.y - v_top) << 3);
    }
    tkp.cx = 80;
    tkp.ct = 0;
    tkp.cb = 480;
    if (v_panel && y0 < (PANELY + PANELH + 1) * 8 && y1 > PANELY * 8)
        cs(CS_PANEL);                   /* (V465: a panel shown stays over what is drawn again) */
}

/* the link at (x, y) on the page (+1), 0 none */
unsigned int __fastcall__ d_hit_o(unsigned int x, unsigned int y)
{
    unsigned int r = v_top + ((y - BODYY) >> 3), i;
    wlen = 0;
    hres = 0;
    for (i = find(r); !hres && i < doc_rows; ++i) {     /* (V460: a table's cells share a line) */
        row_get(i, &R);
        if (R.y > r)
            break;
        mode = W_HIT;
        hx = x;
        walk(i, 0);
    }
    return hres;
}

/* (the test's) link l's place: its row's top pixel row, *x; NONE not shown */
unsigned int __fastcall__ d_find_o(unsigned int l, unsigned int *x)
{
    unsigned int i;
    wlen = 0;
    mode = W_FIND;
    hl = l;
    for (i = find(v_top); i < doc_rows; ++i) {
        row_get(i, &R);
        if (R.y + 1 >= v_top + SHOWN)
            break;
        hres = NONE;
        walk(i, 0);
        if (hres != NONE && R.y >= v_top) {
            *x = hres;
            return (BROW + R.y - v_top) << 3;
        }
    }
    return NONE;
}

/* the link shown after l (dir 1) or before it (-1): its number, NONE */
unsigned int __fastcall__ d_next_o(unsigned int l, signed char dir)
{
    unsigned int i;
    wlen = 0;
    mode = W_SCAN;
    hl = l;
    hdir = dir;
    hres = NONE;
    for (i = find(v_top); i < doc_rows; ++i) {
        row_get(i, &R);
        if (R.y + rh() > v_top + SHOWN)
            break;
        if (R.y >= v_top)
            walk(i, 0);
    }
    return hres;
}

/* the rows shown that have link l (+1) drawn again */
void __fastcall__ d_link_o(unsigned int l)
{
    unsigned int i, y;
    unsigned char hh;
    if (!l)
        return;
    for (i = find(v_top); i < doc_rows; ++i) {
        wlen = 0;
        row_get(i, &R);
        y = R.y;
        hh = rh();
        if (y >= v_top + SHOWN)
            break;
        mode = W_FIND;
        hl = l - 1;
        hres = NONE;
        walk(i, 0);
        if (hres != NONE)
            d_page_o(y, y + hh);
    }
}

/* (ui.c's RecoverVector, overlay 1's room) what a menu or a box covered
   (r3 .. r4 by r11 .. r12) drawn again; ui.c draws the address typed */
void __fastcall__ d_recover_o(unsigned char u)
{
    unsigned int y0 = r11, y1 = r12 + 1, x1 = r4;
    unsigned char k = dispBufferOn;
    (void)u;
    dispBufferOn = ST_WR_FORE;
    if (y0 < 32)
        c_title();
    if (y0 < 56 && y1 > 32)
        c_tool();
    if (y1 > BODYY && y0 < BODYY + SHOWN * 8) {
        if (v_marks)
            mk(MK_DRAW);
        else {
            if (y0 < BODYY)
                y0 = BODYY;
            if (y1 > BODYY + SHOWN * 8)
                y1 = BODYY + SHOWN * 8;
            y0 &= ~7;
            y1 = (y1 + 7) & ~7;
            tkp.ct = y0;                /* the desk and the sheet's edges there */
            tkp.cb = y1;
            tkp.x = 0;
            tkp.x1 = 78;
            tkp.y = y0;
            tkp.y1 = y1;
            tk(TK_CLEAR);
            tkp.x = 88;
            tkp.x1 = 88;
            tkp.y = BODYY;
            tkp.y1 = BODYY + SHOWN * 8 - 1;
            tkp.f = 0;
            tk(TK_FILL);
            tkp.x = tkp.x1 = 535;
            tk(TK_FILL);
            tkp.x = tkp.x1 = 536;
            tkp.y = BODYY + 2;
            tk(TK_FILL);
            tkp.ct = 0;
            tkp.cb = 480;
            d_page(v_top + ((y0 - BODYY) >> 3), v_top + ((y1 - BODYY) >> 3));
            if (x1 >= SBX * 8)
                c_scroll(1);
        }
    }
    if (y1 > 464)
        c_status();
    dispBufferOn = k;
}
