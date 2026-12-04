/*
 * recu.c -- Veranda Composer: the takes' quantize button (overlay 9:
 * co.h; DECISIONS V234; rec.c is the rest; a take's undo is undo.c's
 * since V238).
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY9")
#pragma rodata-name ("OVL9RO")
#pragma data-name ("OVL9DATA")
#pragma bss-name ("OVL9BSS")


/* the takes' quantize, beside Record (cards 36-37): Q over the grid */
void rec_qdraw(void)
{
    static const char *const qn[4] = { "off", "16", "8", "16T" };
    const char *n = qn[rec_q == 24 ? 1 : rec_q == 48 ? 2 : rec_q == 16 ? 3 : 0];
    theme_rect(36, 2, 2, 4, CHROME);
    SetPattern(0);                      /* (V669) the label cleared first: the fast text ORs its letters in */
    WRectangle(36 * 8, 18, 38 * 8 - 2, 44);
    ft_text(36 * 8 + 8 - ft_width("Q", FT_SMALL) / 2, 20, "Q", FT_SMALL);
    ft_text(36 * 8 + 8 - ft_width(n, FT_SMALL) / 2, 31, n, FT_SMALL);
}

void rec_qnext(void)
{
    rec_q = rec_q == 24 ? 48 : rec_q == 48 ? 16 : rec_q == 16 ? 0 : 24;
    rec_qdraw();
    co_status(rec_q ? "Takes: their notes on this grid" : "Takes: their notes as played");
}
