/* Veranda PDF: the contents, the outline's bookmarks (overlay 12 on the
   X16; DECISIONS V593).

   ol_build: the outline (/Outlines in the catalog), its items in order
   (/First, /Next; up to OLMAX of them, indented up to OLLEV levels),
   each a line of the contents: two columns a level, its title in
   Veranda's set (PDFDocEncoding, UTF-16BE or UTF-8; /Title a string or
   a string object), a tab and its page's number (disp.c sets it at the
   right). Each item's page: /Dest or a GoTo action's /D (/A, inline or
   an object): an array (its first element: a page object, or a page's
   number), a name or a string (the catalog's /Dests of PDF 1.1, or the
   /Dests name tree of /Names, read once for every name wanted: a node
   whose /Limits hold none of them is not read further), or an object
   holding one of those. An encrypted file's strings decrypted (crypt.c's
   c_str; not those of an object in an object stream). Two passes over
   the outline: the pages first (names need the tree), then the lines.
   The lines (77 columns at most: one a line of the view) and the pages
   (u16 each, 0xFFFF none) go to the pool's last bank (ol_out, ol_pg;
   the PC: host.c's).

   MIT licence (see LICENSE). */
#include <string.h>
#include "pdf.h"
#ifdef PDF_HOST
unsigned char cs_byte(unsigned int u);
unsigned char cs_near(unsigned int u);
#else
#include <veranda.h>
#include <vrcs.h>
#pragma code-name ("OVERLAY12")
#pragma rodata-name ("OVL12RO")
#pragma bss-name ("OVL12BSS")
#pragma static-locals (on)
#endif

extern u8 wlvl;
extern u8 pgl;

#define OLMAX 160                       /* items */
#define OLLEV 7                         /* levels shown (deeper: as the 7th) */
#define OLTEXT (8192 - 512)             /* the lines' bytes */

/* each item's page: its kind and value, until it is a page's index */
#define K_NONE 0
#define K_PAGE 1                        /* a page object */
#define K_DEST 2                        /* an object: a destination (array, or a dictionary's /D) */
#define K_NAME 3                        /* a name (its hash) */
#define K_IDX  4                        /* a page's index: done */
#define K_ACT  5                        /* an action object (its /D) */
static u8 ek[OLMAX];
static u16 ev[OLMAX];
static u8 nent;
static u16 tlen;

static u8 sb[200];                      /* a string read (tsp) */
static u8 ln[84];                       /* a line */
static u16 cur_o;                       /* the object scanned */
static u8 cur_e;                        /* its item */

/*---------------------------------------------------------------
  the output (the X16: the pool's last bank)
 ---------------------------------------------------------------*/
#ifdef PDF_HOST
void ol_out(const u8 *s, u8 n, u16 at);
void ol_pg(u8 i, u16 pg);
#else
extern u8 bPool, nPool;
static void FASTCALL ol_out(const u8 *s, u8 n, u16 at)
{
    BankCopy((void *)s, (void *)(0xA000 + 512 + at), n, *(volatile u8 *)0, bPool + nPool - 1);
}

static u16 pgv;
static void FASTCALL ol_pg(u8 i, u16 pg)
{
    pgv = pg;
    BankCopy(&pgv, (void *)(0xA000 + 2 * i), 2, *(volatile u8 *)0, bPool + nPool - 1);
}
#endif

/*---------------------------------------------------------------
  a string (sb, n bytes; decrypted) to Veranda's set
 ---------------------------------------------------------------*/
static const u16 pdfdoc[31] = {        /* PDFDocEncoding's $80-$9E */
    0x2022, 0x2020, 0x2021, 0x2026, 0x2014, 0x2013, 0x0192, 0x2044, 0x2039, 0x203A, 0x2212, 0x2030,
    0x201E, 0x201C, 0x201D, 0x2018, 0x2019, 0x201A, 0x2122, 0xFB01, 0xFB02, 0x0141, 0x0152, 0x0160,
    0x0178, 0x017D, 0x0131, 0x0142, 0x0153, 0x0161, 0x017E
};

static u8 FASTCALL uch(u16 u)
{
    u8 r;
    if (u < 0x20)
        return ' ';
    if (u < 0x7F)
        return (u8)u;
    if (u == 0xA0)
        return ' ';
    r = cs_byte(u);
    return r >= 0xA0 ? r : cs_near(u);
}

