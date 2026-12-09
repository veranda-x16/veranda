/* gate gemini (DECISIONS V124, V300): pngcore.s's steps in C for the host
   (tests/png_host.c, after the SDK's sdk/lib/pic/png.c): inflate, the
   filters, the pixels and Veranda Gemini's sink (the 16 colours, the
   ordered dither, the tiles: apps/gemini/pngtile.s on the X16), as png.c
   had them under PNG_HOST before V300.

   MIT licence (see LICENSE). */
#define WINV   0x09600UL        /* the window (32 KB) */
#define ROWV   0x11600UL        /* the row (4,864 bytes; the code lengths after it, at $12900) */
#define TILEV  0x13000UL
#define MAPV   0x1AC00UL

/*---------------------------------------------------------------- inflate (Commander Calc's) */
#define ST_HEADER 0
#define ST_STORED 1
#define ST_CODES  2
#define ST_DONE   3

static unsigned int bb;                 /* bits, least significant first */
static unsigned char bc;
static unsigned char state, last;
static unsigned int left, copy_len, copy_dist, wpos;
static unsigned char wrapped;
static unsigned int lcount[16], lsym[288], dcount[16], dsym[30];
static unsigned char cl[320];

static const unsigned char bmask[9] = { 0, 1, 3, 7, 15, 31, 63, 127, 255 };

/* n bits (at most 8) */
static unsigned char __fastcall__ bits(unsigned char n)
{
    unsigned char v;
    if (bc < n) {
        bb |= (unsigned int)inb() << bc;
        bc += 8;
    }
    v = (unsigned char)bb & bmask[n];
    bb >>= n;
    bc -= n;
    return v;
}

static unsigned int __fastcall__ bits16(unsigned char n)
{
    unsigned int v;
    if (n <= 8)
        return bits(n);
    v = bits(8);
    return v | ((unsigned int)bits(n - 8) << 8);
}

static void __fastcall__ build(unsigned int *count, unsigned int *symbol, unsigned int base, unsigned int n)
{
    static unsigned int offs[16];
    unsigned int s;
    unsigned char len;
    memset(count, 0, 16 * sizeof count[0]);
    for (s = 0; s < n; ++s)
        ++count[cl[base + s]];
    count[0] = 0;
    offs[1] = 0;
    for (len = 1; len < 15; ++len)
        offs[len + 1] = offs[len] + count[len];
    for (s = 0; s < n; ++s)
        if ((len = cl[base + s]) != 0)
            symbol[offs[len]++] = s;
}

static int __fastcall__ decode(const unsigned int *count, const unsigned int *symbol)
{
    int code = 0, first = 0, index = 0, n;
    unsigned char len;
    for (len = 1; len < 16; ++len) {
        if (!bc) {
            bb = inb();
            bc = 8;
        }
        code |= bb & 1;
        bb >>= 1;
        --bc;
        n = count[len];
        if (code - first < n)
            return symbol[index + (code - first)];
        index += n;
        first = (first + n) << 1;
        code <<= 1;
    }
    perr = PE_DATA;
    return -1;
}

static void fixed(void)
{
    unsigned int i;
    memset(cl, 8, 144);
    memset(cl + 144, 9, 112);
    memset(cl + 256, 7, 24);
    memset(cl + 280, 8, 8);
    build(lcount, lsym, 0, 288);
    memset(cl, 5, 30);
    build(dcount, dsym, 0, 30);
    (void)i;
}

static const unsigned char order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

static void dynamic(void)
{
    unsigned int nlen, ndist, ncode, i, rep;
    int s;
    unsigned char v;
    nlen = bits(5) + 257;
    ndist = bits(5) + 1;
    ncode = bits(4) + 4;
    if (nlen > 286 || ndist > 30) {
        perr = PE_DATA;
        return;
    }
    for (i = 0; i < 19; ++i)
        cl[order[i]] = i < ncode ? bits(3) : 0;
    build(dcount, dsym, 0, 19);
    for (i = 0; i < nlen + ndist && !perr; ) {
        s = decode(dcount, dsym);
        if (s < 0)
            return;
        if (s < 16) {
            cl[i++] = s;
            continue;
        }
        v = 0;
        if (s == 16) {
            if (!i) {
                perr = PE_DATA;
                return;
            }
            v = cl[i - 1];
            rep = 3 + bits(2);
        } else if (s == 17)
            rep = 3 + bits(3);
        else
            rep = 11 + bits(7);
        if (i + rep > nlen + ndist) {
            perr = PE_DATA;
            return;
        }
        while (rep--)
            cl[i++] = v;
    }
    build(lcount, lsym, 0, nlen);
    build(dcount, dsym, nlen, ndist);
}

static const unsigned int lbase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43,
    51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const unsigned char lextra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3,
    4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const unsigned int dbase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385,
    513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
static const unsigned char dextra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9,
    10, 10, 11, 11, 12, 12, 13, 13 };

static unsigned char obuf[256];

/* a byte into the window (port 0 at wpos) and obuf */
#define PUT(b) do { VW(b); obuf[n++] = (b); if (++wpos == 0x8000u) { wpos = 0; wrapped = 1; vset(0, WINV); } } while (0)

