/* Veranda Maps (DECISIONS V445): a search for places through Nominatim
   (OpenStreetMap's), in overlay 4 beside the cache: what was typed made
   the query's form (UTF-8, %-escaped), and the answer read as it comes
   (net.c's HTTP hands each packet to json_feed): a JSON scanner keeps each
   place's display_name (UTF-8 to Veranda's ISO-8859-16; V503: shown in
   Gate Sans 12, a character the set lacks as its letter without the
   mark), lat, lon and
   boundingbox (the zoom that shows it: geo.c's geo_fit).
   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrcs.h>
#include "maps.h"
#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")
#pragma data-name ("OVL4DATA")
#pragma bss-name ("OVL4BSS")

/*---------------------------------------------------------------- the search */
static const char hexd[] = "0123456789ABCDEF";
extern char nq[100];                    /* (main.c's: net.c's too) the query, as an address's part */
extern const unsigned char *jb;         /* (main.c's) the answer's bytes net.c hands on */
extern unsigned int jlen;

static unsigned char hex(char c)
{
    return c <= '9' ? c - '0' : (c | 32) - 'a' + 10;
}

/* tmp (what was typed) made the query's form in tmp: 1 ok */
unsigned char search_go(void)
{
    unsigned char i, n, k;
    char u[3], *d = nq;
    for (i = 0; tmp[i] && d < nq + sizeof nq - 10; ++i) {
        n = cs_utf8(tmp[i], u);
        for (k = 0; k < n; ++k) {
            unsigned char c = u[k];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_')
                *d++ = c;
            else if (c == ' ')
                *d++ = '+';
            else {
                *d++ = '%';
                *d++ = hexd[c >> 4];
                *d++ = hexd[c & 15];
            }
        }
    }
    *d = 0;
    srch = 1;                           /* (net.c's S_WANT) */
    return 1;
}

/*---------------------------------------------------------------- JSON */
/* the answer's places: [ { "lat": "...", "lon": "...", "display_name":
   "...", "boundingbox": ["s", "n", "w", "e"], ... }, ... ] */
static unsigned char jd, jstr, jesc, jkey, jexp, jw, jbb, ju, jn;
static unsigned char jobj;              /* the containers' kinds by depth (a bit each: 1 an object) */
static char jk[16], jv[64];
static unsigned int juc;
static struct res *jr;
static long jbox[4];
static unsigned char jhave;

static void jval(void)
{
    long v;
    if (!jr)
        return;
    if (jw == 3) {                      /* display_name */
        strncpy(jr->name, jv, sizeof jr->name - 1);
        jr->name[sizeof jr->name - 1] = 0;
        return;
    }
    v = e7(jv);
    if (jw == 1) {
        jr->lat = v;
        jhave |= 1;
    } else if (jw == 2) {
        jr->lon = v;
        jhave |= 2;
    } else if (jw == 4 && jbb < 4)
        jbox[jbb++] = v;
}

static void jput(unsigned int u)
{
    unsigned char c;
    if (jkey) {
        if (jn < sizeof jk - 1)
            jk[jn++] = (char)u;
        return;
    }
    if (!jw)
        return;
    c = cs_near(u);                     /* (V503: the set's, else the letter without its mark) */
    if (c >= 0xA0 && ufnt == FONT_UI)   /* (no Gate Sans: the UI font has ASCII alone) */
        c = cs_ascii(c);
    if (jn < sizeof jv - 1)
        jv[jn++] = c;
}

unsigned char json_feed(void)
{
    static unsigned char c;
    static unsigned int u, n;
    static const unsigned char *b;
    b = jb;
    n = jlen;
    if (!b) {
        jd = jstr = jesc = jkey = jexp = jw = 0;
        jobj = 0;
        jr = 0;
        cs_dec_reset();
        return 0;
    }
    while (n--) {
        c = *b++;
        if (jstr) {
            if (jesc) {
                if (jesc > 1) {         /* \uXXXX */
                    juc = juc << 4 | hex(c);
                    if (++jesc == 6) {
                        jesc = 0;
                        jput(juc);
                    }
                    continue;
                }
                jesc = 0;
                if (c == 'u') {
                    jesc = 2;
                    juc = 0;
                    continue;
                }
                jput(c == 'n' || c == 't' || c == 'r' ? ' ' : c);
                continue;
            }
            if (c == '\\') {
                jesc = 1;
                continue;
            }
            if (c == '"') {
                jstr = 0;
                if (jkey) {
                    jk[jn] = 0;
                    jkey = 0;
                    jw = 0;
                    if (jd == 2) {
                        jw = !strcmp(jk, "lat") ? 1 : !strcmp(jk, "lon") ? 2 : !strcmp(jk, "display_name") ? 3
                            : !strcmp(jk, "boundingbox") ? 4 : 0;
                        if (jw == 4)
                            jbb = 0;
                    }
                } else {
                    jv[jn] = 0;
                    if ((jd == 2 && jw && jw < 4) || (jd == 3 && jw == 4))
                        jval();
                    if (jd == 2)
                        jw = 0;
                }
                continue;
            }
            if (c < 128) {
                jput(c);
                continue;
            }
            u = cs_dec(c);
            if (u)
                jput(u);
            continue;
        }
        switch (c) {
        case '"':
            jstr = 1;
            jn = 0;
            jkey = jexp && (jobj >> jd & 1);
            jexp = 0;
            break;
        case '{':
        case '[':
            ++jd;
            if (jd < 8) {
                if (c == '{')
                    jobj |= 1 << jd;
                else
                    jobj &= ~(1 << jd);
            }
            jexp = c == '{';
            if (jd == 2 && c == '{' && nres < NRES) {
                jr = rs + nres;
                memset(jr, 0, sizeof *jr);
                jhave = 0;
                memset(jbox, 0, sizeof jbox);
            }
            break;
        case '}':
        case ']':
            if (jd == 2 && c == '}' && jr) {
                if (jhave == 3) {
                    g_lat = jbox[0];
                    g_lat2 = jbox[1];
                    g_lon = jbox[2];
                    g_lon2 = jbox[3];
                    jr->z = 15;
                    if (jbox[0] || jbox[1])
                        jr->z = callb(ov3bank, geo_fit);
                    if (!jr->name[0])
                        strcpy(jr->name, "?");
                    ++nres;
                }
                jr = 0;
            }
            if (jd == 3 && jw == 4)
                jw = 0;
            if (jd)
                --jd;
            jexp = 0;
            break;
        case ',':
            jexp = 1;
            break;
        }
    }
    return 0;
}
