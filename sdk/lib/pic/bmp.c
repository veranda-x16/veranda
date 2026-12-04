/* Veranda's shared picture decoders (sdk/lib/pic, the SDK's src/pic;
   DECISIONS V300, V310): BMP, in C.

     the header    "BM", the info header of 40, 52, 56, 108 or 124 bytes
                   (OS/2's 12 refused: PE_DATA); a negative height a
                   top-down picture
     the pixels    1, 4 and 8 bits (a palette, BGR0), 16 (BI_RGB: 5-5-5),
                   24 (BGR) and 32 (BI_RGB: BGRx); BI_BITFIELDS for 16 and
                   32 (the masks after a 40-byte header, or in a larger
                   one); RLE8 and RLE4 (runs, absolute runs, the line's
                   and the picture's ends, deltas; pixels skipped are index
                   0). A channel of fewer than 8 bits is widened to
                   v * 255 / (2^n - 1), rounded down (as Pillow does; a
                   table made at the start), one of more by its top 8.
                   Alpha is not used.
     the rows      (V310) each file row to the scaler as it is read, at its
                   place (picscale.c's ps_at: a bottom-up picture's rows
                   need no frame store, so its size is not limited by
                   RAM); a row not shown is passed over without its
                   pixels. RLE rows are made in the frame store (picfs.h:
                   one row, so PIC_FSSIZE bytes is the widest) and go out
                   at the line's end; rows a delta or the picture's end
                   passed over are index 0. PM_COLOUR (the index in ps_i)

   Other compressions (JPEG, PNG in a BMP): PE_DATA; a scale picscale.c
   refuses, an RLE row wider than the frame store: PE_BIG; picconf.h's
   PIC_ROWHOOK() (if defined) after each row, nonzero: stopped (PE_STOP).
   Bytes the file has not got: PE_DATA. (V310) The rows of BI_RGB pictures
   of 1, 4, 8, 24 and 32 bits go through bmprow.s (assembly); the others
   through the C here.

   MIT licence (see LICENSE). */
#include <string.h>
#include "picconf.h"
#include "pixsink.h"
#include "picfs.h"

/* (V320) the file's bytes: through picconf.h's PIC_READTO(buffer, n) in
   blocks of PIC_READBIG bytes into bmp_buf when the program defines them
   (fewer calls: a card's or a host folder's read costs per call), else
   PIC_READ into ln, 256 at a time */
#ifdef PIC_READBIG
unsigned char bmp_buf[PIC_READBIG];
#define BUF bmp_buf
#define READ() PIC_READTO(bmp_buf, PIC_READBIG)
#else
#define BUF ln
#define READ() PIC_READ(256)
#endif
unsigned char *bmp_bp;                  /* (bmprow.s) the buffer: bmp_buf or ln */
unsigned int bmp_ip, bmp_il;            /* the buffer's place, its bytes (bmprow.s goes on from them) */
#define ip bmp_ip
#define il bmp_il
unsigned char bmp_eof;
#define eof bmp_eof
static unsigned long pos;               /* the file's bytes read */
unsigned char bmp_pr[256], bmp_pg[256], bmp_pb[256];      /* the palette (bmprow.s's) */
unsigned char bmp_rf;                   /* (bmprow.s) the row's kind: 24, 32, 8, 4, 1 bits */
unsigned int bmp_n;                     /* (bmprow.s) its pixels */
void bmp_row(void);                     /* bmprow.s: a row's pixels to the scaler */
static unsigned char bpp, comp, topdown, bpb;   /* bits a pixel, the compression, rows top-down, bytes a stored pixel */
static unsigned long off;               /* the pixels' place in the file */
static unsigned long mask[3];           /* red, green, blue */
static unsigned char msh[3], mbits[3];
static unsigned char wide[3][256];      /* a channel of fewer than 8 bits: its 8 */

/* (bmprow.s) the buffer again: its bytes (0: the file's end) */
unsigned int bmp_fill(void)
{
    il = READ();
    ip = 0;
    if (!il)
        eof = 1;
    return il;
}

static unsigned char rawb(void)
{
    if (ip == il) {
        il = READ();
        ip = 0;
        if (!il) {
            eof = 1;
            return 0;
        }
    }
    ++pos;
    return BUF[ip++];
}

static unsigned int le16(void)
{
    unsigned int v = rawb();
    return v | (unsigned int)rawb() << 8;
}

static unsigned long le32(void)
{
    static unsigned long v;
    unsigned char i;
    for (i = 0; i < 4; ++i)
        ((unsigned char *)&v)[i] = rawb();
    return v;
}

