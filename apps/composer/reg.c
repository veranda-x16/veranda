/*
 * reg.c -- Veranda Composer's regions (overlay 17: co.h; DECISIONS V226):
 * the arrangement on the Tracks view, the approved design's step D.
 *
 * A region is a named stretch of one track: its start and length in
 * ticks, its name, and a link (0 none): the regions of one link are copies
 * of one another, and a note changed in one is changed in the others
 * (reg_sync, after every edit in Notes or Drums; Make unique ends it). The
 * notes themselves stay one list a track, sorted, as the engine plays them:
 * a region's notes are the track's notes inside it (200 at most for a
 * move or a copy), so moving a region moves them, copying copies them, shortening it drops the
 * ones past its new end, deleting it deletes them.
 *
 * Drawn by regd.c (overlay 20): the cycle band and the ruler (rows 6-7: the band yellow
 * over the cycle, its ends dragged, a click on it switches Cycle) and the
 * lanes' regions: whole cards in the track's colour, an ink frame, the
 * name in the system font over a dotted rule (the selected region's title
 * strip inverted), the notes drawn small (a drum region its hits, a
 * sample region small waveforms), a muted track's under a 50 % pattern.
 * A region is dragged to move it (Shift: a linked copy), by its right edge
 * to resize it; a double-click edits it.
 *
 * The table, 64 regions, lives in this overlay's bank.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"
#include <theme.h>

#pragma code-name ("OVERLAY17")
#pragma rodata-name ("OVL17RO")
#pragma data-name ("OVL17DATA")
#pragma bss-name ("OVL17BSS")

#define T0      18
#define TW      60
#define LANE0   8
#define LANE_H  4
#define NREG    64
/* the table, a field an array (cc65 indexes them cheaply): the track ($FF
   free), the start and length (ticks), the link (0 none), the name */
static struct {                         /* (V238: one block, for the undo's copy) */
    unsigned char trk[NREG], link[NREG];
    unsigned int start[NREG], len[NREG];
    char name[NREG][10];
} rg;
#define rg_trk rg.trk
#define rg_link rg.link
#define rg_start rg.start
#define rg_len rg.len
#define rg_name rg.name
/* (V238, undo.c) the table's address and size */
void reg_tab(void) { cr_w = (unsigned int)&rg; t_w2 = sizeof rg; }
#define sel reg_sel
/* the sections (SECT: 1.1's arrangement, kept for the file and for
   reg_from_sects): their starts and names */
static struct sect sects[NSECT];

/* (files) section cr_a from or into rgbuf (start, name[10]) */
void reg_sect_get(void) { memcpy(rgbuf, &sects[cr_a], 12); }
void reg_sect_put(void) { memcpy(&sects[cr_a], rgbuf, 12); sects[cr_a].name[9] = 0; }

static void edited(void)
{
    ++co_rev;                           /* (V238) */
    if (!dirty) {
        dirty = 1;
        ui_title();
    }
}

/*---------------------------------------------------------------
  the table
 ---------------------------------------------------------------*/
static unsigned char nfree(void)
{
    unsigned char i;
    for (i = 0; i < NREG; ++i)
        if (rg_trk[i] == 0xFF)
            return i;
    return 0xFF;
}

static unsigned char add(unsigned char t, unsigned int s, unsigned int l, const char *nm, unsigned char link)
{
    unsigned char i = nfree();
    if (i == 0xFF)
        return i;
    rg_trk[i] = t;
    rg_start[i] = s;
    rg_len[i] = l;
    rg_link[i] = link;
    strncpy(rg_name[i], nm, 9);
    rg_name[i][9] = 0;
    return i;
}

/* a region of track t overlapping [s, s + l), other than x: its index, 0xFF none */
static unsigned char overlap(unsigned char t, unsigned int s, unsigned int l, unsigned char x)
{
    unsigned char i;
    for (i = 0; i < NREG; ++i)
        if (i != x && rg_trk[i] == t && rg_start[i] < s + l && s < rg_start[i] + rg_len[i])
            return i;
    return 0xFF;
}

static unsigned char new_link(void)
{
    unsigned char i, m = 0;
    for (i = 0; i < NREG; ++i)
        if (rg_trk[i] != 0xFF && rg_link[i] > m)
            m = rg_link[i];
    return m + 1;
}

/* every region gone */
void reg_clear(void)
{
    unsigned char i;
    for (i = 0; i < NREG; ++i)
        rg_trk[i] = 0xFF;
    sel = 0xFF;
}

/* a new song's: a region a track over the whole song */
void reg_new_song(void)
{
    unsigned char t;
    reg_clear();
    for (t = 0; t < NT; ++t)
        add(t, 0, e_len, trk[t].name, 0);
}

