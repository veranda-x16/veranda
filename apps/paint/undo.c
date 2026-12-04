/* Paint: Undo and Redo (overlay 5; DECISIONS V523). The picture is on
   the screens (the back screen holds it whole, V20). A change keeps what
   it draws over, before it draws, in a record: whole card rows (8 rows of
   74 bytes from the back screen and their 74 colours: a unit of 666
   bytes), each once, in a ring of RAM banks. paint.c says where: u_new at
   a change's start (a shape's box at its release, the whole area for the
   fill, Clear, Invert, the text's rows ...). A stroke (the pencil, the
   eraser, the brush, the spray) draws on the foreground only while the
   button is down (u_open: its record), its colours kept as colour() sets
   them (u_col: the colour map has no second copy); at the release its
   rows are kept from the back screen, as they were, and copied there from
   the foreground (u_pix). So a stroke costs nothing more while it is
   drawn but its colours. Undo exchanges the last record's card rows with
   the screens' (both screens and the colour map), so the record then
   holds the change for Redo; a new change drops the records undone. The
   oldest records are dropped when the ring is full (16 at most); a change
   bigger than the whole ring is not kept (nor anything before it). The
   ring takes what the switcher says is free less the paste's 6 banks and
   4 more, up to 16 (3 at least; the whole area, 58 card rows, needs 5);
   with less there is no undo (Edit shows Undo without levels and it does
   nothing). The ring is counted in pages of 256 bytes (a record starts on
   one): no long arithmetic. The screens and the colour map are read
   through VERA's port as tools.c's fill does (a kernel call a row or a
   card took too long); this code maps no bank itself: BankCopy does.
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <vr.h>
#include <string.h>
#include "paint.h"
#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVL5RO")
#pragma data-name ("OVL5DATA")
#pragma bss-name ("OVL5BSS")

#define HMAX    16
#define HWANT   16
#define HMIN    3
#define PIX     (8 * CBYTES)            /* a unit: the card row's 8 rows (592 bytes), */
#define UNIT    (PIX + CBYTES)          /* then its 74 colours: 666 bytes */

struct rec {
    unsigned int at;                    /* its first page */
    unsigned char n;                    /* card rows kept */
    unsigned char row[MH];              /* which, in the order kept */
};

static struct rec rec[HMAX];
static char hlog[] = "PAINT HISTORY 00 BANKS";
static unsigned char hb0, hnb, cnt, cur, open;
static unsigned int rp, used, head;     /* pages: the ring's, those in records, the next free */
static unsigned char cb;                /* the ring's cursor: its bank (from hb0) and offset */
static unsigned int co;
static unsigned char unit[MH];          /* the open record: each card row's unit (255: none) */
static unsigned char kpix[MH];          /* and whether its rows are kept (its colours always are) */
static struct rec *q;

#define VERA_ADDR_L (*(volatile unsigned char *)0x9F20)
#define VERA_ADDR_M (*(volatile unsigned char *)0x9F21)
#define VERA_ADDR_H (*(volatile unsigned char *)0x9F22)
#define VERA_DATA0  (*(volatile unsigned char *)0x9F23)
#define VERA_CTRL   (*(volatile unsigned char *)0x9F25)
#define BACK    0x9600                  /* the back screen (640 x 480, 80 bytes a row; the
                                           foreground at 0) */
#define MAP     0xAC00                  /* the colour map, $1AC00: 128 x 64 entries of 2 bytes
                                           (kernel/s/tiles.s) */
#define SHADOW  160                     /* a covered card's own attribute: byte 160 + x of its row */

/* uvera.s: n bytes of port 0 to vptr (it moves past them); to port 1 */
extern unsigned char *vptr;
void __fastcall__ vread(unsigned char n);
void __fastcall__ vcopy(unsigned char n);

/* VERA's port p (0, 1) at a, h its bit 16, stepping 1 */
static void port(unsigned char p, unsigned int a, unsigned char h)
{
    VERA_CTRL = p;
    VERA_ADDR_L = a;
    VERA_ADDR_M = a >> 8;
    VERA_ADDR_H = 0x10 | h;
}

/* screen row y's drawing area on the back screen (fore: the foreground) */
static void rowport(unsigned char p, unsigned int y, unsigned char fore)
{
    unsigned int a = y * 80 + CCARD;
    if (fore)
        port(p, a, 0);
    else {
        a += BACK;
        port(p, a, a < BACK);           /* (rows from 340 in VRAM bank 1; 339 crosses it) */
    }
}