/* up to 256 bytes into obuf: their count (0: the end, or perr) */
static unsigned int inflate(void)
{
    unsigned int n = 0, src;
    unsigned char b, t;
    int s;
    vset(0, WINV + wpos);
    while (n < 256 && !perr && state != ST_DONE) {
        if (copy_len) {
            src = (wpos - copy_dist) & 0x7FFF;
            if (copy_dist == 1) {       /* (a run: port 1's prefetch would be stale) */
                vset(1, WINV + src);
                b = VR();
                vset(0, WINV + wpos);
                while (copy_len && n < 256) {
                    PUT(b);
                    --copy_len;
                }
                continue;
            }
            vset(1, WINV + src);
            vset(0, WINV + wpos);
            while (copy_len && n < 256) {
                b = VR();
                if (++src == 0x8000u) {
                    src = 0;
                    vset(1, WINV);
                }
                PUT(b);
                --copy_len;
            }
            continue;
        }
        switch (state) {
        case ST_HEADER:
            last = bits(1);
            t = bits(2);
            if (t == 0) {
                bc = 0;
                bb = 0;
                left = inb();
                left |= (unsigned int)inb() << 8;
                s = inb();
                s |= inb() << 8;
                if (((left ^ (unsigned int)s) & 0xFFFF) != 0xFFFF)
                    perr = PE_DATA;
                state = ST_STORED;
            } else if (t == 1) {
                fixed();
                state = ST_CODES;
            } else if (t == 2) {
                dynamic();
                state = ST_CODES;
            } else
                perr = PE_DATA;
            vset(0, WINV + wpos);       /* (inb may have read the card) */
            break;
        case ST_STORED:
            if (!left) {
                state = last ? ST_DONE : ST_HEADER;
                break;
            }
            b = inb();
            PUT(b);
            --left;
            break;
        case ST_CODES:
            s = decode(lcount, lsym);
            if (s < 0)
                break;
            if (s < 256) {
                PUT((unsigned char)s);
            } else if (s == 256)
                state = last ? ST_DONE : ST_HEADER;
            else {
                s -= 257;
                if (s >= 29) {
                    perr = PE_DATA;
                    break;
                }
                copy_len = lbase[s] + bits(lextra[s]);
                s = decode(dcount, dsym);
                if (s < 0 || s >= 30) {
                    perr = PE_DATA;
                    break;
                }
                copy_dist = dbase[s] + bits16(dextra[s]);
                if (!wrapped && copy_dist > wpos) {
                    perr = PE_DATA;
                    copy_len = 0;
                }
            }
            break;
        }
    }
    return n;
}

/*---------------------------------------------------------------- pixels to tiles */
static unsigned int rpos;               /* the byte in the row (0: its filter type) */
static unsigned char ftype, la[8], lc[8], li;   /* the last bpp bytes of this row, of the row above */
static unsigned int accy, accx, ox;      /* (iy, oy: png.c's) */
static unsigned char show;              /* this row is shown (emitted show times) */
static unsigned char outrow[320];       /* the output row's pixels, 4 bpp */
static unsigned int sr, sg, sbl;        /* the sums across */
static unsigned char nsum, cr, cg, cbl, ci, ki;
static unsigned int smp;
static unsigned char px[4];             /* a pixel's samples */

/* the ordered dither's thresholds: a 4 x 4 Bayer matrix b, ((2b + 1) * 255) / 32 */
static const unsigned char thr[16] = { 7, 135, 39, 167, 199, 71, 231, 103, 55, 183, 23, 151, 247, 119, 215, 87 };

/* an output pixel (cr, cg, cbl, or ci) at ox */
static void emit(void)
{
    unsigned char t, v;
    unsigned int o = ox;
    unsigned int x;
    if (nsum) {
        if (pmode != PM_DIRECT) {
            cr = (sr + (nsum >> 1)) / nsum;
            if (pmode == PM_COLOUR) {
                cg = (sg + (nsum >> 1)) / nsum;
                cbl = (sbl + (nsum >> 1)) / nsum;
            }
        }
        nsum = 0;
        sr = sg = sbl = 0;
    }
    t = thr[((oy & 3) << 2) | (o & 3)];
    if (pmode == PM_DIRECT)
        v = ci;
    else if (pmode == PM_GRAY) {
        x = (unsigned int)cr * 15 + t;
        v = DIV255(x);
    } else {
        x = cr + t;
        v = DIV255(x) << 3;
        x = (unsigned int)cg * 3 + t;
        v |= DIV255(x) << 1;
        x = cbl + t;
        v |= DIV255(x);
    }
    if (o & 1)
        outrow[o >> 1] = (outrow[o >> 1] & 0xF0) | v;
    else
        outrow[o >> 1] = (outrow[o >> 1] & 0x0F) | (v << 4);
    ++ox;
}

