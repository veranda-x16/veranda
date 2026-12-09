/*
 * roll.c -- Veranda Composer's piano roll (overlay 2: co.h): the current
 * track's notes on a grid of card rows, one semitone a row, one grid step
 * a card column (the zoom: 1/32, 1/16, 1/8 or 1/4 a card), a keyboard
 * strip at the left (a click auditions), the ruler above, the notes'
 * velocities below, the scroll bars, the tools (Draw, Select, Erase), the
 * snap and the track.
 *
 * The screen is 1 bpp with a paper colour a card (V33), so the roll is
 * card-aligned: a row's paper is the key's (black keys chrome), a note is
 * its track's colour over the cards it covers with an ink outline drawn
 * to the pixel; a selected note has the highlight and a second outline,
 * never the colour alone. A card row is composed in main RAM (gt: the
 * grid's lines for the view, then the notes) and put up in one call
 * (grid.s: straight to VRAM, its 8 pixel rows and its cards' colours):
 * only the rows an edit touched are drawn again.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>
#include <vrwin.h>
#include "../sysui/sysui.h"

#pragma code-name ("OVERLAY2")
#pragma rodata-name ("OVL2RO")
#pragma data-name ("OVL2DATA")
#pragma bss-name ("OVL2BSS")
#include "../musickit/notes.h"

#ifdef CO_PROF                          /* (a test build's profile: the counter's bits 8-23) */
extern unsigned long prof[8];            /* (main.c's) */
static void prof_at(unsigned char n)
{
    unsigned char *p = (unsigned char *)&prof[n];
    p[0] = *(volatile unsigned char *)0x9FB8;
    p[1] = *(volatile unsigned char *)0x9FB9;
    p[2] = *(volatile unsigned char *)0x9FBA;
    p[3] = *(volatile unsigned char *)0x9FBB;
}
#define PROF(n) prof_at(n)
#else
#define PROF(n)
#endif

#define GX      6               /* the grid: cards 6-77 */
#define GW      72
#define GY      96              /* card rows 12-46: 35 semitones (V220) */
#define GROW    12
#define NROW    35
#define HS_ROW  55              /* the scroll bar across: rows 55-56 */

/* (the state both halves share is rv, main RAM: the tool, the top row's
   pitch, the zoom, the snap, the first tick shown, a new note's length and
   velocity, the scale shown) */
#define tool rv.tool
#define ptop rv.ptop
#define zi rv.zi
#define si rv.si
#define vx rv.vx
#define len_last rv.len_last
static const unsigned char zooms[4] = { 12, 24, 48, 96 };
static const unsigned char snaps[4] = { 96, 48, 24, 12 };
#define VEL(f) (far_bank = vel_bank, far_call(f))
/* a card row's 8 pixel rows (72 bytes each), the grid's lines, the cards'
   colours: in this overlay (grid.s reads them with it mapped) */
static unsigned char rb[8 * 80], gt[8 * 72], cb[80];
static unsigned char dirty_rows[NROW];
static unsigned int ph_x = 0xFFFF;

#define UI(f) (far_bank = ui_bank, far_call(f))

static void scroll_draw(struct vrscroll *s)
{
    sc = s;
    UI(ui_scroll);
}

static unsigned char scroll_hit(struct vrscroll *s)
{
    sc = s;
    UI(ui_scroll_hit);
    return sc_hit;
}

static unsigned int z(void) { return zooms[zi]; }


/*---------------------------------------------------------------
  bits in a 72-byte pixel row
 ---------------------------------------------------------------*/
static void span(unsigned char *p, int x0, int x1, unsigned char on)
{
    unsigned char a, b, m;
    if (x0 < 0)
        x0 = 0;
    if (x1 > GW * 8 - 1)
        x1 = GW * 8 - 1;
    if (x0 > x1)
        return;
    a = (unsigned char)(x0 >> 3);
    b = (unsigned char)(x1 >> 3);
    if (a == b) {
        m = (unsigned char)((0xFF >> (x0 & 7)) & (0xFF << (7 - (x1 & 7))));
        p[a] = on ? p[a] | m : p[a] & ~m;
        return;
    }
    m = (unsigned char)(0xFF >> (x0 & 7));
    p[a] = on ? p[a] | m : p[a] & ~m;
    for (++a; a < b; ++a)
        p[a] = on ? 0xFF : 0;
    m = (unsigned char)(0xFF << (7 - (x1 & 7)));
    p[b] = on ? p[b] | m : p[b] & ~m;
}

