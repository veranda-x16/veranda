/* Veranda Web: what each tag does (overlay 6; DECISIONS V341): the
   tag's name found (tagnames), then at its ">" the model's context
   changed and the stream's items written (model.c): blocks, lists,
   quotes, centring, the styles, a link wanted, a picture, a field, the
   <base>, a <meta> naming a charset; at an end tag the context back.
   Part of the tokenizer: tests/web_model.py is its model (its Model's
   start_tag, end_tag, img, field, meta).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "web.h"
#define HTML_RAWTAB
#include "html.h"
#pragma code-name ("OVERLAY6")
#pragma rodata-name ("OVL6RO")
#pragma bss-name ("OVL6BSS")

static const char tagnames[] =
    "p\0div\0h1\0h2\0h3\0h4\0h5\0h6\0ul\0ol\0li\0blockquote\0pre\0hr\0br\0center\0img\0a\0input\0td\0th\0"
    "base\0meta\0b\0strong\0i\0em\0cite\0var\0dfn\0small\0code\0tt\0kbd\0samp\0u\0ins\0"
    "script\0style\0textarea\0iframe\0noscript\0title\0svg\0select\0math\0"
    "tr\0table\0dl\0dt\0dd\0form\0header\0footer\0main\0nav\0article\0section\0aside\0figure\0figcaption\0"
    "address\0fieldset\0legend\0details\0summary\0caption\0thead\0tbody\0tfoot\0hgroup\0";
/* the styles' bits (T_B .. T_INS) */
static const unsigned char tstyle[] = { 0, 0, 1, 1, 1, 1, 1, 2, 3, 3, 3, 3, 4, 4 };

/* tname's number (T_*), 0 not one known */
unsigned char tag_find_o(void)
{
    const char *p = tagnames;
    unsigned char i = 1, k;
    if (tnn > NAMEMAX)
        return 0;
    while (*p) {
        k = strlen(p);
        if (k == tnn && !memcmp(p, tname, k))
            return i;
        p += k + 1;
        ++i;
    }
    return 0;
}

/* a raw attribute's value is s */
static unsigned char __fastcall__ rawis(unsigned char a, const char *s)
{
    unsigned char i = a - AT_RAW0;
    return (seen & (1 << a)) && rawn[i] == strlen(s) && !memcmp(RAWP(a), s, rawn[i]);
}

/*---------------------------------------------------------------- tags */

/* (V460) a <th>'s bold off */
static void thoff(void)
{
    if (thb) {
        thb = 0;
        if (cnt[0])
            --cnt[0];
    }
}

static unsigned long url_keep(void)
{
    return heap_add(rel, rn);
}

static void img(void)
{
    unsigned int w;
    unsigned char i;
    FLUSH();
    header(K_I, 0);
    if ((seen & (1 << AT_SRC)) && doc_links < LINKMAX) {
        w = doc_links;
        if (link_add(url_keep(), 1))
            put3(C_IMG, w);
    }
    w = want_link();
    if (w != NOLINK)
        put3(C_LNK, w);
    if (seen & (1 << AT_ALT))
        for (i = 0; i < altn; ++i)
            put1(alt[i]);
    if (w != NOLINK)
        put1(C_LEND);
    blk = 0;
    nkind = K_P;
    nmark = 0;
}

/* a form's record (V370): in the links, never shown: kind L_FORM (its
   method 'G' or 'P', then its action as written), L_FEND (</form>),
   L_FIELD (the field's kind 'T' 'S' 'B' 'R' 'C' 'H', '1' checked or '0',
   its name (64 bytes at most), 1, its value in Veranda's set); n bytes of
   rel */
static void __fastcall__ record(unsigned char kind, unsigned int n)
{
    if (link_add(heap_add(rel, n), kind))
        ++doc_forms;
}

static void form(void)
{
    unsigned int n = (seen & (1 << AT_ACTION)) ? rn : 0;
    FLUSH();
    memmove(rel + 1, rel, n);
    rel[0] = rawis(AT_METHOD, "post") ? 'P' : 'G';
    record(L_FORM, n + 1);
}

static const char *const fields[] = { "text", "search", "email", "url", "password", "tel", "number", 0 };