/* the title's characters to ln + at (up to max of them) -> the end */
static u8 FASTCALL title(u8 n, u8 at, u8 max)
{
    u8 i = 0, c, k;
    u16 u;
    max += at;
    if (n >= 2 && sb[0] == 0xFE && sb[1] == 0xFF) {         /* UTF-16BE */
        for (i = 2; i + 1 < n && at < max; i += 2) {
            u = sb[i] << 8 | sb[i + 1];
            if (u >= 0xD800 && u < 0xE000) {
                if (u >= 0xDC00)
                    ln[at++] = '?';
                continue;
            }
            ln[at++] = uch(u);
        }
        return at;
    }
    if (n >= 3 && sb[0] == 0xEF && sb[1] == 0xBB && sb[2] == 0xBF)   /* UTF-8 (PDF 2.0) */
        for (i = 3; i < n && at < max;) {
            c = sb[i++];
            if (c < 0x80)
                u = c;
            else {
                k = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
                u = c & (0x3F >> k);
                for (; k && i < n; --k)
                    u = u << 6 | (sb[i++] & 0x3F);
                if (c >= 0xF0)
                    u = '?';
            }
            ln[at++] = uch(u);
        }
    else
        for (; i < n && at < max; ++i) {     /* PDFDocEncoding */
            c = sb[i];
            ln[at++] = c >= 0x80 && c < 0x9F ? uch(pdfdoc[c - 0x80]) : c == 0xA0 ? uch(0x20AC)
                     : uch(c);
        }
    return at;
}

/* the string at tsp (its tnum bytes) decrypted -> its length (through
   sbuf, in main RAM: crypt.c runs with its own bank mapped, not this
   one's) */
extern u8 sbuf[256];
static u8 strd(void)
{
    u8 n = (u8)tnum;
    if (!cstr)
        return n;
    kobj = cur_o;
    kgen = ogen;
    memcpy(sbuf, sb, n);
    cbuf = sbuf;
    cn = n;
    dbank = bOv11;
    n = door(c_str);
    memcpy(sb, sbuf, n);
    return n;
}

/* a name's hash (mh, and a second one, mh2: 32 bits in all) */
static u16 mh, mh2;
static u16 eh[OLMAX];                   /* (each item's name: its second hash) */
static const u8 *hs;                    /* (the name hashed last) */
static u8 hn;
static void FASTCALL hash(const u8 *s, u8 n)
{
    hs = s;
    hn = n;
    mh = 5381;
    mh2 = n;
    while (n--) {
        mh = (mh << 5) + mh + *s;
        mh2 = (mh2 << 3 | mh2 >> 13) ^ *s++;
    }
}

/*---------------------------------------------------------------
  the items
 ---------------------------------------------------------------*/
static u16 first, next, outl;
static u8 tn, dgot;                     /* the title's length; the item's page found */
static u8 ttl[160];                     /* (the second pass) its title */

/* the names wanted, by their first PL bytes (0 after a shorter one),
   sorted: a name tree's node whose /Limits hold none of them is not
   read further */
#define PL 8
static u8 wp[OLMAX][PL], nw;
static u8 lim[2][PL], nlim;

static void FASTCALL pfx(u8 *d, const u8 *s, u8 n)
{
    memset(d, 0, PL);
    memcpy(d, s, n < PL ? n : PL);
}

static void wput(void)
{
    static u8 k[PL];
    u8 i;
    pfx(k, hs, hn);
    for (i = nw; i && memcmp(wp[i - 1], k, PL) > 0; --i)
        ;
    memmove(wp[i + 1], wp[i], (nw - i) * PL);
    memcpy(wp[i], k, PL);
    ++nw;
}

/* one of them between lim[0] and lim[1] */
static u8 wanted(void)
{
    u8 lo = 0, hi = nw, m;
    while (lo < hi) {
        m = (lo + hi) >> 1;
        if (memcmp(wp[m], lim[0], PL) < 0)
            lo = m + 1;
        else
            hi = m;
    }
    return lo < nw && memcmp(wp[lo], lim[1], PL) <= 0;
}

/* a destination's value at depth d (the item's /Dest, its action's /D) */
static void FASTCALL dval(u8 e)
{
    if (dgot)
        return;
    dgot = 1;                           /* (an array's first element only) */
    if (wev == EV_REF) {
        ek[e] = warr ? K_PAGE : K_DEST;
        ev[e] = (u16)tnum;
    } else if (ttype == T_NUM && warr) {
        ek[e] = K_IDX;
        ev[e] = tnum < 0 ? 0 : (u16)tnum;
    } else if (ttype == T_NAME || ttype == T_STR) {
        if (ttype == T_NAME)
            hash((const u8 *)tname, strlen(tname));
        else
            hash(sb, strd());
        ek[e] = K_NAME;
        ev[e] = mh;
        eh[e] = mh2;
        wput();
    }
}

static u16 tref;                        /* the title: a string object */
static void ev_title(void)
{
    if (ttype == T_STR) {
        tn = strd();
        if (tn > sizeof ttl)
            tn = sizeof ttl;
        memcpy(ttl, sb, tn);
    }
}

