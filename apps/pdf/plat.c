/* Veranda PDF on the X16: the platform (main RAM; DECISIONS V554). The
   file through a 256-byte buffer (FRead, FSeek, FSize), the tables in RAM
   banks (a repaired file's objects, the page lists, the fonts' tables),
   the pages' text (a cache in RAM banks), inflate (the SDK's inflate.s in
   overlay 3, its window in VRAM's back screen: the program draws to the
   foreground only), the other filters' door (filt.c, overlay 9), the
   area of streams kept decoded (V581: 4 banks; the reader reads it as it
   reads the file), the Type0 fonts' tables (V584: 2 banks) and the doors
   into the overlays (each maps its bank, calls, and maps back the bank it
   found).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "pdf.h"
#include "ui.h"

#pragma static-locals (on)

/*---------------------------------------------------------------
  the file
 ---------------------------------------------------------------*/
u8 fh;
u8 rbuf[256];
u16 rpos, rlen;
u32 rat, fsize;
char fname[64];                         /* the file's name (f_seek opens it again) */
static u8 feof_;                        /* a read reached its end */

/* the file at off. (A read that reached the file's end leaves the DOS's
   channel at its end: a seek after it reads nothing; the file is opened
   again first) */
void FASTCALL f_seek(u32 off)
{
    if (feof_) {
        FClose(fh);
        fh = FOpen(fname, 'r');
        feof_ = 0;
    }
    FSeek(fh, (u16)off, (u16)(off >> 16));
}

/* up to n bytes into d (never past fsize) */
#ifdef PDF_PROF
static u16 FASTCALL f_read_(void *d, u16 n, u32 at);
u16 FASTCALL f_read(void *d, u16 n, u32 at)
{
    u16 r;
    PON(5);
    r = f_read_(d, n, at);
    POFF(5);
    return r;
}

u32 prof[8];
static u32 pst[8];
static u32 clk(void)
{
    u32 v;
    u8 *p = (u8 *)&v;
    p[0] = *(volatile u8 *)0x9FB8;
    p[1] = *(volatile u8 *)0x9FB9;
    p[2] = *(volatile u8 *)0x9FBA;
    p[3] = *(volatile u8 *)0x9FBB;
    return v;
}

void FASTCALL prof_on(u8 k)
{
    pst[k] = clk();
}

void FASTCALL prof_off(u8 k)
{
    prof[k] += clk() - pst[k];
}
#define F_READ f_read_
#else
#define F_READ f_read
#endif
u16 FASTCALL F_READ(void *d, u16 n, u32 at)
{
    u16 k;
    if (at >= fsize) {
        feof_ = 1;
        return 0;
    }
    if (fsize - at < n)
        n = fsize - at;
    k = FRead(fh, d, n);
    if (k < n || at + k >= fsize)
        feof_ = 1;
    return k;
}

/* the area (V581): its banks; the reader in it (rsrc), at rsat, rslen
   bytes */
u8 bSc, bCt, rsrc;
static u16 rsat, rslen;

int rd_fill(void)
{
    u16 a;
    rat += rlen;
    rpos = 0;
    if (rsrc) {
        rlen = 0;
        if (rat < rslen) {
            rlen = rslen - (u16)rat > 256 ? 256 : rslen - (u16)rat;
            a = rsat + (u16)rat;
            BankCopy(BANKMEM + (a & 0x1FFF), rbuf, rlen, bSc + (a >> 13), 0);
        }
    } else
        rlen = f_read(rbuf, sizeof rbuf, rat);
    if (!rlen)
        return -1;
    return rbuf[rpos++];
}

void FASTCALL rd_area(u16 a, u16 n)
{
    rsrc = 1;
    rsat = a;
    rslen = n;
    rat = 0;
    rpos = rlen = 0;
}

void rd_file(void)
{
    if (rsrc) {
        rsrc = 0;
        rat = 0xFFFFFF00UL;
        rpos = rlen = 0;
    }
}

void FASTCALL sc_write(u16 a, const u8 *b, u16 n)
{
    if (n)                              /* (b in main RAM, or in the bank mapped: filt.c's) */
        BankCopy((void *)b, BANKMEM + (a & 0x1FFF), n, RAMBANK, bSc + (a >> 13));
}

