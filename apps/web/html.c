/* Veranda Web: the HTML tokenizer and the page's model (overlay 2;
   DECISIONS V341).

   A page's body a byte at a time, as it comes (a packet, inflate's
   output), into the stream of blocks, styles, links and text in
   Veranda's set that doc.c keeps and ui.c draws. tests/web_model.py is
   this file's model, step for step, and gate web compares the two byte
   for byte (its docstring has the stream's codes); web-design/mock.py's
   rules, made exact.

   The tokenizer: text, tags and their attributes (names to 10 letters,
   lower case; values quoted or not, entities in them), comments,
   declarations; script, style, textarea, iframe, noscript and title
   read as raw text to their end tag (passed over with memchr: CNN Lite's
   240 KB of CSS and script; the title kept); svg, select and math left
   out with what is in them. Entities: numeric (decimal, hex; C1's as
   windows-1252's, as HTML 5 says), named (tables.h's 418, V461, looked up in
   overlay 4), seven read without their ";" in text. The charsets: UTF-8,
   windows-1252 (ISO-8859-1's and the default), ISO-8859-2,
   windows-1250, ISO-8859-16: the header's, else the first <meta> that
   names one; a code point to the set by vrcs's cs_byte, else a fold
   (quotes, dashes, the ellipsis, bullets, "TM", "GBP" ...), else the
   letter without its accent, else '?'.

   The model: blocks (p div h1-h6 li pre hr img blockquote center, the
   table's rows, HTML 5's sections), a block written when its first
   character comes (so an empty one is never there), its flags (quotes,
   centred, lists deep) as they are then; white space folded to one
   space between words; a <br> a line break (two at most); a table's
   cells a tab apart (V460); a link's start when its first character comes (an
   empty link is never there: FrogFind's /more), its end before the
   space after it; the style likewise. Addresses go to the heap
   (heap_add), a link's number when it is first shown (link_add).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrcs.h>
#include "web.h"
#pragma code-name ("OVERLAY2")
#pragma rodata-name ("OVL2RO")
#pragma bss-name ("OVL2BSS")
#pragma data-name ("OVL2DATA")
#define WEB_CS
#include "tables.h"
#define HTML_RAWTAB
#define HTML_RAWCAP
#include "html.h"

enum { S_TEXT, S_LT, S_TAG, S_END0, S_END, S_ENDSKIP, S_ATTRS, S_ANAME, S_AAFTER, S_AVAL0, S_AVALQ, S_AVALU,
       S_BANG, S_BANG1, S_COMM, S_CD1, S_CD2, S_DECL, S_RDATA, S_RLT, S_RSL };
enum { E_NONE, E_AMP, E_HASH, E_DEC, E_HEX0, E_HEX, E_NAME };
enum { X_TEXT, X_ATTR, X_ATTRU };              /* an entity's place */
enum { A_NONE, A_URL, A_TEXT, A_RAW };

static const char attrnames[] = "href\0src\0name\0action\0alt\0value\0type\0size\0checked\0charset\0http-equiv\0content\0align\0method\0";

static unsigned char st, es, ectx;
static unsigned long ev;
static unsigned char en[NAMEMAX + 1], enn;
static unsigned char u8n, big, dsink;           /* the decoder: bytes to come; dsink 0 the text, 1 a value */
static unsigned int u8;
static unsigned char an[NAMEMAX + 1], ann, aid, amode, avlong, avpend, q;
static unsigned char *avp, avn, avcap;          /* the value being read (alt, val, raw[..]) */
static unsigned char rtag, rk, rcap, rend, tn, tpend, tdone;      /* raw text: its tag, the end tag's letters matched */
static const char *rname;
static unsigned char cb[4], cbn;

/* (the space, tab, LF, FF, CR) */
static unsigned char __fastcall__ isws(unsigned int u)
{
    return u == 32 || u == 9 || u == 10 || u == 12 || u == 13;
}

/* a code point (not white space) as the set's bytes into cb (cbn) */
static void __fastcall__ cp_out(unsigned int u)
{
    const unsigned char *p;
    unsigned char c;
    cbn = 0;
    if (u < 0x20 || u == 0x7F || (u >= 0x80 && u < 0xA0))
        return;
    cbn = 1;
    if (u < 0x7F) {
        cb[0] = u;
        return;
    }
    c = cs_byte(u);
    if (c) {
        cb[0] = c;
        return;
    }
    for (p = fold_tab; p[2] != 0xFF; p += 3 + p[2])
        if (p[0] == (unsigned char)u && p[1] == (unsigned char)(u >> 8)) {
            cbn = p[2];
            memcpy(cb, p + 3, cbn);
            return;
        }
    cb[0] = u >= 0xC0 && u < 0x180 ? fold_latin[u - 0xC0] : '?';
}

