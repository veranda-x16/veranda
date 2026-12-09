/* Veranda PDF: the content streams (main RAM on the X16: lex_feed runs
   for every byte inflate makes; DECISIONS V553).

   lex_feed reads the operators a byte at a time, as they come (a state
   between calls): numbers (8 bits of fraction), names, strings (literal
   with escapes and octal codes, hex), arrays, dictionaries (skipped),
   comments, keywords; BI ... ID <bytes> EI skipped (a picture).

   The text: Tj, TJ, ' and " put their strings' characters (the current
   font's table: font.c) into a line; TJ's numbers move it (a gap wider
   than a fifth of an em is a space). Where the text is: the text matrix
   (Tm, Td, TD, T*, TL, BT), the CTM (cm, q, Q), the widths of what was
   shown (Tc, Tw, Tz): a show whose baseline is half its size or more from
   the last one's starts a new line (a gap of 1.7 sizes or more, or a move
   up the page: a new paragraph, a blank line); on the same line, a gap of
   a fifth of an em is a space.

   Reflowed: a line that ends near the page's widest line so far (70%)
   and is followed by one at the usual distance goes on in the same
   paragraph (a space, or nothing after a hyphen); the screen wraps the
   paragraphs at its width. Not joined (stage 2, V585): a line with a dot
   leader (four dots or more) or a gap of two ems or more in it (tables
   of contents, tables), and before a list's item or a numbered heading
   (1.2.3, a bullet alone). A Type0 font's codes (two bytes) through its
   table (cmap.c, V584). A picture (Do of an image, an inline image)
   is the line "[picture]"; a form (Do) is read after the page's streams.

   MIT licence (see LICENSE). */
#include <string.h>
#include "pdf.h"
#ifdef PDF_HOST
#define umul16x16r32(a, b) ((u32)(a) * (u32)(b))
#else
#include <cc65.h>
#endif

#ifndef PDF_HOST
#pragma static-locals (on)
#pragma code-name ("OVERLAY6")
#pragma rodata-name ("OVL6RO")
#endif

const char *const multi[16] = { "fi", "fl", "ff", "ffi", "ffl", "...", "TM", "%o", "<<", ">>", "OE", "oe",
                                "1/2", "1/4", "3/4", "--" };

u8 *cfp, cfb;
u8 lx_cur, lx_stop, lx_note;
extern u16 cfn;
extern u8 cdw;
u16 lx_chars, lx_pics, lx_cid;

#define FX 256L                         /* 1.0 */

s32 FASTCALL fmul(s32 a, s32 b)
{
    u8 neg = 0;
    u32 ua, ub, r, t;
    if (!a || !b)                       /* (the usual cases, quickly: 0 and 1) */
        return 0;
    if (b == FX)
        return a;
    if (a == FX)
        return b;
    if (a < 0) {
        a = -a;
        neg = 1;
    }
    if (b < 0) {
        b = -b;
        neg ^= 1;
    }
    ua = a;
    ub = b;
    if (ua > ub) {
        t = ua;
        ua = ub;
        ub = t;
    }
    if (ub < 0x10000UL)
        r = umul16x16r32((u16)ua, (u16)ub) >> 8;
    else if (ua < 0x10000UL && (ub >> 8) < 0x10000UL)
        r = umul16x16r32((u16)ua, (u16)(ub >> 8)) + (umul16x16r32((u16)ua, (u16)(ub & 255)) >> 8);
    else {
        r = (ua >> 8) * (ub >> 8);
        r = r > 0x7FFFFFUL ? 0x7FFFFFFFUL : r << 8;
    }
    return neg ? -(s32)r : (s32)r;
}

/*---------------------------------------------------------------
  the state
 ---------------------------------------------------------------*/
enum { S_WS, S_STR, S_NUM, S_KW, S_NAME, S_HEX, S_COM, S_LT, S_GT, S_IMG };   /* (the busiest first: the switch tests them in order) */
static u8 st;
static u8 sdepth, sesc, soct, sval, hhi;
static u16 nint;                         /* (a number's whole part: up to 65,535) */
static u16 nfrac, nfd;
static u8 nneg;
static s32 nums[6];
static u8 nn;
static char lname[NAMEL], kw[4];
static u8 lnn, kwn, arr, dictd;
static u8 imgst;                        /* S_IMG: E I seen */

