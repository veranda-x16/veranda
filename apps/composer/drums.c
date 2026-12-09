/*
 * drums.c -- Veranda Composer's Drums view (overlay 3: co.h; the approved
 * design's drums, DECISIONS V222): a drum track's notes as steps.
 *
 *   rows 6-9    the kit's picture, the track; the bar tabs (the bar shown
 *               inverted) and + (a bar more, up to 8); Copy bar (to the
 *               next; Shift: to every bar), Clear, Humanize; Swing (50-75 %:
 *               the off-beat sixteenths later in the engine); the step (1/16
 *               or 1/8); Add a row, Remove the row
 *   rows 10-11  the beats; the step playing has yellow paper (no sprite)
 *   rows 12-35  8 rows of 3 card rows (up to 16 rows: the others scroll):
 *               a header (a colour tab, a picture, the drum's name, its
 *               sound, M and S, a volume slider), then 16 steps (12 in 3/4)
 *               of 3 x 3 cards: a step on takes the row's colour with 1-8
 *               ink rungs, its velocity (0-127 by sixteens), so the level
 *               reads in both themes without the colour alone
 *   rows 36-46  the velocity lane for the chosen row: a bar a step, 0-127
 *               to the pixel; drag a bar up or down, or brush across; Even,
 *               Ramp, Random
 *   rows 47-56  the row's panel (drow.c, overlay 15): its sound (any of the
 *               61 drums of the ROM's kit), its volume
 *
 * (V664) A range of steps: a press on the beats' strip (rows 10-11) and a
 * drag along it, Shift and a press there to widen it, Ctrl+A the bar
 * (the steps' columns, every row, the strip's papers in the highlight);
 * Ctrl+C copies them, Ctrl+X cuts them, Delete clears them, Ctrl+V puts
 * what was copied at the range's first step (the bar's first without
 * one), row by row, with its repeats and flams; Esc: no range (drow.c's
 * drow_range does the work).
 *
 * A click on a step switches it and sounds it (a new step at the row's
 * velocity, 100); a drag up or down on a step changes its velocity. A drum
 * hit is an ordinary note (a GM drum note, a step long), so the piano roll
 * shows the same track; the rows are the song's kit (co.h: drows).
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY3")
#pragma rodata-name ("OVL3RO")
#pragma data-name ("OVL3DATA")
#pragma bss-name ("OVL3BSS")

#define ROW0    12              /* the first row's card row: 3 card rows each */
#define NVIS    8
#define LANE    36              /* the velocity lane: rows 36-46 */
#define LY0     296
#define LY1     366
#define LH      (LY1 - LY0)
#define DEF_VEL 100
#define DLANE(f) (far_bank = drow_bank, far_call(f))
static unsigned char dt = 0xFF;         /* the drum track shown */
#define st dsteps
#define page dpage
static unsigned char play_s = 0xFF;     /* the step shown playing */
static unsigned char rtop;              /* the first row shown */
static unsigned char drag, d_r, d_s, d_moved;
static unsigned int d_y;
static unsigned char d_v;
#define DG_STEP 1
#define DG_LANE 2
#define DG_SWING 3
#define DG_SEL  4
static unsigned char sel0 = 0xFF, sel1;
static unsigned char sx(unsigned char i);
static void rows(void);
static unsigned char lo(void) { return sel0 < sel1 ? sel0 : sel1; }
static unsigned char hi(void) { return sel0 < sel1 ? sel1 : sel0; }
/* the beats' strip's paper at step s: the range's, the step playing's, or none */
static void strip(unsigned char s)
{
    theme_rect(sx(s), 3, 10, 2, s == play_s ? YELLOW : sel0 != 0xFF && s >= lo() && s <= hi() ? hilite : PAPER);
}

static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

static unsigned char nsteps(void) { return dstep == 48 ? song.beats * 2 : song.beats * 4; }
static unsigned char sx(unsigned char i) { return (unsigned char)(22 + 3 * i + i / 4); }

static void edited(void)
{
    co_edited(dt);
}

static void load_bar(void) { DLANE(bar_load); }

/*---------------------------------------------------------------
  the header (rows 6-9)
 ---------------------------------------------------------------*/