static void __fastcall__ title_cp(unsigned int u)
{
    unsigned char i;
    if (isws(u)) {
        if (tn)
            tpend = 1;
        return;
    }
    cp_out(u);
    if (!cbn)
        return;
    if (tpend) {
        tpend = 0;
        if (tn < TITLEMAX - 1)
            title[tn++] = ' ';
    }
    for (i = 0; i < cbn; ++i)
        if (tn < TITLEMAX - 1)
            title[tn++] = cb[i];
    title[tn] = 0;
}

/* a character of the page's text */
static void __fastcall__ text_cp(unsigned int u)
{
    unsigned char i;
    if (rcap) {
        title_cp(u);
        return;
    }
    if (sup)
        return;
    if (pre) {
        if (u == 13)
            return;
        if (u == 10) {
            if (prefirst) {
                prefirst = 0;
                return;
            }
            if (!blk)
                open_block();
            ready();
            put1(C_NL);
            has = 1;
            last = C_NL;
            col = 0;
            return;
        }
        prefirst = 0;
        if (u == 9) {
            for (i = 8 - (col & 7); i; --i)
                chr_(' ');
            return;
        }
        if (u == 12 || u == 32) {
            chr_(' ');
            return;
        }
        cp_out(u);
        for (i = 0; i < cbn; ++i)
            chr_(cb[i]);
        return;
    }
    if (isws(u)) {
        if (blk && has && !pnl && !pend && last != ' ')
            pend = 1;
        return;
    }
    cp_out(u);
    for (i = 0; i < cbn; ++i)
        chr_(cb[i]);
}

/*---------------------------------------------------------------- attribute values */

static void __fastcall__ url_bytes(const unsigned char *b, unsigned char n)
{
    while (n--) {
        if (rn >= URLMAX - 1) {
            avlong = 1;
            return;
        }
        rel[rn++] = *b++;
    }
}

static void __fastcall__ value_cp(unsigned int u)
{
    unsigned char i, k[3];
    if (amode == A_URL) {
        if (u < 0x80)
            k[0] = u, i = 1;
        else if (u < 0x800)
            k[0] = 0xC0 | (u >> 6), k[1] = 0x80 | (u & 63), i = 2;
        else
            k[0] = 0xE0 | (u >> 12), k[1] = 0x80 | ((u >> 6) & 63), k[2] = 0x80 | (u & 63), i = 3;
        url_bytes(k, i);
    } else if (amode == A_TEXT) {
        if (isws(u)) {
            if (avn)
                avpend = 1;
            return;
        }
        cp_out(u);
        if (!cbn)
            return;
        if (avpend) {
            avpend = 0;
            if (avn < avcap)
                avp[avn++] = ' ';
        }
        for (i = 0; i < cbn; ++i)
            if (avn < avcap)
                avp[avn++] = cb[i];
    } else if (amode == A_RAW) {
        if (u < 0x80 && avn < avcap)
            avp[avn++] = u >= 'A' && u <= 'Z' ? u + 32 : u;
    }
}

/*---------------------------------------------------------------- the decoder */

static void __fastcall__ sink(unsigned int u)
{
    if (dsink)
        value_cp(u);
    else
        text_cp(u);
}

static void __fastcall__ dec(unsigned char c)
{
    if (h_cs == CS_UTF8) {
        if (u8n) {
            if (c >= 0x80 && c <= 0xBF) {
                u8 = u8 << 6 | (c & 0x3F);
                if (!--u8n)
                    sink(big ? 0xFFFD : u8);
                return;
            }
            u8n = 0;
            sink(0xFFFD);
        }
        if (c < 0x80)
            sink(c);
        else if (c >= 0xC2 && c <= 0xDF)
            u8n = 1, u8 = c & 0x1F, big = 0;
        else if (c >= 0xE0 && c <= 0xEF)
            u8n = 2, u8 = c & 0x0F, big = 0;
        else if (c >= 0xF0 && c <= 0xF4)
            u8n = 3, u8 = 0, big = 1;
        else
            sink(0xFFFD);
        return;
    }
    if (c < 0x80)
        sink(c);
    else if (h_cs == CS_L16)
        sink(c >= 0xA0 ? c : 0x80);
    else
        sink((h_cs == CS_W1252 ? cs_cp1252 : h_cs == CS_L2 ? cs_iso8859_2 : cs_cp1250)[c - 0x80]);
}