/* the strings shown, not yet placed */
#define PEND 240
static u8 pend[PEND];
static u8 pn, plead;
static s32 pw;                          /* their widths, 1/250 em, with TJ's moves */
extern u16 pws;                         /* (the widths sbyte adds: 16 bits, put into pw by show) */
static u16 pc, psp;

/* the text state (8.8 fixed point) */
static s32 tm[6], tlm[6], ctm[6];
static s32 qs[8][6];
static u8 qn;
static s32 tfs, tl, tc, tw, th;
static u8 cflags;

/* the page's layout */
static u8 haveline;                     /* a line has text */
static s32 lasty, lastx, lastfs, linex;    /* (linex: where the line began) */
static u16 srclen, runmax;
static u8 lastpic;
static u8 tabbed, dots;                 /* the line has a dot leader or a wide gap; dots in a row */
static int gapu, tcem;                  /* the gap before the next character, 1/1000 em; Tc's */

static const s32 ident[6] = { FX, 0, 0, FX, 0, 0 };


extern const u8 pdfcls[256];
#define cls(c) pdfcls[c]
static void endnum(void);

/*---------------------------------------------------------------
  the page's text
 ---------------------------------------------------------------*/
static void FASTCALL put(u8 c)
{
    if (px_len >= PAGEMAX) {
        lx_note |= LN_LONG;
        return;
    }
    px_put(c);
}

static void nl(void)
{
    if (px_last() == ' ')
        px_back();
    if (px_len && px_last() != '\n')
        put('\n');
}

static void para(void)
{
    nl();
    if (px_len >= 2)
        put('\n');
}

static u8 ob[64];                       /* (show's characters, a line's at a time) */
static void FASTCALL putn(u8 k)
{
    if (px_len + k > PAGEMAX) {
        lx_note |= LN_LONG;
        k = px_len < PAGEMAX ? PAGEMAX - px_len : 0;
    }
    if (k)
        px_putn(ob, k);
}

static void FASTCALL say(const char *s)
{
    while (*s)
        put(*s++);
}

static void picture(void)
{
    ++lx_pics;
    if (lastpic)
        return;
    nl();
    say("[picture]\n");
    lastpic = 1;
    haveline = 0;
    srclen = 0;
}

/* the device's x, y of the text matrix's origin */
static s32 devx, devy;
static u8 ctmid;                        /* the CTM only moves (the usual case: no multiplying) */
static void ctmchk(void)
{
    ctmid = ctm[0] == FX && ctm[3] == FX && !ctm[1] && !ctm[2];
}

static void dev(void)
{
    if (ctmid) {
        devx = tm[4] + ctm[4];
        devy = tm[5] + ctm[5];
        return;
    }
    devx = fmul(tm[4], ctm[0]) + fmul(tm[5], ctm[2]) + ctm[4];
    devy = fmul(tm[4], ctm[1]) + fmul(tm[5], ctm[3]) + ctm[5];
}

static s32 FASTCALL sabs(s32 v)
{
    return v < 0 ? -v : v;
}

/* pend starts a list's item: "1. ", "a) ", "- ", a bullet (alone too),
   a numbered heading "1.2 " */
static u8 listy(void)
{
    u8 i = 0, k, k0, d = 0;
    while (i < pn && pend[i] == ' ')
        ++i;
    if (i >= pn)
        return 0;
    k = pend[i];
    if (k == 0xB7 && (i + 1 == pn || pend[i + 1] == ' '))
        return 1;
    if (i + 1 >= pn)
        return 0;
    if ((k == '-' || k == '*' || k == 'o') && pend[i + 1] == ' ')
        return 1;
    k = i;
    for (;;) {                          /* 1, 12, 1.2, 1.2.3 */
        k0 = k;
        while (k < pn && k < k0 + 3 && pend[k] >= '0' && pend[k] <= '9')
            ++k;
        if (k == k0)
            break;
        ++d;
        if (k + 1 < pn && pend[k] == '.' && pend[k + 1] >= '0' && pend[k + 1] <= '9')
            ++k;
        else
            break;
    }
    if (!d && pend[i] >= 'a' && pend[i] <= 'z')
        k = i + 1;
    if (k == i || k >= pn)
        return 0;
    if (pend[k] == '.' || pend[k] == ')')
        return k + 1 == pn || pend[k + 1] == ' ';
    return d > 1 && pend[k] == ' ';
}