static void slider(unsigned int x0, unsigned int x1, unsigned int y, unsigned char v, unsigned char most)
{
    unsigned int k = x0 + (unsigned int)((unsigned long)(x1 - x0) * v / most);
    clear(x0 - 2, y - 3, x1 + 2, y + 4);
    WHorizontalLine(0xFF, x0, x1, y);
    WHorizontalLine(0xFF, x0, k, y + 1);
    clear(k - 1, y - 3, k + 1, y + 4);
    WFrameRectangle(0xFF, k - 1, y - 3, k + 1, y + 4);
}

static void swing(void)
{
    char *p;
    slider(41 * 8, 49 * 8, 55, song.swing - 50, 25);
    clear(50 * 8, 49, 53 * 8 + 7, 62);
    p = ui_num(sb, song.swing);
    strcpy(p, "%");
    ft_text(50 * 8, 49, sb, FT_SMALL | FT_BOLD);
}

/* the bar tabs: 8 at a time (the eight the shown bar is in) */
static unsigned char tab0(void) { return page & ~7; }

static void tabs(void)
{
    unsigned char b, x, f = tab0();
    clear(19 * 8, 48, 36 * 8 + 7, 63);
    theme_rect(19, 18, 6, 2, SIDEBAR);
    for (b = f; b < song.bars && b < f + 8; ++b) {
        x = 19 + (b - f) * 2;
        ui_num(sb, b + 1);
        if (b == page) {
            theme_rect(x, 2, 6, 2, PAPER);
            SetPattern(1);
            WRectangle(x * 8 + 1, 49, x * 8 + 14, 62);
            ft_text(x * 8 + (b < 9 ? 4 : 1), 49, sb, FT_BOLD | FT_CUT);
        } else
            co_btn(x, 2, 6, sb, 0);
    }
    if (b == song.bars && b < f + 8 && song.bars < BARS_MAX)
        co_btn(19 + (b - f) * 2, 2, 6, "+", 0);
}

static void header(void)
{
    char *p;
    clear(0, 48, 638, 79);
    theme_rect(0, 80, 6, 4, SIDEBAR);
    theme_rect(0, 4, 6, 3, PAPER);
    theme_rect(0, 4, 9, 1, trk[dt].colour);
    PIC(pics_bank, P_I32(PI_DRUMS), 0, 6, 4, 4, PIC_COPY);
    ft_text(38, 48, trk[dt].name, FT_BOLD);
    p = ui_num(sb, song.bars);
    strcpy(p, song.bars == 1 ? " bar" : " bars");
    ft_text(38, 62, sb, FT_SMALL);
    ft_text(16 * 8, 50, "Bar", FT_SMALL);
    tabs();
    co_btn(16, 8, 8, "Copy bar", 0);
    co_btn(24, 7, 8, "Clear", 0);
    co_btn(31, 9, 8, "Humanize", 0);
    ft_text(37 * 8, 50, "Swing", FT_SMALL);
    swing();
    ft_text(41 * 8, 65, "Steps", FT_SMALL);
    co_btn(45, 6, 8, dstep == 48 ? "1/8" : "1/16", 0);
    co_btn(67, 12, 6, "Add a row", 0);
    co_btn(67, 12, 8, "Remove the row", 0);
    WHorizontalLine(0xFF, 0, 638, 79);
}

/* rows 10-11: the beats; the step playing (yellow paper) */
static void beats(void)
{
    unsigned char i, n = nsteps();
    unsigned int x;
    clear(0, 80, 638, 95);
    theme_rect(0, 80, 10, 2, PAPER);
    ft_text(8, 82, "Sounds", FT_BOLD);
    for (i = 0; i < n; ++i) {
        x = sx(i) * 8;
        if (i % (dstep == 48 ? 2 : 4) == 0) {
            sb[0] = '1' + (dstep == 48 ? i / 2 : i / 4);
            sb[1] = 0;
            ft_text(x + 9, 80, sb, FT_BOLD);
        } else {
            SetPattern(1);
            WRectangle(x + 11, 89, x + 12, 90);
        }
    }
    ft_text(74 * 8, 82, "Steps", FT_SMALL);
    WHorizontalLine(0xFF, 0, 638, 95);
    play_s = 0xFF;
    for (i = 0; i < n; ++i)
        strip(i);
}

/* (V664) drow.c's range work (d_arg: 1 copy, 2 clear, 3 cut, 4 paste;
   dw_r, dw_s the range, dw_v the bar's steps), then the rows again */