static void dflush(void)
{
    if (u8n) {
        u8n = 0;
        sink(0xFFFD);
    }
}

/*---------------------------------------------------------------- entities */

static void __fastcall__ ent_cp(unsigned int u)
{
    dsink = ectx != X_TEXT;
    sink(u);
}

static void __fastcall__ value_byte(unsigned char c);

static void __fastcall__ ent_lit(const unsigned char *s, unsigned char n)
{
    while (n--) {
        if (ectx == X_TEXT)
            text_cp(*s++);
        else
            value_byte(*s++);
    }
}

static unsigned int __fastcall__ numeric(unsigned long v)
{
    if (!v || v > 0x10FFFFUL || (v >= 0xD800 && v <= 0xDFFF))
        return 0xFFFD;
    if (v >= 0x80 && v <= 0x9F)         /* (windows-1252's; its undefined ones C1's, V462) */
        return cs_cp1252[(unsigned char)v - 0x80];
    return v > 0xFFFF ? 0xFFFD : (unsigned int)v;
}

static unsigned char __fastcall__ isalpha_(unsigned char c)
{
    c |= 32;
    return c >= 'a' && c <= 'z';
}

static unsigned char __fastcall__ isalnum_(unsigned char c)
{
    return isalpha_(c) || (c >= '0' && c <= '9');
}

static unsigned char __fastcall__ hexv(unsigned char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    c |= 32;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return 0xFF;
}

static unsigned char legacy(void)
{
    const unsigned char *p;
    for (p = ent_legacy; *p; p += 1 + *p)
        if (*p == enn && !memcmp(p + 1, en, enn))
            return 1;
    return 0;
}

static const unsigned char amp[] = "&#";

/* a byte in an entity (c 0x100: the page's end): 1 when it was taken
   (else it is read again) */
static unsigned char __fastcall__ ent(unsigned int c)
{
    unsigned char d;
    unsigned int u;
    switch (es) {
    case E_AMP:
        if (c == '#') {
            es = E_HASH;
            return 1;
        }
        if (c < 0x100 && isalnum_(c)) {
            en[0] = c;
            enn = 1;
            es = E_NAME;
            return 1;
        }
        es = E_NONE;
        ent_lit(amp, 1);
        return 0;
    case E_HASH:
        if (c == 'x' || c == 'X') {
            es = E_HEX0;
            en[0] = c;
            return 1;
        }
        if (c >= '0' && c <= '9') {
            ev = c - '0';
            es = E_DEC;
            return 1;
        }
        es = E_NONE;
        ent_lit(amp, 2);
        return 0;
    case E_DEC:
    case E_HEX:
        d = 0xFF;
        if (c < 0x100)
            d = es == E_DEC ? (c >= '0' && c <= '9' ? c - '0' : 0xFF) : hexv(c);
        if (d != 0xFF) {
            ev = ev * (es == E_DEC ? 10 : 16) + d;
            if (ev > 0x110000UL)
                ev = 0x110000UL;
            return 1;
        }
        es = E_NONE;
        ent_cp(numeric(ev));
        return c == ';';
    case E_HEX0:
        d = c < 0x100 ? hexv(c) : 0xFF;
        if (d != 0xFF) {
            ev = d;
            es = E_HEX;
            return 1;
        }
        es = E_NONE;
        ent_lit(amp, 2);
        ent_lit(en, 1);
        return 0;
    case E_NAME:
        if (c < 0x100 && isalnum_(c)) {
            if (enn == NAMEMAX) {
                es = E_NONE;
                ent_lit(amp, 1);
                ent_lit(en, enn);
                return 0;
            }
            en[enn++] = c;
            return 1;
        }
        es = E_NONE;
        memcpy(ename, en, enn);
        u = ent_find(enn);
        if (c == ';') {
            if (u)
                ent_cp(u);
            else {
                ent_lit(amp, 1);
                ent_lit(en, enn);
                ent_lit((const unsigned char *)";", 1);
            }
            return 1;
        }
        if (u && legacy() && !(ectx != X_TEXT && c == '='))
            ent_cp(u);
        else {
            ent_lit(amp, 1);
            ent_lit(en, enn);
        }
        return 0;
    }
    return 0;
}

/*---------------------------------------------------------------- attribute values */

