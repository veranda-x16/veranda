/*
 * drow.c -- Veranda Composer's drum row panel (overlay 15: co.h;
 * DECISIONS V222), under the Drums view's velocity lane: the chosen row's
 * sound (any of the 61 drums of the ROM's kit, notes 27-87: a click the
 * next, Shift and a click the one before), its volume; Add a row (up to
 * 16), Remove the row. And the drums' names (General MIDI's, with the
 * kit's extra notes 27-34 and 82-87).
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY15")
#pragma rodata-name ("OVL15RO")
#pragma data-name ("OVL15DATA")
#pragma bss-name ("OVL15BSS")

#define P0 47
#define LANE    36              /* the velocity lane: rows 36-46 */
#define LY0     296
#define LY1     366
#define LH      (LY1 - LY0)
#define st dsteps

static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b);

static unsigned char nsteps(void) { return dstep == 48 ? song.beats * 2 : song.beats * 4; }
static unsigned char sx(unsigned char i) { return (unsigned char)(22 + 3 * i + i / 4); }

/* step s of the chosen row (track drum_t, bar dpage) set to v (0 off) */
/*---------------------------------------------------------------
  (V229) the steps: a step written to the track's notes, the bar read,
  cleared, copied. A row of its own length (drows[r].steps) repeats its
  cycle through the whole song: its step s is written at every s + k n
 ---------------------------------------------------------------*/
static void one(unsigned int tk)
{
    unsigned int i = mdl_find(drum_t, tk, drows[dw_r].note);
    if (i != 0xFFFF) {
        if (dw_v) {
            mdl_get(drum_t, i);
            nb.vel = dw_v;
            nb.spare = dw_sp;
            mdl_put(drum_t, i);
        } else
            mdl_delete(drum_t, i);
    } else if (dw_v) {
        nb.tick = tk;
        nb.dur = dstep;
        nb.pitch = drows[dw_r].note;
        nb.vel = dw_v;
        nb.flags = 0;
        nb.spare = dw_sp;
        if (mdl_insert(drum_t) == 0xFFFF)
            co_status("This track is full (1000 notes)");
    }
}

void step_write(void)
{
    unsigned char n = drows[dw_r].steps;
    unsigned int t;
    if (!n)
        one(dpage * bar_ticks() + dw_s * dstep);
    else
        for (t = dw_s * dstep; t < e_len; t += n * dstep)
            one(t);
    st[dw_r][dw_s] = dw_v;
    dspare[dw_r][dw_s] = dw_v ? dw_sp : 0;
}

/* (V664) the Drums view's range of steps (dw_r to dw_s, every row; dw_v
   the bar's steps): d_arg 1 copied, 2 cleared, 3 cut, 4 the copy put at
   dw_r, row by row (a row's own length kept). The copy in the presets
   bank (CLIP_DR: 16 rows of 16 velocities, then their repeats and flams) */
#define CLIP_DR 0x1800
static unsigned char clip_w, clip_r;
void drow_range(void)
{
    unsigned char k = d_arg, r, s, p = dw_r, e = dw_s, n = dw_v, v[32];
    if (k == 4) {
        for (r = 0; r < clip_r && r < ndrows; ++r) {
            pre_peek(v, CLIP_DR + 16 * r, clip_w);
            pre_peek(v + 16, CLIP_DR + 256 + 16 * r, clip_w);
            for (s = 0; s < clip_w && p + s < n; ++s)
                if (!drows[r].steps || p + s < drows[r].steps) {
                    dw_r = r;
                    dw_s = p + s;
                    dw_v = v[s];
                    dw_sp = v[16 + s];
                    step_write();
                }
        }
        return;
    }
    if (k & 1) {
        for (r = 0; r < ndrows; ++r) {
            pre_poke(&st[r][p], CLIP_DR + 16 * r, e - p + 1);
            pre_poke(&dspare[r][p], CLIP_DR + 256 + 16 * r, e - p + 1);
        }
        clip_w = e - p + 1;
        clip_r = ndrows;
    }
    if (k & 2)
        for (r = 0; r < ndrows; ++r)
            for (s = p; s <= e; ++s)
                if (st[r][s]) {
                    dw_r = r;
                    dw_s = s;
                    dw_v = 0;
                    step_write();
                }
}

/* the bar's steps (a row of its own length: its cycle from the song's
   start) */
