/* Veranda Maps (DECISIONS V444): the cache's size, in overlay 4.

   The tiles' files (*.vmt) in /VERANDA/.SYSTEM/MAPS, read from CMDR-DOS's
   long listing ("=L": each file's size and date). At the start, and after
   each megabyte written, the files are counted: over the size Settings
   gives (8 MB at first), the oldest go until the rest take 7/8 of it.
   A tile is also fetched again when it is older than the days kept (14
   at first, a week at least: view.c). Empty the cache deletes them all.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "maps.h"
#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")
#pragma data-name ("OVL4DATA")
#pragma bss-name ("OVL4BSS")

extern unsigned char dent[128];

#define NE 96
struct ent {
    char name[24];
    unsigned long when;                 /* the date: a key that grows with time */
    unsigned long size;
};
static struct ent e[NE];
static unsigned char ne;
static unsigned long total;

static unsigned char d2(const char *p)
{
    return (p[0] - '0') * 10 + p[1] - '0';
}

static unsigned char hex(unsigned char c)
{
    return c <= '9' ? c - '0' : (c & 0x0F) + 9;
}

/* the listing's *.vmt files: e (the oldest NE), their bytes in total */
static void scan(void)
{
    char *q, *n;
    unsigned char first = 1, i, k, nl;
    unsigned long sz, w;
    ne = 0;
    total = 0;
    strcpy(kbuf, "=L");
    if (DirOpen(kbuf))
        return;
    while (DirNext(dent) == 0) {
        dent[125] = 0;
        if (first) {
            first = 0;
            continue;
        }
        q = strchr((char *)dent + 3, '"');
        if (!q)
            continue;
        n = ++q;
        q = strchr(q, '"');
        if (!q)
            continue;
        *q++ = 0;
        nl = strlen(n);
        if (nl < 5 || nl > 23 || strcmp(n + nl - 4, ".vmt"))
            continue;
        while (*q == ' ')
            ++q;
        if (*q)
            q += 3;
        while (*q == ' ' || *q == '<')
            ++q;
        w = 0;
        if (q[0] >= '0' && q[0] <= '9' && q[4] == '-' && q[7] == '-' && q[13] == ':') {
            w = ((((unsigned long)(d2(q + 2)) * 12 + d2(q + 5)) * 31 + d2(q + 8)) * 24 + d2(q + 11)) * 60 + d2(q + 14);
            q += 19;
            while (*q == ' ')
                ++q;
        }
        sz = 0;
        if (q[0] && q[1] && q[2] == ' ') {
            q += 3;
            for (i = 0; i < 8 && q[i] > ' '; ++i)
                sz = sz << 4 | hex(q[i]);
        }
        total += sz;
        /* kept in order of age: the oldest NE */
        for (k = ne; k && e[k - 1].when > w; --k)
            ;
        if (k >= NE)
            continue;
        if (ne < NE)
            ++ne;
        memmove(e + k + 1, e + k, (ne - 1 - k) * sizeof e[0]);
        strcpy(e[k].name, n);
        e[k].when = w;
        e[k].size = sz;
    }
}

static void del(unsigned char i)
{
    strcpy(kbuf, e[i].name);
    FDelete(kbuf);
}

unsigned char cache_scan(void)
{
    unsigned long lim = (unsigned long)cachemb << 20;
    unsigned char i;
    scan();
#ifdef MAPS_TEST
    {
        char *p;
        strcpy(tmp, "MAPS CACHE ");
        p = dec(tmp + 11, total);
        *p++ = ' ';
        dec(p, ne);
        mt_log(tmp);
    }
#endif
    if (total <= lim)
        return 0;
    lim -= lim >> 3;
    for (i = 0; i < ne && total > lim; ++i) {
        del(i);
        total -= e[i].size;
#ifdef MAPS_TEST
        strcpy(tmp, "MAPS EVICT ");
        strcat(tmp, e[i].name);
        mt_log(tmp);
#endif
    }
    return 1;
}

unsigned char cache_clear(void)
{
    unsigned char i;
    do {
        scan();
        for (i = 0; i < ne; ++i)
            del(i);
    } while (ne == NE);
    TLOG("MAPS CLEARED");
    return 1;
}