static void field(void)
{
    unsigned char k, arg = 0, i, d, *v = val, vn = valn, n;
    const unsigned char *s;
    const char *t = "text";
    char ty[17];
    if (seen & (1 << AT_TYPE)) {
        memcpy(ty, RAWP(AT_TYPE), rawn[AT_TYPE - AT_RAW0]);
        ty[rawn[AT_TYPE - AT_RAW0]] = 0;
        t = ty;
    }
    if (!(seen & (1 << AT_VALUE)))
        vn = 0;
    n = (seen & (1 << AT_NAME)) ? (rn > 64 ? 64 : rn) : 0;
    for (i = 0; fields[i]; ++i)
        if (!strcmp(t, fields[i]))
            break;
    if (!strcmp(t, "hidden")) {
        k = 'H';
        goto rec;
    }
    if (fields[i]) {
        k = 'T';
        d = 0;
        if (seen & (1 << AT_SIZE))
            for (s = RAWP(AT_SIZE), i = rawn[AT_SIZE - AT_RAW0]; i && *s >= '0' && *s <= '9'; ++s, --i) {
                d = d > 25 || (d == 25 && *s > '5') ? 255 : d * 10 + (*s - '0');
            }
        arg = d ? d : 20;
    } else if (!strcmp(t, "submit") || !strcmp(t, "button")) {
        k = 'S';
        if (!(seen & (1 << AT_VALUE)) && t[0] == 's') {
            v = (unsigned char *)"Submit";
            vn = 6;
        }
    } else if (!strcmp(t, "radio") || !strcmp(t, "checkbox")) {
        k = t[0] == 'r' ? 'R' : 'C';
        arg = (seen & (1 << AT_CHECKED)) ? 1 : 0;
        vn = 0;
    } else
        return;
    ready();
    if (room(3)) {
        ob[obn++] = C_WID;
        ob[obn++] = k;
        ob[obn++] = arg;
    }
    for (i = 0; i < vn; ++i)
        put1(v[i]);
    put1(C_WEND);
    has = 1;
    last = C_WEND;
    if (k == 'C' || k == 'R') {
        v = val;
        vn = valn;
        if (!(seen & (1 << AT_VALUE))) {
            v = (unsigned char *)"on";
            vn = 2;
        }
    } else if (k == 'S' && t[0] == 'b')
        k = 'B';
rec:
    memmove(rel + 2, rel, n);
    rel[0] = k;
    rel[1] = k == 'R' || k == 'C' ? '0' + arg : '0';
    rel[n + 2] = 1;
    memcpy(rel + n + 3, v, vn);
    record(L_FIELD, n + 3 + vn);
}

static const char chs[] = "charset=";

/* a <meta>: a refresh (V463: meta.c's meta_o, overlay 4's room), a
   charset (its content is in rel, as an address: its case kept) */
static void meta(void)
{
    unsigned char c = 0xFF, i, n, k;
    const unsigned char *p;
    if (rawis(AT_HTTPEQ, "refresh") && (seen & (1 << AT_CONTENT)) && !h_refresh) {
        ENT_CALL(bOv4, meta_o, 0);
        return;
    }
    if (h_csfixed)
        return;
    if (seen & (1 << AT_CHARSET)) {
        p = RAWP(AT_CHARSET);
        n = rawn[AT_CHARSET - AT_RAW0];
    } else if (rawis(AT_HTTPEQ, "content-type") && (seen & (1 << AT_CONTENT))) {
        p = (unsigned char *)rel;
        n = rn > 200 ? 200 : rn;
        for (i = 0; i + 8 <= n; ++i) {
            for (k = 0; k < 8 && (p[i + k] | 32) == chs[k]; ++k)
                ;
            if (k == 8)
                break;
        }
        if (i + 8 > n)
            return;
        p += i + 8;
        n -= i + 8;
    } else
        return;
    while (n && (*p == ' ' || *p == '"' || *p == '\''))
        ++p, --n;
    for (i = 0; i < n && p[i] != ' ' && p[i] != ';' && p[i] != '"' && p[i] != '\''; ++i)
        ;
    if (i < 24) {
        for (n = 0; n < i; ++n)
            line[n] = p[n] >= 'A' && p[n] <= 'Z' ? p[n] + 32 : p[n];
        line[i] = 0;
        c = cs_find_o(line);
    }
    if (c != 0xFF) {
        h_cs = c;
        h_csfixed = 1;
    }
}

