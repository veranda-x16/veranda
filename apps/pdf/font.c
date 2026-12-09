/* Veranda PDF: the fonts (overlay 5 on the X16; DECISIONS V552). A
   font's table: for each code (a byte of a string shown) the byte of
   Veranda's set (ISO-8859-16) that shows it, $80-$8F several characters
   (multi[]), 0 nothing; and its width in 1/250 em (the layout's spaces).

   The encoding: /Encoding a name (WinAnsiEncoding, StandardEncoding,
   MacRomanEncoding, PDFDocEncoding as WinAnsi), or a dictionary (in the
   font or an object of its own) with /BaseEncoding and /Differences, the
   glyph names looked up in enc.h's sorted list (mkenc.py), uniXXXX and
   uXXXX names by the set's table (vrcs: cs_byte, else cs_near). Without
   one: StandardEncoding for Type 1, WinAnsi for TrueType; Symbol and
   ZapfDingbats '?'. /Subtype /Type0 (two-byte codes, CID fonts): FF_CID,
   and a ToUnicode CMap FF_UNI: cmap.c reads them (stage 2). The widths: /FirstChar and
   /Widths (in the font or an array object), else Helvetica's by the
   character (Courier: 600), else 500.

   MIT licence (see LICENSE). */
#include <string.h>
#include "pdf.h"
#ifdef PDF_HOST
unsigned char cs_byte(unsigned int u);
unsigned char cs_near(unsigned int u);
#else
#include <vrcs.h>
#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVL5RO")
#pragma bss-name ("OVL5BSS")
#pragma static-locals (on)
#endif
#include "enc.h"

#ifdef PDF_HOST
u8 fmap[256], fwid[256];
#endif

static u8 set_[32];                     /* the codes the Differences set */
static const u8 bit[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };
static u8 base, sub, cour, sym, times, haswid, nextc, hasenc, subset, uni, t3;
static s32 fmx;                         /* a Type 3 font's FontMatrix's first number, 8.8 x 1000 */
static u16 nwid;
static u16 encref, widref;
static s32 firstc;

#define B_NONE 0
#define B_STD  1
#define B_WIN  2
#define B_MAC  3

static u8 basename(const char *n)
{
    if (!strcmp(n, "WinAnsiEncoding") || !strcmp(n, "PDFDocEncoding"))
        return B_WIN;
    if (!strcmp(n, "StandardEncoding"))
        return B_STD;
    if (!strcmp(n, "MacRomanEncoding") || !strcmp(n, "MacExpertEncoding"))
        return B_MAC;
    return B_NONE;
}

static int hexn(const char *s, u8 n, u16 *v)
{
    u8 i;
    char c;
    *v = 0;
    for (i = 0; i < n; ++i) {
        c = s[i];
        if (c >= '0' && c <= '9')
            c -= '0';
        else if (c >= 'A' && c <= 'F')
            c -= 'A' - 10;
        else if (c >= 'a' && c <= 'f')
            c -= 'a' - 10;
        else
            return 0;
        *v = *v << 4 | c;
    }
    return s[n] == 0 || s[n] == '.' || s[n] == '_';
}

/* a glyph name's byte */
static u8 glyph(char *n)
{
    int lo = 0, hi = NNAMES - 1, mid, r;
    u16 u;
    char *p;
    if (!n[0])
        return '?';
    if (n[0] == 'u' && n[1] == 'n' && n[2] == 'i' && hexn(n + 3, 4, &u))
        goto uni;
    if (n[0] == 'u' && (hexn(n + 1, 4, &u) || hexn(n + 1, 5, &u)))
        goto uni;
    p = strchr(n + 1, '.');             /* a.sc, one.oldstyle, f_i ...: the base */
    if (p)
        *p = 0;
    if (!n[1])
        return n[0] >= 0x20 && n[0] < 0x7F ? n[0] : '?';
    while (lo <= hi) {
        mid = (lo + hi) >> 1;
        r = strcmp(n, g_names + g_off[mid]);
        if (!r)
            return g_byte[mid];
        if (r < 0)
            hi = mid - 1;
        else
            lo = mid + 1;
    }
    if (!strcmp(n, "f_i"))
        return 0x80;
    if (!strcmp(n, "f_l"))
        return 0x81;
    return '?';
uni:
    if (u >= 0x20 && u < 0x7F)
        return (u8)u;
    if (u == 0xFB01)
        return 0x80;
    if (u == 0xFB02)
        return 0x81;
    if (u == 0x2026)
        return 0x85;
    r = cs_byte(u);
    if (r >= 0xA0)
        return r;
    r = cs_near(u);
    return r ? r : '?';
}

static void diff(void)
{
    if (ttype == T_NUM) {
        nextc = tnum < 0 ? 0 : tnum > 255 ? 255 : tnum;
    } else if (ttype == T_NAME) {
        fmap[nextc] = glyph(tname);
        set_[nextc >> 3] |= bit[nextc & 7];
        if (nextc < 255)
            ++nextc;
    }
}