static void range(unsigned char k)
{
    if (sel0 == 0xFF && k != 4)
        return;
    d_arg = k;
    dw_r = sel0 == 0xFF ? 0 : lo();
    dw_s = hi();
    dw_v = nsteps();
    DLANE(drow_range);
    if (k > 1) {
        rows();
        DLANE(dlane);
        edited();
    }
}

/*---------------------------------------------------------------
  the rows
 ---------------------------------------------------------------*/
static void small_btn(unsigned char cx, unsigned char cy, const char *t, unsigned char on)
{
    unsigned int x = (unsigned int)cx * 8 + 1, y = (unsigned int)cy * 8 + 1;
    theme_rect(cx, 2, cy, 2, PAPER);
    clear(x - 1, y - 1, x + 14, y + 14);
    if (on) {
        SetPattern(1);
        WRectangle(x, y, x + 13, y + 13);
        ft_text(x + 4, y, t, FT_BOLD | FT_CUT);
    } else {
        ui_rframe(x, y, x + 13, y + 13);
        ft_text(x + 4, y, t, 0);
    }
}

static void cell(unsigned char r, unsigned char s)
{
    unsigned char x = sx(s), y0 = ROW0 + 3 * (r - rtop), v = st[r][s], k, h;
    unsigned int X0 = x * 8 + 2, Y0 = y0 * 8 + 2, X1 = X0 + 19, Y1 = Y0 + 19;
    clear(x * 8, y0 * 8, x * 8 + 23, y0 * 8 + 23);
    if (v) {
        theme_rect(x, 3, y0, 3, drum_colour(drows[r].smp ? 0x80 : drows[r].note));
        ui_rframe(X0, Y0, X1, Y1);
        h = (unsigned char)((v * 8 + 63) / 127);
        if (!h)
            h = 1;
        for (k = 0; k < h; ++k)
            WHorizontalLine(0xFF, X0 + 4, X1 - 4, Y1 - 3 - k * 2);
        h = dspare[r][s];               /* (V229) repeats: dots at the top; a flam: two ticks */
        if (h & SP_REP)                 /* (above the frame: a dot a hit, 2-4) */
            for (k = 0; k <= (h & SP_REP); ++k)
                WHorizontalLine(0xFF, X0 + 2 + k * 4, X0 + 3 + k * 4, Y0 - 2);
        if (h & SP_FLAM) {
            WHorizontalLine(0xFF, X1 - 8, X1 - 7, Y0 - 2);
            WHorizontalLine(0xFF, X1 - 3, X1 - 1, Y0 - 2);
            WHorizontalLine(0xFF, X1 - 8, X1 - 1, Y0 - 1);
        }
    } else if (drows[r].steps && s >= drows[r].steps) {    /* past the row's own length */
        theme_rect(x, 3, y0, 3, CHROME);
        SetPattern(2);
        WRectangle(X0 + 1, Y0 + 1, X1 - 1, Y1 - 1);
        SetPattern(0);
    } else {
        theme_rect(x, 3, y0, 3, (s / 4) & 1 ? SIDEBAR : PAPER);
        ui_rframe(X0 + 1, Y0 + 1, X1 - 1, Y1 - 1);
    }
}

static void row_head(unsigned char r)
{
    unsigned char y0 = ROW0 + 3 * (r - rtop);
    unsigned int Y = y0 * 8;
    struct drow *d = drows + r;
    clear(0, Y, 175, Y + 23);
    theme_rect(0, 22, y0, 3, r == drow_cur ? hilite : SIDEBAR);
    theme_rect(0, 1, y0, 3, drum_colour(d->smp ? 0x80 : d->note));
    theme_rect(1, 2, y0, 3, PAPER);
    PIC(pics_bank, P_I16(drum_pic(d->smp ? 0x80 : d->note)), 1, y0, 2, 2, PIC_COPY);
    t_drum = d->note;
    DRUM_NAME();
    while (ft_width(gm, FT_BOLD) > 92)
        gm[strlen(gm) - 1] = 0;
    ft_text(26, Y, gm, FT_BOLD);
    ui_num(sb, d->note);
    ft_text(26, Y + 12, "FM . note ", FT_SMALL);
    ft_text(26 + ft_width("FM . note ", FT_SMALL), Y + 12, sb, FT_SMALL);
    small_btn(15, y0, "M", d->mute);
    small_btn(17, y0, "S", d->solo);
    slider(15 * 8 + 2, 21 * 8 - 3, Y + 20, d->vol, 15);
    WVerticalLine(0xFF, 175, Y, Y + 23);
    WHorizontalLine(0xFF, 0, 175, Y + 23);
}