/* a song read without regions (1.1 and 1.0): its sections' (a track's
   region where it has notes in it), or a region a track with notes */
void reg_from_sects(void)
{
    unsigned char t, k;
    unsigned int s, e;
    reg_clear();
    for (t = 0; t < NT; ++t) {
        if (!song.nsect) {
            add(t, 0, e_len, trk[t].name, 0);
            continue;
        }
        for (k = 0; k < song.nsect; ++k) {
            s = sects[k].start;
            e = k + 1 < song.nsect ? sects[k + 1].start : e_len;
            mdl_query(t, s, e, 0, 127);
            if (vis_n && vis[0].tick < e)
                add(t, s, e - s, sects[k].name, 0);
        }
    }
}

/* the song's length changed (old: e_len before): the regions past its end
   cut, the ones that ended at the old end taken to the new */
void reg_song_len(void)
{
    unsigned char i;
    unsigned int old = cr_w;
    for (i = 0; i < NREG; ++i) {
        if (rg_trk[i] == 0xFF)
            continue;
        if (rg_start[i] >= e_len)
            rg_trk[i] = 0xFF;
        else if (rg_start[i] + rg_len[i] >= old || rg_start[i] + rg_len[i] > e_len)
            rg_len[i] = e_len - rg_start[i];
    }
}

/* (files) region cr_a into rgbuf ($FF: none), or rgbuf into a free one */
void reg_get(void)
{
    unsigned char i = cr_a;
    rgbuf[0] = rg_trk[i];
    memcpy(rgbuf + 1, &rg_start[i], 2);
    memcpy(rgbuf + 3, &rg_len[i], 2);
    rgbuf[5] = rg_link[i];
    memcpy(rgbuf + 6, rg_name[i], 10);
}

void reg_put(void)
{
    if (rgbuf[0] < NT)
        add(rgbuf[0], rgbuf[1] | rgbuf[2] << 8, rgbuf[3] | rgbuf[4] << 8, (char *)rgbuf + 6, rgbuf[5]);
}

/* the region of track cr_a at tick cr_w: its name into gm ("" none); cr_r its index */
void reg_at(void)
{
    unsigned char i;
    gm[0] = 0;
    cr_r = 0xFF;
    for (i = 0; i < NREG; ++i)
        if (rg_trk[i] == cr_a && rg_start[i] <= cr_w && cr_w < rg_start[i] + rg_len[i]) {
            strcpy(gm, rg_name[i]);
            cr_r = i;
            return;
        }
}

/*---------------------------------------------------------------
  notes and regions
 ---------------------------------------------------------------*/
/* region r's notes copied to [s, ...) of its track (the place there emptied first) */
/* (V252) region r's notes can go to s: at most VIS_MAX (160) of them, and
   the track has room for them before the place is emptied; else the
   status line says why (0) */
static unsigned char ct;                /* (V665) the track the notes go to */
static unsigned char can_copy(unsigned char r, unsigned int s)
{
    unsigned char t = ct;
    unsigned int i, n = mdl_count(t), m = 0, d = 0, e = s + rg_len[r];
    mdl_query(rg_trk[r], rg_start[r], rg_start[r] + rg_len[r], 0, 127);
    if (vis_n >= VIS_MAX) {
        co_status("A region of over 160 notes: not moved");
        return 0;
    }
    for (i = 0; i < vis_n; ++i)
        m += vis[i].tick >= rg_start[r];
    for (i = 0; i < n; ++i) {
        mdl_get(t, i);
        d += nb.tick >= s && nb.tick < e;
    }
    if (n - d + m > NOTE_MAX) {
        co_status("The track is full");
        return 0;
    }
    return 1;
}

static void copy_notes(unsigned char r, unsigned int s)
{
    unsigned char gi = r;
    unsigned char t = ct;
    unsigned int i, n, e = s + rg_len[gi], k;
    mdl_query(rg_trk[gi], rg_start[gi], rg_start[gi] + rg_len[gi], 0, 127);     /* (its notes first: at most VIS_MAX, 160) */
    for (i = 0, n = mdl_count(t); i < n;) {    /* (the place emptied) */
        mdl_get(t, i);
        if (nb.tick >= s && nb.tick < e) {
            mdl_delete(t, i);
            --n;
        } else
            ++i;
    }
    for (k = 0; k < vis_n; ++k) {
        if (vis[k].tick < rg_start[gi])
            continue;
        memcpy(&nb, vis + k, 8);
        nb.tick = nb.tick - rg_start[gi] + s;
        nb.flags = 0;
        if (nb.tick + nb.dur > e_len)
            nb.dur = e_len - nb.tick;
        if (mdl_insert(t) == 0xFFFF)
            break;
    }
}