static void wid(void)
{
    if (ttype == T_NUM) {
        if (nwid < 256)
            fwid[nwid++] = tnum <= 0 ? 0 : tnum >= 1020 ? 255 : (u8)(tnum >> 2);
        haswid = 1;
    }
}

/* the encoding's dictionary, its keys at depth b + 1 */
static void enc(u8 b)
{
    if (wdep != b + 1)
        return;
    if (key(b + 1, "BaseEncoding") && ttype == T_NAME)
        base = basename(tname);
    else if (key(b + 1, "Differences") && warr)
        diff();
}

static void ev_enc(void)
{
    enc(0);
}

static void ev_wid(void)
{
    if (wdep == 0 && warr)
        wid();
}

static u8 cid;
static void ev_font(void)
{
    if (wdep == 1) {
        if (warr && ttype == T_NUM && key(1, "Widths")) {    /* (the usual leaf first: V587) */
            wid();
            return;
        }
        if (key(1, "Subtype") && ttype == T_NAME) {
            if (!strcmp(tname, "Type0"))
                cid = 1;
            else if (!strcmp(tname, "TrueType"))
                sub = 1;
            else if (!strcmp(tname, "Type3"))
                t3 = 1;
        } else if (key(1, "Encoding")) {
            hasenc = 1;
            if (ttype == T_NAME) {
                base = basename(tname);
                if (!base && (!strcmp(tname, "Identity-H") || !strcmp(tname, "Identity-V")))
                    cid = 1;
            } else if (wev == EV_REF)
                encref = tnum;
        } else if (key(1, "BaseFont") && ttype == T_NAME) {
            if (strstr(tname, "Courier"))
                cour = 1;
            if (strstr(tname, "Symbol") || strstr(tname, "Dingbats"))
                sym = 1;
            if (strstr(tname, "Times") || strstr(tname, "Serif") || strstr(tname, "Roman"))
                times = 1;
            if (tname[6] == '+')
                subset = 1;
        } else if (key(1, "FirstChar") && ttype == T_NUM)
            firstc = tnum;
        else if (key(1, "Widths")) {
            if (wev == EV_REF)
                widref = tnum;
            else if (warr)
                wid();
        } else if (key(1, "ToUnicode"))
            uni = 1;
        else if (key(1, "FontMatrix") && warr && !fmx && ttype == T_NUM)
            fmx = tfrac();
    } else if (wdep >= 2 && key(1, "Encoding"))
        enc(1);
}


void FASTCALL font_load(u8 slot)
{
    u8 c, b, w;
    u16 lo, hi;
    const u8 *t, *wt;
    memset(set_, 0, sizeof set_);
    base = B_NONE;
    sub = cour = sym = cid = times = hasenc = subset = uni = t3 = 0;
    fmx = 0;
    nwid = haswid = 0;
    nextc = 0;
    encref = widref = 0;
    firstc = 0;
    evh = ev_font;
    if (!scan(cfnt.obj)) {
        cfnt.flags = FF_BAD;
        cid = 0;
    }
    if (encref) {
        evh = ev_enc;
        scan(encref);
    }
    if (widref) {
        nwid = 0;
        evh = ev_wid;
        scan(widref);
    }
    /* the widths read move to FirstChar */
    if (haswid) {
        if (firstc < 0 || firstc > 255)
            firstc = 0;
        if (nwid > 256 - firstc)
            nwid = 256 - firstc;
        if (t3 && fmx > 0 && fmx != 256)      /* (a Type 3 font's widths in its own units) */
            for (lo = 0; lo < nwid; ++lo)
                fwid[lo] = (u8)((fwid[lo] * fmx) >> 8 > 255 ? 255 : (fwid[lo] * fmx) >> 8);
        memmove(fwid + firstc, fwid, nwid);
    }
    /* the base encoding under the Differences */
    if (!base)
        base = sub ? B_WIN : B_STD;
    t = (base == B_WIN ? e_win : base == B_MAC ? e_mac : e_std) - 32;
    wt = (times ? w_times : w_helv) - 0x20;
    if (!haswid)
        nwid = 0;
    lo = firstc;
    hi = lo + nwid;
    c = 0;
    do {                                /* (u8 and pointers: cc65 is slow with wider ones) */
        if (!(set_[c >> 3] & bit[c & 7]))
            fmap[c] = c < 32 ? 0 : sym ? (c == 0xB7 && base != B_MAC ? 0xB7 : '?') : t[c];
        if (c >= lo && c < hi)
            continue;
        b = fmap[c];
        w = 125;
        if (cour)
            w = 150;
        else if (b >= 0x20 && b < 0x80)
            w = wt[b];
        else if (b >= 0xA0)
            w = wt[b - 0x20];
        else if (b >= 0x80 && b < 0x85)
            w = 139;
        fwid[c] = w;
    } while (++c);
    /* (a ToUnicode CMap: cmap.c reads it, V583; a subset font's with no
       encoding has the subset's own codes, not characters: FF_GID) */
    cfnt.flags = (cid ? FF_CID : sym ? FF_SYM : 0) | (uni ? FF_UNI : 0)
                        | (subset && uni && !hasenc && !t3 ? FF_GID : 0);
    fm_put(cfnt.slot);
}
