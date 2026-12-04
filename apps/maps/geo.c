/* Veranda Maps (DECISIONS V442): places and pixels, in overlay 3.

   No floating point: a latitude or longitude is a long of 1e-7 degrees;
   the world at zoom 19 is 2^27 pixels each way. Across: x = (lon + 180) /
   360 of it, exactly (a 64-bit product and quotient, muldiv). Down:
   Mercator's y = 2^26 - F(lat) (F's sign the latitude's), F from
   geotab.h's values at every eighth of a degree (mkgeo.py) by Newton's
   quadratic through the three about it at t / 2^24 of the interval
   (within 1.3 pixels at zoom 19 to 70 degrees); back from a y the same
   table's interval and its quadratic solved by two corrections. The scale: the table's slope gives the
   latitude's cosine (the equator's slope over it), so a pixel's metres
   at zoom z are 156,543.034 m x cos >> z.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "maps.h"
#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVL3RO")
#pragma data-name ("OVL3DATA")
#pragma bss-name ("OVL3BSS")
#include "geotab.h"


/*---------------------------------------------------------------- 64-bit products */
static unsigned long hi, lo;

/* hi:lo = a * b */
static void mul(unsigned long a, unsigned long b)
{
    unsigned int m0 = (unsigned int)a, m1 = a >> 16, n0 = (unsigned int)b, n1 = b >> 16;
    unsigned long p00 = (unsigned long)m0 * n0, p01 = (unsigned long)m0 * n1;
    unsigned long p10 = (unsigned long)m1 * n0, p11 = (unsigned long)m1 * n1;
    unsigned long mid = (p00 >> 16) + (p01 & 0xFFFF) + (p10 & 0xFFFF);
    lo = (p00 & 0xFFFF) | (mid << 16);
    hi = p11 + (p01 >> 16) + (p10 >> 16) + (mid >> 16);
}

/* a * b / c, rounded down (the quotient below 2^32) */
static unsigned long muldiv(unsigned long a, unsigned long b, unsigned long c)
{
    unsigned char i, k;
    unsigned long q = 0;
    mul(a, b);
    for (i = 0; i < 32; ++i) {
        k = (unsigned char)(hi >> 31);
        hi = hi << 1 | lo >> 31;
        lo <<= 1;
        q <<= 1;
        if (k || hi >= c) {
            hi -= c;
            q |= 1;
        }
    }
    return q;
}

/*---------------------------------------------------------------- Mercator */
static unsigned int gi;                 /* the interval */
static unsigned long d1, d2;

static void diffs(void)
{
    d1 = geotab[gi + 1] - geotab[gi];
    d2 = geotab[gi + 2] - 2 * geotab[gi + 1] + geotab[gi];
}

/* F at t / 2^24 of interval gi (Newton's quadratic: t d1 - t (1 - t) / 2 d2) */
#define T1 0x1000000UL
static unsigned long fq(unsigned long t)
{
    unsigned long u = muldiv(t, T1 - t, T1);
    return geotab[gi] + muldiv(d1, t, T1) - muldiv(d2, u, 2 * T1);
}

/* |lat| (1e-7 degrees, at most 85.0511) to F */
static unsigned long fwd(unsigned long a)
{
    gi = (unsigned int)(a / 1250000UL);
    if (gi > GEO_N - 3)
        gi = GEO_N - 3;
    diffs();
    return fq(muldiv(a - gi * 1250000UL, T1, 1250000UL));
}

/* F back to |lat| */
static unsigned long back(unsigned long f)
{
    unsigned int a = 0, b = GEO_N - 2, m;
    unsigned long t;
    long e;
    unsigned char k;
    while (b - a > 1) {
        m = (a + b) >> 1;
        if (geotab[m] <= f)
            a = m;
        else
            b = m;
    }
    gi = a;
    diffs();
    t = muldiv(f - geotab[gi], T1, d1);
    if (t > T1 - 1)
        t = T1 - 1;
    for (k = 0; k < 2; ++k) {           /* (two corrections) */
        e = (long)(f - fq(t));
        if (e >= 0)
            t += muldiv(e, T1, d1);
        else if (muldiv(-e, T1, d1) > t)
            t = 0;
        else
            t -= muldiv(-e, T1, d1);
        if (t > T1 - 1)
            t = T1 - 1;
    }
    return gi * 1250000UL + muldiv(t, 1250000UL, T1);
}

#define LATMAX 850511287L               /* (atan(sinh(pi)) degrees) */
#define HALF   0x4000000UL              /* 2^26 */

static unsigned long ywork(long lat)
{
    unsigned long f;
    if (lat > LATMAX)
        lat = LATMAX;
    if (lat < -LATMAX)
        lat = -LATMAX;
    f = fwd(lat < 0 ? -lat : lat);
    if (f > HALF)
        f = HALF;
    return lat < 0 ? HALF + f : HALF - f;       /* (zoom 19's pixels) */
}

static unsigned long xwork(long lon)
{
    return muldiv((unsigned long)(lon + 1800000000L), 0x8000000UL, 3600000000UL);
}

/* (g_lat, g_lon, g_z) to the view's z, cx, cy */
unsigned char geo_to(void)
{
    unsigned char s;
    z = g_z < MINZ ? MINZ : g_z > maxz ? maxz : g_z;
    s = TOPZ - z;
    cx = xwork(g_lon) >> s;
    cy = ywork(g_lat) >> s;
    return 1;
}