/* the notes of track t in [s, e) deleted */
static void drop(unsigned char t, unsigned int s, unsigned int e)
{
    unsigned int i, n;
    for (i = 0, n = mdl_count(t); i < n;) {
        mdl_get(t, i);
        if (nb.tick >= s && nb.tick < e) {
            mdl_delete(t, i);
            --n;
        } else
            ++i;
    }
}

/* after an edit of track cr_a near tick mdl_last: its region's linked
   copies made the same */
void reg_sync(void)
{
    unsigned char i, r;
    cr_w = mdl_last;
    reg_at();
    r = cr_r;
    if (r == 0xFF || !rg_link[r])
        return;
    for (i = 0; i < NREG; ++i)
        if (i != r && rg_trk[i] != 0xFF && rg_link[i] == rg_link[r]) {
            ct = rg_trk[r];
            if (rg_trk[i] != rg_trk[r] || rg_len[i] != rg_len[r] || !can_copy(r, rg_start[i]))
                continue;
            copy_notes(r, rg_start[i]);
        }
}

/*---------------------------------------------------------------
  (V234, rec.c) a take's notes from cr_w to rgbuf's u16 on track cr_a: the region at s
  lengthened over them (to the end of e's bar, not over the next region),
  or one made from s's bar (between its neighbours); undone by
  reg_take_undo
 ---------------------------------------------------------------*/
static unsigned char u_reg = 0xFF, u_new;
static unsigned int u_rs, u_rl;

void reg_take(void)
{
    unsigned char i, k, t = cr_a;
    unsigned int s = cr_w, e = rgbuf[0] | rgbuf[1] << 8, b = bar_ticks(), rs = s - s % b, re = (e + b - 1) / b * b,
        lo = 0, hi = e_len;
    u_reg = 0xFF;
    if (re > e_len)
        re = e_len;
    cr_a = t;
    cr_w = s;
    reg_at();
    i = cr_r;
    for (k = 0; k < NREG; ++k)          /* the neighbours: the end before s, the start after */
        if (rg_trk[k] == t && k != i) {
            if (rg_start[k] + rg_len[k] <= s && rg_start[k] + rg_len[k] > lo)
                lo = rg_start[k] + rg_len[k];
            if (rg_start[k] > s && rg_start[k] < hi)
                hi = rg_start[k];
        }
    if (re > hi)
        re = hi;
    if (i != 0xFF) {
        if (rg_start[i] + rg_len[i] >= re)
            return;
        u_reg = i;
        u_new = 0;
        u_rs = rg_start[i];
        u_rl = rg_len[i];
        rg_len[i] = re - rg_start[i];
    } else {
        if (rs < lo)
            rs = lo;
        i = add(t, rs, re - rs, trk[t].name, 0);
        if (i == 0xFF)
            return;
        u_reg = i;
        u_new = 1;
    }
    edited();
}

/* (V251, rec.c) the regions of track cr_a from cr_w to rgbuf's u16:
   each one's linked copies made the same */
void reg_sync_range(void)
{
    unsigned char i, t = cr_a;
    unsigned int s = cr_w, e = rgbuf[0] | rgbuf[1] << 8, st;
    for (i = 0; i < NREG; ++i) {
        st = rg_start[i];
        if (rg_trk[i] == t && rg_link[i] && st < e && s < st + rg_len[i]) {
            mdl_last = st;
            reg_sync();
            cr_a = t;
        }
    }
}


/*---------------------------------------------------------------
  (regd.c's) a drag's end: region reg_sel moved (cr_a 1), copied linked
  (2) or resized (3) to cr_w; cr_r 0 done, else refused
 ---------------------------------------------------------------*/
