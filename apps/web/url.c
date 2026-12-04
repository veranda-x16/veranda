/* Veranda Web: addresses (overlay 4; DECISIONS V340).

   Veranda Gemini's url.c (V118: RFC 3986 section 5.2, checked there on
   all of section 5.4's examples), its limit raised to 1 KB: a link's
   address resolved against the page's (its <base href>, itself resolved
   against the page's address, when it has one), a Location against the
   address asked, an address typed: one with "://" as it is, a host
   (a dot, no space) given "http://", words a FrogFind search
   ("http://frogfind.com/?q=", the words in UTF-8, percent-encoded).
   A fragment is dropped. u_ret: U_HTTP (http, https), U_OTHER (another
   scheme: mailto:, gemini: ...), U_BAD.

   Its buffers are in this overlay's bank; it reads rel, cur and hurl in
   main RAM and writes hurl.

   The links visited (V364): an address opened is a bit set of 32,768 in
   crcbank ($B000-$BFFF; CRC-32's table is at $A000), its CRC-32's low 15
   bits; a page's link is visited when its address, resolved, has its bit
   (a few hundred pages read: a false one now and then, as a Bloom filter
   of one hash, and no harm: a dotted underline).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrcs.h>
#include "web.h"
void crc_start(void);
void __fastcall__ crc_add(const void *buf, unsigned int n);
unsigned long crc_end(void);
extern unsigned char crcbank;
#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")
#pragma bss-name ("OVL4BSS")

static char base[URLMAX], t[URLMAX + 8], out[URLMAX + 8], res[URLMAX + 8];

static unsigned char __fastcall__ lower(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

static unsigned char __fastcall__ alpha(unsigned char c)
{
    c = lower(c);
    return c >= 'a' && c <= 'z';
}

#define H_SCHEME 1
#define H_AUTH   2
#define H_QUERY  4
struct parts {
    const char *s, *a, *p, *q;
    unsigned int sn, an, pn, qn;
    unsigned char has;
};
static struct parts B, R;

static void __fastcall__ split(const char *u, struct parts *x)
{
    const char *e;
    memset(x, 0, sizeof *x);
    e = u;
    if (alpha(*e)) {
        while (alpha(*e) || (*e >= '0' && *e <= '9') || *e == '+' || *e == '-' || *e == '.')
            ++e;
        if (*e == ':') {
            x->s = u;
            x->sn = e - u;
            x->has = H_SCHEME;
            u = e + 1;
        }
    }
    if (u[0] == '/' && u[1] == '/') {
        u += 2;
        for (e = u; *e && *e != '/' && *e != '?' && *e != '#'; ++e)
            ;
        x->a = u;
        x->an = e - u;
        x->has |= H_AUTH;
        u = e;
    }
    for (e = u; *e && *e != '?' && *e != '#'; ++e)
        ;
    x->p = u;
    x->pn = e - u;
    u = e;
    if (*u == '?') {
        for (e = ++u; *e && *e != '#'; ++e)
            ;
        x->q = u;
        x->qn = e - u;
        x->has |= H_QUERY;
    }
}

/* the dot segments of the path in t removed, into out (RFC 3986, 5.2.4) */
static void dots(void)
{
    char *i = t, *o = out;
    char *k;
    while (*i) {
        if (!memcmp(i, "../", 3))
            i += 3;
        else if (!memcmp(i, "./", 2))
            i += 2;
        else if (!memcmp(i, "/./", 3))
            i += 2;
        else if (!strcmp(i, "/."))
            i[1] = 0;
        else if (!memcmp(i, "/../", 4) || !strcmp(i, "/..")) {
            if (i[3])
                i += 3;
            else {
                i += 2;
                *i = '/';
            }
            while (o > out && *--o != '/')
                ;
            *o = 0;
        } else if (!strcmp(i, ".") || !strcmp(i, ".."))
            *i = 0;
        else {
            k = i + 1;
            while (*k && *k != '/')
                ++k;
            while (i < k)
                *o++ = *i++;
            *o = 0;
        }
    }
    *o = 0;
}

static char *__fastcall__ cat(char *d, const char *s, unsigned int n)
{
    memcpy(d, s, n);
    d[n] = 0;
    return d + n;
}

