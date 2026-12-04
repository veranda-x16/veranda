/* Veranda Web: the pages of ours and the cache (overlay 8, with lay.c;
   DECISIONS V373, V376).

   The cache of the last 2 pages (V373): a page left is copied whole (its
   stream, rows, links, addresses, title, status) into 2 banks of its own
   when it fits in them (13.5 KB with the header; the slots' last 1.5 KB
   are marks.c's bookmarks), and Back or Forward to it copies it back: no
   request.

   Veranda Web's start page, Settings and the size warning are HTML read
   by the same reader as the web's (veranda:help, veranda:Settings; the
   warning shown at the address that was too long). Settings is a form
   sent to veranda:Settings?ff=..&se=..&lim=..&as=..: FrogFind over http
   or https, the search field's site (FrogFind or wiby.me), the size the
   warning starts at (0 never), the sites always simplified; they are
   kept in WEB.SET in the system's folder (/VERANDA/.SYSTEM), a line each
   (frogfind=, search=, limit=, always=: nav.c's).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vr.h>
#include "web.h"
#pragma code-name ("OVERLAY8")
#pragma rodata-name ("OVL8RO")
#pragma bss-name ("OVL8BSS")
#pragma data-name ("OVL8DATA")

static void __fastcall__ feed(const char *s)
{
    unsigned int n, i, k;
    for (n = strlen(s), i = 0; i < n; i += k) {
        k = n - i > 100 ? 100 : n - i;
        memcpy(ln, s + i, k);           /* (main RAM: html.c reads it from its bank) */
        html_feed(ln, k);
    }
}

static void page_start(void)
{
    doc_clear();
    lay_start();
    h_cs = CS_W1252;
    h_csfixed = 1;
    h_plain = 0;
    html_start();
}

static void page_end(void)
{
    html_end();
    doc_done = 1;
    lay_run();
    nav(NV_FIELDS);
}

/* (V464) the help: /VERANDA/HELP/WEB.HTM (the package's apps/web/help.htm),
   read by the same reader; Veranda Web's start page and veranda:Help (F1) */
static const char hname[] = VR_HELPPATH "WEB.HTM";
static const char nohelp[] = "<title>Veranda Web</title><p>No /VERANDA/HELP/WEB.HTM on the card.";

static void help(void)
{
    unsigned char h;
    unsigned int n;
    page_start();
    strcpy(line, hname);
    h = FOpen(line, 'r');
    if (h >= 2 && h <= 4) {
        while ((n = FRead(h, ln, 200)) != 0)
            html_feed(ln, n);
        FClose(h);
    } else
        feed(nohelp);
    page_end();
}

static const char sets1[] =
    "<title>Settings</title><h1>Settings</h1><form action=\"veranda:Settings\">"
    "<p><b>FrogFind</b> (Home, the search field, Open simplified):<br><input type=radio name=ff value=0";
static const char sets2[] = "> over http (faster) <input type=radio name=ff value=1";
static const char sets3[] = "> over https</p><p><b>The search field</b> searches with:<br><input type=radio name=se value=0";
static const char sets4[] = "> FrogFind <input type=radio name=se value=1";
static const char sets5[] = "> wiby.me</p><p><b>Ask first</b> before a page of more than <input name=lim size=6 value=\"";
static const char sets6[] = "\"> KB (0: never).</p><p><b>Always simplified</b> through FrogFind's reader:<br>"
    "<input name=as size=40 value=\"";
/* (V412) the rest, the modem's pictures and Save: nav.c's NV_SETEND (this overlay's room) */

static void __fastcall__ chk(unsigned char on)
{
    if (on)
        feed(" checked");
}