static void dot(unsigned char *p, int x)
{
    if (x >= 0 && x < GW * 8)
        p[x >> 3] |= 0x80 >> (x & 7);
}

/*---------------------------------------------------------------
  the grid's lines for the view (gt: 8 rows of 72 bytes): a bar's line
  solid, a beat's dotted, a step's one dot
 ---------------------------------------------------------------*/
static void grid_make(void)
{
    unsigned char c, r;
    unsigned int t, bt = bar_ticks();
    memset(gt, 0, sizeof gt);
    for (c = 0, t = vx; c < GW; ++c, t += z()) {
        if (t >= e_len)
            break;
        if (t % bt == 0)
            for (r = 0; r < 8; ++r)
                gt[r * GW + c] = 0x80;
        else if (t % PPQ == 0)
            for (r = 0; r < 8; r += 2)
                gt[r * GW + c] = 0x80;
        else
            gt[3 * GW + c] = 0x80;
    }
    /* past the loop's end: a hatch */
    for (; c < GW; ++c)
        for (r = 0; r < 8; ++r)
            gt[r * GW + c] = r & 1 ? 0x22 : 0x88;
}

static unsigned char black(unsigned char p)
{
    static const unsigned char bk[12] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 };
    return bk[p % 12];
}

/* a row's paper: with the scale shown, its notes white, the others chrome,
   the root's sidebar (the key seen without colour alone: the root's rows
   and the others differ in their keys too); else the black keys chrome */
static unsigned char row_paper(unsigned char p)
{
    static const unsigned char maj[12] = { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 };
    static const unsigned char min[12] = { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0 };
    unsigned char d;
    if (!rv.scale)
        return black(p) ? CHROME : PAPER;
    d = (unsigned char)((p + 12 - (song.key & 15)) % 12);
    if (!d)
        return SIDEBAR;
    return (song.key & 0x80 ? min[d] : maj[d]) ? PAPER : CHROME;
}

/* the x (pixel in the grid) of tick t; may be off the grid */
static int tx(unsigned int t)
{
    return (int)(((long)t - (long)vx) * 8 / (int)z());
}

/*---------------------------------------------------------------
  a row: the key at the left, the grid and the notes
 ---------------------------------------------------------------*/
static void key_row(unsigned char r, unsigned char p)
{
    unsigned char k, *q = rb;
    unsigned int y = GY + r * 8;
    memset(rb, 0, 48);
    if (black(p)) {
        for (k = 0; k < 7; ++k, q += 6)
            q[0] = q[1] = q[2] = q[3] = 0xFF, q[4] = 0xF0;
    } else if (p % 12 == 0 || p % 12 == 5)
        memset(rb + 42, 0xFF, 6);       /* (the line under C and F: B-C and E-F meet) */
    else
        memset(rb + 42 + 4, 0x0F, 1), memset(rb + 47, 0xFF, 1);
    for (k = 0; k < 8; ++k)
        rb[k * 6 + 5] |= 0x01;          /* (the strip's edge) */
    if (p % 12 == 0) {                  /* C and its octave, in the small letters */
        unsigned char o = p / 12, g, gi;
        const char *s;
        char nm[3];
        nm[0] = 'C';
        nm[1] = o ? '0' + o - 1 : '-';
        nm[2] = 0;
        for (s = nm, gi = 0; *s; ++s, ++gi) {
            g = (unsigned char)(strchr(NOTE_CHARS, *s) - NOTE_CHARS);
            for (k = 0; k < 7; ++k)
                rb[k * 6 + 4 + gi] |= note_rows[g][k] >> 1;
        }
    }
    gr_x = 0;
    gr_w = 6;
    gr_y = y;
    co_rows(rb);
    if (theme_map_on()) {
        memset(cb, PAPER, 6);
        co_cmap(cb);
    }
}

