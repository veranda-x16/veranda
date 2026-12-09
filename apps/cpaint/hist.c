/* Colour Paint: undo's history (overlay 7; DECISIONS V523). Undo's copy
   (10 banks, cpaint.c's keep_box, keep_lazy) holds the bytes the last
   change is about to change, as before; when the next change starts, or
   Undo is chosen, that record (only what its change touched: the change's
   box within undo's box, or a stroke's rows within the columns it
   changed) moves into a ring of RAM
   banks of its own. Undo and Redo exchange a record's bytes with the
   picture's, so a record undone holds the change again for Redo; a new
   change drops the records undone. The oldest records are dropped when
   the ring is full (16 at most). The ring takes what the switcher says is
   free less 2 banks (the clipboard's), up to 20 (4 at least); with none, Undo exchanges
   undo's copy (one level, as before V523). The ring is counted in pages
   of 256 bytes (a record starts on one): no long arithmetic. This code
   maps no bank itself: BankCopy does.
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "cpaint.h"
#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVL7RO")
#pragma data-name ("OVL7DATA")
#pragma bss-name ("OVL7BSS")

#define HMAX    16
#define HWANT   20
#define HMIN    4

struct rec {
    unsigned int at, len;       /* pages */
    int l, t, r, b;
    unsigned char lazy;
    unsigned char saved[30];    /* (a stroke's rows: usaved's bits) */
};

static struct rec rec[HMAX], nr;
static char hlog[] = "CPAINT HISTORY 00 BANKS";
static unsigned char hb0, hnb, cnt, cur;
static unsigned int rp, used, head;     /* pages: the ring's, those in records, the next free */
static int xl, xt, xr, xb;      /* the pending change's extent (h_changed) */
static struct rec *q;
static unsigned int n, x;
static unsigned char y, pb, last;
static unsigned int pa;
static unsigned char cb;        /* the ring's cursor: its bank (from hb0) and offset */
static unsigned int co;

static void noext(void)
{
    xl = xt = 32767;
    xr = xb = -1;
}

void h_init(void)
{
    unsigned char room = vr_room(), w;
    w = room == 0xFF ? HWANT : room > HMIN + 2 ? room - 2 : 0;
    if (w > HWANT)
        w = HWANT;
    for (; w >= HMIN; --w)
        if ((hb0 = BankAlloc(w)) != 0) {
            hnb = w;
            rp = w << 5;
            break;
        }
    noext();
    hlog[15] = '0' + hnb / 10;
    hlog[16] = '0' + hnb % 10;
    LogText(hlog);                      /* (the gate reads it) */
}

/* k bytes at the cursor (it moves past them, round the ring) to (toring)
   or from main RAM or a bank's address m (mb its bank; 0: main RAM) */
static void rcopy(unsigned int m, unsigned char mb, unsigned int k, unsigned char toring)
{
    unsigned int c;
    void *ra;
    while (k) {
        c = 0x2000 - co;
        if (c > k)
            c = k;
        ra = (void *)(0xA000 + co);
        if (toring)
            BankCopy((void *)m, ra, c, mb, hb0 + cb);
        else
            BankCopy(ra, (void *)m, c, hb0 + cb, mb);
        co += c;
        if (co == 0x2000) {
            co = 0;
            if (++cb == hnb)
                cb = 0;
        }
        m += c;
        k -= c;
    }
}

/* row y's bytes from x: pb, pa in the picture (base pbank) or undo's copy */
static void rowat(unsigned char base)
{
    pb = base + rowbank[y];
    pa = (rowhi[y] << 8 | rowlo[y]) + x;
}

/* the record q's rows, one by one (y from its top: span): y, x, n; 0 when
   done */
static void span(void)
{
    y = q->t;
    last = q->b;
}

static unsigned char next(void)
{
    x = q->l;
    n = q->r - q->l + 1;
    if (q->lazy) {
        while (y <= last && !(q->saved[y >> 3] & (1 << (y & 7))))
            ++y;
    }
    return y <= last;
}