static unsigned char __fastcall__ find(const char *names, const unsigned char *s, unsigned char n)
{
    unsigned char i = 1, k;
    if (n > NAMEMAX)
        return 0;
    while (*names) {
        k = strlen(names);
        if (k == n && !memcmp(names, s, n))
            return i;
        names += k + 1;
        ++i;
    }
    return 0;
}

static void value_start(void)
{
    aid = find(attrnames, an, ann);
    amode = A_NONE;
    avn = 0;
    avlong = avpend = 0;
    if (!aid || (seen & (1 << aid)) || (aid == urlat && longseen))
        return;                         /* (not one kept, or there already: the first wins) */
    if (aid <= AT_ACTION || aid == AT_CONTENT) {
        if (aid != urlat)
            return;
        amode = A_URL;
        rn = 0;
    } else if (aid == AT_ALT || aid == AT_VALUE) {
        amode = A_TEXT;
        avp = aid == AT_ALT ? alt : val;
        avcap = aid == AT_ALT ? ALTMAX : VALMAX;
    } else {
        amode = A_RAW;
        avp = RAWP(aid);
        avcap = rawcap[aid - AT_RAW0];
    }
}

static void __fastcall__ value_byte(unsigned char c)
{
    if (amode == A_URL) {
        if (c == 9 || c == 10 || c == 13 || (c == ' ' && !rn))
            return;
        url_bytes(&c, 1);
    } else if (amode == A_TEXT) {
        dsink = 1;
        dec(c);
    } else if (amode == A_RAW && avn < avcap)
        avp[avn++] = c >= 'A' && c <= 'Z' ? c + 32 : c;
}

static void value_end(void)
{
    if (amode == A_TEXT) {
        dsink = 1;
        dflush();
    }
    if (amode == A_URL) {
        while (rn && rel[rn - 1] == ' ')
            --rn;
        rel[rn] = 0;
    }
    if (amode) {
        seen |= 1 << aid;
        if (amode == A_TEXT) {
            if (aid == AT_ALT)
                altn = avn;
            else
                valn = avn;
        } else if (amode == A_RAW)
            rawn[aid - AT_RAW0] = avn;
        else if (avlong) {
            seen &= ~(1 << aid);        /* (too long: no address) */
            longseen = 1;
        }
    }
    amode = A_NONE;
}

static void attr_novalue(void)
{
    value_start();
    value_end();
}

/* a start tag's ">": raw text, or what the tag does (tags.c) */
static void start(void)
{
    unsigned char t = tag;
    if (t >= T_SCRIPT && t <= T_TITLE) {
        rtag = t;
        rname = t == T_SCRIPT ? "script" : t == T_STYLE ? "style" : t == T_TEXTAREA ? "textarea"
            : t == T_IFRAME ? "iframe" : t == T_NOSCRIPT ? "noscript" : "title";
        rk = 0;
        rcap = t == T_TITLE && !tdone && !sup;
        st = S_RDATA;
        return;
    }
    st = S_TEXT;
    start_tag();
}

static void end(void)
{
    st = S_TEXT;
    end_tag();
}

static void raw_end(void)
{
    if (rtag == T_TITLE && rcap) {
        rcap = 0;
        if (tn)
            tdone = 1;
    }
    st = S_TEXT;
}

/* the tag's name has ended: what it is, which address it keeps */
static void named(void)
{
    tag = tag_find();
    urlat = tag == T_A || tag == T_BASE ? AT_HREF : tag == T_IMG ? AT_SRC : tag == T_INPUT ? AT_NAME
        : tag == T_FORM ? AT_ACTION : tag == T_META ? AT_CONTENT : 0;    /* (V463: a <meta>'s content as an address: its refresh's) */
}

static void __fastcall__ grow(unsigned char *b, unsigned char *n, unsigned char c)
{
    if (*n <= NAMEMAX) {
        b[*n] = c >= 'A' && c <= 'Z' ? c + 32 : c;
        ++*n;
    }
}

/*---------------------------------------------------------------- the bytes */