static void row_draw(unsigned char r)
{
    unsigned char p = (unsigned char)(ptop - r), k, c, c0, c1, col;
    unsigned int i;
    int x0, x1;
    struct note *n;
    unsigned char paper = row_paper(p);
    int lv;
    const unsigned char *src = rb;
    for (i = 0, n = vis; i < vis_n && n->pitch != p; ++i, ++n)
        ;
    memset(cb, paper, GW);
    if (i == vis_n && p % 12) {
        src = gt;                       /* (no note, no octave line: the grid as it is) */
        goto put;
    }
    memcpy(rb, gt, sizeof gt);
    if (p % 12 == 0)
        span(rb + 7 * GW, 0, GW * 8 - 1, 1);    /* (under each C: the octave) */
    for (i = 0, n = vis; i < vis_n; ++i, ++n) {
        if (n->pitch != p)
            continue;
        x0 = tx(n->tick);
        x1 = tx(n->tick + n->dur) - 1;
        if (x1 < x0)
            x1 = x0;
        for (k = 0; k < 8; ++k)
            span(rb + k * GW, x0, x1, 0);
        span(rb, x0, x1, 1);
        span(rb + 7 * GW, x0, x1, 1);
        for (k = 1; k < 7; ++k) {
            dot(rb + k * GW, x0);
            dot(rb + k * GW, x1);
        }
        lv = x1 - x0 - 5;               /* (V220) the velocity: a line inside, its length the velocity's */
        if (lv > 1) {
            lv = (int)((long)lv * n->vel / 127);
            span(rb + 3 * GW, x0 + 3, x0 + 3 + lv, 1);
            span(rb + 4 * GW, x0 + 3, x0 + 3 + lv, 1);
        }
        col = trk[cur_t].colour;
        if (n->flags & NF_SEL) {
            col = hilite;
            span(rb + GW, x0 + 1, x1 - 1, 1);
            span(rb + 6 * GW, x0 + 1, x1 - 1, 1);
        }
        if (x1 < 0 || x0 >= GW * 8)
            continue;
        c0 = x0 < 0 ? 0 : (unsigned char)((x0 + 3) >> 3);
        c1 = x1 >= GW * 8 ? GW - 1 : (unsigned char)((x1 - 3 < 0 ? 0 : x1 - 3) >> 3);
        for (c = c0; c <= c1 && c < GW; ++c)
            cb[c] = col;
    }
put:
    gr_x = GX;
    gr_w = GW;
    gr_y = GY + r * 8;
    co_rows(src);
    if (theme_map_on())
        co_cmap(cb);
    dirty_rows[r] = 0;
}

static void query(void)
{
    mdl_query(cur_t, vx, vx + GW * z(), (unsigned char)(ptop - NROW + 1), ptop);
}

/* the rows marked dirty drawn again */
static void rows(void)
{
    unsigned char r;
    query();
    for (r = 0; r < NROW; ++r)
        if (dirty_rows[r])
            row_draw(r);
}

static void mark(unsigned char p)
{
    if (p <= ptop && p > ptop - NROW)
        dirty_rows[ptop - p] = 1;
}

static void mark_all(void) { memset(dirty_rows, 1, NROW); }

/* the rows of the selected notes in view */
static void mark_sel(void)
{
    unsigned int i;
    query();
    for (i = 0; i < vis_n; ++i)
        if (vis[i].flags & NF_SEL)
            mark(vis[i].pitch);
}

/*---------------------------------------------------------------
  the scroll bars (the header, the ruler, the velocity lane: vel.c)
 ---------------------------------------------------------------*/
static void bars(void)
{
    vbar.first = 127 - ptop;
    scroll_draw(&vbar);
    hbar.first = vx / z();
    hbar.total = e_len / z();
    if (hbar.total < GW)
        hbar.total = GW;
    scroll_draw(&hbar);
}

void roll_draw(void)
{
    unsigned char r;
    if (vx >= e_len)
        vx = 0;
    ph_x = 0xFFFF;
    PROF(0);
    VEL(vel_header);
    VEL(vel_ruler);
    PROF(1);
    grid_make();
    query();
    PROF(2);
    for (r = 0; r < NROW; ++r)
        key_row(r, (unsigned char)(ptop - r));
    PROF(3);
    for (r = 0; r < NROW; ++r)
        row_draw(r);
    PROF(4);
    VEL(vel_lane);
    PROF(5);
    bars();
    VEL(vel_bottom);
    PROF(6);
}

