/* Veranda Web: the page in RAM banks (main RAM; DECISIONS V341).

   doc_bank and the ALLBANKS after it:
     0-7    the stream (html.c's: blocks, styles, links, text), 64,000
            bytes at most
     8-10   the rows (lay.c's: 12 bytes a row, 2,048 rows)
     11     the links: 4 bytes each (the address's place in the heap, 3
            bytes; its kind, 0 a link, 1 a picture), 2,048; which were
            visited: a bit each in main RAM (vbits)
     12-15  the heap: the addresses, each its length (2 bytes) and its
            bytes, 32 KB; past it the spill file, WEB.URL in the system's
            data folder (/VERANDA/.SYSTEM), the same way, its offsets
            from HEAPSIZE on (FrogNews' 159 links take 47 KB, up to 695
            bytes each)
     16-17  the history: 7 entries a bank of 1,152 bytes (the address,
            the title, the row shown)
     18     CRC-32's table (crc32.s, crcbank)
   Whatever bank is mapped when these are called is mapped again after
   (html.c in overlay 2 calls doc_put, heap_add and link_add).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrpath.h>
#include "web.h"

#define B_ROWS  (DOCBANKS)
#define B_LINKS (B_ROWS + ROWBANKS)
#define B_HEAP  (B_LINKS + LINKBANKS)

unsigned char doc_bank;
unsigned int doc_len, doc_rows, doc_links, doc_tot;
unsigned char doc_full, doc_done, doc_forms;
unsigned long heap_len;
unsigned char heap_bad;

unsigned char nfld;
struct fld FL;
extern unsigned char crcbank;
static unsigned char sph;               /* the spill file's handle, 0 closed */
static unsigned long spn;               /* its bytes */
static const char spname[] = "WEB.URL";

/* bytes between main RAM and the banks from bank b's offset o on (a
   bank's end crossed): to (1) or from */
static void __fastcall__ xfer(unsigned char b, unsigned int o, unsigned char *p, unsigned int n, unsigned char to)
{
    unsigned int k, a;
    b += (unsigned char)(o >> 13);
    a = (unsigned int)o & 0x1FFF;
    while (n) {
        k = 0x2000 - a;
        if (k > n)
            k = n;
        if (to)
            BankCopy(p, (void *)(0xA000 + a), k, 0, doc_bank + b);
        else
            BankCopy((void *)(0xA000 + a), p, k, doc_bank + b, 0);
        p += k;
        n -= k;
        a = 0;
        ++b;
    }
}

static void spill_close(void)
{
    if (sph)
        FClose(sph);
    sph = 0;
}

/* crcbank's bytes at a: p's n to them (to), or from them into p (main RAM) */
void __fastcall__ cbx(unsigned int a, void *p, unsigned int n, unsigned char to)
{
    unsigned char k = RAMBANK;
    RAMBANK = crcbank;
    if (to)
        memcpy((void *)a, p, n);
    else
        memcpy(p, (void *)a, n);
    RAMBANK = k;
}

void doc_clear(void)
{
    unsigned char k = RAMBANK;
    doc_len = doc_rows = doc_links = doc_forms = 0;
    nfld = 0;
    RAMBANK = crcbank;                  /* (the links visited: none) */
    memset((void *)CB_VBITS, 0, LINKMAX / 8);
    RAMBANK = k;
    doc_full = doc_done = 0;
    heap_len = 0;
    heap_bad = 0;
    spill_close();
    spn = 0;
}

void __fastcall__ doc_put(const unsigned char *b, unsigned char n)
{
    xfer(0, doc_len, (unsigned char *)b, n, 1);
    doc_len += n;
}

void __fastcall__ doc_get(unsigned int o, unsigned char *b, unsigned int n)
{
    xfer(0, o, b, n, 0);
}

/*---------------------------------------------------------------- the heap and its spill */

static unsigned char __fastcall__ spill_open(unsigned char mode)
{
    unsigned char h;
    vr_cd(VR_DATA);
    h = FOpen((char *)spname, mode);
    return h < 2 || h > 4 ? 0 : h;
}

/* the spill file opened to be written at its end (made, the first time;
   again after heap_get read it, or after the switcher put Veranda Web
   aside: spill_end) */
static void spill_again(void)
{
    if (!spn) {
        sph = spill_open('w');
        return;
    }
    sph = spill_open('m');
    if (sph && FSeek(sph, (unsigned int)spn, (unsigned int)(spn >> 16)))
        spill_close();
}