/* card row c's 8 rows from the back screen to p */
static void getpix(unsigned char c, unsigned char *p)
{
    unsigned char r;
    vptr = p;
    for (r = 0; r < 8; ++r) {
        rowport(0, CY + c * 8 + r, 0);
        vread(CBYTES);
    }
}

/* card row c's colours from the colour map to s (kernel/s/tiles.s's
   TileGet: an entry is the tile and its attribute, palette row << 4; a
   covered card's own attribute is its shadow byte; colour c is tile c of
   row 0, a card of the program's own tiles 0) */
#define ENT     (packed + 700)          /* (getcol's entries: packed's room past a unit) */
static void getcol(unsigned char c, unsigned char *s)
{
    unsigned char i, t, at, *e = ENT;
    vptr = s;
    port(0, MAP + (MROW + c) * 256 + SHADOW + MCARD, 1);
    vread(MW);
    vptr = e;
    port(0, MAP + (MROW + c) * 256 + MCARD * 2, 1);
    vread(2 * MW);
    for (i = 0; i < MW; ++i, e += 2) {
        t = e[0];
        at = s[i] ? s[i] : e[1];
        s[i] = at & 0xF0 || t > 15 ? 0 : t;
    }
}

/* card row c from a unit at p on both screens and in the colour map */
static void put(unsigned char c, unsigned char *p)
{
    unsigned char r, x, n, k, *s = p + PIX;
    dispBufferOn = BOTH;
    for (r = 0; r < 8; ++r, p += CBYTES)
        WriteRow(p, CCARD, CBYTES, CY + c * 8 + r);
    for (x = 0; x < MW; x += n) {       /* runs of a colour */
        k = s[x];
        for (n = 1; x + n < MW && s[x + n] == k; ++n)
            ;
        ColorRect(MCARD + x, n, MROW + c, 1, k);
    }
}

/* k bytes at the cursor (it moves past them, round the ring) to (toring)
   or from main RAM m */