/* the grid again (a scroll, a zoom): the keys only when they moved */
static void grid_again(unsigned char keys)
{
    unsigned char r;
    ph_hide();
    ph_x = 0xFFFF;
    grid_make();
    query();
    for (r = 0; r < NROW; ++r) {
        if (keys)
            key_row(r, (unsigned char)(ptop - r));
        row_draw(r);
    }
    if (!keys)
        VEL(vel_ruler);
    VEL(vel_lane);
    bars();
}

static void after_edit(void)
{
    rows();
    VEL(vel_lane);
    VEL(vel_bottom);
    co_edited(cur_t);
}

/*---------------------------------------------------------------
  scrolling
 ---------------------------------------------------------------*/
static void pitch_to(int p)
{
    if (p > 127)
        p = 127;
    if (p < NROW - 1)
        p = NROW - 1;
    if ((unsigned char)p == ptop)
        return;
    ptop = (unsigned char)p;
    grid_again(1);
}

static void time_to(long t)
{
    long most = (long)e_len - (long)GW * z();
    if (t > most)
        t = most;
    if (t < 0)
        t = 0;
    t -= t % z();
    if ((unsigned int)t == vx)
        return;
    vx = (unsigned int)t;
    grid_again(0);
}

static void zoom_by(signed char d)
{
    signed char n = (signed char)zi + d;
    if (n < 0 || n > 3)
        return;
    zi = (unsigned char)n;
    vx -= vx % z();
    time_to(vx);
    grid_again(0);
}

/*---------------------------------------------------------------
  editing
 ---------------------------------------------------------------*/
static unsigned char drag;              /* 0 none, D_SIZE, D_MOVE, D_ERASE */
#define D_SIZE  1
#define D_MOVE  2
#define D_ERASE 3
#define D_BAND  4                       /* (V239) a rubber band: roll2.c */
#define R2(f) (far_bank = fwr_bank, far_call(f))
static unsigned int d_tick;             /* the dragged note: its tick and pitch now */
static unsigned char d_pitch;
static unsigned int d_at;               /* the press's snapped tick */
static unsigned char d_atp;             /* and pitch */

/* the pointer in the grid: its tick (unsnapped) and pitch; 0 outside */
static unsigned char at(unsigned int *t, unsigned char *p)
{
    unsigned int x = ev_x, y = ev_y;
    unsigned long tt;
    if (x < GX * 8 || x >= (GX + GW) * 8 || y < GY || y >= GY + NROW * 8)
        return 0;
    tt = vx + (unsigned long)(x - GX * 8) * z() / 8;
    if (tt >= e_len)
        return 0;
    *t = (unsigned int)tt;
    *p = (unsigned char)(ptop - (y - GY) / 8);
    return 1;
}

static unsigned int snap(unsigned int t) { return t - t % snaps[si]; }

static void sel_none(void)
{
    unsigned int i;
    query();
    for (i = 0; i < vis_n; ++i)
        if (vis[i].flags & NF_SEL)
            mark(vis[i].pitch);
    mdl_sel_none(cur_t);
}

/* note i selected (alone unless add) */
static void sel_one(unsigned int i, unsigned char add)
{
    if (!add)
        sel_none();
    mdl_get(cur_t, i);
    nb.flags = add ? nb.flags ^ NF_SEL : nb.flags | NF_SEL;
    mdl_put(cur_t, i);
    mark(nb.pitch);
}