static void ev_item(void)
{
    if (wdep == 1) {
        if (key(1, "Title")) {
            if (wev == EV_REF)
                tref = (u16)tnum;
            else
                ev_title();
        } else if (wev == EV_REF && key(1, "First"))
            first = (u16)tnum;
        else if (wev == EV_REF && key(1, "Next"))
            next = (u16)tnum;
        else if (key(1, "Dest"))
            dval(cur_e);
        else if (key(1, "A") && wev == EV_REF && !dgot) {
            ek[cur_e] = K_ACT;
            ev[cur_e] = (u16)tnum;
            dgot = 1;
        }
    } else if (wdep == 2 && key(1, "A") && key(2, "D"))
        dval(cur_e);
}

/* an object that is a destination (an array, a dictionary's /D) or an
   action (its /D) */
static void ev_dest(void)
{
    if (wdep == 0 || (wdep == 1 && key(1, "D")))
        dval(cur_e);
}

/* a /Names dictionary's /Dests (its keys at depth nb + 1): the name
   tree's root (first), or its /Kids put on the list */
static u8 nb;
static u16 nref;
static u16 nq[128];                     /* the name tree's nodes to read */
static u8 nqn;
static void ev_nd(void)
{
    if (wev != EV_REF || !key(nb + 1, "Dests"))
        return;
    if (wdep == nb + 1)
        first = (u16)tnum;
    else if (wdep == nb + 2 && key(nb + 2, "Kids") && nqn < 128)
        nq[nqn++] = (u16)tnum;
}

static void ev_cat(void)
{
    if (wdep == 1 && wev == EV_REF) {
        if (key(1, "Outlines"))
            outl = (u16)tnum;
        else if (key(1, "Dests"))
            next = (u16)tnum;           /* (PDF 1.1's dictionary) */
        else if (key(1, "Names"))
            nref = (u16)tnum;
    } else if (wdep >= 2 && key(1, "Names")) {
        nb = 1;
        ev_nd();
    }
}

static void ev_top(void)
{
    if (wdep == 1 && wev == EV_REF && key(1, "First"))
        first = (u16)tnum;
}

/* the outline's items in order: pass 0 their pages' kinds, pass 1 their
   lines */
static u16 stk[OLLEV + 1];
static void FASTCALL items(u8 pass)
{
    u16 o, guard = 0;
    u8 lev = 0, e = 0, at, k;
    static u8 num[6];
    first = 0;
    evh = ev_top;
    if (!scan(outl))
        return;
    o = first;
    while (o && e < OLMAX && ++guard < 1000) {
        if (!(guard & 15))
            busy();
        first = next = 0;
        tn = 0;
        tref = 0;
        dgot = 1;
        if (!pass) {
            ek[e] = K_NONE;
            dgot = 0;
        }
        cur_o = o;
        cur_e = e;
        evh = ev_item;
        if (!scan(o))
            break;
        if (pass) {                     /* its line */
            if (tref) {
                cur_o = tref;
                evh = ev_title;
                scan(tref);
            }
            k = lev < OLLEV ? lev : OLLEV - 1;
            memset(ln, ' ', 2 * k);
            memcpy(sb, ttl, tn);
            at = title(tn, 2 * k, 70 - 2 * k);
            if (ek[e] == K_IDX && ev[e] < npages) {
                ln[at++] = '\t';        /* (disp.c sets the number at the right) */
                o = ev[e] + 1;
                k = 6;
                do {
                    num[--k] = '0' + o % 10;
                    o /= 10;
                } while (o);
                memcpy(ln + at, num + k, 6 - k);
                at += 6 - k;
                ol_pg(e, ev[e]);
            } else
                ol_pg(e, 0xFFFF);
            ln[at++] = '\n';
            if (tlen + at > OLTEXT)
                break;
            ol_out(ln, at, tlen);
            tlen += at;
        }
        ++e;
        if (first && lev < 8) {         /* its children, then its next */
            stk[lev++] = next;
            o = first;
            continue;
        }
        o = next;
        while (!o && lev)
            o = stk[--lev];
    }
    nent = e;
}

/*---------------------------------------------------------------
  the pages
 ---------------------------------------------------------------*/
static u8 head[64], link[OLMAX];        /* the names wanted by their hash: entry + 1 */
static u8 nst;                          /* a name tree's /Names: 0 a key next, 1 its value, 2 in it */
static u8 mcur;                         /* the entry the key named (0xFF none) */

/* the entries named mh, mh2: mcur one of them (0xFF none) */
static void match(void)
{
    u8 i = head[mh & 63];
    mcur = 0xFF;
    while (i) {
        --i;
        if (ek[i] == K_NAME && ev[i] == mh && eh[i] == mh2) {
            mcur = i;
            return;
        }
        i = link[i];
    }
}

