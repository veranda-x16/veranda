/*
 * regd.c -- Veranda Composer's regions drawn and dragged (overlay 18: co.h;
 * DECISIONS V226; the table and its work are reg.c's, overlay 19, read a
 * region at a time through rgbuf): the cycle band and the ruler (rows 6-7),
 * the lanes' regions, the pointer on them.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY18")
#pragma rodata-name ("OVL18RO")
#pragma data-name ("OVL18DATA")
#pragma bss-name ("OVL18BSS")

#define T0      18
#define TW      60
#define LANE0   8
#define LANE_H  4
#define NREG    64
#define REG(f) (far_bank = reg_bank, far_call(f))
#define RUL() (far_bank = frame_bank, far_call(reg_ruler))     /* (ruler.c, overlay 9: V246) */
static unsigned char dmode;             /* the drag: 1 move, 2 copy, 3 resize, 4 the cycle's start, 5 its end */
static unsigned int dx0, dpos;          /* the press's x; the drag's new start or end (ticks) */
static unsigned char dclick, dtr;      /* (V665) the lane the region is dragged to */
static unsigned char f_trk, f_link;     /* a region read (fetch) */
static unsigned int f_start, f_len;
#define f_name ((char *)rgbuf + 6)
#define sel reg_sel

static void fetch(unsigned char i)
{
    cr_a = i;
    REG(reg_get);
    f_trk = rgbuf[0];
    f_start = rgbuf[1] | rgbuf[2] << 8;
    f_len = rgbuf[3] | rgbuf[4] << 8;
    f_link = rgbuf[5];
}

static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

static void edited(void)
{
    if (!dirty) {
        dirty = 1;
        ui_title();
    }
}

/*---------------------------------------------------------------
  the timeline's scale (as tracks.c's)
 ---------------------------------------------------------------*/
static unsigned char bar_w(void)
{
    if ((unsigned int)song.bars * song.beats <= TW)
        return song.beats;
    return song.bars * 2 <= TW ? 2 : 1;
}

/* (V237) a pixel is tpp ticks (12 to 48: a whole number for 3/4 and 4/4
   at every scale), from tick x_base at the timeline's left: scale() sets
   them at each entry */
static unsigned char tpp;
static unsigned int x_base;
static void scale(void)
{
    tpp = (unsigned char)(bar_ticks() / (8 * bar_w()));
    x_base = trk_off * bar_ticks();
}

static int x_of(unsigned int t)
{
    if (t >= x_base)
        return T0 * 8 + (t - x_base) / tpp;
    return T0 * 8 - (int)((x_base - t) / tpp);
}

/* a short ink line (vline.s) */
void __fastcall__ vhl(unsigned int x0), vvl(unsigned int x);
extern unsigned int vh_x1, vh_y;
static void hl(unsigned int x0, unsigned int x1, unsigned int y)
{
    vh_x1 = x1;
    vh_y = y;
    vhl(x0);
}

/* x's tick, snapped to a beat (a card a beat) or a bar */
static unsigned int t_of(unsigned int x)
{
    long t;
    unsigned int q = bar_w() == song.beats ? PPQ : bar_ticks();
    if (x < T0 * 8)
        x = T0 * 8;
    t = (long)(x - T0 * 8) * bar_ticks() / (8 * bar_w()) + (long)trk_off * bar_ticks();
    t = (t + q / 2) / q * q;
    return t > e_len ? e_len : (unsigned int)t;
}

/*---------------------------------------------------------------
  drawing
 ---------------------------------------------------------------*/