/* the strings in pend placed: Tj, TJ, ', " */
static void show(void)
{
    s32 fs, d, d2, adv, gap;
    u8 i, c, l, k;
    const char *m;
    pw += pws;
    pws = 0;
    if (!pn && !pw) {
        plead = 0;
        return;
    }
    /* the size on the page */
    d = ctmid ? tm[3] : fmul(tm[2], ctm[1]) + fmul(tm[3], ctm[3]);
    if (!d)
        d = fmul(tm[0], ctm[0]) + fmul(tm[1], ctm[2]);
    fs = sabs(fmul(tfs, d));
    if (fs < FX)
        fs = FX;
    dev();
    if (pn) {
        if (haveline) {
            d = lasty - devy;           /* down the page */
            gap = (fs > lastfs ? fs : lastfs) >> 1;
            if (d > gap || d < -gap) {
                l = px_last();
                if (srclen > runmax)
                    runmax = srclen;
                d2 = fs - lastfs;       /* (another size: a heading) */
                if (d > fs + (fs >> 1) + (fs >> 3) + (fs >> 4) || d < -gap) {   /* (1.69 sizes) */
                    para();
                } else if (srclen * 10 >= runmax * 7 && runmax >= 30 && l != ':' && sabs(d2) <= fs >> 3
                           && devx >= linex - fs && devx <= linex + 3 * fs
                           && !tabbed && !listy()) {
                    if (l != '-' && l != ' ')
                        put(' ');       /* the paragraph goes on */
                } else
                    nl();
                srclen = 0;
                tabbed = dots = 0;
                linex = devx;
            } else {
                gap = devx - lastx;
                l = px_last();
                if ((gap > (fs >> 3) + (fs >> 4) + (fs >> 6) || gap < -fs) && l != ' ' && l != '\n')   /* (0.2 em) */
                    put(' ');
                if (gap > fs << 1)
                    tabbed = 1;         /* (a gap of two ems: a table's, a contents' page number) */
            }
        } else
            linex = devx;
        if (plead && haveline && px_last() != ' ' && px_last() != '\n')
            put(' ');
        l = px_len ? px_last() : '\n';  /* (V587: the characters into ob, then the page's text at once) */
        k = 0;
        for (i = 0; i < pn; ++i) {
            c = pend[i];
            if (k >= sizeof ob - 4) {
                putn(k);
                k = 0;
            }
            if (c >= 0x80 && c < 0x90) {
                for (m = multi[c - 0x80]; *m; ++m) {
                    ob[k++] = *m;
                    ++srclen;
                }
                l = 'x';
            } else if (c == ' ') {
                if (l != ' ' && l != '\n' && dots < 4) {
                    ob[k++] = ' ';
                    ++srclen;
                    l = ' ';
                }
            } else if (c >= 0x20) {
                if (c != '.')
                    dots = 0;
                else if (++dots >= 4) {
                    tabbed = 1;         /* (a dot leader: its first three dots shown, V585) */
                    continue;
                }
                ob[k++] = c;
                l = c;
                ++srclen;
                ++lx_chars;
            }
        }
        if (k)
            putn(k);
        haveline = 1;
        lastpic = 0;
        lasty = devy;
        lastfs = fs;
    }
    /* the matrix moves past what was shown */
    {                                   /* pw x tfs / 250 (16 x 16 bits: cc65's quick multiply) */
        u32 q;
        u8 neg = 0;
        s32 a = pw, f = tfs;
        if (a < 0) {
            a = -a;
            neg = 1;
        }
        if (f < 0) {
            f = -f;
            neg ^= 1;
        }
        if (a > 0xFFFF)
            a = 0xFFFF;
        if (f > 0xFFFF)
            f = 0xFFFF;
        q = umul16x16r32((u16)a, (u16)f) >> 8;
        q += (q >> 6) + (q >> 7);       /* (x 256 / 250) */
        adv = neg ? -(s32)q : (s32)q;
    }
    if (tc)
        adv += pc * tc;
    if (tw)
        adv += psp * tw;
    if (th != 100)
        adv = adv * th / 100;
    tm[4] += fmul(adv, tm[0]);
    tm[5] += fmul(adv, tm[1]);
    if (pn) {
        dev();
        lastx = devx;
    }
    pn = 0;
    pw = 0;
    pws = 0;
    pc = psp = 0;
    plead = 0;
    gapu = 0;
}