/* a mask's shift and bits */
static void __fastcall__ setmask(unsigned char k)
{
    unsigned long m = mask[k];
    unsigned char s = 0, n = 0;
    if (m)
        while (!(m & 1)) {
            m >>= 1;
            ++s;
        }
    while (m & 1) {
        m >>= 1;
        ++n;
    }
    msh[k] = s;
    mbits[k] = n;
}

unsigned char bmp_open(void)
{
    unsigned long hsize, ncol, h32, w32;
    unsigned int i, n;
    ip = il = 0;
    bmp_bp = BUF;
    eof = perr = 0;
    pos = 0;
    if (rawb() != 'B' || rawb() != 'M')
        return PE_NOTPNG;
    le32();                             /* (the file's size, reserved) */
    le32();
    off = le32();
    hsize = le32();
    if (hsize != 40 && hsize != 52 && hsize != 56 && hsize != 108 && hsize != 124)
        return PE_DATA;
    w32 = le32();
    h32 = le32();
    le16();                             /* (planes) */
    bpp = (unsigned char)le16();
    comp = (unsigned char)le32();
    le32();                             /* (the size, the resolution) */
    le32();
    le32();
    ncol = le32();
    le32();
    topdown = (h32 & 0x80000000UL) != 0;
    if (topdown)
        h32 = 0 - h32;
    if (!w32 || !h32 || (w32 | h32) > 0xFFFFu || (w32 & 0x80000000UL))
        return PE_DATA;
    pw = (unsigned int)w32;
    ph = (unsigned int)h32;
    if (comp == 3 && hsize == 40) {     /* (the masks after the header) */
        hsize = 52;
    }
    if (hsize >= 52) {
        mask[0] = le32();
        mask[1] = le32();
        mask[2] = le32();
        for (i = 52; i < hsize; ++i)
            rawb();
    }
    if (comp != 3) {
        mask[0] = bpp == 16 ? 0x7C00 : 0xFF0000UL;
        mask[1] = bpp == 16 ? 0x03E0 : 0x00FF00UL;
        mask[2] = bpp == 16 ? 0x001F : 0x0000FFUL;
    }
    for (i = 0; i < 3; ++i) {
        setmask(i);
        if (mbits[i] && mbits[i] <= 8)  /* (v * 255 / (2^n - 1), rounded down) */
            for (n = 0; n < (1u << mbits[i]); ++n)
                wide[i][n] = (unsigned char)((unsigned long)n * 255 / ((1u << mbits[i]) - 1));
    }
    if (!(comp == 0 && (bpp == 1 || bpp == 4 || bpp == 8 || bpp == 16 || bpp == 24 || bpp == 32))
        && !(comp == 1 && bpp == 8) && !(comp == 2 && bpp == 4) && !(comp == 3 && (bpp == 16 || bpp == 32)))
        return PE_DATA;
    memset(bmp_pr, 0, 256);
    memset(bmp_pg, 0, 256);
    memset(bmp_pb, 0, 256);
    if (bpp <= 8) {
        n = 1u << bpp;
        if (ncol && ncol < n)
            n = (unsigned int)ncol;
        for (i = 0; i < n; ++i) {
            bmp_pb[i] = rawb();
            bmp_pg[i] = rawb();
            bmp_pr[i] = rawb();
            rawb();
        }
    }
    if (eof || pos > off)
        return PE_DATA;
    bpb = bpp <= 8 ? 1 : 3;
    if ((comp == 1 || comp == 2) && pw > PIC_FSSIZE)
        return PE_BIG;
    pmode = PM_COLOUR;
    pdepth = bpp;
    pctype = comp;
    return 0;
}

/* a channel (k) of the pixel value v, 8 bits */
static unsigned char __fastcall__ chan(unsigned long v, unsigned char k)
{
    unsigned char n = mbits[k];
    v = (v & mask[k]) >> msh[k];
    if (n > 8)
        return (unsigned char)(v >> (n - 8));
    return wide[k][(unsigned char)v];
}

/* n bytes of the file passed over */
static void __fastcall__ skip(unsigned int n)
{
    unsigned int k;
    while (n && !eof) {
        if (ip == il) {
            rawb();
            --n;
            continue;
        }
        k = il - ip;
        if (k > n)
            k = n;
        ip += k;
        pos += k;
        n -= k;
    }
}

/* file row r started: its output rows (ps_oy the first) */
static unsigned char __fastcall__ rowgo(unsigned int r)
{
    unsigned char n = ps_at(topdown ? r : ph - 1 - r);
    ps_in(n);
    return n;
}