/* the view's middle to g_lat, g_lon */
unsigned char geo_from(void)
{
    unsigned char s = TOPZ - z;
    unsigned long y = cy << s, x = cx << s;
    g_lon = (long)muldiv(x, 3600000000UL, 0x8000000UL) - 1800000000L;
    g_lat = y <= HALF ? (long)back(HALF - y) : -(long)back(y - HALF);
    g_z = z;
    return 1;
}

/* the zoom that shows the box g_lat..g_lat2 x g_lon..g_lon2 */
unsigned char geo_fit(void)
{
    unsigned long dx, dy, a, b;
    unsigned char s;
    a = xwork(g_lon);
    b = xwork(g_lon2);
    dx = a > b ? a - b : b - a;
    a = ywork(g_lat);
    b = ywork(g_lat2);
    dy = a > b ? a - b : b - a;
    g_z = maxz < 17 ? maxz : 17;
    for (;;) {
        s = TOPZ - g_z;
        if (g_z <= MINZ || ((dx >> s) <= 300 && (dy >> s) <= 180))
            break;
        --g_z;
    }
    return g_z;
}

/*---------------------------------------------------------------- text */
static char *num(char *p, long v, unsigned char dp)
{
    unsigned long a = v < 0 ? -v : v;
    unsigned long f = a % 10000000UL;
    p = dec(p, a / 10000000UL);
    *p++ = '.';
    f /= dp == 4 ? 1000 : 1;
    if (dp == 4) {
        *p++ = '0' + (unsigned char)(f / 1000);
        *p++ = '0' + (unsigned char)(f / 100 % 10);
        *p++ = '0' + (unsigned char)(f / 10 % 10);
        *p++ = '0' + (unsigned char)(f % 10);
    } else {
        p = dec(p, f + 10000000UL);
        memmove(p - 8, p - 7, 8);
        --p;
    }
    *p = 0;
    return p;
}

/* g_lat, g_lon as "52.2297 N  21.0122 E" in tmp */
unsigned char geo_text(void)
{
    char *p = num(tmp, g_lat, 4);
    *p++ = ' ';
    *p++ = g_lat < 0 ? 'S' : 'N';
    *p++ = ' ';
    *p++ = ' ';
    p = num(p, g_lon, 4);
    *p++ = ' ';
    *p++ = g_lon < 0 ? 'W' : 'E';
    *p = 0;
    return 1;
}

/* (settings) g_lat, g_lon, g_z as "52.2297000,21.0122000,12" in tmp */
unsigned char geo_save(void)
{
    char *p = tmp;
    if (g_lat < 0)
        *p++ = '-';
    p = num(p, g_lat, 7);
    *p++ = ',';
    if (g_lon < 0)
        *p++ = '-';
    p = num(p, g_lon, 7);
    *p++ = ',';
    dec(p, g_z);
    return 1;
}

static const char *skip(const char *s)
{
    while (*s == ' ' || *s == ',' || *s == ';')
        ++s;
    return s;
}

/* tmp "lat, lon[, zoom]" (N, S, E, W after a number) to g_*: 1 ok */
unsigned char geo_parse(void)
{
    const char *s = skip(tmp);
    unsigned char z0 = z;
    if (!((*s >= '0' && *s <= '9') || *s == '-' || *s == '+' || *s == '.'))
        return 0;
    g_lat = e7(s);
    s = e7end;
    while (*s == ' ')
        ++s;
    if (*s == 'S' || *s == 's')
        g_lat = -g_lat, ++s;
    else if (*s == 'N' || *s == 'n')
        ++s;
    s = skip(s);
    if (!((*s >= '0' && *s <= '9') || *s == '-' || *s == '+' || *s == '.'))
        return 0;
    g_lon = e7(s);
    s = e7end;
    while (*s == ' ')
        ++s;
    if (*s == 'W' || *s == 'w')
        g_lon = -g_lon, ++s;
    else if (*s == 'E' || *s == 'e')
        ++s;
    s = skip(s);
    g_z = z0;
    if (*s >= '0' && *s <= '9') {
        g_z = 0;
        while (*s >= '0' && *s <= '9')
            g_z = g_z * 10 + (*s++ - '0');
    }
    if (g_lat > 900000000L || g_lat < -900000000L || g_lon > 1800000000L || g_lon < -1800000000L)
        return 0;
    return 1;
}

/*---------------------------------------------------------------- the scale */
static const unsigned long nice[] = { 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 50000,
                                      100000, 200000, 500000, 1000000, 2000000, 5000000 };

/* the scale bar at the view's middle: g_px pixels (at most 80), its
   length's text in tmp ("500 m", "2 km") */
unsigned char geo_scale(void)
{
    unsigned long mm, px, best = 1, bp = 0;
    unsigned char i, s = TOPZ - z;
    unsigned long y = cy << s;
    fwd(y <= HALF ? HALF - y : y - HALF);      /* (the interval and its slope) */
    mm = muldiv(156543034UL, geotab[1], d1) >> z;
    if (!mm)
        mm = 1;
    for (i = 0; i < sizeof nice / sizeof nice[0]; ++i) {
        px = muldiv(nice[i], 1000, mm);
        if (px > 80)
            break;
        best = nice[i];
        bp = px;
    }
    g_px = (unsigned char)bp;
    if (best >= 1000)
        strcpy(dec(tmp, best / 1000), " km");
    else
        strcpy(dec(tmp, best), " m");
    return 1;
}