void FASTCALL rd_seek(u32 off)
{
    if (off >= rat && off <= rat + rlen) {
        rpos = off - rat;
        return;
    }
    if (rsrc) {
        rat = off;
        rpos = rlen = 0;
        return;
    }
    if (off > rat + rlen && off - (rat + rlen) < 768 && !feof_ && rat != 0xFFFFFF00UL) {
        do {                            /* (a little ahead: read on, quicker than the DOS's seek) */
            rpos = rlen;
            if (rd_fill() < 0)
                break;
        } while (off > rat + rlen);
        if (off >= rat && off <= rat + rlen) {
            rpos = off - rat;
            return;
        }
    }
    f_seek(off);
    rat = off;
    rpos = rlen = 0;
}

/* the open file's size: the DOS's (FSize), else counted (a folder of the
   emulator's host files answers 0), 8 KB at a time into a bank of the
   pool; the reader at the start */
void file_size(void)
{
    u8 s = RAMBANK;
    u16 n;
    feof_ = 0;
    FSize(fh);
    fsize = r0 | (u32)r1 << 16;
    if (!fsize) {
        RAMBANK = bPool;
        do {
            n = FRead(fh, BANKMEM, 0x2000);
            fsize += n;
        } while (n == 0x2000);
        RAMBANK = s;
        feof_ = 1;
    }
    f_seek(0);
    rat = 0;
    rpos = rlen = 0;
}

/*---------------------------------------------------------------
  the banks
 ---------------------------------------------------------------*/
u8 bOt, bPl, bFm, bLs, bPool, nPool;
u8 bOv3, bOv4, bOv5, bOv6, bOv8, bOv9, bOv10;

static u8 *FASTCALL at(u8 b, u32 off)
{
    u8 *p = (u8 *)&off;                 /* (bytes, not a 32-bit shift: cc65's is a loop) */
    RAMBANK = b + (p[1] >> 5 | p[2] << 3);
    return BANKMEM + (*(u16 *)p & 0x1FFF);
}

/* (2,730 entries a bank: none straddles two) */
static u8 *FASTCALL otp(u16 n)
{
    return at(bOt, (u32)(n / 2730) << 13 | (n % 2730) * 3);
}

void FASTCALL ot_set(u16 n, u32 off)
{
    u8 s = RAMBANK, *p;
    if (!bOt)
        return;
    p = otp(n);
    p[0] = off;
    p[1] = off >> 8;
    p[2] = off >> 16;
    RAMBANK = s;
}

u32 FASTCALL ot_get(u16 n)
{
    u8 s = RAMBANK, *p;
    u32 v;
    if (!bOt)
        return 0;
    p = otp(n);
    v = p[0] | (u16)p[1] << 8 | (u32)p[2] << 16;
    RAMBANK = s;
    return v;
}

#define OTBANKS 6                       /* (MAXOBJ + 1) / 2730 */
void ot_clear(void)
{
    u8 s = RAMBANK, i;
    if (!bOt)
        bOt = BankAlloc(OTBANKS);
    if (bOt)
        for (i = 0; i < OTBANKS; ++i) {
            RAMBANK = bOt + i;
            memset(BANKMEM, 0, 0x2000);
        }
    RAMBANK = s;
}

void FASTCALL pl_set(u8 l, u16 i, u16 v)
{
    u8 s = RAMBANK;
    RAMBANK = bPl + l;
    ((u16 *)BANKMEM)[i] = v;
    RAMBANK = s;
}

u16 FASTCALL pl_get(u8 l, u16 i)
{
    u8 s = RAMBANK;
    u16 v;
    RAMBANK = bPl + l;
    v = ((u16 *)BANKMEM)[i];
    RAMBANK = s;
    return v;
}

u8 fmap[256], fwid[256];

void FASTCALL fm_put(u8 slot)
{
    u8 s = RAMBANK, *p = at(bFm, (u32)slot << 9);
    memcpy(p, fmap, 256);
    memcpy(p + 256, fwid, 256);
    RAMBANK = s;
}

void FASTCALL fm_get(u8 slot)
{
    u8 s = RAMBANK;
    cfp = at(bFm, (u32)slot << 9);      /* (lex.c reads it there, its bank mapped: no copy) */
    cfb = RAMBANK;
    RAMBANK = s;
}

/* the Type0 fonts' tables (V584): 2 KB each, four a bank */
u16 ctn[NCT], ctobj[NCT];
u8 ctdw[NCT];