/* the pending change (undo's copy) into the ring; nothing pending after */
void h_push(void)
{
    unsigned int len;
    unsigned char rem;
    if (!hnb || ul > ur)
        goto done;
    while (cnt > cur) {                 /* a new change: the records undone go */
        --cnt;
        used -= rec[cnt].len;
        head = rec[cnt].at;
    }
    if (xr < 0)                         /* (nothing changed) */
        goto done;
    q = &nr;
    q->lazy = ulazy;
    q->l = ul > xl ? ul : xl;
    q->r = ur < xr ? ur : xr;
    q->t = ut > xt ? ut : xt;
    q->b = ub < xb ? ub : xb;
    if (q->l > q->r || q->t > q->b)
        goto done;
    if (ulazy)                          /* (a stroke's rows: the columns it changed) */
        memcpy(q->saved, usaved, 30);
    len = 0;                            /* pages */
    rem = 0;
    span();
    while (next()) {
        len += n >> 8;
        if ((unsigned char)n > (unsigned char)~rem)
            ++len;
        rem += (unsigned char)n;
        ++y;
    }
    if (rem)
        ++len;
    if (!len)
        goto done;
    if (len > rp) {                     /* (bigger than the ring: none kept) */
        cnt = cur = 0;
        used = head = 0;
        goto done;
    }
    while (cnt && (cnt == HMAX || rp - used < len)) {
        used -= rec[0].len;             /* the oldest dropped */
        memmove(rec, rec + 1, sizeof(struct rec) * (HMAX - 1));
        --cnt;
    }
    q->at = head;
    q->len = len;
    cb = head >> 5;
    co = (head & 31) << 8;
    span();
    while (next()) {
        rowat(ubank);
        rcopy(pa, pb, n, 1);
        ++y;
    }
    head += len;
    if (head >= rp)
        head -= rp;
    used += len;
    memcpy(&rec[cnt], q, sizeof(struct rec));
    cur = ++cnt;
done:
    ul = 1;
    ur = 0;
    noext();
}

/* record q's bytes exchanged with the picture's (through rowbuf); its box
   to dl .. db */
static void xchg(void)
{
    unsigned char kb;
    unsigned int ko;
    cb = q->at >> 5;
    co = (q->at & 31) << 8;
    dl = q->l;
    dr = q->r;
    dt = 32767;
    db = -1;
    span();
    while (next()) {
        if (y < dt)
            dt = y;
        db = y;
        rowat(pbank);
        kb = cb;
        ko = co;
        rcopy((unsigned int)rowbuf, 0, n, 0);   /* the record to rowbuf */
        cb = kb;
        co = ko;
        rcopy(pa, pb, n, 1);                    /* the picture to the record */
        BankCopy(rowbuf, (void *)pa, n, 0, pb); /* rowbuf to the picture */
        ++y;
    }
}

/* 2: no history (Undo exchanges undo's copy, as before); 1: done; 0: none */
unsigned char h_undo(void)
{
    if (!hnb)
        return 2;
    h_push();
    if (!cur)
        return 0;
    q = &rec[--cur];
    xchg();
    return 1;
}

unsigned char h_redo(void)
{
    if (!hnb || ul <= ur || cur == cnt)
        return 0;
    q = &rec[cur++];
    xchg();
    return 1;
}

/* forget everything (New, Open) */
void h_clear(void)
{
    cnt = cur = 0;
    used = head = 0;
    ul = 1;
    ur = 0;
    noext();
}

/* the menu's texts: "Undo (3 left)\tCtrl Z", "Undo\tCtrl Z" */
static void text(char *t, const char *w, unsigned char k)
{
    memcpy(t, w, 4);
    t += 4;
    if (k) {
        *t++ = ' ';
        *t++ = '(';
        if (k >= 10)
            *t++ = '0' + k / 10;
        *t++ = '0' + k % 10;
        memcpy(t, " left)", 6);
        t += 6;
    }
    memcpy(t, w + 4, 8);
}

void h_text(void)
{
    text(utext, "Undo\tCtrl Z", hnb ? cur + (ul <= ur) : 0);
    text(rtext, "Redo\tCtrl Y", hnb && ul > ur ? cnt - cur : 0);
}

/* a change shown (cpaint.c's change_show): its box into the pending
   change's extent; the menu's texts */
void h_changed(void)
{
    if (dr >= 0) {
        if (dl < xl) xl = dl;
        if (dt < xt) xt = dt;
        if (dr > xr) xr = dr;
        if (db > xb) xb = db;
    }
    h_text();
}

unsigned char h_banks(void)
{
    return hnb;
}