static void settc(void)
{
    s32 t;
    if (!tc || !tfs) {                  /* (the usual Tc 0: no 32-bit division at each Tf, V587) */
        tcem = 0;
        return;
    }
    t = tc * 1000 / tfs;
    tcem = t > 30000 ? 30000 : t < -30000 ? -30000 : (int)t;
}

/*---------------------------------------------------------------
  the operators
 ---------------------------------------------------------------*/
static void FASTCALL td(s32 x, s32 y)
{
    tlm[4] += fmul(x, tlm[0]) + fmul(y, tlm[2]);
    tlm[5] += fmul(x, tlm[1]) + fmul(y, tlm[3]);
    memcpy(tm, tlm, sizeof tm);
}

#define N(k) (nn > (k) ? nums[nn - 1 - (k)] : 0)

static void font(void)
{
    u8 k;
    tfs = N(0);
    if (font_find_x(lname)) {
        cflags = cfnt.flags;
        if (cflags & FF_TAB) {          /* a Type0 font's codes' table (V584) */
            k = cfnt.cslot;
            if (ctobj[k] != cfnt.obj)
                cflags = FF_CID;        /* (its table given to another font: left out, a note) */
            else if (lx_cur != (0x80 | k)) {
                ct_get(k);
                cfn = ctn[k];
                cdw = ctdw[k];
                lx_cur = 0x80 | k;
            }
        } else if (lx_cur != cfnt.slot) {
            fm_get(cfnt.slot);
            lx_cur = cfnt.slot;
        }
        settc();
        return;
    }
    lx_cur = 0xFF;                      /* not there: WinAnsi-like, its widths 500 */
    cflags = 0;
    cfb = 0xFE;                         /* (no table: ASCII, the rest '?', widths 500) */
}

static void doxo(void)
{
    if (xo_find_x(lname) == XT_IMAGE)
        picture();
}

static void op(void)
{
    char a = kw[0], b = kw[1];
    s32 t[6];
    u8 i;
    if (kwn == 1) {
        switch (a) {
        case '\'':
        case '"':
            if (a == '"' && nn >= 2) {
                tw = N(1);
                tc = N(0);
                settc();
            }
            td(0, -tl);
            show();
            break;
        case 'q':
            if (qn < 8)
                memcpy(qs[qn], ctm, sizeof ctm);
            ++qn;
            break;
        case 'Q':
            if (qn && --qn < 8)
                memcpy(ctm, qs[qn], sizeof ctm);
            ctmchk();
            break;
        }
    } else if (kwn == 2) {
        if (a == 'T') {
            switch (b) {
            case 'j':
            case 'J':
                show();
                break;
            case 'f':
                font();
                break;
            case 'd':
                td(N(1), N(0));
                break;
            case 'D':
                tl = -N(0);
                td(N(1), N(0));
                break;
            case 'm':
                for (i = 0; i < 6; ++i)
                    tm[i] = N(5 - i);
                memcpy(tlm, tm, sizeof tm);
                break;
            case '*':
                td(0, -tl);
                break;
            case 'L':
                tl = N(0);
                break;
            case 'c':
                tc = N(0);
                settc();
                break;
            case 'w':
                tw = N(0);
                break;
            case 'z':
                th = N(0) >> 8;
                break;
            }
        } else if (a == 'B' && b == 'T') {
            memcpy(tm, ident, sizeof tm);
            memcpy(tlm, ident, sizeof tm);
        } else if (a == 'c' && b == 'm' && nn >= 6) {
            for (i = 0; i < 6; ++i)
                t[i] = N(5 - i);
            nums[0] = fmul(t[0], ctm[0]) + fmul(t[1], ctm[2]);
            nums[1] = fmul(t[0], ctm[1]) + fmul(t[1], ctm[3]);
            nums[2] = fmul(t[2], ctm[0]) + fmul(t[3], ctm[2]);
            nums[3] = fmul(t[2], ctm[1]) + fmul(t[3], ctm[3]);
            nums[4] = fmul(t[4], ctm[0]) + fmul(t[5], ctm[2]) + ctm[4];
            nums[5] = fmul(t[4], ctm[1]) + fmul(t[5], ctm[3]) + ctm[5];
            memcpy(ctm, nums, sizeof ctm);
            ctmchk();
        } else if (a == 'D' && b == 'o')
            doxo();
        else if (a == 'I' && b == 'D') {
            st = S_IMG;                 /* an inline image's bytes, to EI */
            imgst = 0;
            sval = ' ';
        }
    } else if (kwn >= 6 && !memcmp(kw, "ends", 4))
        lx_stop = 1;                    /* (endstream: past an uncompressed stream's end) */
    nn = 0;
    pn = 0;
    pw = 0;
    pws = 0;
    pc = psp = 0;
    plead = 0;
    gapu = 0;
    arr = 0;
}