static void settings(void)
{
    unsigned char s = !strncmp(ffbase, "https", 5);
    page_start();
    feed(sets1);
    chk(!s);
    feed(sets2);
    chk(s);
    feed(sets3);
    chk(!set_wiby);
    feed(sets4);
    chk(set_wiby);
    feed(sets5);
    unum(line, set_limit);
    feed(line);
    feed(sets6);
    nav(NV_ALWCOPY);
    feed(line);
    nv_a = 0;
    nav(NV_SETEND);
    feed(line);
    nv_a = 1;
    nav(NV_SETEND);
    feed(line);
    page_end();
}

/* the size warning: hurl's page is hlen bytes */
static void warn(void)
{
    char *p;
    unsigned int s;
    page_start();
    strcpy(line, "<title>A long page</title><h1>This page is ");
    p = unum(line + strlen(line), (hlen + 1023) >> 10);
    strcpy(p, " KB</h1><p>At about 4 KB a second it takes about ");
    s = hlen / 4096;                    /* (its seconds at 4 KB a second) */
    if (s < 90) {
        p = unum(p + strlen(p), s ? s : 1);
        strcpy(p, s > 1 ? " seconds" : " second");
    } else {
        p = unum(p + strlen(p), (s + 30) / 60);
        strcpy(p, " minutes");
    }
    feed(line);
    feed(" to come.</p><ul><li><a href=\"");
    if (nav(NV_SIMPLE)) {
        feed(hurl);
        feed("\">Open it simplified</a> through FrogFind's reader</li><li><a href=\"");
    }
    feed("veranda:anyway\">Open it anyway</a></li></ul><p><small>Settings sets the size (now ");
    unum(line, set_limit);
    feed(line);
    feed(" KB).</small></p>");
    page_end();
    strcpy(hurl, cur);
    doc_full = 1;                       /* (never into the cache: it is not the page at cur) */
}

static unsigned char local(void)
{
    char *p = hurl + 8;
    if (!strcmp(p, "anyway"))
        return 2;
    if (!strncmp(p, "Settings", 8)) {
        if (p[8] == '?') {
            nv_a = (unsigned int)(p + 9);
            nav(NV_APPLY);
            p[8] = 0;
        }
        settings();
    }
    else if ((p[0] | 32) == 'h' && !strcmp(p + 1, "elp"))
        help();
    else
        return 0;
    return 1;
}


/*---------------------------------------------------------------- the cache (V373) */
#define CSLOT   16384u
#define CHEAD   1280u                   /* the header, the address (at 256), then the page */
#define CMARKS  1536u                   /* (the slot's last bytes: marks.c's bookmarks) */
struct chd {
    unsigned char used;
    unsigned int len, rows, tot, links, heap, status, age;
    unsigned long base;
    unsigned char cs, full, forms;
    char title[TITLEMAX];
    char msg[96];
};
static struct chd hd;
static unsigned int age;

/* n bytes from bank sb's offset so to bank db's offset dO (doc_bank's,
   offsets past 8 KB in the banks after) */
static void __fastcall__ bcp(unsigned char sb, unsigned int so, unsigned char db, unsigned int dO, unsigned int n)
{
    unsigned int k;
    sb += so >> 13;
    so &= 0x1FFF;
    db += dO >> 13;
    dO &= 0x1FFF;
    while (n) {
        k = 0x2000 - so;
        if (0x2000 - dO < k)
            k = 0x2000 - dO;
        if (n < k)
            k = n;
        BankCopy((void *)(0xA000 + so), (void *)(0xA000 + dO), k, doc_bank + sb, doc_bank + db);
        so += k;
        dO += k;
        n -= k;
        if (so == 0x2000) {
            so = 0;
            ++sb;
        }
        if (dO == 0x2000) {
            dO = 0;
            ++db;
        }
    }
}

#define B_ROWS  DOCBANKS
#define B_LINKS (B_ROWS + ROWBANKS)
#define B_HEAP  (B_LINKS + LINKBANKS)

static void __fastcall__ head_get(unsigned char s)
{
    BankCopy((void *)0xA000, &hd, sizeof hd, doc_bank + CACHEB + 2 * s, bOv8);
}

