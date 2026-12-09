/* Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
   DECISIONS V300, V310): the C decoders' scaling (gif.c, bmp.c),
   pngcore.s's and jpegcore.s's rules: to pow_ x poh, never more than
   twice; across a box filter (an output pixel the mean of the input
   pixels that end in it, (sum + n / 2) / n), down the nearest row (input
   row y is shown floor((y + 1) poh / ph) - floor(y poh / ph) times, from
   output row floor(y poh / ph)). The output goes to the program's sink,
   ps_rowgo, ps_px (ps_r, ps_g, ps_b), ps_row (pixsink.h), with ps_oy the
   output row ps_row is.

   (V310) The rows may come in any order (an interlaced GIF's passes, a
   BMP's bottom-up rows): ps_at(y) gives input row y's place, so no frame
   store is needed for them. The pixels across go through picscale.s,
   which adds tables of ceil(c * 65536 / n) (24 bits) for the n input
   pixels of the output column: its top byte is (sum + n / 2) / n exactly
   for n up to 255, so an output column of more than 255 input pixels is
   refused (PE_BIG); this sets the tables up.

   Also the frame store a C decoder keeps a row in when its pixels come
   out of order (BMP's RLE): bytes in RAM banks from $A000, picconf.h's
   PIC_FSBANK(n) the store's n-th bank, PIC_FSBANKS of them.

   MIT licence (see LICENSE). */
#include "picconf.h"
#include "pixsink.h"
#include "picfs.h"

unsigned char ps_r, ps_g, ps_b, ps_i;
unsigned int ps_oy;

/* picscale.s's state (pixsink.h's PS_COLMAX: the output columns' bits) */
extern unsigned char ps_fast, ps_shown, ps_n0;
extern unsigned int ps_accx;
extern unsigned char ps_cbits[PS_COLMAX / 8];
extern unsigned char ps_t0[3 * 256], ps_t1[3 * 256];  /* lo, mid, hi pages: for n0 and n0 + 1 */
extern unsigned char ps_b0[3], ps_b1[3];               /* their bias: ceil((n / 2) * 65536 / n) */
void ps_col0(void);

static unsigned int cy, cq, cr;         /* ps_at's row: y, floor(y poh / ph), the remainder */
static unsigned char k;

/* the table of n: ceil(c * 65536 / n) for c 0-255, and the bias */
static void __fastcall__ table(unsigned char *t, unsigned char *b, unsigned char n)
{
    unsigned long q = 65536UL / n, v = 0;
    unsigned int r = (unsigned int)(65536UL % n), e = 0, c;
    unsigned long w;
    for (c = 0; c < 256; ++c) {
        w = v + (e != 0);
        t[c] = (unsigned char)w;
        t[c + 256] = (unsigned char)(w >> 8);
        t[c + 512] = (unsigned char)(w >> 16);
        if (c == (n >> 1)) {
            b[0] = t[c];
            b[1] = t[c + 256];
            b[2] = t[c + 512];
        }
        v += q;
        e += r;
        if (e >= n) {
            e -= n;
            ++v;
        }
    }
}

unsigned char ps_start(void)
{
    unsigned int x, ox, acc;
    unsigned char n, nmin;
    cy = 0;
    cq = cr = 0;
    ps_fast = pow_ >= pw;
    if (!pw || !ph || !pow_ || !poh || (unsigned long)pow_ > 2UL * pw || (unsigned long)poh > 2UL * ph || ph > 0x7FFF
        || poh > 0x7FFF || pw > 0x7FFF || pow_ > 0x7FFF)
        return PE_BIG;
    if (ps_fast)
        return 0;
    if (pow_ > PS_COLMAX)
        return PE_BIG;
    /* the output columns' inputs: n0 or n0 + 1 (bit set) */
    nmin = 255;
    for (x = acc = ox = 0, n = 0; x < pw; ++x) {
        if (++n == 0)
            return PE_BIG;              /* (more than 255 inputs a column) */
        acc += pow_;
        if (acc >= pw) {
            acc -= pw;
            if (n < nmin)
                nmin = n;
            ps_cbits[ox >> 3] &= ~(1 << (ox & 7));
            if (n != nmin)
                ps_cbits[ox >> 3] |= 1 << (ox & 7);
            ++ox;
            n = 0;
        }
    }
    /* (the first columns may have been the larger: again, now nmin known) */
    for (x = acc = ox = 0, n = 0; x < pw; ++x) {
        ++n;
        acc += pow_;
        if (acc >= pw) {
            acc -= pw;
            if (n == nmin)
                ps_cbits[ox >> 3] &= ~(1 << (ox & 7));
            else if (n == nmin + 1)
                ps_cbits[ox >> 3] |= 1 << (ox & 7);
            else
                return PE_BIG;
            ++ox;
            n = 0;
        }
    }
    ps_n0 = nmin;
    table(ps_t0, ps_b0, nmin);
    if (nmin < 255)
        table(ps_t1, ps_b1, nmin + 1);
    return 0;
}

/* input row y: the output rows it is (ps_oy the first), 0 if none */
unsigned char __fastcall__ ps_at(unsigned int y)
{
    unsigned int r;
    if (y == cy + 1) {
        cr += poh;
        while (cr >= ph) {
            cr -= ph;
            ++cq;
        }
    } else if (y + 1 == cy) {
        while (cr < poh) {
            cr += ph;
            --cq;
        }
        cr -= poh;
    } else if (y != cy) {
        unsigned long t = (unsigned long)y * poh;
        cq = (unsigned int)(t / ph);
        cr = (unsigned int)(t % ph);
    }
    cy = y;
    ps_oy = cq;
    r = cr + poh;
    for (k = 0; r >= ph; ++k)
        r -= ph;
#ifdef PIC_CROP
    if (pc_on && (cq + k <= pc_y || cq >= pc_y1))
        return 0;                       /* (V451: outside the window) */
#endif
    return k;
}

void __fastcall__ ps_in(unsigned char n)
{
    k = n;
    ps_shown = n;
    ps_accx = 0;
    if (n) {
        ps_col0();
        ps_rowgo();
    }
}

void ps_end(void)
{
    unsigned char i;
    for (i = k; i; --i) {
        ps_row();
        ++ps_oy;
    }
}

/*---------------------------------------------------------------- the frame store */
#define RAM_BANK (*(volatile unsigned char *)0x00)

static unsigned char *fsp;
static unsigned char fsn, fskeep;

void __fastcall__ fs_at(unsigned long off)
{
    fsn = (unsigned char)(off >> 13);
    fsp = (unsigned char *)0xA000 + ((unsigned int)off & 0x1FFF);
}

static void fs_next(void)
{
    if (fsp == (unsigned char *)0xC000) {
        fsp = (unsigned char *)0xA000;
        ++fsn;
    }
}

void __fastcall__ fs_put(unsigned char b)
{
    fs_next();
    fskeep = RAM_BANK;
    RAM_BANK = PIC_FSBANK(fsn);
    *fsp++ = b;
    RAM_BANK = fskeep;
}

unsigned char fs_get(void)
{
    unsigned char b;
    fs_next();
    fskeep = RAM_BANK;
    RAM_BANK = PIC_FSBANK(fsn);
    b = *fsp++;
    RAM_BANK = fskeep;
    return b;
}
