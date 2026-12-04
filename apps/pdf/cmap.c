/* Veranda PDF: the ToUnicode CMaps (overlay 8 on the X16; DECISIONS
   V583, V584). After font.c has made a font's table:

   - a simple font (Type1, TrueType, Type3) with /ToUnicode: each code
     the CMap maps (bfchar, bfrange with a first character or an array of
     them) gets the character's byte in Veranda's set; a subset font
     without an encoding (FF_GID: its codes are the subset's glyphs) shows
     '?' for the codes its CMap lacks. Its widths stay font.c's.
   - a Type0 font (FF_CID) with /ToUnicode: a table of its codes (two
     bytes: Identity-H and -V, and an embedded CMap's codespace of two
     bytes; one byte when that codespace is one), sorted, up to CTN of
     them, each with its byte and its width (/W of its descendant font by
     CID, Identity's CID being the code; /DW for the rest), kept in a RAM
     bank (ct_put, NCT tables) for lex.c's lookup. A Type0 font without
     ToUnicode stays FF_CID: its text is left out with a note.

   A character to the set (umap): ASCII as it is, the set's own letters
   (Polish ...), ligatures fi fl ff ffi ffl, the ellipsis, TM, per mille
   as several (font.c's multi[]), bullets as the middle dot (lex.c's
   list items), spaces as a space, combining marks left out, the rest the
   set's nearest (vrcs's cs_near: the letter without its mark, quotes and
   dashes as ASCII) or '?'.

   MIT licence (see LICENSE). */
#include <string.h>
#include "pdf.h"
#ifdef PDF_HOST
unsigned char cs_byte(unsigned int u);
unsigned char cs_near(unsigned int u);
#else
#include <vrcs.h>
#pragma code-name ("OVERLAY8")
#pragma rodata-name ("OVL8RO")
#pragma bss-name ("OVL8BSS")
#pragma static-locals (on)
#endif

void tok_reset(void);
u8 FASTCALL sc_load_x(u16 obj, u32 base);
extern u8 wlvl;

static u8 tab[CTN * 4];                 /* the table being made: codes (u16), bytes, widths */
#define TC(i) (((u16 *)tab)[i])
#define TB(i) (tab[CTN * 2 + (i)])
#define TW(i) (tab[CTN * 3 + (i)])
static u16 nt;
static u8 cid, two, gid;
static u16 turef, encref, dref, wref;
static s32 dw;
static u8 dinl;                         /* the descendant font inline (in DescendantFonts' array) */
static u8 darr;                         /* DescendantFonts' reference in an array (else an array object's) */
static u8 ctnext;

/*---------------------------------------------------------------
  a character to the set
 ---------------------------------------------------------------*/
static u8 FASTCALL umap(u16 u)
{
    u8 r;
    if (u < 0x20)
        return u == 9 ? ' ' : 0;
    if (u < 0x7F)
        return (u8)u;
    if (u >= 0x300 && u < 0x370 || u == 0x200B || u == 0xFEFF || u == 0xAD)
        return 0;                       /* (combining marks, zero-width, a soft hyphen) */
    if (u == 0xA0 || u >= 0x2000 && u <= 0x200A || u == 0x202F || u == 0x3000)
        return ' ';
    switch (u) {
    case 0xFB00: return 0x82;
    case 0xFB01: return 0x80;
    case 0xFB02: return 0x81;
    case 0xFB03: return 0x83;
    case 0xFB04: return 0x84;
    case 0x2026: return 0x85;
    case 0x2122: return 0x86;
    case 0x2030: return 0x87;
    case 0x2022: case 0x2023: case 0x2043: case 0x2219: case 0x25AA: case 0x25AB: case 0x25A0: case 0x25A1:
    case 0x25CF: case 0x25CB: case 0x25E6: case 0x25C6: case 0x25C7: case 0x2027: case 0x2024:
        return 0xB7;                    /* (bullets: lex.c's list items) */
    case 0x2212: return '-';
    case 0x2044: case 0x2215: return '/';
    }
    r = cs_byte(u);
    if (r >= 0xA0)
        return r;
    return cs_near(u);
}

/*---------------------------------------------------------------
  the table: codes sorted
 ---------------------------------------------------------------*/