void bar_load(void)
{
    unsigned int t0 = dpage * bar_ticks(), i, tk;
    unsigned char r, s, n;
    memset(st, 0, sizeof st);
    memset(dspare, 0, sizeof dspare);
    for (r = 0; r < ndrows; ++r) {
        n = drows[r].steps;
        for (s = 0; s < 16; ++s) {
            if (n && s >= n)
                break;
            tk = (n ? 0 : t0) + s * dstep;
            if (tk >= e_len)
                break;
            i = mdl_find(drum_t, tk, drows[r].note);
            if (i != 0xFFFF) {
                mdl_get(drum_t, i);
                st[r][s] = nb.vel;
                dspare[r][s] = nb.spare & 7;
            }
        }
    }
}

/* every hit of the shown bar (d_arg: every bar) dropped */
void bars_clear(void)
{
    unsigned int t0 = dpage * bar_ticks(), t1 = t0 + bar_ticks(), n, i;
    if (d_arg) {
        t0 = 0;
        t1 = e_len;
    }
    for (i = 0, n = mdl_count(drum_t); i < n;) {
        mdl_get(drum_t, i);
        if (nb.tick >= t0 && nb.tick < t1) {
            mdl_delete(drum_t, i);
            --n;
        } else
            ++i;
    }
}

/* the shown bar copied to the next (d_arg: to every other bar) */
void bar_copy(void)
{
    unsigned int bt = bar_ticks(), t0 = dpage * bt, i, k;
    unsigned char b, from = dpage, all = d_arg;
    if (!all && dpage + 1 >= song.bars) {
        co_status("This is the last bar: + adds one");
        return;
    }
    mdl_query(drum_t, t0, t0 + bt, 0, 127);
    k = vis_n;
    for (b = 0; b < song.bars; ++b) {
        if (b == from || (!all && b != from + 1))
            continue;
        dpage = b;
        d_arg = 0;
        bars_clear();
        for (i = 0; i < k; ++i) {
            if (vis[i].tick < t0)
                continue;
            memcpy(&nb, vis + i, 8);
            nb.tick = nb.tick - t0 + b * bt;
            nb.flags = 0;
            mdl_insert(drum_t);
        }
    }
    dpage = all ? from : from + 1;
    co_status(all ? "The bar copied to every bar" : "The bar copied to the next");
}

/* (the lane's work) step s of row r to velocity v, its repeats and flam kept */
static void set_step(unsigned char r, unsigned char s, unsigned char v)
{
    dw_r = r;
    dw_s = s;
    dw_v = v;
    dw_sp = dspare[r][s];
    step_write();
    if (r == drow_cur)
        d_arg = s, lane_bar();
    co_edited(drum_t);
}

static const char dnames[] =
    "High Q\0Slap\0Scratch Push\0Scratch Pull\0Sticks\0Square Click\0Metronome Click\0Metronome Bell\0"
    "Acoustic Bass Drum\0Bass Drum 1\0Side Stick\0Acoustic Snare\0Hand Clap\0Electric Snare\0Low Floor Tom\0"
    "Closed Hi-Hat\0High Floor Tom\0Pedal Hi-Hat\0Low Tom\0Open Hi-Hat\0Low-Mid Tom\0Hi-Mid Tom\0Crash Cymbal 1\0"
    "High Tom\0Ride Cymbal 1\0Chinese Cymbal\0Ride Bell\0Tambourine\0Splash Cymbal\0Cowbell\0Crash Cymbal 2\0"
    "Vibraslap\0Ride Cymbal 2\0Hi Bongo\0Low Bongo\0Mute Hi Conga\0Open Hi Conga\0Low Conga\0High Timbale\0"
    "Low Timbale\0High Agogo\0Low Agogo\0Cabasa\0Maracas\0Short Whistle\0Long Whistle\0Short Guiro\0Long Guiro\0"
    "Claves\0Hi Wood Block\0Low Wood Block\0Mute Cuica\0Open Cuica\0Mute Triangle\0Open Triangle\0Shaker\0"
    "Jingle Bell\0Belltree\0Castanets\0Mute Surdo\0Open Surdo";

static void clear(unsigned int l, unsigned int t, unsigned int r, unsigned int b)
{
    SetPattern(0);
    WRectangle(l, t, r, b);
}