static void press_note(unsigned int t, unsigned char p)
{
    unsigned int i = mdl_hit(cur_t, t, p), end;
    unsigned char add = ev_mods & 1;
    int xr;
    d_at = snap(t);
    d_atp = p;
    if (tool == T_ERASE) {
        if (i != 0xFFFF) {
            mdl_delete(cur_t, i);
            mark(p);
            after_edit();
        }
        drag = D_ERASE;
        return;
    }
    if (i == 0xFFFF) {
        if (tool == T_SEL) {            /* (V239) a rubber band from here (Shift: added) */
            if (!add) {
                sel_none();
                rows();
            }
            drag = D_BAND;
            R2(band_start);
            return;
        }
        /* a new note */
        sel_none();
        nb.tick = d_at;
        nb.dur = len_last;
        if (nb.tick + nb.dur > e_len)
            nb.dur = e_len - nb.tick;
        nb.pitch = p;
        nb.vel = rv.vel;
        nb.flags = 0;
        nb.spare = 0;
        if (mdl_insert(cur_t) == 0xFFFF) {
            co_status("This track is full (1000 notes)");
            Beep();
            return;
        }
        eng_audition(cur_t, p);
        mark(p);
        after_edit();
        d_tick = nb.tick;
        d_pitch = p;
        drag = D_SIZE;
        LOG("CO NOTE ADD");
        return;
    }
    mdl_get(cur_t, i);
    d_tick = nb.tick;
    d_pitch = nb.pitch;
    end = nb.tick + nb.dur;
    xr = tx(end);
    if (tool == T_DRAW && (int)(ev_x - GX * 8) >= xr - 3) {     /* (its right edge: a resize) */
        drag = D_SIZE;
        return;
    }
    if (tool == T_DRAW || !(nb.flags & NF_SEL) || add)
        sel_one(i, add && tool == T_SEL);
    eng_audition(cur_t, nb.pitch);
    after_edit();
    drag = D_MOVE;
}

static void vel_after(void);

void roll_press(void)
{
    unsigned int t, x = ev_x, y = ev_y;
    unsigned char p;
    drag = 0;
    if (at(&t, &p)) {
        press_note(t, p);
        return;
    }
    if (y >= GY && y < GY + NROW * 8 && x < GX * 8) {       /* the keys: audition */
        eng_audition(cur_t, (unsigned char)(ptop - (y - GY) / 8));
        return;
    }
    if (x >= 78 * 8 && y >= GY && y < GY + NROW * 8) {
        switch (scroll_hit(&vbar)) {
        case VS_BACK: pitch_to(ptop + 1); break;
        case VS_FWD: pitch_to(ptop - 1); break;
        case VS_PGBACK: pitch_to(ptop + 12); break;
        case VS_PGFWD: pitch_to(ptop - 12); break;
        }
        return;
    }
    if (y >= HS_ROW * 8 && y < HS_ROW * 8 + 16) {
        switch (scroll_hit(&hbar)) {
        case VS_BACK: time_to((long)vx - 4 * z()); break;
        case VS_FWD: time_to((long)vx + 4 * z()); break;
        case VS_PGBACK: time_to((long)vx - (GW - 8) * z()); break;
        case VS_PGFWD: time_to((long)vx + (GW - 8) * z()); break;
        }
        return;
    }
    /* the header, the ruler, the velocity lane: vel.c; what it asks done */
    VEL(vel_press);
    vel_after();
}

/* what vel.c asked: rv.action, rv.rows_again */
static void vel_after(void)
{
    switch (rv.action) {
    case RA_GRID: grid_again(1); break;
    case RA_ALL: mark_all(); after_edit(); break;
    case RA_DRAW: roll_draw(); break;
    case RA_ZOUT: zoom_by(-1); break;
    case RA_ZIN: zoom_by(1); break;
    }
    rv.action = 0;
    if (rv.rows_again) {
        rv.rows_again = 0;
        mark_all();
        rows();
    }
}