/*---------------------------------------------------------------
  the bytes
 ---------------------------------------------------------------*/




/*---------------------------------------------------------------
  a page
 ---------------------------------------------------------------*/
void lex_stream(void)
{
    if (st == S_NUM) {
        nfd &= 0x7F;
        endnum();
    }
    if (st == S_KW && !dictd)
        op();
    st = S_WS;
    nn = 0;
    arr = 0;
    dictd = 0;
    lx_stop = 0;
    sval = ' ';
}

void lex_start(void)
{
    lx_cur = 0xFF;
    lx_chars = lx_pics = lx_cid = 0;
    lx_note = 0;
    memcpy(tm, ident, sizeof tm);
    memcpy(tlm, ident, sizeof tm);
    memcpy(ctm, ident, sizeof tm);
    ctmid = 1;
    qn = 0;
    tfs = 12 * FX;
    tl = tc = tw = 0;
    th = 100;
    cflags = 0;
    haveline = 0;
    lastpic = 0;
    srclen = runmax = 0;
    tabbed = dots = 0;
    pn = 0;
    pw = 0;
    pws = 0;
    pc = psp = 0;
    plead = 0;
    lex_stream();
    lname[0] = 0;
    font();
    tfs = 12 * FX;
    tcem = gapu = 0;
}

void lex_end(void)
{
    lex_stream();
    if (lx_note & LN_CID) {
        para();
        say("[Some text on this page is in fonts that this version of Veranda PDF cannot read.]");
    }
    if (lx_note & LN_FILTER) {
        para();
        say("[Part of this page is compressed in a way that this version cannot read.]");
    }
    if (lx_note & LN_LONG) {
        lx_note = 0;                    /* (no room for more) */
        return;
    }
    nl();
}

/*---------------------------------------------------------------
  main RAM (the X16): the bytes, and the doors into overlay 6
 ---------------------------------------------------------------*/
#ifndef PDF_HOST
#pragma code-name (push, "CODE")
#pragma rodata-name (push, "RODATA")
extern u8 bOv6;
#define RAMBANK (*(volatile unsigned char *)0)
static void FASTCALL door6(void (*f)(void))
{
    u8 s = RAMBANK;
    RAMBANK = bOv6;
    f();
    RAMBANK = s;
}
#define DOOR(f) door6(f)
#else
#define DOOR(f) f()
#endif
static void op(void);
static void picture(void);
u16 cfn;                                /* the current Type0 font's table: its entries, */
u8 cdw;                                 /*   its default width */
static u8 c2h, c2v;                     /* a two-byte code's first byte (c2h: there is one) */
static u8 lm, lw;
u16 pws;
static u8 sb;                           /* (sbyte's byte: a static, not the C stack) */

/* a Type0 font's code in its table (cfp in bank cfb): lm its byte (0x3F
   '?': not there), lw its width */
static void FASTCALL ctlook(u16 c)
{
    u16 lo = 0, hi = cfn, mid;
    const u16 *t = (const u16 *)cfp;
#ifndef PDF_HOST
    u8 s = RAMBANK;
    RAMBANK = cfb;
#endif
    while (lo < hi) {
        mid = (lo + hi) >> 1;
        if (t[mid] < c)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo < cfn && t[lo] == c) {
        lm = cfp[CTN * 2 + lo];
        lw = cfp[CTN * 3 + lo];
    } else {
        lm = '?';
        lw = cdw;
    }
#ifndef PDF_HOST
    RAMBANK = s;
#endif
}