/* a picture's pixel (cr, cg, cbl; ci the palette's index): across */
static void pixel(void)
{
#ifdef PNG_TEST_PIXEL
    PNG_TEST_PIXEL();             /* (the test: every row's pixels summed) */
    if (!show)
        return;
#endif
    if (pmode == PM_DIRECT)
        nsum = 0;
    else {
        sr += cr;
        sg += cg;
        sbl += cbl;
        ++nsum;
    }
    accx += pow_;
    while (accx >= pw) {
        accx -= pw;
        emit();
    }
}

static void __fastcall__ index_px(unsigned char i)
{
    ci = i;
    cr = pr[i];
    cg = pg[i];
    cbl = pb[i];
    pixel();
}

static void __fastcall__ gray_px(unsigned char v)
{
    cr = cg = cbl = v;
    pixel();
}

/* row byte v (unfiltered) of a shown row */
static void __fastcall__ sample(unsigned char v)
{
    unsigned char k, d;
    if (pdepth < 8) {
        d = pdepth;
        for (k = 8 / d; k && smp < pw; --k, ++smp) {
            v = (v << d) | (v >> (8 - d));      /* (rotate: the top sample to the bottom) */
            if (pctype == 3)
                index_px(v & bmask[d]);
            else
                gray_px((v & bmask[d]) * (255 / bmask[d]));
        }
        return;
    }
    if (psb == 2 && (rpos & 1) == 0)
        return;                         /* (a 16-bit sample's low byte) */
    px[li++] = v;
    if (li < pch)
        return;
    li = 0;
    switch (pctype) {
    case 0: gray_px(px[0]); break;
    case 3: index_px(px[0]); break;
    case 4: gray_px(over(px[0], px[1])); break;
    case 2:
        cr = px[0]; cg = px[1]; cbl = px[2];
        pixel();
        break;
    default:
        cr = over(px[0], px[3]); cg = over(px[1], px[3]); cbl = over(px[2], px[3]);
        pixel();
    }
}

/* the output row oy to the tiles (tile row oy & 7) */
static void out_row(void)
{
    unsigned char tx, k;
    unsigned int t = (oy >> 3) * ptw;
    unsigned char *p = outrow;
    for (tx = 0; tx < ptw; ++tx, ++t) {
        vset(0, TILEV + (unsigned long)(t < 464 ? 16 + t : 80 + t) * 32 + ((oy & 7) << 2));
        for (k = 0; k < 4; ++k)
            VW(*p++);
    }
#ifdef PNG_TEST_ROW
    PNG_TEST_ROW();
#endif
    ++oy;
}

/* the start of a row: shown? */
static void row_start(void)
{
    show = 0;
    accy += poh;
    while (accy >= ph) {
        accy -= ph;
        ++show;
    }
    smp = li = 0;
    accx = ox = 0;
    nsum = 0;
    sr = sg = sbl = 0;
}

/* the end of a row */
static void row_end(void)
{
    if (show) {
        while (ox < ptw * 8) {          /* (the tiles' columns past the picture: white) */
            ci = 15;
            cr = cg = cbl = 255;
            emit();
        }
        while (show--)
            out_row();
    }
#ifdef PNG_TEST_IROW
    PNG_TEST_IROW();
#endif
    ++iy;
    rpos = 0;
    vset(1, ROWV);
    vset(0, ROWV);
}

static unsigned char __fastcall__ paeth(unsigned char a, unsigned char b, unsigned char c)
{
    int p = (int)a + b - c, pa = p - a, pb = p - b, pc = p - c;
    if (pa < 0) pa = -pa;
    if (pb < 0) pb = -pb;
    if (pc < 0) pc = -pc;
    if (pa <= pb && pa <= pc)
        return a;
    return pb <= pc ? b : c;
}

/* obuf's n bytes: unfiltered, the shown rows' pixels */
static void __fastcall__ unfilter(unsigned int n)
{
    unsigned char *p = obuf, x, a, b, c, k;
    vset(1, ROWV + (rpos ? rpos - 1 : 0));
    vset(0, ROWV + (rpos ? rpos - 1 : 0));
    while (n--) {
        x = *p++;
        if (!rpos) {
            ftype = x;
            if (x > 4)
                perr = PE_DATA;
            memset(la, 0, 8);
            memset(lc, 0, 8);
            ki = 0;
            row_start();
            ++rpos;
            continue;
        }
        k = ki;
        if (++ki == bpp)
            ki = 0;
        a = la[k];
        c = lc[k];
        b = VR();
        switch (ftype) {
        case 1: x += a; break;
        case 2: x += b; break;
        case 3: x += (unsigned char)(((unsigned int)a + b) >> 1); break;
        case 4: x += paeth(a, b, c); break;
        }
        VW(x);
        la[k] = x;
        lc[k] = b;
#ifdef PNG_TEST_PIXEL
        if (show || png_sums)
#else
        if (show)
#endif
            sample(x);
        if (rpos++ == rowb) {
            row_end();
            if (iy == ph)
                return;
        }
    }
}


/* png.c's png_start: the decoder's state */
static void core_init(void)
{
    bb = bc = 0;
    state = ST_HEADER;
    wpos = copy_len = 0;
    wrapped = 0;
    rpos = iy = oy = accy = 0;
}