void roll_drag(void)
{
    unsigned int t, i;
    unsigned char p;
    int dt;
    if (rv.lane_drag) {
        VEL(vel_drag);
        vel_after();
        return;
    }
    if (drag == D_BAND) {
        R2(band_drag);
        return;
    }
    if (!drag || !at(&t, &p))
        return;
    switch (drag) {
    case D_ERASE:
        i = mdl_hit(cur_t, t, p);
        if (i != 0xFFFF) {
            mdl_delete(cur_t, i);
            mark(p);
            after_edit();
        }
        break;
    case D_SIZE:
        i = mdl_find(cur_t, d_tick, d_pitch);
        if (i == 0xFFFF)
            return;
        mdl_get(cur_t, i);
        t = snap(t) + snaps[si];
        if (t <= nb.tick)
            t = nb.tick + snaps[si];
        if (t > e_len)
            t = e_len;
        if (t - nb.tick == nb.dur)
            return;
        nb.dur = t - nb.tick;
        len_last = nb.dur;
        mdl_put(cur_t, i);
        mark(nb.pitch);
        after_edit();
        break;
    case D_MOVE:
        t = snap(t);
        dt = (int)t - (int)d_at;
        if (!dt && p == d_atp)
            return;
        mark_sel();
        if (!mdl_sel_move(cur_t, dt, (signed char)(p - d_atp)))
            return;
        d_tick += dt;
        d_pitch += (signed char)(p - d_atp);
        d_at = t;
        if (p != d_atp)
            eng_audition(cur_t, d_pitch);
        d_atp = p;
        mark_sel();
        after_edit();
        break;
    }
}

void roll_release(void)
{
    if (drag == D_BAND) {
        R2(band_end);
        mark_all();
        rows();
        VEL(vel_lane);
    }
    drag = 0;
    VEL(vel_release);
}

/*---------------------------------------------------------------
  keys
 ---------------------------------------------------------------*/
void roll_key(void)
{
    unsigned char k = ev_k;
    unsigned int i;
    if (k < 32) {                       /* (V239) the selection nudged; cut, copy, paste */
        cr_a = k;
        R2(roll2_key);
        if (cr_r) {
            mark_all();
            after_edit();
            return;
        }
    }
    switch (k) {
    case KEY_UP: pitch_to(ptop + 3); break;
    case KEY_DOWN: pitch_to(ptop - 3); break;
    case KEY_PGUP: pitch_to(ptop + 12); break;
    case KEY_PGDN: pitch_to(ptop - 12); break;
    case KEY_RIGHT: time_to((long)vx + 8 * z()); break;
    case KEY_LEFT:
        if (ev_mods & KEYM_ARROW)
            time_to((long)vx - 8 * z());
        else if (mdl_sel_del(cur_t)) {  /* (Backspace) */
            mark_all();
            after_edit();
        }
        break;
    case KEY_DELETE:
        if (mdl_sel_del(cur_t)) {
            mark_all();
            after_edit();
            LOG("CO NOTES DELETED");
        }
        break;
    case KEY_ESC:
        sel_none();
        rows();
        break;
    case 1:                             /* select all */
        for (i = mdl_count(cur_t); i--;) {
            mdl_get(cur_t, i);
            nb.flags |= NF_SEL;
            mdl_put(cur_t, i);
        }
        mark_all();
        rows();
        break;
    case 'd': case 'D': tool = T_DRAW; VEL(vel_tools); break;
    case 's': case 'S': tool = T_SEL; VEL(vel_tools); break;
    case 'e': case 'E': tool = T_ERASE; VEL(vel_tools); break;
    case 'r': case 'R': tool = T_RAMP; VEL(vel_tools); break;
    case 'g': case 'G': si = (si + 1) & 3; VEL(vel_tools); break;
    case ',': zoom_by(-1); break;
    case '.': zoom_by(1); break;
    }
}

/*---------------------------------------------------------------
  the playhead
 ---------------------------------------------------------------*/
void roll_tick(void)
{
    unsigned int now = e_now, x;
    if (now < vx || now >= vx + GW * z()) {
        if (mouseData & 0x80)           /* (V696) the page follows the playhead (not while the button is down; */
            time_to(now - now % bar_ticks());   /* its grid_again leaves ph_x 0xFFFF: drawn at the next tick) */
        if (ph_x != 0xFFFF) {
            ph_hide();
            ph_x = 0xFFFF;
        }
        return;
    }
    x = GX * 8 + (unsigned int)((now - vx) * 8 / z());
    if (x == ph_x)
        return;
    ph_x = x;
    ph_show(x, GROW, NROW);
}

#ifdef CO_TEST
void t_roll_tool(void) { tool = t_a; VEL(vel_tools); }
void t_roll_view(void) { ptop = t_a; zi = t_b; vx = t_w; si = t_c; }
#endif