/* a string's byte */
#define b sb
static void sbyte(void)
{
    u8 m, w;
    if (dictd)
        return;
    if (cflags & FF_CID) {
        ++lx_cid;
        lx_note |= LN_CID;
        return;
    }
    if ((cflags & FF_TWO) && !c2h) {
        c2v = b;
        c2h = 1;
        return;
    }
    if (gapu > 120) {                   /* (Tc and TJ's numbers: a word's gap) */
        if (pn) {
            if (pend[pn - 1] != ' ' && pn < PEND)
                pend[pn++] = ' ';
        } else
            plead = 1;
    }
    gapu = tcem;
    if (cflags & FF_TAB) {
        ctlook(c2h ? c2v << 8 | b : b);
        c2h = 0;
        m = lm;
        w = lw;
        if (cflags & FF_TWO)
            b = 0;                      /* (Tw: one-byte code 32 only) */
    } else if (cfb == 0xFE) {
        m = b >= 32 && b < 127 ? b : '?';
        w = 125;
    } else
#ifndef PDF_HOST
    if (cfb != 0xFF) {                  /* (the font's table in its bank) */
        u8 s = RAMBANK;
        RAMBANK = cfb;
        m = cfp[b];
        w = cfp[256 + b];
        RAMBANK = s;
    } else
#endif
    {
        m = cfp[b];
        w = cfp[256 + b];
    }
    pws += w;
    ++pc;
    if (b == 32)
        ++psp;
    if (pn < PEND && m)
        pend[pn++] = m;
}
#undef b
#define SBYTE(v) (sb = (v), sbyte())

/* a number in TJ's array: a move left (negative: right, a gap) */
static void tjnum(s32 v)
{
    pw -= v >> 10;                      /* (thousandths of an em, 8.8: 1/250 em) */
    v >>= 8;
    if (v > 30000)
        v = 30000;
    else if (v < -30000)
        v = -30000;
    gapu -= (int)v;
}

static void endnum(void)
{
    s32 v;
    u16 f = nfrac;
    u8 *p = (u8 *)&v;                   /* (nint << 8 by its bytes: cc65 shifts 32 bits in a loop) */
    p[0] = 0;
    p[1] = (u8)nint;
    p[2] = nint >> 8;
    p[3] = 0;
    if (nfd) {
        if (nfd == 1)
            f = (f << 6) + (f << 5) + (f << 2);
        else if (nfd == 2)
            f = (f << 3) + (f << 1);
        v += (f >> 2) + (f >> 7);         /* (x 256 / 1000) */
    }
    if (nneg)
        v = -v;
    if (arr) {
        tjnum(v);
        return;
    }
    if (dictd)
        return;
    if (nn == 6) {
        memmove(nums, nums + 1, 5 * sizeof(s32));
        nn = 5;
    }
    nums[nn++] = v;
}

static u8 hexv(u8 c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    c |= 0x20;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return 0xFF;
}

/* a byte that starts a token (st is S_WS) */
static void start(u8 c)
{
    u8 k = cls(c);
    if (k == 1)
        return;
    if (k == 0) {
        if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.') {
            st = S_NUM;
            nint = 0;
            nfrac = nfd = 0;
            nneg = c == '-';
            if (c >= '0' && c <= '9')
                nint = c - '0';
            else if (c == '.')
                nfd = 0x80;             /* (in the fraction) */
            return;
        }
        st = S_KW;
        kw[0] = c;
        kwn = 1;
        return;
    }
    switch (c) {
    case '/':
        st = S_NAME;
        lnn = 0;
        break;
    case '(':
        st = S_STR;
        sdepth = 1;
        sesc = 0;
        c2h = 0;
        break;
    case '<':
        st = S_LT;
        c2h = 0;
        break;
    case '>':
        st = S_GT;
        break;
    case '[':
        ++arr;
        break;
    case ']':
        if (arr)
            --arr;
        break;
    case '%':
        st = S_COM;
        break;
    }
}