void FASTCALL ct_put(u8 k, const u8 *t)
{
    BankCopy((void *)t, BANKMEM + ((k & 3) << 11), 2048, RAMBANK, bCt + (k >> 2));
}

void FASTCALL ct_get(u8 k)
{
    cfp = BANKMEM + ((k & 3) << 11);
    cfb = bCt + (k >> 2);
}

/*---------------------------------------------------------------
  the pages' text: a cache in the pool's banks
 ---------------------------------------------------------------*/
u32 pbase, psize;                       /* the page being made: its start; the pool's size */
u16 px_len;
static u32 pnext;                       /* the pool's first free byte */
struct pc cache[NCACHE];
u8 ncache;

static u8 pxlast;                       /* the last byte put */
static u8 *pxp;                         /* where the next goes (in bank pxb), pxn bytes left there */
static u8 pxb;
static u16 pxn;

void FASTCALL px_put(u8 c)
{
    u8 s = RAMBANK;
    if (!px_len || !pxn) {
        pxp = at(bPool, pbase + px_len);
        pxb = RAMBANK;
        pxn = 0x2000 - ((u16)(pbase + px_len) & 0x1FFF);
    }
    RAMBANK = pxb;
    *pxp++ = c;
    --pxn;
    ++px_len;
    pxlast = c;
    RAMBANK = s;
}

void FASTCALL px_putn(const u8 *s, u8 n)
{
    u32 o = pbase + px_len;
    BankCopy((void *)s, BANKMEM + ((u16)o & 0x1FFF), n, RAMBANK, bPool + (u8)(o >> 13));
    px_len += n;
    pxlast = s[n - 1];
    pxn = 0;                            /* (the next px_put finds its place again) */
}

u8 px_last(void)
{
    return px_len ? pxlast : 0;
}

void px_back(void)
{
    u8 s = RAMBANK;
    if (!px_len)
        return;
    --px_len;
    pxn = 0;                            /* (the next put finds its place again) */
    if (px_len)
        pxlast = *at(bPool, pbase + px_len - 1);
    RAMBANK = s;
}

/* a byte of the pool */
u8 FASTCALL pb(u32 off)
{
    u8 s = RAMBANK, c = *at(bPool, off);
    RAMBANK = s;
    return c;
}

void FASTCALL pcopy(u32 off, u8 *d, u16 n)
{
    BankCopy(BANKMEM + ((u16)off & 0x1FFF), d, n, bPool + (u8)(off >> 13), 0);
}

/* the lines on the screen: their starts (disp.c), in a bank */
void FASTCALL ls_set(u16 k, u16 v)
{
    u8 s = RAMBANK;
    RAMBANK = bLs;
    ((u16 *)BANKMEM)[k] = v;
    RAMBANK = s;
}

u16 FASTCALL ls_get(u16 k)
{
    u8 s = RAMBANK;
    u16 v;
    RAMBANK = bLs;
    v = ((u16 *)BANKMEM)[k];
    RAMBANK = s;
    return v;
}

void cache_clear(void)
{
    ncache = 0;
    pnext = 0;
}

/* page k's text in the cache: its entry (its text made now if it is not
   there) */
struct pc *FASTCALL get_page(u16 k)
{
    u8 i;
    struct pc *e;
    for (i = 0; i < ncache; ++i)
        if (cache[i].page == k)
            return &cache[i];
    if (ncache == NCACHE || pnext + PAGEMAX + 64 > psize)
        cache_clear();
    e = &cache[ncache];
    pbase = pnext;
    px_len = 0;
    page_text_x(k);
    e->page = k;
    e->off = pbase;
    e->len = px_len;
    e->chars = lx_chars;
    e->note = lx_note;
    e->pics = lx_pics;
    pnext += px_len;
    ++ncache;
    return e;
}

/*---------------------------------------------------------------
  inflate (overlay 3) and the streams
 ---------------------------------------------------------------*/
void __fastcall__ z_start(unsigned long zsize);
void __fastcall__ z_feed(const unsigned char *b, unsigned int n);
unsigned char z_run(void);
void z_eof(void);
extern unsigned int zcount;
unsigned char iobuf[256];               /* (inflate.s's output: INFL_IOBSZ 256) */
u8 sbuf[256];                           /* (filt.c's text filters: their input at 192) */
void FASTCALL (*sink)(const u8 *b, u16 n) = lex_feed;
u8 FASTCALL rs_run(u32 off, u32 len);
void FASTCALL emit(const u8 *b, u16 n);

