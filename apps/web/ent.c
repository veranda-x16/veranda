/* Veranda Web: the named entities' tables and the charsets' names
   (DECISIONS V341, V461, V462): tables.h's (apps/web/mktab.py).

   Built three times (V461), a table each, beside entl.s (the lookup, in
   assembly) in the same overlay: overlay 6 (this, ENT_A: the common
   names, Latin-1's and Latin Extended-A's letters; and the charsets'
   names), overlay 14 (ENT_B: HTML 4's Greek letters, arrows, mathematics
   and symbols), overlay 11 (ENT_C: HTML 5's punctuation and symbol
   names). On the PC (tests/web_host.c, its builds entb.c and entc.c) the
   lookup is this file's C, entl.s's steps.

   MIT licence (see LICENSE). */
#include <string.h>
#include "web.h"
#if defined(ENT_B)
#pragma rodata-name ("OVL14RO")
#define ENT_FN ent_find_b
#define TAB ent_tab_b
#define HI ent_hi_b
#elif defined(ENT_C)
#pragma rodata-name ("OVL11RO")
#define ENT_FN ent_find_c
#define TAB ent_tab_c
#define HI ent_hi_c
#else
#pragma code-name ("OVERLAY6")
#pragma rodata-name ("OVL6RO")
#pragma bss-name ("OVL6BSS")
#define ENT_FN ent_find_o
#define TAB ent_tab
#define HI ent_hi
#define WEB_CSN
unsigned int __fastcall__ ent_find_b(unsigned char n), ent_find_c(unsigned char n);
#endif
#define WEB_ENT
#include "tables.h"

#ifndef __CC65__
/* ename's first n letters: the entity's code point, 0 none (entl.s's) */
unsigned int __fastcall__ ENT_FN(unsigned char n)
{
    const unsigned char *p = TAB;
    unsigned char h, k, g;
    unsigned int u;
#if !defined(ENT_B) && !defined(ENT_C)
    unsigned char x = 0xFF;
    for (p = ent_sfx, k = 0; *p; p += 1 + *p, ++k)     /* (its accent's name: Aacute ... zdot) */
        if (*p == n - 1 && !memcmp(p + 1, ename + 1, n - 1)) {
            x = k;
            break;
        }
    p = TAB;
#endif
    while ((h = *p) != 0xFF) {
        k = h & 15;
        g = h >> 4;
#if !defined(ENT_B) && !defined(ENT_C)
        if (!k) {
            if (p[1] == ename[0] && p[2] == x)
                return p[3] | (unsigned int)HI[g] << 8;
            p += 4;
            continue;
        }
#endif
        if (k == n && !memcmp(p + 2, ename + 1, n - 1)) {
            if (p[1] == ename[0])
                return p[1 + n] | (unsigned int)(g == 15 ? 3 : HI[g]) << 8;
#if defined(ENT_B)
            if (g == 15 && p[1] == (ename[0] | 32))     /* (a Greek letter's capital) */
                return (p[1 + n] | 0x300) - 32;
#endif
        }
        p += k + 2;
    }
#if !defined(ENT_B) && !defined(ENT_C)
    u = ent_find_b(n);
    return u ? u : ent_find_c(n);
#else
    (void)u;
    return 0;
#endif
}
#endif

#if !defined(ENT_B) && !defined(ENT_C)
/* a charset's name (lower case; its "-" and "_" left out in place, V462:
   mktab.py's cs_norm): CS_*, 0xFF not one known */
unsigned char __fastcall__ cs_find_o(char *s)
{
    static const unsigned char *p;
    static char *d, *t;
    static unsigned char n;
    for (d = t = s; *t; ++t)
        if (*t != '-' && *t != '_')
            *d++ = *t;
    *d = 0;
    n = d - s;
    for (p = cs_names; *p; p += 2 + *p)
        if (*p == n && !memcmp(p + 1, s, n))
            return p[1 + n];
    return 0xFF;
}
#endif
