/* Veranda Web: a page saved as text (overlay 6, with tags.c; DECISIONS
   V377).

   File > Save as text: the page's stream as UTF-8 plain
   text in /DOCUMENTS, named by its title: a paragraph a line, a blank
   line after each block (a list's items, a preformatted block's lines
   one a line), a line break a line's end, a list item "* " or "3. ", a
   rule "----", a picture its alternative text in brackets, a field its
   value in brackets ("( )", "(*)", "[ ]", "[x]" for radio buttons and
   check boxes), a link's text followed by "[n]" (its number), and at the
   end the links' addresses resolved, "[n] address" (tests/web_look.py's
   page_text is this).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrcs.h>
#include <vrpath.h>
#include "web.h"
#pragma code-name ("OVERLAY6")
#pragma rodata-name ("OVL6RO")
#pragma bss-name ("OVL6BSS")

/*---------------------------------------------------------------- saving as text */
static unsigned char sh, sn, serr;

static void flush_(void)
{
    if (sn && FWrite(sh, ln, sn))
        serr = 1;
    sn = 0;
}

static void __fastcall__ byte_(unsigned char c)
{
    ln[sn++] = c;
    if (sn == 255)
        flush_();
}

static void __fastcall__ out(unsigned char c)
{
    char u[3];
    unsigned char k, i;
    if (c >= 0x80) {
        k = cs_utf8(c, u);
        for (i = 0; i < k; ++i)
            byte_(u[i]);
    } else
        byte_(c);
}

static void __fastcall__ outs(const char *s)
{
    while (*s)
        byte_(*s++);
}

static void __fastcall__ outn(unsigned int v)
{
    unum(line + 150, v);
    outs(line + 150);
}

static unsigned char wb_[128];
static unsigned int wbase, wlen;
static char nbuf_[40];

static unsigned char __fastcall__ at(unsigned int o)
{
    if (o < wbase || o >= wbase + wlen) {
        wbase = o;
        wlen = doc_len - o < 128 ? doc_len - o : 128;
        doc_get(o, (unsigned char *)rel, wlen);
        memcpy(wb_, rel, wlen);
    }
    return wb_[o - wbase];
}

void tx_o(void)
{
    unsigned int o = 0, i, link = 0;
    unsigned char c, k = 0, n = 0, nl = 0;
    char *p;
    for (p = title; *p && n < 28; ++p)
        if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == ' ' || *p == '-')
            nbuf_[n++] = *p == ' ' ? '-' : *p;
    nbuf_[n] = 0;
    if (!n)
        strcpy(nbuf_, "Page");
    strcat(nbuf_, ".txt");
    vr_cd(VR_DOCS);
    strcpy(line, nbuf_);
    sh = FOpen(line, 'w');
    if (sh < 2 || sh > 4) {
        strcpy(msg, "The text could not be saved.");
        return;
    }
    sn = serr = 0;
    wlen = 0;
    while (o < doc_len) {
        c = at(o);
        if (c == C_BLK) {
            if (k == 'I')
                out(']');
            if (o) {
                out('\n');
                if (!(k == 'L' && at(o + 1) == 'L'))
                    out('\n');
            }
            k = at(o + 1);
            c = at(o + 3);
            o += 4;
            if (k == 'L') {
                if (c) {
                    outn(c);
                    outs(". ");
                } else
                    outs("* ");
            } else if (k == 'T')
                outs("----");
            else if (k == 'I')
                out('[');
            nl = 0;
            continue;
        }
        switch (c) {
        case C_STY:
            o += 2;
            break;
        case C_LNK:
            link = 1 + (at(o + 1) | (unsigned int)at(o + 2) << 8);
            o += 3;
            break;
        case C_IMG:
            o += 3;
            break;
        case C_LEND:
            if (link) {
                out('[');
                outn(link);
                out(']');
            }
            link = 0;
            ++o;
            break;
        case C_NL:
            out('\n');
            ++o;
            break;
        case C_WID:
            c = at(o + 1);
            n = at(o + 2);
            if (c == 'R')
                outs(n ? "(*)" : "( )");
            else if (c == 'C')
                outs(n ? "[x]" : "[ ]");
            else
                out('[');
            for (o += 3; o < doc_len && at(o) != C_WEND; ++o)
                out(at(o));
            ++o;
            if (c != 'R' && c != 'C')
                out(']');
            break;
        default:
            if (c >= ' ' || c == C_TAB)  /* (V460: a table's cells a tab apart) */
                out(c);
            ++o;
        }
    }
    if (k == 'I')
        out(']');
    out('\n');
    for (i = 0, n = 0; i < doc_links; ++i) {
        if (link_kind(i) != L_LINK)
            continue;
        if (!n++)
            outs("\nLinks:\n");
        out('[');
        outn(i + 1);
        outs("] ");
        link_get(i, rel);
        u_resolve();
        flush_();
        p = u_ret == U_BAD ? rel : hurl;
        if (FWrite(sh, p, strlen(p)))
            serr = 1;
        out('\n');
    }
    flush_();
    FClose(sh);
    strcpy(hurl, cur);
    strcpy(msg, serr ? "The text could not be written (is the card full?)." : "Saved as /DOCUMENTS/");
    if (!serr)
        strcat(msg, nbuf_);
}

