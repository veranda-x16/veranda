/*
 * disp.c -- Veranda Composer: the display's position in the big digits
 * (overlay 10, with the pictures: co.h; DECISIONS V245, moved out
 * of ui.c, overlay 1, for its room): bar:beat, bar 0 in the count-in.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include "../musickit/digits.h"

#pragma code-name ("OVERLAY10")
#pragma rodata-name ("OVL10RO")
#pragma data-name ("OVL10DATA")
#pragma bss-name ("OVL10BSS")

#define POS_W   8
#define BIG_X   39
#define BIG_Y   22
#define b fbuf                          /* (main RAM: WBitmapUp reads it; 160 of the files' 256 bytes, free here) */
/* the position, bar:beat, in the big digits (one raw WBitmapUp) */
static unsigned int pos_shown;          /* (0xFFFF: drawn again; V244 clears it to 0, never a position) */

static void big(const char *s)
{
    unsigned char g, r, sh, hi, lo, c, *q;
    unsigned int x = 0;
    memset(b, 0, POS_W * BIG_H);
    for (; *s; ++s) {
        g = *s == ':' ? BIG_COLON : (unsigned char)(*s - '0');
        if (g > BIG_COLON || x + big_w[g] > POS_W * 8)
            continue;
        sh = x & 7;
        c = (unsigned char)(x >> 3);
        q = b + c;
        for (r = 0; r < BIG_H; ++r, q += POS_W) {
            hi = (unsigned char)(big_rows[g][r] >> 8);
            lo = (unsigned char)big_rows[g][r];
            q[0] |= hi >> sh;
            if (c + 1 < POS_W)
                q[1] |= (unsigned char)(hi << (8 - sh)) | (lo >> sh);
            if (c + 2 < POS_W && sh)
                q[2] |= (unsigned char)(lo << (8 - sh));
        }
        x += big_w[g] + 2;
    }
    WBitmapUp(b, BIG_X, POS_W, BIG_Y, BIG_H | 0x8000);
}

void disp_pos(void)
{
    unsigned int t = e_run ? e_now : 0, bt = bar_ticks();
    unsigned char bar = (unsigned char)(t / bt) + 1, beat = (unsigned char)((t % bt) / PPQ) + 1;
    unsigned int k;
    char s[8];
    if (e_cin) {                        /* (V234) the count-in: bar 0 */
        bar = 0;
        beat = e_beats - e_cin + 1;
    }
    k = ((unsigned int)bar << 4) | beat;
    if (k == pos_shown)
        return;
    pos_shown = k;
    s[0] = '0';
    if (bar >= 100) {                   /* (V331: bars 100-128 too) */
        bar -= 100;
        s[0] = '1';
    }
    s[1] = '0' + bar / 10;
    s[2] = '0' + bar % 10;
    s[3] = ':';
    s[4] = '0' + beat;
    s[5] = 0;
    big(s);
}

void disp_force(void)
{
    pos_shown = 0xFFFF;
    disp_pos();
}