unsigned long __fastcall__ heap_add(const char *s, unsigned int n)
{
    unsigned long o;
    unsigned char l[2];
    l[0] = (unsigned char)n;
    l[1] = n >> 8;
    if (heap_len + n + 2 <= HEAPSIZE) {
        o = heap_len;
        xfer(B_HEAP, (unsigned int)o, l, 2, 1);
        xfer(B_HEAP, (unsigned int)o + 2, (unsigned char *)s, n, 1);
        heap_len += n + 2;
        return o;
    }
    heap_len = HEAPSIZE;                /* (from here on the spill file) */
    if (heap_bad)
        return 0xFFFFFFUL;
    if (!sph)
        spill_again();
    if (!sph || FWrite(sph, l, 2) || (n && FWrite(sph, (void *)s, n))) {
        heap_bad = 1;
        spill_close();
        return 0xFFFFFFUL;
    }
    o = HEAPSIZE + spn;
    spn += n + 2;
    return o;
}

void spill_end(void)
{
    spill_close();
}

unsigned int __fastcall__ heap_get(unsigned long o, char *s)
{
    unsigned char l[2], h, w = sph != 0;
    unsigned int n;
    s[0] = 0;
    if (o == 0xFFFFFFUL)
        return 0;
    if (o < HEAPSIZE) {
        xfer(B_HEAP, (unsigned int)o, l, 2, 0);
        n = l[0] | (unsigned int)l[1] << 8;
        if (n >= URLMAX)
            n = URLMAX - 1;
        xfer(B_HEAP, (unsigned int)o + 2, (unsigned char *)s, n, 0);
        s[n] = 0;
        return n;
    }
    o -= HEAPSIZE;                      /* (the spill file: closed first if it is being written) */
    spill_close();
    n = 0;
    h = spill_open('r');
    if (h) {
        if (!FSeek(h, (unsigned int)o, (unsigned int)(o >> 16)) && FRead(h, l, 2) == 2) {
            n = l[0] | (unsigned int)l[1] << 8;
            if (n >= URLMAX)
                n = URLMAX - 1;
            n = FRead(h, s, n);
        }
        FClose(h);
    }
    s[n] = 0;
    if (w)
        spill_again();                  /* (and on with the page's addresses at its end) */
    return n;
}

/*---------------------------------------------------------------- links */

unsigned char __fastcall__ link_add(unsigned long o, unsigned char kind)
{
    unsigned char e[4];
    if (doc_links >= LINKMAX)
        return 0;
    e[0] = (unsigned char)o;
    e[1] = (unsigned char)(o >> 8);
    e[2] = (unsigned char)(o >> 16);
    e[3] = kind;
    xfer(B_LINKS, doc_links << 2, e, 4, 1);
    ++doc_links;
    return 1;
}

unsigned char __fastcall__ link_get(unsigned int i, char *s)
{
    unsigned char e[4];
    s[0] = 0;
    if (i >= doc_links)
        return 0xFF;
    xfer(B_LINKS, i << 2, e, 4, 0);
    heap_get(e[0] | (unsigned long)e[1] << 8 | (unsigned long)e[2] << 16, s);
    return e[3];
}

unsigned char __fastcall__ link_kind(unsigned int i)
{
    unsigned char e[4];
    xfer(B_LINKS, i << 2, e, 4, 0);
    return e[3];
}

unsigned char __fastcall__ link_vis(unsigned int i)
{
    unsigned char b;
    if (i >= LINKMAX)
        return 0;
    cbx(CB_VBITS + (i >> 3), &b, 1, 0);
    return b & (1 << (i & 7));
}

void __fastcall__ link_setvis(unsigned int i)
{
    unsigned char b;
    if (i < LINKMAX) {
        cbx(CB_VBITS + (i >> 3), &b, 1, 0);
        b |= 1 << (i & 7);
        cbx(CB_VBITS + (i >> 3), &b, 1, 1);
    }
}

/*---------------------------------------------------------------- the fields (V371) */

void __fastcall__ fld_get(unsigned char i)
{
    cbx(CB_FLD + (i << 3), &FL, 8, 0);
}

void __fastcall__ fld_put(unsigned char i)
{
    cbx(CB_FLD + (i << 3), &FL, 8, 1);
}

unsigned char __fastcall__ fld_find(unsigned int off)
{
    unsigned char a = 0, b = nfld, c;
    while (a < b) {
        c = (a + b) >> 1;
        fld_get(c);
        if (FL.off < off)
            a = c + 1;
        else if (FL.off > off)
            b = c;
        else
            return c;
    }
    return 0xFF;
}

/*---------------------------------------------------------------- rows */

void __fastcall__ row_get(unsigned int i, struct row *r)
{
    xfer(B_ROWS, i * sizeof *r, (unsigned char *)r, sizeof *r, 0);
}

void __fastcall__ row_put(unsigned int i, const struct row *r)
{
    xfer(B_ROWS, i * sizeof *r, (unsigned char *)r, sizeof *r, 1);
}