static void rcopy(unsigned char *m, unsigned int k, unsigned char toring)
{
    unsigned int c;
    void *ra;
    while (k) {
        c = 0x2000 - co;
        if (c > k)
            c = k;
        ra = (void *)(0xA000 + co);
        if (toring)
            BankCopy(m, ra, c, 0, hb0 + cb);
        else
            BankCopy(ra, m, c, hb0 + cb, 0);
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

/* the cursor at byte o of unit u of record q */
static void at(unsigned char u, unsigned int o)
{
    unsigned int p;
    o += u * UNIT;
    p = q->at + (o >> 8);
    if (p >= rp)
        p -= rp;
    cb = p >> 5;
    co = ((p & 31) << 8) + (o & 255);
}

/* pages of n units */
static unsigned int pages(unsigned char n)
{
    return (n * UNIT + 255u) >> 8;
}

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

/* the Edit menu's items: "Undo (3 left)\tCtrl Z", "Redo\tCtrl Y" */
void u_text(void)
{
    text(utext, "Undo\tCtrl Z", cur);
    text(rtext, "Redo\tCtrl Y", cnt - cur);
}

void u_init(void)
{
    unsigned char room = vr_room(), w;
    w = room == 0xFF ? HWANT : room > HMIN + 10 ? room - 10 : 0;
    if (w > HWANT)
        w = HWANT;
    for (; w >= HMIN; --w)
        if ((hb0 = BankAlloc(w)) != 0) {
            hnb = w;
            rp = w << 5;
            break;
        }
    hlog[14] = '0' + hnb / 10;
    hlog[15] = '0' + hnb % 10;
    LogText(hlog);                      /* (the gate reads it) */
}

/* the history forgotten (the start, New, Open) */
void u_reset(void)
{
    cnt = cur = open = 0;
    used = head = 0;
    u_text();
}

/* a new record, open, empty (the records undone go) */
void u_open(void)
{
    open = 0;
    if (!hnb)
        return;
    while (cnt > cur) {
        --cnt;
        used -= pages(rec[cnt].n);
        head = rec[cnt].at;
    }
    if (cnt == HMAX) {                  /* (the oldest dropped) */
        used -= pages(rec[0].n);
        memmove(rec, rec + 1, sizeof(struct rec) * (HMAX - 1));
        --cnt;
    }
    q = &rec[cnt++];
    q->at = head;
    q->n = 0;
    cur = cnt;
    open = 1;
    memset(unit, 255, MH);
    u_text();
}

/* card row c's unit in the open record, made (its colours kept) if it has
   none: its number, 255 when the ring has no room (nothing kept then) */
static unsigned char unitof(unsigned char c)
{
    unsigned int need;
    q = &rec[cnt - 1];
    if (unit[c] != 255)
        return unit[c];
    need = pages(q->n + 1) - pages(q->n);
    while (rp - used < need && cnt > 1) {       /* room: the oldest records dropped */
        used -= pages(rec[0].n);
        memmove(rec, rec + 1, sizeof(struct rec) * (HMAX - 1));
        --cnt;
        --cur;
        q = &rec[cnt - 1];
    }
    if (rp - used < need) {             /* (bigger than the ring: nothing kept) */
        cnt = cur = 0;
        used = head = 0;
        open = 0;
        u_text();
        return 255;
    }
    getcol(c, band);
    at(q->n, PIX);
    rcopy(band, CBYTES, 1);
    kpix[q->n] = 0;
    q->row[q->n] = c;
    used += need;
    head = q->at + pages(q->n + 1);
    if (head >= rp)
        head -= rp;
    unit[c] = q->n;
    return q->n++;
}

/* card row c's rows kept from the back screen (once) */
static unsigned char pix(unsigned char c)
{
    unsigned char u = unitof(c);
    if (u == 255)
        return 0;
    if (!kpix[u]) {
        getpix(c, band);
        at(u, 0);
        rcopy(band, PIX, 1);
        kpix[u] = 1;
    }
    return 1;
}

/* screen rows t .. b (clipped) to card rows c, c1: 0 if none */
static unsigned char c0_, c1_;
static unsigned char span(int t, int b)
{
    if (t < CY)
        t = CY;
    if (b > CB)
        b = CB;
    c0_ = (t - CY) >> 3;
    c1_ = (b - CY) >> 3;
    return open && t <= b;
}

/* the screen rows t .. b kept in the open record (rows and colours) */
void __fastcall__ u_cap(int t, int b)
{
    if (span(t, b))
        for (; c0_ <= c1_; ++c0_)
            if (!pix(c0_))
                return;
    u_text();
}

/* a change starts: a new record, the screen rows t .. b kept */
void __fastcall__ u_new(int t, int b)
{
    u_open();
    u_cap(t, b);
}

/* (a stroke) the colours of the screen's card rows c .. c1, about to be
   set, kept in the open record */
void __fastcall__ u_col(unsigned char c, unsigned char c1)
{
    if (!open)
        return;
    for (c -= MROW, c1 -= MROW; c <= c1 && c < MH; ++c)
        if (unitof(c) == 255)
            return;
}

/* (a stroke's release) screen rows t .. b, and the card rows whose
   colours it kept: their rows kept from the back screen (as they were
   before it), then copied there from the foreground (where it drew) */
void __fastcall__ u_pix(int t, int b)
{
    unsigned char u;
    unsigned int y;
    if (span(t, b)) {
        for (; c0_ <= c1_; ++c0_)
            if (!pix(c0_))
                break;
        for (u = 0; open && u < q->n; ++u)
            pix(q->row[u]);
    }
    if (t < CY)
        t = CY;
    if (b > CB)
        b = CB;
    for (y = t; (int)y <= b; ++y) {     /* the foreground's rows to the back screen */
        rowport(0, y, 1);
        rowport(1, y, 0);
        vcopy(CBYTES);
    }
    VERA_CTRL = 0;
    u_text();
}

/* record q's card rows exchanged with the screens' (through band and
   packed) */
static void xchg(void)
{
    unsigned char u;
    for (u = 0; u < q->n; ++u) {
        getpix(q->row[u], band);
        getcol(q->row[u], band + PIX);
        at(u, 0);
        rcopy(packed, UNIT, 0);
        put(q->row[u], packed);
        at(u, 0);
        rcopy(band, UNIT, 1);
    }
}

/* 1: undone (redone) */
unsigned char u_undo(void)
{
    open = 0;
    if (!cur)
        return 0;
    q = &rec[--cur];
    xchg();
    u_text();
    return 1;
}

unsigned char u_redo(void)
{
    open = 0;
    if (cur == cnt)
        return 0;
    q = &rec[cur++];
    xchg();
    u_text();
    return 1;
}