/* drum t_drum's name into gm */
void drum_name(void)
{
    const char *p = dnames;
    unsigned char i;
    if (t_drum < DRUM0 || t_drum >= DRUM0 + NDRUM) {
        strcpy(gm, "Drum");
        return;
    }
    for (i = t_drum - DRUM0; i; --i)
        p += strlen(p) + 1;
    strcpy(gm, p);
}

void drow_draw(void)
{
    struct drow *d = drows + drow_cur;
    unsigned char face;
    unsigned int w;
    clear(0, 376, 638, 455);
    theme_rect(0, 80, P0, 10, PAPER);
    t_drum = d->note;
    drum_name();
    strcpy(sb, gm);
    strcat(sb, " row");
    ft_text(8, 378, sb, FT_BOLD);
    theme_rect(1, 20, 49, 4, SIDEBAR);
    PIC(pics_bank, P_I16(drum_pic(d->smp ? 0x80 : d->note)), 1, 49, 2, 2, PIC_COPY);
    strcat(gm, " (FM)");
    co_btn(4, 17, 49, gm, 0);
    if (d->smp) {
        t_slot = d->smp;
        far_bank = smp_bank;
        far_call(smp_name);
        strcpy(sb, "Sample: ");
        strcat(sb, gm);
    } else
        strcpy(sb, "Use a sample...");
    co_btn(4, 17, 51, sb, d->smp != 0);
    ft_text(10, 434, "Click: the next drum, Shift: back.", FT_SMALL);
    ft_text(10, 444, "Click a step to hear it.", FT_SMALL);
    /* the volume's knob */
    face = (unsigned char)(d->vol * 16 / 15);
    w = ft_width("Volume", 0);
    ft_text(24 * 8 + 12 - w / 2, 50 * 8 - 16, "Volume", 0);
    PIC(pics_bank, P_KNOB(face), 24, 50, 3, 3, PIC_COPY);
    ui_num(sb, d->vol);
    w = ft_width(sb, FT_SMALL);
    ft_text(24 * 8 + 12 - w / 2, 50 * 8 + 24, sb, FT_SMALL);
    /* (V229) the step last clicked: its repeats and flam; the row's own
       length; its choke group */
    ft_text(31 * 8, 382, "Repeat (roll)", FT_SMALL);
    face = dspare[drow_cur][d_last];
    for (w = 0; w < 4; ++w) {
        sb[0] = '1' + w;
        sb[1] = 0;
        co_btn(31 + w * 3, 3, 49, sb, (face & SP_REP) == w);
    }
    ft_text(31 * 8, 413, "Flam", FT_SMALL);
    co_btn(31, 5, 53, "Off", !(face & SP_FLAM));
    co_btn(36, 4, 53, "On", (face & SP_FLAM) != 0);
    ft_text(45 * 8, 382, "Steps in row", FT_SMALL);
    co_btn(45, 3, 49, "-", 0);
    ui_num(sb, d->steps ? d->steps : nsteps());
    ft_text(48 * 8 + 6, 392, sb, d->steps ? FT_BOLD : 0);
    co_btn(51, 3, 49, "+", 0);
    ft_text(45 * 8, 413, "Cuts off", FT_SMALL);
    strcpy(sb, "nothing");
    if (d->choke) {
        strcpy(sb, "group ");
        ui_num(sb + 6, d->choke);
    }
    co_btn(45, 9, 53, sb, 0);
    ft_text(56 * 8, 382, "The step clicked last: Shift and", FT_SMALL);
    ft_text(56 * 8, 392, "a click on a step for its repeats,", FT_SMALL);
    ft_text(56 * 8, 402, "Alt and a click for a flam.", FT_SMALL);
    ft_text(56 * 8, 416, "A row shorter than the bar", FT_SMALL);
    ft_text(56 * 8, 426, "repeats its steps through the song;", FT_SMALL);
    ft_text(56 * 8, 436, "rows of one group cut each other.", FT_SMALL);
}