static void region(unsigned char i)
{
    unsigned char t, y0, kind, lo = 127, hi = 0, py, lk;
    unsigned int y, X0, X1, Y0, Y1, k, sc;
    struct note *v;
    int c0, c1, x0, x1;
    char nm[10];
    fetch(i);
    t = f_trk;
    y0 = LANE0 + LANE_H * t;
    y = (unsigned int)y0 << 3;
    Y0 = y + 1;
    Y1 = y + 30;
    kind = trk[t].kind;
    memcpy(nm, f_name, 10);
    lk = f_link;
    c0 = (x_of(f_start) + 7) >> 3;
    c1 = (x_of(f_start + f_len) + 4) >> 3;
    if (c0 < T0)
        c0 = T0;
    if (c1 > T0 + TW)
        c1 = T0 + TW;
    if (c1 - c0 < 1)
        return;
    X0 = c0 * 8 + 1;
    X1 = c1 * 8 - 2;
    theme_rect((unsigned char)c0, (unsigned char)(c1 - c0), y0, 4, trk[t].colour);
    clear(X0, Y0, X1, Y1);
    ui_rframe(X0, Y0, X1, Y1);
    if (i == sel) {
        ui_rframe(X0 + 1, Y0 + 1, X1 - 1, Y1 - 1);
        SetPattern(1);
        WRectangle(X0 + 2, Y0 + 2, X1 - 2, Y0 + 10);
        if (X1 - X0 > 24)
            ft_text(X0 + 4, Y0 - 1, nm, FT_SMALL | FT_BOLD | FT_CUT);
    } else {
        if (X1 - X0 > 24)
            ft_text(X0 + 3, Y0 - 1, nm, FT_SMALL);
        WHorizontalLine(0xAA, X0 + 1, X1 - 1, Y0 + 11);
    }
    if (lk && X1 - X0 > 40)            /* (a linked copy: a small chain) */
        ft_text(X1 - 10, Y0 - 1, "=", FT_SMALL | (i == sel ? FT_CUT : 0));
    mdl_query(t, f_start, f_start + f_len, 0, 127);
    for (v = vis, k = vis_n; k; --k, ++v) {
        if (v->pitch < lo)
            lo = v->pitch;
        if (v->pitch > hi)
            hi = v->pitch;
    }
    if (hi - lo < 12)
        lo = hi > 12 ? hi - 12 : 0;
    sc = 14 * 256 / (hi - lo);          /* (V237: a note's height, 8.8) */
    for (v = vis, k = vis_n; k; --k, ++v) {
        if (v->tick < f_start)
            continue;
        x0 = x_of(v->tick) + 2;
        if (x0 < (int)X0 + 2)
            x0 = X0 + 2;
        if (x0 >= (int)X1 - 2)
            break;
        if (kind == 1) {                /* drums: the hits, a row a sound */
            py = (unsigned char)(3 + (v->pitch % 3) * 5);
            hl(x0, x0 + 1, Y1 - 2 - py);
            hl(x0, x0 + 1, Y1 - 1 - py);
        } else if (kind == 2) {         /* a sample: a small decaying wave */
            for (py = 0; py < 10 && x0 + py < (int)X1 - 3; ++py)
                WVerticalLine(0xFF, x0 + py, Y1 - 9 + py / 2 - (8 - py / 2 - 1) / 2, Y1 - 9 + (8 - py / 2) / 2 + py / 2);
        } else {
            x1 = x_of(v->tick + v->dur) + 1;
            if (x1 > (int)X1 - 3)
                x1 = X1 - 3;
            py = (unsigned char)(2 + ((unsigned char)(v->pitch - lo) * sc >> 8));
            hl(x0, x1 < x0 ? x0 : x1, Y1 - 2 - py);
        }
    }
    if (trk[t].mute) {
        SetPattern(2);
        WRectangle(X0 + 1, Y0 + 12, X1 - 1, Y1 - 1);
        SetPattern(0);
    }
}

/* track cr_a's lane: its paper, the bars' dotted lines, its regions */
void reg_lane(void)
{
    unsigned char t = cr_a, y0 = LANE0 + LANE_H * t, bw = bar_w(), b, i;
    unsigned int y = (unsigned int)y0 << 3;
    scale();
    clear(T0 * 8, y, 623, y + 31);
    theme_rect(T0, TW, y0, 4, t & 1 ? SIDEBAR : PAPER);
    for (b = 0; b * bw <= TW; ++b) {    /* (V237: straight into VRAM, vline.s) */
        vh_y = y;
        vh_x1 = 31;
        vvl((T0 + b * bw) * 8);
    }
    WHorizontalLine(0xAA, T0 * 8, 623, y + 31);
    for (i = 0; i < NREG; ++i) {
        fetch(i);
        if (f_trk == t)
            region(i);
    }
}

static void lane_of(unsigned char t)
{
    cr_a = t;
    reg_lane();
}

/*---------------------------------------------------------------
  the pointer: rows 6-7 and the lanes
 ---------------------------------------------------------------*/
static void select(unsigned char i)
{
    unsigned char o = sel, ot = 0xFF;
    sel = i;
    if (o != 0xFF) {
        fetch(o);
        ot = f_trk;
        if (ot != 0xFF)
            lane_of(ot);
    }
    if (i != 0xFF) {
        fetch(i);
        if (f_trk != ot)
            lane_of(f_trk);
    }
}

static void say_at(const char *what, unsigned int t)
{
    unsigned int bt = bar_ticks();
    char *p;
    strcpy(sb, what);
    p = ui_num(sb + strlen(sb), t / bt + 1);
    *p++ = '.';
    ui_num(p, (t % bt) / PPQ + 1);
    co_status(sb);
}