void start_tag_o(void)
{
    unsigned char t = tag, al;
    if (t >= T_SVG && t <= T_MATH) {
        if (!sc && sup < 255)
            ++sup;
        return;
    }
    if (sup)
        return;
    al = rawis(AT_ALIGN, "center");
    switch (t) {
    case T_P:
        FLUSH();
        pcenter = al;
        break;
    case T_DIV:
        FLUSH();
        if (dn < DIVMAX) {
            if (al)
                divs |= 1 << dn;
            else
                divs &= ~(1 << dn);
            ++dn;
        } else
            ++dov;
        break;
    case T_H1: case T_H2: case T_H3: case T_H4: case T_H5: case T_H6:
        flush(K_H, t - T_H1 + 1 > 3 ? 3 : t - T_H1 + 1);
        pcenter = al;
        break;
    case T_UL:
    case T_OL:
        FLUSH();
        if (lnn < LISTMAX) {
            if (t == T_OL)
                lol |= 1 << lnn;
            else
                lol &= ~(1 << lnn);
            lcnt[lnn++] = 0;
        } else
            ++lov;
        break;
    case T_LI:
        al = 0;
        if (lnn && !lov && (lol & (1 << (lnn - 1)))) {
            if (lcnt[lnn - 1] < 255)
                ++lcnt[lnn - 1];
            al = lcnt[lnn - 1];
        }
        flush(K_L, al);
        break;
    case T_BQ:
        FLUSH();
        if (quote < 255)
            ++quote;
        break;
    case T_PRE:
        flush(K_R, 0);
        if (pre < 255)
            ++pre;
        prefirst = 1;
        break;
    case T_HR:
        FLUSH();
        header(K_T, 0);
        break;
    case T_BR:
        if (blk && has) {
            if (pnl < 2)
                ++pnl;
            pend = 0;
        }
        break;
    case T_CENTER:
        FLUSH();
        if (center < 255)
            ++center;
        break;
    case T_IMG:
        img();
        break;
    case T_A:
        if (seen & (1 << AT_HREF)) {
            wloff = url_keep();
            wl = 1;
        } else if (longseen)
            wl = 0;
        break;
    case T_INPUT:
        field();
        break;
    case T_FORM:
        form();
        break;
    case T_TD:
    case T_TH:                          /* (V460) a cell: a tab before it (but the row's first), a <th> bold */
        thoff();
        if (tcell) {
            pnl = 0;
            if (pend < 2)
                pend = 2;
            else if (pend < 99)
                ++pend;
        }
        if (tcell < 255)
            ++tcell;
        if (t == T_TH && cnt[0] < 255) {
            thb = 1;
            ++cnt[0];
        }
        break;
    case T_BASE:
        if ((seen & (1 << AT_HREF)) && h_base == BADOFF)
            h_base = url_keep();
        break;
    case T_META:
        meta();
        break;
    default:
        if (t >= T_B && t <= T_INS) {
            al = tstyle[t - T_B];
            if (cnt[al] < 255)
                ++cnt[al];
        } else if (t >= T_TR) {
            FLUSH();
            if (t <= T_TR + 1) {        /* (tr, table: a row's cells counted again) */
                thoff();
                tcell = 0;
            }
        }
    }
}

void end_tag_o(void)
{
    unsigned char t = tag, i;
    if (sup) {
        if (t >= T_SVG && t <= T_MATH)
            --sup;
        return;
    }
    switch (t) {
    case T_P: case T_LI: case T_H1: case T_H2: case T_H3: case T_H4: case T_H5: case T_H6:
        FLUSH();
        break;
    case T_DIV:
        FLUSH();
        if (dov)
            --dov;
        else if (dn)
            --dn;
        break;
    case T_UL:
    case T_OL:
        FLUSH();
        if (lov)
            --lov;
        else if (lnn)
            --lnn;
        break;
    case T_BQ:
        FLUSH();
        if (quote)
            --quote;
        break;
    case T_PRE:
        FLUSH();
        if (pre)
            --pre;
        break;
    case T_CENTER:
        FLUSH();
        if (center)
            --center;
        break;
    case T_A:
        wl = 0;
        break;
    case T_FORM:
        FLUSH();
        record(L_FEND, 0);
        break;
    default:
        if (t >= T_B && t <= T_INS) {
            i = tstyle[t - T_B];
            if (cnt[i])
                --cnt[i];
        } else if (t >= T_TR) {
            FLUSH();
            if (t <= T_TR + 1)
                thoff();
        } else if (t == T_TH)
            thoff();
    }
}

