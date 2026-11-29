/*
 * roll2.c -- Veranda Composer's piano roll, its selection's work (overlay
 * 16: co.h; DECISIONS V239; roll.c, overlay 2, calls it): a rubber band
 * (shown inverted) drawn on the empty grid with the Select tool selects the notes it
 * covers (Shift: added to the selection); the arrow keys nudge the
 * selected notes (Up and Down a semitone, Left and Right a snap step);
 * Ctrl+X, Ctrl+C and Ctrl+V cut, copy and paste them, through a RAM bank
 * of their own (taken at the first copy), pasted at the playhead (the
 * first tick shown when the song is stopped) and left selected.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"

#pragma code-name ("OVERLAY16")
#pragma rodata-name ("OVL16RO")
#pragma data-name ("OVL16DATA")
#pragma bss-name ("OVL16BSS")

#define GX      6               /* (roll.c's grid) */
#define GW      72
#define GY      96
#define NROW    35
static const unsigned char zooms[4] = { 12, 24, 48, 96 };
static const unsigned char snaps[4] = { 96, 48, 24, 12 };
static unsigned int bx0, by0, bx1, by1;
static unsigned char clip_bank;
static unsigned int clip_n;

static void frame(void)                 /* (the band shown inverted: drawn twice, gone) */
{
    unsigned int l = bx0 < bx1 ? bx0 : bx1, t = by0 < by1 ? by0 : by1;
    WInvertRectangle(l, t, bx0 ^ bx1 ^ l, by0 ^ by1 ^ t);
}

void band_start(void)
{
    bx0 = bx1 = ev_x;
    by0 = by1 = ev_y;
    frame();
}

void band_drag(void)
{
    frame();
    bx1 = ev_x < GX * 8 ? GX * 8 : ev_x >= (GX + GW) * 8 ? (GX + GW) * 8 - 1 : ev_x;
    by1 = ev_y < GY ? GY : ev_y >= GY + NROW * 8 ? GY + NROW * 8 - 1 : ev_y;
    frame();
}

/* the band's notes selected */
void band_end(void)
{
    unsigned int l, r, t0, t1, i, n = 0;
    unsigned char hi, lo, z = zooms[rv.zi];
    frame();
    l = bx0 < bx1 ? bx0 : bx1;
    r = bx0 ^ bx1 ^ l;
    t0 = rv.vx + (l - GX * 8) * z / 8; /* (under 576 x 96: no long) */
    t1 = rv.vx + (r - GX * 8) * z / 8;
    hi = (unsigned char)(rv.ptop - ((by0 < by1 ? by0 : by1) - GY) / 8);
    lo = (unsigned char)(rv.ptop - ((by0 < by1 ? by1 : by0) - GY) / 8);
    for (i = 0; i < mdl_count(cur_t); ++i) {
        mdl_get(cur_t, i);
        if (nb.pitch >= lo && nb.pitch <= hi && nb.tick + nb.dur > t0 && nb.tick <= t1) {
            nb.flags |= NF_SEL;
            mdl_put(cur_t, i);
            ++n;
        }
    }
#ifdef CO_TEST
    t_saynum("CO BAND NOTES ", n);
#endif
}

static unsigned int selected(void)
{
    unsigned int i, n = 0;
    for (i = 0; i < mdl_count(cur_t); ++i) {
        mdl_get(cur_t, i);
        n += (nb.flags & NF_SEL) != 0;
    }
    return n;
}

static void copy(void)
{
    unsigned int i, k = 0, t0 = 0xFFFF;
    for (i = 0; i < mdl_count(cur_t); ++i) {
        mdl_get(cur_t, i);
        if ((nb.flags & NF_SEL) && nb.tick < t0)
            t0 = nb.tick;
    }
    if (t0 == 0xFFFF)
        return;
    if (!clip_bank && !(clip_bank = BankAlloc(1)))
        return;
    for (i = 0; i < mdl_count(cur_t); ++i) {
        mdl_get(cur_t, i);
        if (nb.flags & NF_SEL) {
            nb.tick -= t0;
            BankCopy(&nb, (void *)(0xA000 + k * 8), 8, 0, clip_bank);
            ++k;
        }
    }
    clip_n = k;
}

static void paste(void)
{
    unsigned int i, at = e_run ? e_now : rv.vx;
    if (!clip_n)
        return;
    mdl_sel_none(cur_t);
    for (i = 0; i < clip_n; ++i) {
        BankCopy((void *)(0xA000 + i * 8), &nb, 8, clip_bank, 0);
        nb.tick += at;
        if (nb.tick < at || nb.tick >= e_len)
            continue;
        if (nb.dur > e_len - nb.tick)
            nb.dur = e_len - nb.tick;
        nb.flags = NF_SEL;
        if (mdl_find(cur_t, nb.tick, nb.pitch) == 0xFFFF)
            mdl_insert(cur_t);
    }
}

/* (roll.c's keys) cr_a the key: cr_r 1 done (the notes changed), 0 not ours */
void roll2_key(void)
{
    unsigned char k = cr_a, s = snaps[rv.si];
    cr_r = 0;
    if (k == 3 || k == 24) {            /* Ctrl+C, Ctrl+X */
        copy();
        if (k == 24 && clip_n && mdl_sel_del(cur_t)) {
            u_name = 15;
            cr_r = 1;
        }
        return;
    }
    if (k == 22) {                      /* Ctrl+V */
        paste();
        u_name = 14;
        cr_r = 1;
        return;
    }
    if ((k != KEY_UP && k != KEY_DOWN && k != KEY_RIGHT && (k != KEY_LEFT || !(ev_mods & KEYM_ARROW))) ||
        !selected())                    /* (not an arrow, or none selected: the arrows scroll then) */
        return;
    u_name = 16;
    cr_r = mdl_sel_move(cur_t, k == KEY_RIGHT ? s : k == KEY_LEFT ? -(int)s : 0,
                        k == KEY_UP ? 1 : k == KEY_DOWN ? -1 : 0) || 1;
}
