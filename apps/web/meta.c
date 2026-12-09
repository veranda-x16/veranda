/* Veranda Web: a <meta> refresh (DECISIONS V463): meta.s's steps in C, for
   the PC (tests/web_host.c builds it with the tokenizer; the program
   assembles meta.s into overlay 4). Its content is read as an address
   (html.c: into rel, its case kept), its first 255 bytes looked at.
   tests/web_model.py's do_refresh is the two's model.

   MIT licence (see LICENSE). */
#include <string.h>
#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")
#pragma bss-name ("OVL4BSS")
#include "web.h"
#include "html.h"

static unsigned char i, n;
static const char moves[] = "This page moves on to: ";

/* rel[i] is one of set's */
static unsigned char __fastcall__ isin(const char *set)
{
    return i < n && rel[i] && strchr(set, rel[i]);
}

static void __fastcall__ skip(const char *set)
{
    while (isin(set))
        ++i;
}

/* "N", "N; url=X", "N, X", X quoted or not: with an address, a block of
   its own, "This page moves on to: " and the address, as written (60 bytes
   shown), its link; h_refresh that link + 1, h_rdelay N, 99 at most
   (ui.c follows it after N seconds when N <= 5) */
void __fastcall__ meta_o(unsigned char u)
{
    static unsigned char c, d, j;
    static unsigned int e;
    (void)u;
    n = rn > 255 ? 255 : rn;
    i = 0;
    for (d = 0; i < n && rel[i] >= '0' && rel[i] <= '9'; ++i)
        if (d < 10)
            d = d * 10 + rel[i] - '0';
    skip(".0123456789");
    skip(" ;,");
    j = i;
    if (n - i >= 3 && (rel[i] | 32) == 'u' && (rel[i + 1] | 32) == 'r' && (rel[i + 2] | 32) == 'l') {
        i += 3;
        skip(" ");
        if (i < n && rel[i] == '=') {
            ++i;
            skip(" ");
        } else
            i = j;
    }
    e = rn;
    if (i < n && (rel[i] == '"' || rel[i] == '\'')) {
        for (c = rel[i++], e = i; e < rn && rel[e] != c; ++e)
            ;
    }
    if (i >= e || doc_links >= LINKMAX)
        return;
    FLUSH();
    wl = 0;
    rn = e - i;
    memmove(rel, rel + i, rn);
    for (j = 0; moves[j]; ++j)
        chr_(moves[j]);
    wloff = heap_add(rel, rn);
    if (wloff != BADOFF) {
        h_refresh = doc_links + 1;      /* (want_link gives it this number) */
        h_rdelay = d;
    }
    wl = 1;
    for (j = 0; j < rn && j < 60; ++j) {
        c = rel[j];
        chr_(c >= ' ' && c < 127 ? c : '?');
    }
    wl = 0;
    FLUSH();
}