/* slot s's address into rel */
static void __fastcall__ url_get(unsigned char s)
{
    BankCopy((void *)0xA100, rel, URLMAX, doc_bank + CACHEB + 2 * s, 0);
}

static void cstore(void)
{
    unsigned char s, b;
    unsigned int o, n;
    if (strncmp(cur, "http", 4) || !doc_done || doc_full || heap_len >= HEAPSIZE || fbusy)
        return;
    n = doc_len + doc_rows * sizeof(struct row) + doc_links * 4 + (unsigned int)heap_len;
    if (doc_len > CSLOT || n > CSLOT - CHEAD - CMARKS)
        return;
    for (b = 0xFF, s = 0; s < 2; ++s) { /* the slot with this address, else an unused one, else the older */
        head_get(s);
        if (hd.used) {
            url_get(s);
            if (!strcmp(rel, cur))
                b = s;
        }
    }
    if (b == 0xFF) {
        head_get(0);
        if (!hd.used)
            b = 0;
        else {
            o = hd.age;
            head_get(1);
            b = !hd.used || hd.age < o;
        }
    }
    b = CACHEB + 2 * b;
    hd.used = 1;
    hd.len = doc_len;
    hd.rows = doc_rows;
    hd.tot = doc_tot;
    hd.links = doc_links;
    hd.heap = (unsigned int)heap_len;
    hd.base = h_base;
    hd.cs = h_cs;
    hd.full = doc_full;
    hd.forms = doc_forms;
    hd.status = hstatus;
    hd.age = ++age;
    memcpy(hd.title, title, TITLEMAX);
    memcpy(hd.msg, msg, sizeof hd.msg);
    BankCopy(&hd, (void *)0xA000, sizeof hd, bOv8, doc_bank + b);
    BankCopy(cur, (void *)0xA100, URLMAX, 0, doc_bank + b);
    o = CHEAD;
    bcp(0, 0, b, o, doc_len);
    o += doc_len;
    bcp(B_ROWS, 0, b, o, n = doc_rows * sizeof(struct row));
    o += n;
    bcp(B_LINKS, 0, b, o, n = doc_links * 4);
    o += n;
    bcp(B_HEAP, 0, b, o, (unsigned int)heap_len);
}

static unsigned char cload(void)
{
    unsigned char s, b;
    unsigned int o, n;
    for (s = 0; s < 2; ++s) {
        head_get(s);
        if (!hd.used)
            continue;
        url_get(s);
        if (!strcmp(rel, hurl))
            break;
    }
    if (s == 2)
        return 0;
    b = CACHEB + 2 * s;
    doc_clear();
    lay_start();
    o = CHEAD;
    bcp(b, o, 0, 0, hd.len);
    o += hd.len;
    bcp(b, o, B_ROWS, 0, n = hd.rows * sizeof(struct row));
    o += n;
    bcp(b, o, B_LINKS, 0, n = hd.links * 4);
    o += n;
    bcp(b, o, B_HEAP, 0, hd.heap);
    doc_len = hd.len;
    doc_rows = hd.rows;
    doc_tot = hd.tot;
    doc_links = hd.links;
    heap_len = hd.heap;
    h_base = hd.base;
    h_cs = hd.cs;
    doc_full = hd.full;
    doc_forms = hd.forms;
    doc_done = 1;
    lay_end = doc_len;
    hstatus = hd.status;
    memcpy(title, hd.title, TITLEMAX);
    memcpy(msg, hd.msg, sizeof hd.msg);
    strcpy(cur, hurl);
    nav(NV_FIELDS);
    return 1;
}



/*---------------------------------------------------------------- the door */
unsigned char __fastcall__ og_o(unsigned char op)
{
    switch (op) {
    case OG_START:
        help();
        break;
    case OG_LOCAL:
        return local();
    case OG_CSTORE:
        cstore();
        break;
    case OG_CLOAD:
        return cload();
    case OG_WARN:
        warn();
        break;
    }
    return 0;
}