/* palette entry i to the pixel */
static void __fastcall__ pal(unsigned char i)
{
    ps_i = i;
    ps_r = bmp_pr[i];
    ps_g = bmp_pg[i];
    ps_b = bmp_pb[i];
}

/* (RLE) the store's row out as file row r (r < ph), then index 0 again */
static unsigned char __fastcall__ flush(unsigned int r)
{
    unsigned int x;
    if (rowgo(r)) {
        fs_at(0);
        for (x = 0; x < pw; ++x) {
            pal(fs_get());
            ps_put();
        }
    }
    ps_end();
    fs_at(0);
    for (x = 0; x < pw; ++x)
        fs_put(0);
    fs_at(0);
#ifdef PIC_ROWHOOK
    if (PIC_ROWHOOK())
        return PE_STOP;
#endif
    return 0;
}

/* (RLE) the rows to row r out (the one made, then rows of index 0) */
static unsigned int done;

static unsigned char __fastcall__ upto(unsigned int r)
{
    unsigned char e;
    for (; done < r && done < ph; ++done)
        if ((e = flush(done)) != 0)
            return e;
    return 0;
}

static unsigned char rle(void)
{
    unsigned int x = 0, r = 0, k;
    unsigned char a, b, i, e;
    done = 0;
    fs_at(0);
    for (k = 0; k < pw; ++k)            /* (pixels skipped: index 0) */
        fs_put(0);
    fs_at(0);
    for (;;) {
        a = rawb();
        b = rawb();
        if (eof)
            return PE_DATA;
        if (a) {                        /* a run */
            for (i = 0; i < a; ++i, ++x)
                if (x < pw && r < ph)
                    fs_put(comp == 1 ? b : i & 1 ? b & 15 : b >> 4);
            continue;
        }
        if (b == 0) {                   /* the line's end */
            x = 0;
            ++r;
            if ((e = upto(r)) != 0)
                return e;
        } else if (b == 1) {            /* the picture's end: the rows to come index 0 */
            if ((e = upto(ph)) != 0)
                return e;
            return 1;
        } else if (b == 2) {            /* a delta */
            x += rawb();
            k = rawb();
            if (k) {
                r += k;
                if ((e = upto(r)) != 0)
                    return e;
            }
            if (r < ph && x < pw)
                fs_at(x);
        } else {                        /* an absolute run of b */
            k = comp == 1 ? b : (b + 1) >> 1;
            for (i = 0; i < b; ++i, ++x) {
                if (comp == 1)
                    a = rawb();
                else if (!(i & 1))
                    a = rawb();
                if (x < pw && r < ph)
                    fs_put(comp == 1 ? a : i & 1 ? a & 15 : a >> 4);
            }
            if (k & 1)
                rawb();                 /* (to a word) */
        }
    }
}

unsigned char bmp_run(void)
{
    unsigned int r, x, rowb, k;
    unsigned char b, i, s;
    unsigned long v;
    b = ps_start();
    if (b)
        return b;
    while (pos < off && !eof)
        rawb();
    if (comp == 1 || comp == 2)
        return rle();
    rowb = (unsigned int)((((unsigned long)pw * bpp + 31) >> 5) << 2);
    for (r = 0; r < ph; ++r) {
        k = 0;
        if (!rowgo(r))
            ;
        else if (comp == 0 && bpp != 16) {     /* (V310) bmprow.s */
            bmp_rf = bpp;
            bmp_n = pw;
            bmp_row();
            k = (unsigned int)(((unsigned long)pw * bpp + 7) >> 3);
        } else if (bpp <= 8) {
            s = 0;
            for (x = 0; x < pw; ++x) {
                if (!s) {
                    b = rawb();
                    ++k;
                    s = 8;
                }
                s -= bpp;
                pal((b >> s) & ((1 << bpp) - 1));
                ps_put();
            }
        } else if (bpp == 24) {
            ps_i = 0;
            for (x = 0; x < pw; ++x) {
                ps_b = rawb();
                ps_g = rawb();
                ps_r = rawb();
                ps_put();
            }
            k = pw * 3;
        } else
            for (x = 0; x < pw; ++x) {
                v = 0;
                for (i = 0; i < bpp; i += 8)
                    v |= (unsigned long)rawb() << i;
                k += bpp >> 3;
                ps_r = chan(v, 0);
                ps_g = chan(v, 1);
                ps_b = chan(v, 2);
                ps_i = 0;
                ps_put();
            }
        skip(rowb - k);
        if (eof)
            return PE_DATA;
        ps_end();
#ifdef PIC_ROWHOOK
        if (PIC_ROWHOOK())
            return PE_STOP;
#endif
    }
    return 1;
}