static void row(unsigned char r)
{
    unsigned char s, n = nsteps(), y0 = ROW0 + 3 * (r - rtop);
    unsigned int Y = y0 * 8;
    if (r < rtop || r >= rtop + NVIS)
        return;
    if (r >= ndrows) {
        clear(0, Y, 623, Y + 23);
        theme_rect(0, 78, y0, 3, PAPER);
        return;
    }
    row_head(r);
    for (s = 0; s < n; ++s)
        cell(r, s);
    clear(sx(n) * 8, Y, 623, Y + 23);
    theme_rect(sx(n), 78 - sx(n), y0, 3, PAPER);
    ui_num(sb, drows[r].steps ? drows[r].steps : n);
    ft_text(75 * 8, Y + 4, sb, drows[r].steps ? FT_BOLD : 0);
    WHorizontalLine(0x88, 176, 623, Y + 23);
}

static void rows(void)
{
    unsigned char r;
    for (r = rtop; r < rtop + NVIS; ++r)
        row(r);
    theme_rect(78, 2, 10, 26, CHROME);
    dbar.first = rtop;
    dbar.total = ndrows > NVIS ? ndrows : NVIS;
    sc = &dbar;
    far_bank = ui_bank;
    far_call(ui_scroll);
    WHorizontalLine(0xFF, 0, 638, 287);
}

static unsigned char find_dt(void)
{
    unsigned char t;
    if (trk[cur_t].kind == 1)
        return cur_t;
    for (t = 0; t < NT; ++t)
        if (trk[t].kind == 1)
            return t;
    return 0xFF;
}

static void panel(void)
{
    far_bank = drow_bank;
    far_call(drow_draw);
}

void drums_draw(void)
{
    dt = find_dt();
    if (page >= song.bars)
        page = 0;
    if (drow_cur >= ndrows)
        drow_cur = 0;
    if (dt == 0xFF) {
        ft_text(16, 64, "There is no drum track. In Tracks, choose a track: Tone's sound, Drum kits.", 0);
        return;
    }
    cur_t = dt;
    drum_t = dt;
    load_bar();
    header();
    beats();
    rows();
    DLANE(dlane);
    panel();
}

/*---------------------------------------------------------------
  editing
 ---------------------------------------------------------------*/

/* step s of row r set to velocity v (0: off) */
static void set_step(unsigned char r, unsigned char s, unsigned char v)
{
    dw_r = r;
    dw_s = s;
    dw_v = v;
    dw_sp = v ? dspare[r][s] : 0;
    DLANE(step_write);
    if (r >= rtop && r < rtop + NVIS)
        cell(r, s);
    if (r == drow_cur) {
        d_arg = s;
        DLANE(lane_bar);
    }
    edited();
}

static void choose_row(unsigned char r)
{
    unsigned char o = drow_cur;
    if (r == o)
        return;
    drow_cur = r;
    if (o >= rtop && o < rtop + NVIS)
        row_head(o);
    if (r >= rtop && r < rtop + NVIS)
        row_head(r);
    DLANE(dlane);
    panel();
}

static unsigned char step_at(unsigned int cx)
{
    unsigned char s, n = nsteps();
    for (s = 0; s < n; ++s)
        if (cx >= sx(s) && cx < sx(s) + 3)
            return s;
    return 0xFF;
}

static void row_mute(unsigned char r, unsigned char solo)
{
    if (solo)
        drows[r].solo = !drows[r].solo;
    else
        drows[r].mute = !drows[r].mute;
    drows_apply();
    edited();
    row_head(r);
}