/* r resolved against base into res; u_ret */
static void __fastcall__ resolve(const char *r)
{
    char *d = res;
    unsigned int n, qn, an;
    const char *q, *sc, *au;
    unsigned char sn, i, qhas;
    split(base, &B);
    split(r, &R);
    u_ret = U_BAD;
    res[0] = 0;
    if (!(R.has & H_SCHEME) && !(B.has & H_SCHEME))
        return;
    t[0] = 0;
    if (R.pn >= URLMAX || B.pn >= URLMAX)
        return;
    qhas = R.has & H_QUERY;
    q = R.q;
    qn = R.qn;
    au = R.a;
    an = R.an;
    if (R.has & (H_SCHEME | H_AUTH)) {
        cat(t, R.p, R.pn);
    } else if (!R.pn) {
        cat(t, B.p, B.pn);
        if (!qhas) {
            qhas = B.has & H_QUERY;
            q = B.q;
            qn = B.qn;
        }
    } else if (R.p[0] == '/') {
        cat(t, R.p, R.pn);
    } else {
        if (B.pn + R.pn >= URLMAX)
            return;
        if ((B.has & H_AUTH) && !B.pn)
            strcpy(t, "/");
        else {
            for (n = B.pn; n && B.p[n - 1] != '/'; --n)
                ;
            cat(t, B.p, n);
        }
        n = strlen(t);
        cat(t + n, R.p, R.pn);
    }
    dots();
    if (R.has & H_SCHEME) {
        sc = R.s;
        sn = R.sn;
    } else {
        sc = B.s;
        sn = B.sn;
        if (!(R.has & H_AUTH))
            au = B.a, an = B.an;
    }
    if (sn > 10)
        return;
    for (i = 0; i < sn; ++i)
        t[i] = lower(sc[i]);
    t[sn] = 0;
    u_ret = !strcmp(t, "http") || !strcmp(t, "https") ? U_HTTP : U_OTHER;
    if (u_ret == U_HTTP && !out[0])
        strcpy(out, "/");               /* (http://host is http://host/) */
    if (strlen(out) + an + qn + sn + 6 >= URLMAX) {
        u_ret = U_BAD;
        return;
    }
    d = cat(d, t, sn);
    *d++ = ':';
    if ((R.has & H_AUTH) || (!(R.has & H_SCHEME) && (B.has & H_AUTH))) {
        *d++ = '/';
        *d++ = '/';
        for (i = 0; i < an; ++i)
            *d++ = lower(au[i]);
    }
    d = cat(d, out, strlen(out));
    if (qhas) {
        *d++ = '?';
        d = cat(d, q, qn);
    }
    *d = 0;
}



void u_resolve_o(void)
{
    u_based = 0;
    strcpy(base, cur);
    if (h_base != 0xFFFFFFUL && heap_get(h_base, hurl)) {
        resolve(hurl);                  /* (the page's <base href>, against its address) */
        if (u_ret == U_HTTP)
            strcpy(base, res);
    }
    resolve(rel);
    if (u_ret != U_BAD)
        strcpy(hurl, res);
}

void u_redirect_o(void)
{
    u_based = 0;
    strcpy(base, hurl);
    resolve(rel);
    if (u_ret == U_HTTP)
        strcpy(hurl, res);
}

/* s's bit (a string below $A000): its byte in crcbank, *m its mask */
static unsigned int __fastcall__ vbit(const char *s, unsigned char *m)
{
    unsigned int c;
    crc_start();
    crc_add(s, strlen(s));
    c = (unsigned int)crc_end() & 0x7FFF;
    *m = 1 << (c & 7);
    return 0xB000 + (c >> 3);
}

void __fastcall__ u_visit_o(const char *s)
{
    unsigned char m, b;
    unsigned int a = vbit(s, &m);
    BankCopy((void *)a, &b, 1, crcbank, 0);
    b |= m;
    BankCopy(&b, (void *)a, 1, 0, crcbank);
}

/* link i: visited (its address resolved against the page's base, made
   once a page: it costs hurl, given back as cur) */
unsigned char __fastcall__ u_visited_o(unsigned int i)
{
    unsigned char m, b;
    unsigned int a;
    if (!u_based) {
        strcpy(base, cur);
        if (h_base != 0xFFFFFFUL && heap_get(h_base, hurl)) {
            resolve(hurl);
            if (u_ret == U_HTTP)
                strcpy(base, res);
            strcpy(hurl, cur);
        }
        u_based = 1;
    }
    if (link_get(i, rel) == 0xFF)
        return 0;
    resolve(rel);
    if (u_ret != U_HTTP)
        return 0;
    strcpy(rel, res);
    a = vbit(rel, &m);
    BankCopy((void *)a, &b, 1, crcbank, 0);
    return (b & m) != 0;
}

static const char hexd[] = "0123456789ABCDEF";

void u_typed_o(void)
{
    char *s = rel, *e, *d;
    unsigned char c, k, u[3];
    while (*s == ' ')
        ++s;
    for (e = s + strlen(s); e > s && e[-1] == ' '; --e)
        ;
    *e = 0;
    base[0] = 0;
    if (!memcmp(s, "veranda:", 8)) {  /* (a page of ours: Bookmarks, Settings, help; V376) */
        strcpy(res, s);
        u_ret = U_HTTP;
    } else if (strstr(s, "://")) {
        resolve(s);
    } else if (!strchr(s, ' ') && (strchr(s, '.') || !memcmp(s, "localhost", 9))) {
        strcpy(t, "http://");
        strncat(t, s, URLMAX - 9);
        resolve(t);
    } else {
        strcpy(t, ffbase);
        strcat(t, "?q=");
        d = t + strlen(t);
        while ((c = *s++) != 0 && d < t + URLMAX - 10) {
            if (c == ' ')
                *d++ = '+';
            else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.'
                     || c == '_' || c == '~')
                *d++ = c;
            else {
                for (k = c < 0x80 ? (u[0] = c, 1) : cs_utf8(c, (char *)u), c = 0; c < k; ++c) {
                    *d++ = '%';
                    *d++ = hexd[u[c] >> 4];
                    *d++ = hexd[u[c] & 15];
                }
            }
        }
        *d = 0;
        resolve(t);
    }
    if (u_ret != U_BAD)
        strcpy(hurl, res);
}