/* each of them given its value (a page or an object) */
static void FASTCALL setall(u8 kind, u16 v)
{
    u8 i = head[mh & 63];
    while (i) {
        --i;
        if (ek[i] == K_NAME && ev[i] == mh && eh[i] == mh2) {
            ek[i] = kind;
            ev[i] = v;
        }
        i = link[i];
    }
}

static void ev_names(void)
{
    if (!wdep)
        return;
    if (wdep == 1 && key(1, "Kids") && wev == EV_REF) {
        if (nqn < 128)
            nq[nqn++] = (u16)tnum;
        return;
    }
    if (wdep == 1 && key(1, "Limits") && ttype == T_STR && nlim < 2) {
        pfx(lim[nlim++], sb, strd());
        return;
    }
    if (key(1, "Names")) {             /* [key value key value ...]: a key at level 2 */
        if (wdep == 1 && wlvl == 2 && nst != 1 && ttype == T_STR) {
            hash(sb, strd());
            match();
            nst = 1;
            return;
        }
        nst = 2;
        if (mcur != 0xFF && wev == EV_REF) {    /* (the value's first reference) */
            setall(wlvl == 2 ? K_DEST : K_PAGE, (u16)tnum);
            mcur = 0xFF;
        }
    }
}

/* PDF 1.1's /Dests: each key a name (its first 15 characters), its
   value a destination */
static void ev_dests(void)
{
    if (wev != EV_REF || wdep < 1)
        return;
    hash((const u8 *)keys[1], strlen(keys[1]));
    setall(wdep == 1 && !warr ? K_DEST : K_PAGE, (u16)tnum);
}

static u16 last;                        /* (the page found last: the next search starts there) */
static void FASTCALL topage(u8 e)
{
    u16 k, n = npages;
    if (!n)
        return;
    k = last;
    do {
        if ((pl_get(pgl, k) & 0x7FFF) == ev[e]) {
            ek[e] = K_IDX;
            ev[e] = k;
            last = k;
            return;
        }
        if (++k == n)
            k = 0;
    } while (k != last);
    ek[e] = K_NONE;
}

static void pages(void)
{
    u8 e, any = 0, k;
    u16 o, names, dests, guard;
    for (e = 0; e < nent; ++e)          /* actions: their /D */
        if (ek[e] == K_ACT) {
            o = ev[e];
            ek[e] = K_NONE;
            dgot = 0;
            cur_e = e;
            cur_o = o;
            evh = ev_dest;
            scan(o);
        }
    memset(head, 0, sizeof head);
    for (e = 0; e < nent; ++e)          /* the names wanted */
        if (ek[e] == K_NAME) {
            link[e] = head[ev[e] & 63];
            head[ev[e] & 63] = e + 1;
            any = 1;
        }
    if (any) {
        first = next = nref = 0;
        nqn = 0;
        evh = ev_cat;
        scan(root);
        dests = next;
        if (nref) {
            nb = 0;
            evh = ev_nd;
            scan(nref);
        }
        names = first;
        if (dests) {
            evh = ev_dests;
            scan(dests);
        }
        if (names && nqn < 128)
            nq[nqn++] = names;
        for (guard = 0; nqn && guard < 800; ++guard) {
            o = nq[--nqn];
            busy();
            nst = 0;
            nlim = 0;
            mcur = 0xFF;
            cur_o = o;
            k = nqn;
            evh = ev_names;
            scan(o);
            if (nlim == 2 && !wanted())
                nqn = k;                /* (its kids: none of the names wanted) */
        }
    }
    for (e = 0; e < nent; ++e) {        /* objects that are destinations */
        if (ek[e] == K_DEST) {
            o = ev[e];
            ek[e] = K_NONE;
            dgot = 0;
            cur_e = e;
            cur_o = o;
            evh = ev_dest;
            scan(o);
        }
        if (ek[e] == K_PAGE)
            topage(e);
        else if (ek[e] != K_IDX)
            ek[e] = K_NONE;
    }
}

/* the contents: their number (0: none); the lines' bytes in tlen */
u16 ol_len = 0;                         /* (main RAM: with a value) */
u8 ol_build(void)
{
    nent = nw = 0;
    tlen = 0;
    last = 0;
    outl = 0;
    tsp = sb;
    tsmax = sizeof sb - 1;
    evh = ev_cat;
    first = next = 0;
    if (scan(root) && outl) {
        items(0);
        pages();
        items(1);
    }
    tsp = (u8 *)tname;
    tsmax = 31;
    ol_len = tlen;
    return nent;
}
