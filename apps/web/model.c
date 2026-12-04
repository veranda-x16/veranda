/* Veranda Web: the page's model, its stream's items (main RAM; DECISIONS
   V341): what html.c (the bytes, overlay 2) and tags.c (the tags,
   overlay 6) both write with, the context they write in (the lists,
   quotes, centring, the style and link wanted and those written), and
   the tag's attributes' values html.c reads and tags.c uses. Part of
   the tokenizer: tests/web_model.py is its model (its Model's item,
   flags, open_block, flush, want_link, ready, char).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "web.h"
#include "html.h"

unsigned char h_cs, h_csfixed, h_plain;
unsigned long h_base;
unsigned int h_last;
unsigned char tname[NAMEMAX + 1], tnn, tag, sc;
unsigned int seen, rn;
unsigned char urlat, longseen;
unsigned char alt[ALTMAX], altn, val[VALMAX], valn;
unsigned char rawbuf[RAWSIZE], rawn[NRAW];
unsigned char sup, cnt[5], center, quote, pre, prefirst, pcenter;
unsigned int divs;
unsigned char dn, dov;
unsigned char lol, lcnt[LISTMAX], lnn, lov;
unsigned char wl;
unsigned long wloff;
unsigned int wlidx, elink;
unsigned char blk, has, last, est, pend, pnl, col, nkind, nmark;
unsigned char tcell, thb;
unsigned int h_refresh;
unsigned char h_rdelay;
unsigned int olen;
unsigned char obn;

/*---------------------------------------------------------------- the stream */

void obflush(void)
{
    if (obn)
        doc_put(ob, obn);
    obn = 0;
}

/* an item of n bytes: room for it (else the page is cut there) */
unsigned char __fastcall__ room(unsigned char n)
{
    if (doc_full)
        return 0;
    if (olen + n > DOCLIMIT) {
        doc_full = 1;
        return 0;
    }
    if (obn + n > 255)              /* (doc_put takes 255 at most) */
        obflush();
    olen += n;
    return 1;
}

void __fastcall__ put1(unsigned char a)
{
    if (room(1))
        ob[obn++] = a;
}

void __fastcall__ put2(unsigned char a, unsigned char b)
{
    if (room(2)) {
        ob[obn++] = a;
        ob[obn++] = b;
    }
}

void __fastcall__ put3(unsigned char a, unsigned int v)
{
    if (room(3)) {
        ob[obn++] = a;
        ob[obn++] = (unsigned char)v;
        ob[obn++] = v >> 8;
    }
}

static unsigned char flags(void)
{
    unsigned char f = quote > 3 ? 3 : quote, d = lnn + lov;
    if (center || (dn && (divs & (0xFFFFu >> (16 - dn)))) || pcenter)
        f |= 4;
    return f | ((d > 7 ? 7 : d) << 4);
}

void __fastcall__ header(unsigned char k, unsigned char m)
{
    unsigned char f = flags();
    if (room(4)) {
        h_last = olen - 4;
        ob[obn++] = C_BLK;
        ob[obn++] = k;
        ob[obn++] = f;
        ob[obn++] = m;
    }
}

void open_block(void)
{
    header(pre ? K_R : nkind, pre ? 0 : nmark);
    blk = 1;
    has = 0;
    last = 0;
    est = 0;
    elink = NOLINK;
    col = 0;
    nkind = K_P;
    nmark = 0;
}

void __fastcall__ flush(unsigned char k, unsigned char m)
{
    if (blk && elink != NOLINK) {
        put1(C_LEND);
        elink = NOLINK;
    }
    blk = pend = pnl = pcenter = 0;
    nkind = k;
    nmark = m;
}

/* the link wanted now: its number (given when it is first shown), NOLINK */
unsigned int want_link(void)
{
    if (wl == 2)
        return wlidx;
    if (wl == 1) {
        if (doc_links >= LINKMAX || wloff == BADOFF) {
            wl = 3;
            return NOLINK;
        }
        wlidx = doc_links;
        link_add(wloff, 0);
        wl = 2;
        return wlidx;
    }
    return NOLINK;
}

static unsigned char wstyle(void)
{
    unsigned char s = 0, i;
    for (i = 0; i < 5; ++i)
        if (cnt[i])
            s |= 1 << i;
    return s;
}

/* before a character or a field: the block, a link that ends, what is
   pending, the style, a link that starts */
void ready(void)
{
    unsigned int w;
    unsigned char s;
    if (!blk)
        open_block();
    w = want_link();
    if (elink != NOLINK && w != elink) {
        put1(C_LEND);
        elink = NOLINK;
    }
    if (pnl) {
        if (pnl == 1)
            put1(C_NL);
        else
            put2(C_NL, C_NL);
    } else if (pend == 1)
        put1(' ');
    else
        while (pend > 1) {              /* (a table's cells: a tab each, V460) */
            put1(C_TAB);
            --pend;
        }
    pnl = pend = 0;
    s = wstyle();
    if (s != est) {
        put2(C_STY, s);
        est = s;
    }
    if (w != elink) {
        put3(C_LNK, w);
        elink = w;
    }
}

void __fastcall__ chr_(unsigned char b)
{
    ready();
    put1(b);
    has = 1;
    last = b;
    ++col;
}