/* c in the state: 1 when it was taken (else it is read again) */
static unsigned char __fastcall__ step(unsigned char c)
{
    unsigned char w;
    if (es != E_NONE)
        return ent(c);
    w = c == ' ' || c == 9 || c == 10 || c == 12 || c == 13;
    switch (st) {
    case S_TEXT:
        if (h_plain) {
            dsink = 0;
            dec(c);
        } else if (c == '<') {
            dsink = 0;
            dflush();
            st = S_LT;
        } else if (c == '&') {
            dsink = 0;
            dflush();
            es = E_AMP;
            ectx = X_TEXT;
        } else {
            dsink = 0;
            dec(c);
        }
        return 1;
    case S_LT:
        if (c == '/')
            st = S_END0;
        else if (isalpha_(c)) {
            tname[0] = c | 32;
            tnn = 1;
            sc = 0;
            seen = 0;
            longseen = 0;
            st = S_TAG;
        } else if (c == '!')
            st = S_BANG;
        else if (c == '?')
            st = S_DECL;
        else {
            st = S_TEXT;
            text_cp('<');
            return 0;
        }
        return 1;
    case S_TAG:
        if (w || c == '/') {
            named();
            if (c == '/')
                sc = 1;
            st = S_ATTRS;
        } else if (c == '>') {
            named();
            start();
        } else
            grow(tname, &tnn, c);
        return 1;
    case S_END0:
        if (isalpha_(c)) {
            tname[0] = c | 32;
            tnn = 1;
            st = S_END;
        } else
            st = c == '>' ? S_TEXT : S_DECL;
        return 1;
    case S_END:
        if (w || c == '/')
            st = S_ENDSKIP;
        else if (c == '>') {
            named();
            end();
        } else
            grow(tname, &tnn, c);
        return 1;
    case S_ENDSKIP:
        if (c == '>') {
            if (rend) {
                rend = 0;
                raw_end();
            } else {
                named();
                end();
            }
        }
        return 1;
    case S_ATTRS:
        if (w)
            ;
        else if (c == '/')
            sc = 1;
        else if (c == '>')
            start();
        else {
            sc = 0;
            an[0] = c >= 'A' && c <= 'Z' ? c + 32 : c;
            ann = 1;
            st = S_ANAME;
        }
        return 1;
    case S_ANAME:
        if (w)
            st = S_AAFTER;
        else if (c == '/') {
            attr_novalue();
            sc = 1;
            st = S_ATTRS;
        } else if (c == '=') {
            value_start();
            st = S_AVAL0;
        } else if (c == '>') {
            attr_novalue();
            start();
        } else
            grow(an, &ann, c);
        return 1;
    case S_AAFTER:
        if (w)
            ;
        else if (c == '=') {
            value_start();
            st = S_AVAL0;
        } else if (c == '>') {
            attr_novalue();
            start();
        } else if (c == '/') {
            attr_novalue();
            sc = 1;
            st = S_ATTRS;
        } else {
            attr_novalue();
            an[0] = c >= 'A' && c <= 'Z' ? c + 32 : c;
            ann = 1;
            st = S_ANAME;
        }
        return 1;
    case S_AVAL0:
        if (w)
            ;
        else if (c == '"' || c == '\'') {
            q = c;
            st = S_AVALQ;
        } else if (c == '>') {
            value_end();
            start();
        } else {
            st = S_AVALU;
            return 0;
        }
        return 1;
    case S_AVALQ:
        if (c == q) {
            value_end();
            sc = 0;
            st = S_ATTRS;
        } else if (c == '&') {
            es = E_AMP;
            ectx = X_ATTR;
        } else
            value_byte(c);
        return 1;
    case S_AVALU:
        if (w) {
            value_end();
            sc = 0;
            st = S_ATTRS;
        } else if (c == '>') {
            value_end();
            start();
        } else if (c == '&') {
            es = E_AMP;
            ectx = X_ATTRU;
        } else
            value_byte(c);
        return 1;
    case S_BANG:
        st = c == '-' ? S_BANG1 : c == '>' ? S_TEXT : S_DECL;
        return 1;
    case S_BANG1:
        st = c == '-' ? S_COMM : c == '>' ? S_TEXT : S_DECL;
        return 1;
    case S_COMM:
        if (c == '-')
            st = S_CD1;
        return 1;
    case S_CD1:
        st = c == '-' ? S_CD2 : S_COMM;
        return 1;
    case S_CD2:
        st = c == '>' ? S_TEXT : c == '-' ? S_CD2 : S_COMM;
        return 1;
    case S_DECL:
        if (c == '>')
            st = S_TEXT;
        return 1;
    case S_RDATA:
        if (c == '<') {
            if (rcap) {
                dsink = 0;
                dflush();
            }
            st = S_RLT;
        } else if (rcap) {
            if (c == '&') {
                es = E_AMP;
                ectx = X_TEXT;
            } else {
                dsink = 0;
                dec(c);
            }
        }
        return 1;
    case S_RLT:
        if (c == '/') {
            rk = 0;
            st = S_RSL;
            return 1;
        }
        if (rcap)
            text_cp('<');
        st = S_RDATA;
        return 0;
    case S_RSL:
        w = strlen(rname);
        if (rk < w && (c >= 'A' && c <= 'Z' ? c + 32 : c) == rname[rk]) {
            ++rk;
            return 1;
        }
        if (rk == w && (c == ' ' || c == 9 || c == 10 || c == 12 || c == 13 || c == '/' || c == '>')) {
            if (c == '>')
                raw_end();
            else {
                rend = 1;
                st = S_ENDSKIP;
            }
            return 1;
        }
        if (rcap) {
            text_cp('<');
            text_cp('/');
            for (w = 0; w < rk; ++w)
                text_cp(rname[w]);
        }
        st = S_RDATA;
        return 0;
    }
    return 1;
}

