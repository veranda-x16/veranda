/* Veranda Web: the status bar's right part, the boxes a failed fetch
   shows (no modem, no connection, a drop and a timeout are chrome.c's
   panels: V465), a download's file name, the menus' places (overlay 5,
   with chrome.c; DECISIONS V340, V377).

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include <vrnet.h>
#include "web.h"
#pragma code-name ("OVERLAY5")
#pragma rodata-name ("OVL5RO")
#pragma bss-name ("OVL5BSS")

static void where(void)
{
    unsigned char s = net_on ? net_state() : NET_OFF;
    unsigned int n, b;
    if (!net_on)
        strcpy(right, "No network card");
    else if (s == NET_FAULT)
        strcpy(right, "The modem does not answer");
    else if (s != NET_READY)
        strcpy(right, "Looking for the modem ...");
    else if (!doc_rows || v_marks)
        right[0] = 0;
    else {
        n = (doc_tot + 1) >> 1;
        b = (v_top + SHOWN) >> 1;
        strcpy(right, "Lines ");
        unum(right + strlen(right), (v_top >> 1) + 1);
        strcat(right, "-");
        unum(right + strlen(right), b < n ? b : n);
        strcat(right, " of ");
        unum(right + strlen(right), n);
    }
    nv_k = s;
}

/* a failed fetch the panels (chrome.c's, V465) do not show: a box */
static void fail(void)
{
    switch (ferr) {
    case H_EREDIR:
        message("The page moves on too often", "(more than 6 redirects).");
        break;
    case H_EURL:
        message("That address cannot be opened:", hurl);
        break;
    case H_EHDR:
        message("The server's answer is not HTTP.", host);
        break;
    case H_ELOCAL:
        message("The file could not be written", "(is the card full?).");
        break;
    }
}

/* hurl's last part as a file's name (/DOCUMENTS) into line */
static void dlname(void)
{
    char *p = hurl, *s = 0, c;
    unsigned char n = 0;
    p = strstr(p, "://");
    if (p) {
        for (p += 3; *p && *p != '?' && *p != '#'; ++p)
            if (*p == '/')
                s = p + 1;
    }
    if (s)
        for (; (c = *s) != 0 && c != '?' && c != '#' && n < 28; ++s)
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-'
                || c == '_')
                line[n++] = c;
    line[n] = 0;
    if (!n)
        strcpy(line, "download.htm");
}


/*---------------------------------------------------------------- the menus' places */
struct item { const char *text; unsigned char type; void *p; };
struct menu6 { unsigned char top, bottom; unsigned int left, right; unsigned char flags; struct item i[6]; };
extern struct menu6 *const u_lists[6];
extern struct menu6 u_mbar;
extern const char *const barnames[6];

/* (the SDK's vr_bar_end, vrbar.c: main RAM's room) the bar's item n's start */
static unsigned int __fastcall__ bar_end(unsigned char n)
{
    unsigned char i;
    unsigned int e = 0;
    const char *p;
    for (i = 0; i < n; ++i) {
        p = barnames[i];
        e += i ? 6 + 6 : 24 + 6;        /* (the mark; 6 pixels each side) */
        while (*p)
            e += GetCharWidth(*p++) + !i;
        e = (e + 7) & ~7;
    }
    return e;
}

static void layout(void)
{
    struct menu6 *m;
    unsigned int b, w, wmax;
    unsigned char i, j, c;
    const char *p;
    UseFont(FONT_UI);
    for (i = 0; i < 6; ++i) {
        b = bar_end(i);
        barx[i] = (b + bar_end(i + 1)) >> 1;
        barl[i] = b;
        m = u_lists[i];
        for (wmax = j = 0; j < (m->flags & 31); ++j) {
            for (w = 0, p = m->i[j].text; (c = *p) != 0; ++p)
                w += c == 9 ? 24 : c == 0x1F ? 0 : GetCharWidth(c);
            if (w > wmax)
                wmax = w;
        }
        m->left = b;
        m->right = b + wmax + 16;
    }
    u_mbar.right = bar_end(6);
    UseSystemFont();
}

/*---------------------------------------------------------------- the door */
unsigned char __fastcall__ cs_o(unsigned char op)
{
    switch (op) {
    case CS_WHERE:
        where();
        break;
    case CS_FAIL:
        fail();
        break;
    case CS_DLNAME:
        dlname();
        break;
    case CS_LAYOUT:
        layout();
        break;
    case CS_PANEL:                      /* (V465) */
        c_panel_o();
        break;
    case CS_PHIT:
        return c_phit_o();
    }
    return 0;
}