void drums_press(void)
{
    unsigned int x = ev_x, cx = ev_x >> 3, cy = ev_y >> 3, Y;
    unsigned char r, s, b, h;
    drag = 0;
    if (dt == 0xFF)
        return;
    if (cy >= 6 && cy < 10) {
        if (cy < 8 && cx >= 19 && cx < 35) {
            b = (unsigned char)(tab0() + (cx - 19) / 2);
            if (b > song.bars)
                return;
            if (b == song.bars) {
                far_bank = ui_bank;
                far_call(ui_bar_more);
                page = song.bars - 1;
            } else
                page = b;
            drums_draw();
            return;
        }
        if (cy >= 8 && cx >= 16 && cx < 24)
            d_arg = ev_mods & 1, DLANE(bar_copy), edited();
        else if (cy >= 8 && cx >= 24 && cx < 31)
            d_arg = 0, DLANE(bars_clear), edited();
        else if (cy >= 8 && cx >= 31 && cx < 40) {
            DLANE(humanize);
            load_bar();
            rows();
            return;
        } else if (cy < 8 && cx >= 41 && cx < 54) {
            drag = DG_SWING;
            drums_drag();
            return;
        } else if (cy >= 8 && cx >= 45 && cx < 51) {
            dstep = dstep == 24 ? 48 : 24;
            play_s = 0xFF;
        } else if (cx >= 67 && cx < 79) {
            far_bank = drow_bank;
            far_call(cy < 8 ? drow_add : drow_remove);
            if (rtop + NVIS > ndrows)
                rtop = ndrows > NVIS ? ndrows - NVIS : 0;
        } else
            return;
        drums_draw();
        return;
    }
    if (cy >= 10 && cy < 12) {          /* (V664) the beats' strip: a range of steps */
        s = step_at(cx);
        if (s == 0xFF)
            return;
        if (!(ev_mods & 1) || sel0 == 0xFF)
            sel0 = s;
        sel1 = s;
        drag = DG_SEL;
        beats();
        LOG("CO DRUM RANGE");
        return;
    }
    if (cy >= ROW0 && cy < ROW0 + 3 * NVIS) {
        r = (unsigned char)(rtop + (cy - ROW0) / 3);
        if (cx >= 78) {
            sc = &dbar;
            far_bank = ui_bank;
            far_call(ui_scroll_hit);
            if (sc_hit == VS_BACK || sc_hit == VS_PGBACK)
                ev_k = KEY_UP;
            else if (sc_hit == VS_FWD || sc_hit == VS_PGFWD)
                ev_k = KEY_DOWN;
            else
                return;
            drums_key();
            return;
        }
        if (r >= ndrows)
            return;
        Y = (ROW0 + 3 * (r - rtop)) * 8;
        if (cx < 22) {
            if (cx >= 15 && cx < 19 && ev_y < Y + 16) {
                row_mute(r, cx >= 17);
                return;
            }
            if (cx >= 15 && ev_y >= Y + 16) {
                drows[r].vol = (unsigned char)(x < 122 ? 0 : x > 165 ? 15 : (x - 122) * 15 / 43);
                drows_apply();
                edited();
                row_head(r);
                return;
            }
            choose_row(r);
            eng_audition(dt, drows[r].note);
            return;
        }
        s = step_at(cx);
        if (s == 0xFF)
            return;
        choose_row(r);
        d_last = s;
        if (st[r][s] && (ev_mods & 5) && (!drows[r].steps || s < drows[r].steps)) {
            h = dspare[r][s];           /* (V229) Shift: the repeats round 1-4; Alt: the flam */
            dspare[r][s] = ev_mods & 1 ? (h & ~SP_REP) | ((h + 1) & SP_REP) : h ^ SP_FLAM;
            set_step(r, s, st[r][s]);
            far_bank = drow_bank;
            far_call(drow_draw);
            return;
        }
        if (drows[r].steps && s >= drows[r].steps)
            return;
        d_r = r;
        d_s = s;
        d_y = ev_y;
        d_moved = 0;
        d_v = st[r][s];
        drag = DG_STEP;
        if (!d_v) {                     /* a new step: on at the row's velocity, heard */
            set_step(r, s, DEF_VEL);
            d_v = DEF_VEL;
            d_moved = 1;
            eng_audition(dt, drows[r].note);
        }
        d_arg = s;
        DLANE(lane_info);
        LOG("CO STEP");
        return;
    }
    if (cy >= LANE && cy < LANE + 11) {
        if (cy >= 44 && cx < 22) {
            d_arg = cx < 9 ? 0 : cx < 15 ? 1 : 2;
            DLANE(lane_op);
            row(drow_cur);
            return;
        }
        drag = DG_LANE;
        drums_drag();
        return;
    }
    if (cy >= 47) {
        far_bank = drow_bank;
        far_call(drow_press);
        if (drow_redraw) {
            drow_redraw = 0;
            drums_draw();
        }
    }
}