void reg_press(void)
{
    unsigned int x = ev_x, cy = ev_y >> 3, t;
    unsigned char i, tr;
    int l, r;
    scale();
    dmode = 0;
    dx0 = x;
    if (cy == 6) {                      /* the cycle band: its ends dragged, else Cycle on or off */
        l = x_of(song.lstart);
        r = x_of(song.lend && song.lend <= e_len ? song.lend : e_len);
        if ((int)x >= l - 6 && (int)x <= l + 6)
            dmode = 4;
        else if ((int)x >= r - 6 && (int)x <= r + 6)
            dmode = 5;
        else {
            song.loop = !song.loop;
            cycle_apply();
            edited();
            RUL();
            far_bank = ui_bank;
            far_call(ui_cpaper);
        }
        return;
    }
    if (cy == 7)
        return;
    tr = (unsigned char)((cy - LANE0) / LANE_H);
    t = t_of(x);
    for (i = 0; i < NREG; ++i) {
        fetch(i);
        if (f_trk == tr && x >= (unsigned int)x_of(f_start) && x < (unsigned int)x_of(f_start + f_len))
            break;
    }
    if (i == NREG) {
        select(0xFF);
        if (dclick && dblClickCount && tr == cur_t) {  /* (a double-click on an empty place: a region of a bar) */
            cr_a = tr;
            cr_w = t;
            REG(reg_newbar);
            lane_of(tr);
        }
        dclick = 1;
        dblClickCount = CLICK_COUNT;
        return;
    }
    if (i == sel && dblClickCount && dclick) {        /* a double-click: its notes edited */
        dblClickCount = 0;
        rv.vx = f_start;
        far_bank = ui_bank;
        far_call(ui_edit_track);
        return;
    }
    dclick = 1;
    dblClickCount = CLICK_COUNT;
    select(i);
    fetch(i);
    dmode = (int)x >= x_of(f_start + f_len) - 4 ? 3 : ev_mods & 1 ? 2 : 1;
    dtr = tr;
    dpos = dmode == 3 ? f_start + f_len : f_start;
    LOG("CO REGION PRESS");
}

void reg_drag(void)
{
    long d;
    unsigned int t, bt = bar_ticks();
    scale();
    if (!dmode)
        return;
    if (dmode >= 4) {
        t = t_of(ev_x);
        t -= t % bt;
        if (dmode == 4 && t < (song.lend ? song.lend : e_len))
            song.lstart = t;
        else if (dmode == 5 && t > song.lstart)
            song.lend = t >= e_len ? 0 : t;
        else
            return;
        cycle_apply();
        edited();
        RUL();
        return;
    }
    if (sel == 0xFF)
        return;
    fetch(sel);
    d = (long)((int)ev_x - (int)dx0) * bt / (8 * bar_w());
    if (dmode == 3) {
        t = t_of(x_of(f_start + f_len) + (int)ev_x - (int)dx0);
        if (t <= f_start)
            t = f_start + (bar_w() == song.beats ? PPQ : bt);
        dpos = t;
        say_at("End at ", t);
    } else {
        d += f_start;
        if (d < 0)
            d = 0;
        t = t_of(x_of((unsigned int)d));
        if (t + f_len > e_len)
            t = e_len - f_len;
        dpos = t;
        t = ev_y >> 3;                  /* (V665) the lane under the pointer */
        if (t >= LANE0 && t < LANE0 + LANE_H * NT)
            dtr = (unsigned char)((t - LANE0) / LANE_H);
        say_at(dtr != f_trk ? "To track at " : dmode == 2 ? "A copy at " : "Move to ", dpos);
    }
}

void reg_release(void)
{
    unsigned char m = dmode, t, k;
    scale();
    dmode = 0;
    if (!m || m >= 4 || sel == 0xFF)
        return;
    fetch(sel);
    t = f_trk;
    if (m == 3)
        dtr = t;
    if (dpos == (m == 3 ? f_start + f_len : f_start) && dtr == t)
        return;
    if (dtr != t) {                     /* (V665) another track: of the same kind (FM and PSG are both notes) */
        k = trk[t].kind == K_PSG ? 0 : trk[t].kind;
        if (k != (trk[dtr].kind == K_PSG ? 0 : trk[dtr].kind)) {
            Beep();
            co_status("Not a track of its kind");
            LOG("CO REGION REFUSED");
            return;
        }
        rg_to = dtr;
        u_trk = dtr;                    /* (undo: the track it goes to; a move, a second step for the one it left) */
        UNDO(undo_push);
    }
    cr_a = m;
    cr_w = dpos;
    REG(reg_apply);
    if (cr_r)
        return;
    if (dtr != t) {
        if (m == 1) {
            u_trk = t;
            UNDO(undo_push);
            REG(reg_xdrop);
        }
        lane_of(dtr);
    }
    lane_of(t);
    co_status(m == 1 ? "Moved" : m == 2 ? "Copied (linked: Make unique to part them)" : "Resized");
    LOG("CO REGION DONE");
}