static unsigned char xs_t;
static unsigned int xs_s, xs_l;
void reg_apply(void)
{
    unsigned char gi = reg_sel, t = rg_trk[gi], m = cr_a, k, tt = rg_to < NT ? rg_to : t;
    unsigned int s = rg_start[gi], dpos = cr_w;
    rg_to = 0xFF;
    ct = tt;                            /* (V665: rg_to, a track of its kind: regd.c checked) */
    cr_r = 1;
    if (m == 3) {                       /* resize */
        if (overlap(t, s, dpos - s, gi) != 0xFF) {
            co_status("It would cover another region");
            return;
        }
        if (dpos < s + rg_len[gi])
            drop(t, dpos, s + rg_len[gi]);
        rg_len[gi] = dpos - s;
        rg_link[gi] = 0;
    } else {
        if (overlap(tt, dpos, rg_len[gi], m == 1 && tt == t ? gi : 0xFF) != 0xFF) {
            co_status("There is a region there already");
            return;
        }
        if (!can_copy(gi, dpos))        /* (V252: nothing dropped then) */
            return;
        if (m == 2) {                   /* a linked copy (on another track: not linked) */
            if (!rg_link[gi] && tt == t)
                rg_link[gi] = new_link();
            k = add(tt, dpos, rg_len[gi], rg_name[gi], tt == t ? rg_link[gi] : 0);
            if (k == 0xFF) {
                co_status("64 regions at most");
                return;
            }
            copy_notes(gi, dpos);
            reg_sel = k;
        } else if (tt != t) {           /* (V665) to another track: copied there; reg_xdrop empties where it was */
            copy_notes(gi, dpos);
            xs_t = t;
            xs_s = s;
            xs_l = rg_len[gi];
            rg_trk[gi] = tt;
            rg_start[gi] = dpos;
            rg_link[gi] = 0;
        } else {                        /* moved: copied there, then the rest of where it was emptied */
            copy_notes(gi, dpos);
            if (dpos < s)
                drop(t, dpos + rg_len[gi] > s ? dpos + rg_len[gi] : s, s + rg_len[gi]);
            else
                drop(t, s, dpos < s + rg_len[gi] ? dpos : s + rg_len[gi]);
            rg_start[gi] = dpos;
        }
    }
    cr_r = 0;
    edited();
}

void reg_xdrop(void)
{
    drop(xs_t, xs_s, xs_s + xs_l);
    edited();
}

/* (regd.c) a region of a bar for track cr_a at tick cr_w, if the place is
   free: reg_sel it, else unchanged */
void reg_newbar(void)
{
    unsigned int t = cr_w - cr_w % bar_ticks();
    if (overlap(cr_a, t, bar_ticks(), 0xFF) == 0xFF && t + bar_ticks() <= e_len) {
        reg_sel = add(cr_a, t, bar_ticks(), trk[cr_a].name, 0);
        edited();
    }
}

/*---------------------------------------------------------------
  the Region menu (ui.c): cr_a the command
 ---------------------------------------------------------------*/
void reg_cmd(void)
{
    unsigned char gi = sel;
    unsigned char k, i, n;
    unsigned int s;
    if (sel == 0xFF || rg_trk[gi] == 0xFF) {
        co_status("Choose a region first (click it on Tracks)");
        return;
    }
    switch (cr_a) {
    case 0:                             /* Rename */
        strcpy(sb, rg_name[gi]);
        rec_hold();
        if (ui_ask("The region's name:", sb, 9) && sb[0]) {
            for (i = 0; i < NREG; ++i)  /* (its linked copies too) */
                if (i == sel || (rg_link[gi] && rg_link[i] == rg_link[gi])) {
                    strncpy(rg_name[i], sb, 9);
                    rg_name[i][9] = 0;
                }
        }
        break;
    case 1:                             /* a linked copy after it */
        s = rg_start[gi] + rg_len[gi];
        if (s + rg_len[gi] > e_len || overlap(rg_trk[gi], s, rg_len[gi], 0xFF) != 0xFF) {
            co_status("No room after it on its track");
            return;
        }
        if (!rg_link[gi])
            rg_link[gi] = new_link();
        k = add(rg_trk[gi], s, rg_len[gi], rg_name[gi], rg_link[gi]);
        if (k == 0xFF)
            return;
        copy_notes(sel, s);
        sel = k;
        break;
    case 2:                             /* Make unique */
        for (i = 0, n = 0; i < NREG; ++i)
            n += i != sel && rg_link[gi] && rg_link[i] == rg_link[gi];
        if (!n) {
            co_status("It is unique already");
            return;
        }
        rg_link[gi] = 0;
        if (n == 1)                     /* (the other one alone: unique too) */
            for (i = 0; i < NREG; ++i)
                if (i != sel && rg_link[i] == rg_link[sel])
                    rg_link[i] = 0;
        co_status("Unique: its notes are its own now");
        break;
    case 3:                             /* Delete: with its notes */
        drop(rg_trk[gi], rg_start[gi], rg_start[gi] + rg_len[gi]);
        rg_trk[gi] = 0xFF;
        k = sel;
        sel = 0xFF;
        (void)k;
        break;
    }
    edited();
    far_bank = trk_bank;
    far_call(tracks_draw);
    LOG("CO REGION CMD");
}

#ifdef CO_TEST
/* (the gate) region t_a's start, length and link to t_w, t_b, t_c: cr_w, cr_r */
void t_reg_info(void)
{
    cr_w = rg_start[t_a];
    cr_r = rg_trk[t_a];
    t_w = rg_len[t_a];
    t_c = rg_link[t_a];
}
void t_reg_sel(void) { sel = t_a; }
#endif