void drums_drag(void)
{
    unsigned char s, v;
    int d;
    switch (drag) {
    case DG_STEP:                       /* up or down: the step's velocity */
        d = ((int)d_y - (int)ev_y) * 2;
        if (d > -4 && d < 4 && !d_moved)
            return;
        d_moved = 1;
        d += d_v;
        v = (unsigned char)(d < 1 ? 1 : d > 127 ? 127 : d);
        if (v != st[d_r][d_s]) {
            set_step(d_r, d_s, v);
            d_arg = d_s;
            DLANE(lane_info);
        }
        break;
    case DG_LANE:                       /* a bar, or brushed across */
        s = step_at(ev_x >> 3);
        if (s == 0xFF || !st[drow_cur][s] || ev_y < LY0 - 4 || ev_y > LY1 + 4)
            return;
        d_arg = (unsigned char)ev_y;
        DLANE(lane_v);
        v = d_arg;
        if (v != st[drow_cur][s]) {
            set_step(drow_cur, s, v);
            d_arg = s;
            DLANE(lane_info);
            LOG("CO DRUM LANE SET");
        }
        break;
    case DG_SEL:
        s = step_at(ev_x >> 3);
        if (s != 0xFF && s != sel1) {
            sel1 = s;
            beats();
        }
        break;
    case DG_SWING:
        d = (int)((long)((int)ev_x - 41 * 8) * 25 / 64) + 50;
        v = (unsigned char)(d < 50 ? 50 : d > 75 ? 75 : d);
        if (v != song.swing) {
            song.swing = v;
            eng_swing(v);
            edited();
            swing();
        }
        break;
    }
}

void drums_release(void)
{
    if (drag == DG_STEP && !d_moved)    /* a click on a step that was on: off */
        set_step(d_r, d_s, 0);
    drag = 0;
}

void drums_key(void)
{
    unsigned char k = ev_k;
    if (dt == 0xFF)
        return;
    if (k == 1 || k == KEY_ESC) {       /* (V664) Ctrl+A: the bar's steps; Esc: none */
        sel0 = k == 1 ? 0 : 0xFF;
        sel1 = nsteps() - 1;
        beats();
        return;
    }
    if (k == 3 || k == 24 || k == KEY_DELETE) {     /* Ctrl+C, Ctrl+X, Delete */
        range(k == 3 ? 1 : k == 24 ? 3 : 2);
        return;
    }
    if (k == 22) {                      /* Ctrl+V */
        range(4);
        return;
    }
    if (k == KEY_RIGHT || k == KEY_PGDN)
        page = page + 1 < song.bars ? page + 1 : 0;
    else if ((k == KEY_LEFT && (ev_mods & KEYM_ARROW)) || k == KEY_PGUP)
        page = page ? page - 1 : song.bars - 1;
    else if (k == KEY_UP && rtop) {
        --rtop;
        rows();
        return;
    } else if (k == KEY_DOWN && rtop + NVIS < ndrows) {
        ++rtop;
        rows();
        return;
    } else
        return;
    drums_draw();
}

/* the step playing: yellow paper over its beat cards (rows 10-11); the
   page follows the song */
void drums_tick(void)
{
    unsigned int now = e_now, bt = bar_ticks();
    unsigned char s, b;
    if (dt == 0xFF)
        return;
    b = (unsigned char)(now / bt);
    if (b != page) {
        page = b;
        drums_draw();
    }
    s = (unsigned char)((now % bt) / dstep);
    if (s == play_s)
        return;
    b = play_s;
    play_s = s;
    if (b != 0xFF)
        strip(b);
    strip(s);
}

void drums_idle(void)
{
    unsigned char s = play_s;
    play_s = 0xFF;
    if (s != 0xFF && dt != 0xFF)
        strip(s);
}

#ifdef CO_TEST
void t_drum_step(void) { page = t_c; load_bar(); set_step(t_a, t_b, (unsigned char)t_w); }
void t_drum_lane(void) { d_arg = t_a; DLANE(lane_op); }
#endif