static const u8 *lp;                    /* (statics, not the C stack: quicker in cc65) */
static u16 ln;
void FASTCALL lex_feed(const u8 *b, u16 n)
{
    u8 c;
    PON(3);
    lp = b;
    ln = n;
    while (ln) {
        c = *lp++;
        --ln;
    again:
        switch (st) {
        case S_WS:
            if (cls(c) != 1)            /* (white space: no call) */
                start(c);
            break;
        case S_STR:
            if (sesc) {
                if (sesc >= 2) {        /* an octal code: up to 3 digits */
                    if (c >= '0' && c <= '7' && sesc < 4) {
                        soct = soct << 3 | (c - '0');
                        ++sesc;
                        break;
                    }
                    SBYTE(soct);
                    sesc = 0;
                    goto again;
                }
                sesc = 0;
                switch (c) {
                case 'n': c = 10; break;
                case 'r': c = 13; break;
                case 't': c = 9; break;
                case 'b': c = 8; break;
                case 'f': c = 12; break;
                case '\r':
                case '\n':
                    goto skip;          /* a line continued */
                default:
                    if (c >= '0' && c <= '7') {
                        soct = c - '0';
                        sesc = 2;
                        goto skip;
                    }
                }
                SBYTE(c);
            skip:
                break;
            }
            if (c == '\\') {
                sesc = 1;
                break;
            }
            if (c == '(')
                ++sdepth;
            else if (c == ')' && !--sdepth) {
                st = S_WS;
                break;
            }
            SBYTE(c);
            break;
        case S_NUM:
            if (c >= '0' && c <= '9') {
                if (nfd & 0x80) {
                    if ((nfd & 0x7F) < 3) {
                        nfrac = (nfrac << 3) + (nfrac << 1) + (c - '0');
                        ++nfd;
                    }
                } else if (nint < 6553)
                    nint = (nint << 3) + (nint << 1) + (c - '0');   /* (shifts: cc65 multiplies by a call) */
                break;
            }
            if (c == '.' && !(nfd & 0x80)) {
                nfd = 0x80;
                break;
            }
            nfd &= 0x7F;
            endnum();
            st = S_WS;
            goto again;
        case S_NAME:
            if (cls(c)) {
                lname[lnn] = 0;
                st = S_WS;
                goto again;
            }
            if (lnn < NAMEL - 1)
                lname[lnn++] = c;
            break;
        case S_KW:
            if (cls(c)) {
                st = S_WS;
                if (!dictd) {
                    PON(7);
                    DOOR(op);
                    POFF(7);
                }
                goto again;
            }
            if (kwn < 4)
                kw[kwn] = c;
            if (kwn < 9)
                ++kwn;
            break;
        case S_LT:
            if (c == '<') {
                ++dictd;
                st = S_WS;
                break;
            }
            st = S_HEX;
            hhi = 0xFF;
            goto again;
        case S_HEX:
            if (c == '>') {
                if (hhi != 0xFF)
                    SBYTE(hhi << 4);
                st = S_WS;
                break;
            }
            sval = hexv(c);
            if (sval == 0xFF)
                break;
            if (hhi == 0xFF)
                hhi = sval;
            else {
                SBYTE(hhi << 4 | sval);
                hhi = 0xFF;
            }
            break;
        case S_GT:
            if (c == '>' && dictd)
                --dictd;
            st = S_WS;
            if (c != '>')
                goto again;
            break;
        case S_COM:
            if (c == '\r' || c == '\n')
                st = S_WS;
            break;
        case S_IMG:                     /* white space, E, I, then a delimiter */
            if (imgst == 2) {
                if (cls(c)) {
                    st = S_WS;
                    DOOR(picture);
                    goto again;
                }
                imgst = 0;
            }
            if (imgst == 1)
                imgst = c == 'I' ? 2 : 0;
            if (!imgst && c == 'E' && cls(sval))
                imgst = 1;
            sval = c;
            break;
        }
    }
    POFF(3);
}

void lex_start_x(void)
{
    DOOR(lex_start);
}

void lex_stream_x(void)
{
    DOOR(lex_stream);
}

void lex_end_x(void)
{
    DOOR(lex_end);
}
#ifndef PDF_HOST
#pragma code-name (pop)
#pragma rodata-name (pop)
#endif
