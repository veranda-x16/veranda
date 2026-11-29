/*
 * ruler.c -- Veranda Composer's Tracks view: the cycle band and the bars'
 * ruler (rows 6-7; overlay 9, with the frame's pictures: co.h; DECISIONS
 * V246, moved out of regd.c, overlay 18, for its room; the scale as
 * regd.c's).
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY9")
#pragma rodata-name ("OVL9RO")
#pragma data-name ("OVL9DATA")
#pragma bss-name ("OVL9BSS")

#define T0      18
#define TW      60

static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

static unsigned char bar_w(void)
{
    if ((unsigned int)song.bars * song.beats <= TW)
        return song.beats;
    return song.bars * 2 <= TW ? 2 : 1;
}

static unsigned char tpp;
static unsigned int x_base;
static int x_of(unsigned int t)
{
    if (t >= x_base)
        return T0 * 8 + (t - x_base) / tpp;
    return T0 * 8 - (int)((x_base - t) / tpp);
}

void reg_ruler(void)
{
    unsigned char b, q, bw = bar_w(), step = bw == 1 ? 4 : bw == 2 ? 2 : 1;
    unsigned int x;
    int l, r;
    tpp = (unsigned char)(bar_ticks() / (8 * bw));
    x_base = trk_off * bar_ticks();
    clear(T0 * 8, 48, 638, 63);
    theme_rect(T0, TW, 6, 1, CHROME);
    theme_rect(T0, TW, 7, 1, PAPER);
    theme_rect(78, 2, 6, 2, CHROME);
    l = x_of(song.lstart) >> 3;
    r = x_of(song.lend && song.lend <= e_len ? song.lend : e_len) >> 3;
    if (l < T0)
        l = T0;
    if (r > T0 + TW)
        r = T0 + TW;
    if (r > l) {
        if (song.loop)
            theme_rect((unsigned char)l, (unsigned char)(r - l), 6, 1, YELLOW);
        ui_rframe(l * 8, 48, r * 8 - 1, 55);
        WVerticalLine(0xFF, l * 8 + 2, 50, 53);
        WVerticalLine(0xFF, r * 8 - 3, 50, 53);
    }
    for (b = 0; b * bw < TW && trk_off + b < song.bars + 16; ++b) {
        x = (T0 + b * bw) * 8;
        WVerticalLine(0xFF, x, (trk_off + b) % step ? 60 : 56, 63);
        if ((trk_off + b) % step == 0) {
            ui_num(sb, trk_off + b + 1);
            ft_text(x + 3, 52, sb, FT_SMALL);
        }
        for (q = 1; q < bw; ++q)
            WVerticalLine(0xFF, x + q * 8, 60, 63);
    }
    WHorizontalLine(0xFF, T0 * 8, 638, 63);
}