void html_start_o(void)
{
    st = S_TEXT;
    es = E_NONE;
    u8n = 0;
    rcap = rend = 0;
    sup = center = quote = pcenter = prefirst = 0;
    memset(cnt, 0, sizeof cnt);
    divs = dn = dov = 0;
    lol = lnn = lov = 0;
    wl = 0;
    blk = has = last = est = pend = pnl = col = 0;
    elink = NOLINK;
    nkind = K_P;
    nmark = 0;
    pre = h_plain;
    tn = tpend = tdone = 0;
    title[0] = 0;
    h_base = BADOFF;
    h_refresh = tcell = thb = 0;
    h_last = 0;
    olen = obn = 0;
}

/* the quick paths (the same bytes as step's, a byte at a time, without
   its calls): a run of ASCII text in a block that has begun (its
   characters straight into ob, white space folded as text_cp folds it);
   an address's quoted value (into rel); a quoted value not kept (passed
   over to its quote: an entity in it ends at the quote too) */
/* a character now would have nothing before it: its block open, nothing
   pending but a space, the style and the link wanted those written (as
   model.c's ready() would find them) */
static unsigned char quick(void)
{
    unsigned char s = 0, i;
    if (!blk || !has || pnl || pend > 1)
        return 0;
    for (i = 0; i < 5; ++i)
        if (cnt[i])
            s |= 1 << i;
    if (s != est)
        return 0;
    if (wl == 2)
        return elink == wlidx;
    return wl != 1 && elink == NOLINK;
}

static const unsigned char *__fastcall__ quickly(const unsigned char *b, const unsigned char *e)
{
    unsigned char c;
    if (st == S_TEXT) {
        if (h_plain || pre || sup || u8n || !quick())
            return b;
        while (b < e) {
            c = *b;
            if (c > ' ' && c < 0x7F && c != '<' && c != '&') {
                if (pend) {
                    put1(' ');
                    pend = 0;
                }
                if (obn < 255 && olen < DOCLIMIT) {
                    ob[obn++] = c;
                    ++olen;
                } else
                    put1(c);
                last = c;
                ++col;
            } else if (c == ' ' || c == 10 || c == 9 || c == 13 || c == 12) {
                if (!pend && last != ' ')
                    pend = 1;
            } else
                break;
            ++b;
        }
        return b;
    }
    if (st == S_AVALQ) {
        if (amode == A_NONE) {
            c = q;
            while (b < e && *b != c)
                ++b;
        } else if (amode == A_URL)
            while (b < e && rn < URLMAX - 1) {
                c = *b;
                if (c == q || c == '&' || c == 9 || c == 10 || c == 13 || (c == ' ' && !rn))
                    break;
                rel[rn++] = c;
                ++b;
            }
    }
    return b;
}

void __fastcall__ html_feed_o(const unsigned char *b, unsigned int n)
{
    const unsigned char *e = b + n, *p;
    while (b < e && !doc_full) {
        if (st == S_RDATA && !rcap && es == E_NONE) {   /* (raw text passed over: script, style) */
            p = memchr(b, '<', e - b);
            if (!p)
                break;
            b = p;
        } else if (es == E_NONE && (st == S_TEXT || st == S_AVALQ)) {
            b = quickly(b, e);
            if (b == e || doc_full)
                break;
        }
        while (!step(*b))
            ;
        ++b;
    }
    obflush();
}

void html_end_o(void)
{
    if (doc_full)
        return;                         /* (the page was cut: nothing more) */
    if (es != E_NONE)
        ent(0x100);
    if (st == S_TEXT || h_plain) {
        dsink = 0;
        dflush();
    }
    FLUSH();
    obflush();
}