/* a stream through filt.c's rs_run (overlay 9) */
u8 FASTCALL run_stream(u32 off, u32 len)
{
    u8 s = RAMBANK, r;
    RAMBANK = bOv9;
    r = rs_run(off, len);
    RAMBANK = s;
    return r;
}

/* inflate (overlay 3) for rs_run: a new stream of zsize bytes; n bytes
   of it at b (n 0: its end, the size not known), what comes out to
   emit (filt.c: its bank mapped again first) -> Z_MORE, Z_END, Z_BAD */
void FASTCALL z_begin(u32 zsize)
{
    u8 s = RAMBANK;
    RAMBANK = bOv3;
    z_start(zsize);
    RAMBANK = s;
}

u8 FASTCALL z_step(const u8 *b, u16 n)
{
    u8 s = RAMBANK, r;
    u16 k;
    RAMBANK = bOv3;
    if (n)
        z_feed(b, n);
    else
        z_eof();
    do {
        PON(4);
        r = z_run();
        POFF(4);
        k = zcount;
        RAMBANK = s;
        if (k)
            emit(iobuf, k);
        RAMBANK = bOv3;
    } while (r == 1 && !lx_stop);     /* (1: iobuf full) */
    RAMBANK = s;
    return r;
}

void busy(void)
{
}

/*---------------------------------------------------------------
  the doors into the overlays
 ---------------------------------------------------------------*/
void repair(void);
u8 FASTCALL font_find(const char *nm);
u8 FASTCALL xo_find(const char *nm);
struct fnt cfnt;

u8 FASTCALL font_find_x(const char *nm)
{
    u8 s = RAMBANK, r;
    RAMBANK = bOv4;
    r = font_find(nm);
    RAMBANK = s;
    return r;
}

u8 FASTCALL xo_find_x(const char *nm)
{
    u8 s = RAMBANK, r;
    RAMBANK = bOv4;
    r = xo_find(nm);
    RAMBANK = s;
    return r;
}

u8 FASTCALL sc_load(u16 obj, u32 base);
u8 FASTCALL objstm_open(u16 n, u16 stm);
void FASTCALL cmap(u8 i);

u8 FASTCALL objstm_x(u16 n, u16 stm)
{
    u8 s = RAMBANK, r;
    RAMBANK = bOv4;
    r = objstm_open(n, stm);
    RAMBANK = s;
    return r;
}

u8 FASTCALL sc_load_x(u16 obj, u32 base)
{
    u8 s = RAMBANK, r;
    RAMBANK = bOv4;
    r = sc_load(obj, base);
    RAMBANK = s;
    return r;
}

void FASTCALL cmap_x(u8 i)
{
    u8 s = RAMBANK;
    RAMBANK = bOv8;
    cmap(i);
    RAMBANK = s;
}

void FASTCALL font_load_x(u8 slot)
{
    u8 s = RAMBANK;
    RAMBANK = bOv5;
    font_load(slot);
    RAMBANK = s;
}

/* (V591) any overlay's function f (u8 f(void), its arguments in main
   RAM) in bank dbank. Its locals on the C stack: doors nest (the
   contents' door, then crypt.c's for a title; static ones were
   overwritten by the inner door, and the outer one went back to the
   wrong bank) */
u8 dbank, bOv11, bOv12, bOv13, oarg;
#pragma static-locals (push, off)
u8 FASTCALL door(u8 (*f)(void))
{
    u8 s = RAMBANK, r;
    RAMBANK = dbank;
    r = f();
    RAMBANK = s;
    return r;
}
#pragma static-locals (pop)

void repair_x(void)
{
    u8 s = RAMBANK;
    RAMBANK = bOv10;
    repair();
    RAMBANK = s;
}

u8 doc_open_x(void)
{
    u8 s = RAMBANK, r;
    RAMBANK = bOv10;
    r = doc_open();
    RAMBANK = s;
    return r;
}

void FASTCALL page_text_x(u16 k)
{
    u8 s = RAMBANK;
    RAMBANK = bOv4;
    PON(0);
    page_text(k);
    POFF(0);
    RAMBANK = s;
}