void drow_press(void)
{
    unsigned int cx = ev_x >> 3, cy = ev_y >> 3;
    struct drow *d = drows + drow_cur;
    unsigned char n = d->note, i, used;
    int v;
    if (cy >= 49 && cy < 51 && cx >= 4 && cx < 21) {
        do {                            /* the next drum no other row has */
            n = ev_mods & 1 ? (n == DRUM0 ? DRUM0 + NDRUM - 1 : n - 1) : (n == DRUM0 + NDRUM - 1 ? DRUM0 : n + 1);
            for (i = 0, used = 0; i < ndrows; ++i)
                used |= i != drow_cur && drows[i].note == n;
        } while (used);
        d->note = n;
        drows_apply();
        eng_audition(drum_t, n);
        drow_redraw = 1;
        dirty = 1;
        return;
    }
    if (cy >= 51 && cy < 53 && cx >= 4 && cx < 21) {    /* the next slot with a sound, then FM again */
        i = d->smp;
        do
            i = i >= NSLOT ? 0 : i + 1;
        while (i && !slots[i].len);
        if (!i && !d->smp && !nslots) {
            co_status("No samples yet: import them in Samples");
            return;
        }
        d->smp = i;
        drows_apply();
        eng_audition(drum_t, d->note);
        drow_redraw = 1;
        dirty = 1;
        return;
    }
    if (cy >= 49 && cy < 55 && cx >= 31 && cx < 43 && cy != 51 && cy != 52) {   /* (V229) the step's repeats, its flam */
        i = dspare[drow_cur][d_last];
        if (cy < 51)
            i = (i & ~SP_REP) | (unsigned char)((cx - 31) / 3);
        else
            i = cx < 36 ? i & ~SP_FLAM : i | SP_FLAM;
        if (dsteps[drow_cur][d_last]) {
            dspare[drow_cur][d_last] = i;
            set_step(drow_cur, d_last, dsteps[drow_cur][d_last]);
        } else
            co_status("Click a step on first");
        drow_redraw = 1;
        return;
    }
    if (cy >= 49 && cy < 51 && cx >= 45 && cx < 54) {   /* the row's own length (the bar's: none) */
        i = d->steps ? d->steps : nsteps();
        i = cx < 48 ? (i > 2 ? i - 1 : 2) : (i < 16 ? i + 1 : 16);
        d->steps = i == nsteps() ? 0 : i;
        drow_redraw = 1;
        dirty = 1;
        return;
    }
    if (cy >= 53 && cy < 55 && cx >= 45 && cx < 54) {   /* its choke group */
        d->choke = (d->choke + 1) & 3;
        drows_apply();
        drow_redraw = 1;
        dirty = 1;
        return;
    }
    if (cy >= 48 && cy < 54 && cx >= 23 && cx < 28) {   /* the volume: a click above or below the middle */
        v = d->vol + (ev_y < 50 * 8 + 12 ? 1 : -1);
        d->vol = (unsigned char)(v < 0 ? 0 : v > 15 ? 15 : v);
        drows_apply();
        drow_redraw = 1;
        dirty = 1;
    }
}

/* a row more: the first drum no row has */
void drow_add(void)
{
    unsigned char n, i, used;
    if (ndrows >= 16) {
        co_status("A kit has 16 rows at most");
        return;
    }
    for (n = 35; ; n = n == DRUM0 + NDRUM - 1 ? DRUM0 : n + 1) {
        for (i = 0, used = 0; i < ndrows; ++i)
            used |= drows[i].note == n;
        if (!used)
            break;
    }
    drows[ndrows].note = n;
    drows[ndrows].vol = 12;
    drows[ndrows].mute = drows[ndrows].solo = 0;
    drow_cur = ndrows++;
    drows_apply();
    dirty = 1;
}

/* the chosen row gone (its hits stay in the track, not shown) */
void drow_remove(void)
{
    if (ndrows <= 1)
        return;
    memmove(drows + drow_cur, drows + drow_cur + 1, (ndrows - drow_cur - 1) * sizeof drows[0]);
    --ndrows;
    if (drow_cur >= ndrows)
        drow_cur = ndrows - 1;
    drows_apply();
    dirty = 1;
}

/*---------------------------------------------------------------
  the Drums view's velocity lane (rows 36-46), Humanize
 ---------------------------------------------------------------*/
/*---------------------------------------------------------------
  the velocity lane (rows 36-46)
 ---------------------------------------------------------------*/
void lane_bar(void)
{
    unsigned char s = d_arg;
    unsigned char x = sx(s), v = st[drow_cur][s];
    unsigned int X0 = x * 8 + 5, h;
    clear(X0 - 1, LY0 - 3, X0 + 14, LY1);
    if (v) {
        h = (unsigned int)LH * v / 127;
        SetPattern(1);
        WRectangle(X0, LY1 - h, X0 + 13, LY1);
        WRectangle(X0 - 1, LY1 - h - 2, X0 + 14, LY1 - h);
        SetPattern(0);
    } else
        WHorizontalLine(0xAA, X0, X0 + 13, LY1);
}