static u16 FASTCALL tfind(u16 c)       /* the first entry >= c */
{
    u16 lo = 0, hi = nt, mid;
    if (nt && TC(nt - 1) < c)
        return nt;
    while (lo < hi) {
        mid = (lo + hi) >> 1;
        if (TC(mid) < c)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

static void FASTCALL tput(u16 c, u8 b)
{
    u16 i;
    if (!cid) {                         /* a simple font: its map */
        if (c < 256)
            fmap[c] = b;
        return;
    }
    i = tfind(c);
    if (i < nt && TC(i) == c) {
        TB(i) = b;
        return;
    }
    if (nt == CTN)
        return;                         /* (full: the code shows '?') */
    if (i < nt) {
        memmove(&TC(i + 1), &TC(i), (nt - i) * 2);
        memmove(&TB(i + 1), &TB(i), nt - i);
        memmove(&TW(i + 1), &TW(i), nt - i);
    }
    TC(i) = c;
    TB(i) = b;
    TW(i) = 0;
    ++nt;
}

/*---------------------------------------------------------------
  the CMap's tokens
 ---------------------------------------------------------------*/
static u16 FASTCALL code(void)          /* a string token as a code (its last two bytes) */
{
    u8 n = (u8)tnum;
    if (!n)
        return 0;
    if (n == 1)
        return (u8)tname[0];
    return (u8)tname[n - 2] << 8 | (u8)tname[n - 1];
}

/* a destination (UTF-16BE in tname, tnum bytes), its last unit + add */
static u8 FASTCALL dest(u16 add)
{
    u8 n = (u8)tnum;
    u16 u0, u1, u2;
    const u8 *t = (const u8 *)tname;
    if (n == 1)
        return umap(t[0] + add);
    if (n < 2)
        return '?';
    u0 = t[0] << 8 | t[1];
    if (n == 2)
        return umap(u0 + add);
    if (u0 >= 0xD800 && u0 < 0xE000)
        return '?';                     /* (past U+FFFF) */
    u1 = (t[2] << 8 | t[3]) + (n == 4 ? add : 0);
    if (n == 4 && u0 == 'f') {
        if (u1 == 'i')
            return 0x80;
        if (u1 == 'l')
            return 0x81;
        if (u1 == 'f')
            return 0x82;
    }
    if (n == 6 && u0 == 'f' && u1 == 'f') {
        u2 = t[4] << 8 | t[5];
        if (u2 == 'i')
            return 0x83;
        if (u2 == 'l')
            return 0x84;
    }
    return umap(u0);
}

#define CM_NONE  0
#define CM_SPACE 1
#define CM_CHAR  2
#define CM_RANGE 3

/* the CMap stream ref (the area, the reader there): its mappings into
   the table (mode 0), or its codespace's length (mode 1: two) */
static void FASTCALL cmap_read(u16 ref, u8 mode)
{
    u8 st = CM_NONE, k = 0, inarr = 0, first = 1;
    u16 a = 0, b = 0, c, guard = 0;
    if (sc_load_x(ref, 0) == 0xFF)
        return;
    tok_reset();
    for (;;) {
        if (!++guard)
            busy();
        if (tok() == T_EOF)
            break;
        if (ttype == T_KW) {
            if (!strcmp(tname, "begincodespacerange"))
                st = CM_SPACE;
            else if (!strcmp(tname, "beginbfchar"))
                st = CM_CHAR;
            else if (!strcmp(tname, "beginbfrange"))
                st = CM_RANGE;
            else if (!memcmp(tname, "end", 3))
                st = CM_NONE;
            k = 0;
            continue;
        }
        if (st == CM_NONE || mode && st != CM_SPACE)
            continue;
        if (ttype == T_LBR) {
            inarr = 1;
            continue;
        }
        if (ttype == T_RBR) {
            inarr = 0;
            k = 0;
            continue;
        }
        if (ttype != T_STR)
            continue;
        if (st == CM_SPACE) {
            if (mode && !k && first) {  /* (the first range's length) */
                two = tnum >= 2;
                first = 0;
            }
            k ^= 1;
        } else if (st == CM_CHAR) {
            if (!k) {
                a = code();
                k = 1;
            } else {
                tput(a, dest(0));
                k = 0;
            }
        } else if (inarr) {             /* bfrange's array: a destination each */
            if (a <= b) {
                tput(a, dest(0));
                if (a == 0xFFFF)
                    b = 0;
                ++a;
            }
        } else if (k == 0) {
            a = code();
            k = 1;
        } else if (k == 1) {
            b = code();
            k = 2;
        } else {
            if (b >= a) {
                b -= a;
                if (b > CTN)            /* (a range wider than a table: its start) */
                    b = CTN;
                for (c = 0; c <= b; ++c)
                    tput(a + c, dest(c));
            }
            k = 0;
        }
    }
}

/*---------------------------------------------------------------
  the font's dictionaries
 ---------------------------------------------------------------*/
static u8 wbase, wq;                    /* /W: its array's level; the numbers queued */
static u8 wlast;                        /* (the last number's level) */
static s32 wv[3];
static u16 wc;                          /* the next CID of an inner array */

static void FASTCALL wset(u16 c, s32 w)
{
    u16 i = tfind(c);
    if (i < nt && TC(i) == c)
        TW(i) = w <= 0 ? 1 : w >= 1020 ? 255 : (u8)(w >> 2);
}

static void FASTCALL wnum(u8 lv)
{
    u16 i, e;
    if (ttype != T_NUM)
        return;
    if (lv == wbase) {
        if (wlast != wbase)
            wq = 0;
        wv[wq++] = tnum;
        if (wq == 3) {                  /* first last width */
            e = wv[1] > 65535L ? 65535U : (u16)wv[1];
            for (i = tfind((u16)wv[0]); i < nt && TC(i) <= e; ++i)
                wset(TC(i), wv[2]);
            wq = 0;
        }
    } else if (lv == wbase + 1) {      /* first [widths] */
        if (wlast == wbase) {
            wc = wq ? (u16)wv[wq - 1] : 0;
            wq = 0;
        }
        wset(wc++, tnum);
    }
    wlast = lv;
}

static void ev_t0(void)
{
    if (wdep == 1) {
        if (key(1, "ToUnicode") && wev == EV_REF)
            turef = tnum;
        else if (key(1, "Encoding")) {
            if (wev == EV_REF)
                encref = tnum;
            else if (ttype == T_NAME && !strstr(tname, "Identity") && !strstr(tname, "UCS2")
                     && !strstr(tname, "UTF16"))
                two = 0;                /* (a predefined CMap of one byte: hardly ever) */
        } else if (key(1, "DescendantFonts")) {
            if (wev == EV_REF && !dref) {
                dref = tnum;
                darr = warr;
            }
            else if (wev == EV_DICT)
                dinl = 1;
        }
    } else if (wdep == 2 && key(1, "DescendantFonts")) {
        if (key(2, "DW") && ttype == T_NUM)
            dw = tnum;
        else if (key(2, "W")) {
            if (wev == EV_REF)
                wref = tnum;
            else
                wnum(wlvl);
        }
    }
}

static void ev_desc(void)               /* the descendant font (an object) */
{
    if (wdep == 1) {
        if (key(1, "DW") && ttype == T_NUM)
            dw = tnum;
        else if (key(1, "W")) {
            if (wev == EV_REF)
                wref = tnum;
            else
                wnum(wlvl);
        }
    }
}

static void ev_dref(void)               /* DescendantFonts an array object: its first font */
{
    if (wdep == 0 && wev == EV_REF && !dref)
        dref = tnum;
}

static void ev_w(void)                  /* /W an array object */
{
    wnum(wlvl);
}

static void ev_uni(void)
{
    if (wdep == 1 && key(1, "ToUnicode") && wev == EV_REF)
        turef = tnum;
}

void FASTCALL cmap(u8 i)
{
    struct fnt *f = &cfnt;
    u16 k;
    cid = (f->flags & FF_CID) != 0;
    gid = (f->flags & FF_GID) != 0;
    two = 1;
    turef = encref = dref = wref = 0;
    dinl = darr = 0;
    dw = 1000;
    nt = 0;
    wq = 0;
    wlast = 0;
    if (!cid) {
        evh = ev_uni;
        scan(f->obj);
        if (!turef)
            return;
        if (gid)
            memset(fmap, '?', 256);
        cmap_read(turef, 0);
        fm_put(f->slot);
        return;
    }
    wbase = 4;                          /* (the font, DescendantFonts' array, its font, W) */
    evh = ev_t0;
    scan(f->obj);
    if (!turef)
        return;                         /* (its codes cannot be read: FF_CID, a note) */
    if (dref && !darr) {                /* (DescendantFonts an array object) */
        k = dref;
        dref = 0;
        evh = ev_dref;
        scan(k);
        if (!dref)
            dref = k;
    }
    if (encref)
        cmap_read(encref, 1);
    cmap_read(turef, 0);
    if (dinl) {                         /* the widths: W read again, the table there now */
        wq = 0;
        wlast = 0;
        evh = ev_t0;
        scan(f->obj);
    } else if (dref) {
        wbase = 2;
        evh = ev_desc;
        scan(dref);
    }
    if (wref) {
        wbase = 1;
        wq = 0;
        wlast = 0;
        evh = ev_w;
        scan(wref);
    }
    dw = dw <= 0 ? 1 : dw >= 1020 ? 255 : dw >> 2;
    for (k = 0; k < nt; ++k)
        if (!TW(k))
            TW(k) = (u8)dw;
    k = ctnext++ & (NCT - 1);
    ct_put((u8)k, tab);
    ctn[k] = nt;
    ctdw[k] = (u8)dw;
    ctobj[k] = f->obj;
    f->cslot = (u8)k;
    f->flags = FF_TAB | (two ? FF_TWO : 0);
}
