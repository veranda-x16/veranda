/*
 * vel.c -- Veranda Composer's piano roll, its other half (overlay 7: co.h;
 * DECISIONS V220): the header (the track's picture and name, the tools
 * Draw, Select, Erase and Ramp, the snap, the scale, a new note's
 * velocity, Quantize, Transpose, the track before and after, the zoom),
 * the region's strip and the ruler, the velocity lane and the bottom row
 * (the notes selected, the scroll bar across). roll.c (overlay 2) has the
 * grid; their shared state is rv (main RAM).
 *
 * The velocity lane: a stalk with a head at each note's start, its height
 * the note's velocity (0-127), the selected notes' heads solid. A head
 * dragged up or down sets that note's velocity; Shift and a drag moves
 * every selected note's velocity by the same amount; the Ramp tool draws a
 * line across the lane and sets each stalk under it to the line's height
 * (a crescendo, accents). The editing changes the notes' own vel byte.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>
#include <vrwin.h>

#pragma code-name ("OVERLAY7")
#pragma rodata-name ("OVL7RO")
#pragma data-name ("OVL7DATA")
#pragma bss-name ("OVL7BSS")

#define GX      6
#define GW      72
#define LANE    47              /* the lane: card rows 47-54 */
#define LY0     386             /* its 127 and 0 lines */
#define LY1     436
#define LH      (LY1 - LY0)
#define BOT     55              /* the bottom row */
static const unsigned char zooms[4] = { 12, 24, 48, 96 };
static const unsigned char snaps[4] = { 96, 48, 24, 12 };
static const char *const snapn[4] = { "1/4", "1/8", "1/16", "1/32" };
static const char *const dyn[6] = { "pp 32", "p 48", "mp 64", "mf 96", "f 112", "ff 127" };
static const unsigned char dynv[6] = { 32, 48, 64, 96, 112, 127 };
static const char *const keyn[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

static unsigned int z(void) { return zooms[rv.zi]; }

static int tx(unsigned int t)
{
    return (int)(((long)t - (long)rv.vx) * 8 / (int)z());
}

/* a label in a button of the header's picture, centred */
static void label(unsigned char x, unsigned char w, unsigned char row, const char *t)
{
    unsigned int l = x * 8 + 2, r = (x + w) * 8 - 3, tw = ft_width(t, FT_SMALL);
    clear(l + 1, row * 8 + 2, r - 1, row * 8 + 13);
    ft_text(((l + r) >> 1) - (tw >> 1) + 1, row * 8 + 1, t, FT_SMALL);
}

void vel_tools(void)
{
    unsigned char i;
    for (i = 0; i < 4; ++i)
        theme_rect(16 + i * 8, 8, 6, 2, i == rv.tool ? hilite : PAPER);
    theme_rect(31, 9, 8, 2, rv.scale ? hilite : PAPER);
    label(20, 6, 8, snapn[rv.si]);
    strcpy(sb, keyn[song.key & 15]);
    strcat(sb, song.key & 0x80 ? " minor" : " major");
    if (!rv.scale)
        strcpy(sb, "Off");
    label(31, 9, 8, sb);
    for (i = 0; i < 5 && dynv[i] < rv.vel; ++i)
        ;
    label(49, 7, 8, dyn[i]);
}

void vel_header(void)
{
    unsigned char t = cur_t;
    clear(0, 48, 638, 79);
    theme_rect(0, 80, 6, 4, SIDEBAR);
    theme_rect(0, 4, 6, 3, PAPER);
    theme_rect(0, 4, 9, 1, trk[t].colour);
    theme_rect(16, 64, 6, 4, SIDEBAR);
    theme_rect(20, 6, 8, 2, PAPER);
    theme_rect(48, 18, 6, 2, PAPER);
    theme_rect(49, 7, 8, 2, PAPER);
    theme_rect(67, 12, 6, 2, PAPER);
    theme_rect(67, 6, 8, 2, PAPER);
    PIC(pics_bank, P_I32(trk_pic(t)), 0, 6, 4, 4, PIC_COPY);
    PIC(frame_bank, P_ROLLHDR, 16, 6, 64, 4, PIC_COPY);
    ft_text(38, 48, trk[t].name, FT_BOLD);
    ui_num(sb, song.bars);
    strcat(sb, song.bars == 1 ? " bar" : " bars");
    ft_text(38, 62, sb, FT_SMALL);
    vel_tools();
}

/* rows 10-11: the region's strip (its name on the track's colour) and the
   bars and beats */
void vel_ruler(void)
{
    unsigned char c;
    unsigned int t, bt = bar_ticks(), x;
    clear(0, 80, 638, 95);
    theme_rect(0, 6, 10, 2, CHROME);
    theme_rect(GX, GW, 10, 1, trk[cur_t].colour);
    theme_rect(GX, GW, 11, 1, PAPER);
    theme_rect(78, 2, 10, 2, CHROME);
    cr_a = cur_t;                       /* (V226) the region at the view's start */
    cr_w = rv.vx;
    far_bank = reg_bank;
    far_call(reg_at);
    ft_text(GX * 8 + 3, 78, gm[0] ? gm : trk[cur_t].name, FT_SMALL | FT_BOLD);
    for (c = 0, t = rv.vx; c <= GW; ++c, t += z()) {
        x = (GX + c) * 8;
        if (t > e_len)
            break;
        if (t % bt == 0) {
            WVerticalLine(0xFF, x, 80, 95);
            ui_num(sb, t / bt + 1);
            ft_text(x + 2, 85, sb, FT_SMALL);
        } else if (t % PPQ == 0)
            WVerticalLine(0xFF, x, 91, 95);
    }
    WHorizontalLine(0xFF, 0, 638, 95);
}

/*---------------------------------------------------------------
  the velocity lane
 ---------------------------------------------------------------*/
static unsigned int nsel;

static void head(int x, unsigned char v, unsigned char sel)
{
    unsigned int X = GX * 8 + x + 3, h = (unsigned int)LH * v / 127;
    WVerticalLine(0xFF, X, LY1 - h, LY1);
    WVerticalLine(0xFF, X + 1, LY1 - h, LY1);
    if (sel) {
        SetPattern(1);
        WRectangle(X - 2, LY1 - h - 2, X + 3, LY1 - h + 3);
        SetPattern(0);
    } else {
        clear(X - 2, LY1 - h - 2, X + 3, LY1 - h + 3);
        WFrameRectangle(0xFF, X - 2, LY1 - h - 2, X + 3, LY1 - h + 3);
    }
}

/* the lane's notes: every pitch in the view's time */
static void lane_query(void)
{
    mdl_query(cur_t, rv.vx, rv.vx + GW * z(), 0, 127);
}

void vel_lane(void)
{
    unsigned int i;
    int x;
    unsigned char c, sv = 0, mixed = 0;
    clear(0, 377, 638, 438);
    theme_rect(0, 6, LANE, 8, CHROME);
    theme_rect(GX, GW, LANE, 8, SIDEBAR);
    theme_rect(78, 2, LANE, 8, CHROME);
    WHorizontalLine(0xFF, 0, 638, 376);
    ft_text(3, 378, "Velo-", FT_SMALL);
    ft_text(3, 388, "city", FT_SMALL);
    ft_text(28, LY0 - 6, "127", FT_SMALL);
    ft_text(32, (LY0 + LY1) / 2 - 6, "64", FT_SMALL);
    WHorizontalLine(0x92, GX * 8, 623, LY0);
    WHorizontalLine(0x92, GX * 8, 623, (LY0 + LY1) / 2);
    for (c = 0; c < GW; c += 16)
        WVerticalLine(0xFF, (GX + c) * 8, 377, 438);
    lane_query();
    nsel = 0;
    for (i = 0; i < vis_n; ++i) {
        x = tx(vis[i].tick);
        if (vis[i].flags & NF_SEL) {
            if (nsel && vis[i].vel != sv)
                mixed = 1;
            sv = vis[i].vel;
            ++nsel;
        }
        if (x < 0 || x >= GW * 8 - 5)
            continue;
        head(x, vis[i].vel, vis[i].flags & NF_SEL);
    }
    if (nsel) {
        ft_text(3, 418, "sel.", FT_SMALL);
        if (mixed)
            strcpy(sb, "mixed");
        else
            ui_num(sb, sv);
        ft_text(3, 427, sb, FT_SMALL | FT_BOLD);
    }
    WHorizontalLine(0xFF, 0, 638, 439);
}

void vel_bottom(void)
{
    unsigned int n = 0, i, k = mdl_count(cur_t);
    clear(0, 440, 47, 455);
    theme_rect(0, 6, BOT, 2, CHROME);
    for (i = 0; i < k; ++i) {
        mdl_get(cur_t, i);
        if (nb.flags & NF_SEL)
            ++n;
    }
    if (n) {
        ui_num(sb, n);
        strcat(sb, " sel.");
        ft_text(4, 441, sb, FT_SMALL);
    }
}

/*---------------------------------------------------------------
  editing the lane
 ---------------------------------------------------------------*/
static unsigned int ld_i = 0xFFFF;      /* the note dragged (its index), or 0xFFFF */
static unsigned int ld_tick;
static unsigned char ld_pitch, ld_v0, ld_shift;
static int rp_x0, rp_y0;                /* the ramp's start (Ramp) */

static unsigned char v_at(int y)
{
    int v = (int)((long)(LY1 - y) * 127 / LH);
    return (unsigned char)(v < 1 ? 1 : v > 127 ? 127 : v);
}

static void changed(void)
{
    vel_lane();
    rv.rows_again = 1;                  /* (the notes' velocity lines: roll.c draws the rows again) */
    co_edited(cur_t);
}

/* every selected note's velocity moved by d */
static void sel_by(int d)
{
    unsigned int i, k = mdl_count(cur_t);
    int v;
    for (i = 0; i < k; ++i) {
        mdl_get(cur_t, i);
        if (!(nb.flags & NF_SEL))
            continue;
        v = nb.vel + d;
        nb.vel = (unsigned char)(v < 1 ? 1 : v > 127 ? 127 : v);
        mdl_put(cur_t, i);
    }
}

/* the stalks between x0 and x1 set to the line from (x0, y0) to (x1, y1) */
static void ramp(int x0, int y0, int x1, int y1)
{
    unsigned int i, j;
    int x, t;
    if (x1 < x0) {
        t = x0, x0 = x1, x1 = t;
        t = y0, y0 = y1, y1 = t;
    }
    lane_query();
    for (i = 0; i < vis_n; ++i) {
        x = tx(vis[i].tick) + 3;
        if (x < x0 || x > x1)
            continue;
        j = mdl_find(cur_t, vis[i].tick, vis[i].pitch);
        if (j == 0xFFFF)
            continue;
        mdl_get(cur_t, j);
        nb.vel = v_at(x1 == x0 ? y1 : y0 + (int)((long)(y1 - y0) * (x - x0) / (x1 - x0)));
        mdl_put(cur_t, j);
    }
}

static void lane_press(void)
{
    int x = (int)ev_x - GX * 8, y = (int)ev_y, d, best = 99, bx;
    unsigned int i, bi = 0xFFFF;
    LOG("CO VEL PRESS");
    if (rv.tool == T_RAMP) {
        rp_x0 = x;
        rp_y0 = y;
        ramp(x, y, x, y);
        changed();
        rv.lane_drag = 1;
        return;
    }
    lane_query();
    for (i = 0; i < vis_n; ++i) {       /* the nearest stalk, then the nearest head */
        bx = tx(vis[i].tick) + 3;
        d = x - bx;
        if (d < 0)
            d = -d;
        if (d > 4)
            continue;
        d = y - (int)(LY1 - (unsigned int)LH * vis[i].vel / 127);
        if (d < 0)
            d = -d;
        if (d < best) {
            best = d;
            bi = i;
        }
    }
    if (bi == 0xFFFF)
        return;
    ld_tick = vis[bi].tick;
    ld_pitch = vis[bi].pitch;
    ld_v0 = vis[bi].vel;
    ld_shift = (vis[bi].flags & NF_SEL) != 0;   /* (V239: a selected note's stalk moves the selection's) */
    ld_i = mdl_find(cur_t, ld_tick, ld_pitch);
    rv.lane_drag = 1;
    eng_audition(cur_t, ld_pitch);
}

void vel_drag(void)
{
    int y = (int)ev_y;
    unsigned char v;
    if (rv.tool == T_RAMP) {
        ramp(rp_x0, rp_y0, (int)ev_x - GX * 8, y);
        changed();
        return;
    }
    if (ld_i == 0xFFFF)
        return;
    ld_i = mdl_find(cur_t, ld_tick, ld_pitch);
    if (ld_i == 0xFFFF)
        return;
    v = v_at(y);
    mdl_get(cur_t, ld_i);
    if (v == nb.vel)
        return;
    if (ld_shift)
        sel_by((int)v - (int)nb.vel);
    else {
        nb.vel = v;
        mdl_put(cur_t, ld_i);
    }
    changed();
    LOG("CO VEL SET");
}

void vel_release(void)
{
    ld_i = 0xFFFF;
    rv.lane_drag = 0;
}

/*---------------------------------------------------------------
  the header's buttons; Quantize, Transpose
 ---------------------------------------------------------------*/
static void quantize(void)
{
    unsigned int i, k = mdl_count(cur_t), q = snaps[rv.si], n = 0, t;
    unsigned char any = 0;
    for (i = 0; i < k; ++i) {
        mdl_get(cur_t, i);
        any |= nb.flags & NF_SEL;
    }
    for (i = 0; i < k;) {
        mdl_get(cur_t, i);
        t = (nb.tick + q / 2) / q * q;
        if ((any && !(nb.flags & NF_SEL)) || t == nb.tick || t >= e_len || mdl_find(cur_t, t, nb.pitch) != 0xFFFF) {
            ++i;
            continue;
        }
        mdl_delete(cur_t, i);
        nb.tick = t;
        if (nb.tick + nb.dur > e_len)
            nb.dur = e_len - nb.tick;
        mdl_insert(cur_t);
        ++n;
        i = 0;                          /* (the order changed: again from the start) */
    }
    ui_num(sb, n);
    strcat(sb, " notes moved to the snap");
    co_status(sb);
}

void vel_press(void)
{
    unsigned int cx = ev_x >> 3, cy = ev_y >> 3;
    unsigned char i;
    rv.action = 0;
    if (cy >= LANE && cy < LANE + 8 && cx >= GX && cx < GX + GW) {
        lane_press();
        return;
    }
    if (cy < 6 || cy >= 10)
        return;
    if (cy < 8 && cx >= 16 && cx < 48) {
        rv.tool = (unsigned char)((cx - 16) >> 3);
        vel_tools();
        co_status(rv.tool == T_RAMP ? "Ramp: drag across the velocity lane" : 0);
        return;
    }
    if (cy >= 8 && cx >= 20 && cx < 26) {
        rv.si = (rv.si + 1) & 3;
        vel_tools();
        return;
    }
    if (cy >= 8 && cx >= 31 && cx < 40) {
        rv.scale = !rv.scale;
        vel_tools();
        rv.action = RA_GRID;
        return;
    }
    if (cy >= 8 && cx >= 49 && cx < 56) {
        for (i = 0; i < 5 && dynv[i] < rv.vel; ++i)
            ;
        rv.vel = dynv[(i + 1) % 6];
        vel_tools();
        return;
    }
    if (cy < 8 && cx >= 48 && cx < 57) {
        quantize();
        rv.action = RA_ALL;
        return;
    }
    if (cy < 8 && cx >= 57 && cx < 66) {
        if (mdl_sel_move(cur_t, 0, ev_mods & 1 ? -1 : 1))
            rv.action = RA_ALL;
        else
            co_status("Select the notes to transpose (Shift: down)");
        return;
    }
    if (cy < 8 && cx >= 67 && cx < 79) {
        cur_t = (unsigned char)((cur_t + (cx < 73 ? NT - 1 : 1)) & (NT - 1));
        rv.action = RA_DRAW;
        return;
    }
    if (cy >= 8 && cx >= 67 && cx < 73)
        rv.action = cx < 70 ? RA_ZOUT : RA_ZIN;
}

#ifdef CO_TEST
void t_ramp(void) { ramp(t_a * 8, LY1 - t_b * LH / 127, t_c * 8, LY1 - t_w * LH / 127); changed(); }
#endif