void lane_info(void)
{
    unsigned char s = d_arg;
    char *p;
    clear(118, 290, 175, 301);
    if (s == 0xFF)
        return;
    strcpy(sb, "step ");
    p = ui_num(sb + 5, s + 1);
    *p++ = ':';
    *p++ = ' ';
    ui_num(p, st[drow_cur][s]);
    ft_text(118, 290, sb, FT_SMALL | FT_BOLD);
}

void dlane(void)
{
    unsigned char s, n = nsteps();
    clear(0, 288, 638, 374);
    theme_rect(0, 80, LANE, 11, SIDEBAR);
    theme_rect(0, 1, LANE, 11, drum_colour(drows[drow_cur].smp ? 0x80 : drows[drow_cur].note));
    for (s = 0; s < n; ++s)
        if (!((s / 4) & 1))
            theme_rect(sx(s), 3, LANE + 1, 9, PAPER);
    ft_text(12, 290, "Velocity", FT_BOLD);
    t_drum = drows[drow_cur].note;
    drum_name();
    strcat(gm, ": drag a bar");
    ft_text(12, 304, gm, FT_SMALL);
    ft_text(12, 316, "up or down, or", FT_SMALL);
    ft_text(12, 328, "brush across.", FT_SMALL);
    WHorizontalLine(0x88, 22 * 8, 72 * 8 + 7, LY0);
    WHorizontalLine(0x88, 22 * 8, 72 * 8 + 7, (LY0 + LY1) / 2);
    ft_text(74 * 8 + 2, LY0 - 6, "127", FT_SMALL);
    ft_text(74 * 8 + 2, (LY0 + LY1) / 2 - 6, "64", FT_SMALL);
    for (s = 0; s < n; ++s)
        d_arg = s, lane_bar();
    co_btn(3, 6, 44, "Even", 0);
    co_btn(9, 6, 44, "Ramp", 0);
    co_btn(15, 6, 44, "Random", 0);
    WHorizontalLine(0xFF, 0, 638, 375);
}

static unsigned char rnd8(void)
{
    static unsigned int r = 0x5A3C;
    r ^= r << 7;
    r ^= r >> 9;
    r ^= r << 8;
    return (unsigned char)r;
}

/* the shown bar's hits: their velocity +-12 at random (Humanize) */
void humanize(void)
{
    unsigned char r, s, n = nsteps();
    int v;
    for (r = 0; r < ndrows; ++r)
        for (s = 0; s < n; ++s)
            if (st[r][s]) {
                v = st[r][s] + (int)(rnd8() % 25) - 12;
                set_step(r, s, (unsigned char)(v < 1 ? 1 : v > 127 ? 127 : v));
            }
    co_status("Humanized: each hit's velocity moved a little");
}

/* the chosen row's steps in the bar: Even (their mean), Ramp (from the
   first's velocity to the last's, or 32 to 127), Random (40-127) */
void lane_op(void)
{
    unsigned char op = d_arg;
    unsigned char s, n = nsteps(), first = 0xFF, last = 0, k = 0, v0, v1, *p = st[drow_cur];
    unsigned int sum = 0;
    for (s = 0; s < n; ++s)
        if (p[s]) {
            if (first == 0xFF)
                first = s;
            last = s;
            sum += p[s];
            ++k;
        }
    if (!k)
        return;
    v0 = p[first];
    v1 = p[last];
    if (v0 == v1)
        v0 = 32, v1 = 127;
    for (s = first; s <= last; ++s) {
        if (!p[s])
            continue;
        if (op == 0)
            set_step(drow_cur, s, (unsigned char)(sum / k));
        else if (op == 1)
            set_step(drow_cur, s, last == first ? v1 : (unsigned char)(v0 + (int)(v1 - v0) * (s - first) / (last - first)));
        else
            set_step(drow_cur, s, (unsigned char)(40 + rnd8() % 88));
    }
    LOG("CO DRUM LANE OP");
}

/* (the drag's) ev_y as a velocity into d_arg */
void lane_v(void)
{
    unsigned int y = ev_y;
    int v = (int)((long)(LY1 - (int)y) * 127 / LH);
    d_arg = (unsigned char)(v < 1 ? 1 : v > 127 ? 127 : v);
}

