/*
 * mdl.c -- Veranda Composer's notes (main RAM: co.h): each track's one
 * pattern in a RAM bank of its own, up to NOTE_MAX notes of 8 bytes from
 * $A000, sorted by tick, then pitch (the order the engine plays them in).
 * The overlays cannot map these banks (their own is at $A000), so every
 * read and write goes through here; the editors take the notes they show
 * as a batch (mdl_query into vis).
 *
 * An edit while the song plays: the track is locked (the engine leaves it
 * alone for that moment), changed, its count set, its cursor to be found
 * again (eng_reseek), unlocked. Notes sounding keep their own off tick in
 * the engine, so nothing hangs.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"

struct note nb;
struct note vis[VIS_MAX];
unsigned int mdl_last;                  /* (V226) the tick of the last note changed: its region's links */
unsigned int vis_n;
unsigned int mdl_total;
unsigned char co_rev;                   /* (V238) bumped by every change of the notes: an undo step's test */

#define NOTES ((struct note *)0xA000)

static unsigned int cnt(unsigned char t) { return tk_nl[t] | ((unsigned int)tk_nh[t] << 8); }

static void set_cnt(unsigned char t, unsigned int n)
{
    unsigned int o = cnt(t);
    ++co_rev;
    mdl_total += n - o;
    tk_nl[t] = (unsigned char)n;
    tk_nh[t] = (unsigned char)(n >> 8);
}

unsigned int __fastcall__ mdl_count(unsigned char t) { return cnt(t); }

void __fastcall__ mdl_get(unsigned char t, unsigned int i)
{
    unsigned char b = BANK;
    MAPBANK(tk_bank[t]);
    memcpy(&nb, NOTES + i, 8);
    MAPBANK(b);
}

void __fastcall__ mdl_put(unsigned char t, unsigned int i)
{
    unsigned char b = BANK;
    struct note *p;
    MAPBANK(tk_bank[t]);
    p = NOTES + i;
    mdl_last = p->tick;
    if (p->dur != nb.dur || p->vel != nb.vel || p->spare != nb.spare)
        ++co_rev;
    p->dur = nb.dur;
    p->vel = nb.vel;
    p->flags = nb.flags;
    p->spare = nb.spare;                /* (V229: a drum step's repeats and flam) */
    MAPBANK(b);
}

/* (bank mapped) the first index whose (tick, pitch) is after nb's */
static unsigned int place(unsigned int n)
{
    unsigned int lo = 0, hi = n, m;
    struct note *p;
    while (lo < hi) {
        m = (lo + hi) >> 1;
        p = NOTES + m;
        if (p->tick < nb.tick || (p->tick == nb.tick && p->pitch <= nb.pitch))
            lo = m + 1;
        else
            hi = m;
    }
    return lo;
}

unsigned int __fastcall__ mdl_insert(unsigned char t)
{
    unsigned char b = BANK;
    unsigned int n = cnt(t), i;
    if (n >= NOTE_MAX)
        return 0xFFFF;
    tk_lock[t] = 1;
    MAPBANK(tk_bank[t]);
    i = place(n);
    if (i < n)
        memmove(NOTES + i + 1, NOTES + i, (n - i) * 8);
    memcpy(NOTES + i, &nb, 8);
    MAPBANK(b);
    mdl_last = nb.tick;
    set_cnt(t, n + 1);
    eng_reseek(t);
    tk_lock[t] = 0;
    return i;
}

void __fastcall__ mdl_delete(unsigned char t, unsigned int i)
{
    unsigned char b = BANK;
    unsigned int n = cnt(t);
    if (i >= n)
        return;
    tk_lock[t] = 1;
    MAPBANK(tk_bank[t]);
    mdl_last = NOTES[i].tick;
    if (i + 1 < n)
        memmove(NOTES + i, NOTES + i + 1, (n - i - 1) * 8);
    MAPBANK(b);
    set_cnt(t, n - 1);
    eng_reseek(t);
    tk_lock[t] = 0;
}

unsigned int __fastcall__ mdl_find(unsigned char t, unsigned int tick, unsigned char pitch)
{
    unsigned char b = BANK;
    unsigned int n = cnt(t), i, r = 0xFFFF;
    struct note *p;
    MAPBANK(tk_bank[t]);
    for (i = 0, p = NOTES; i < n && p->tick <= tick; ++i, ++p)
        if (p->tick == tick && p->pitch == pitch) {
            r = i;
            break;
        }
    MAPBANK(b);
    return r;
}

unsigned int __fastcall__ mdl_hit(unsigned char t, unsigned int tick, unsigned char pitch)
{
    unsigned char b = BANK;
    unsigned int n = cnt(t), i, r = 0xFFFF;
    struct note *p;
    MAPBANK(tk_bank[t]);
    for (i = 0, p = NOTES; i < n && p->tick <= tick; ++i, ++p)
        if (p->pitch == pitch && p->tick + p->dur > tick)
            r = i;
    MAPBANK(b);
    return r;
}

void __fastcall__ mdl_query(unsigned char t, unsigned int t0, unsigned int t1, unsigned char lo, unsigned char hi)
{
    unsigned char b = BANK;
    unsigned int n = cnt(t), i;
    struct note *p;
    vis_n = 0;
    MAPBANK(tk_bank[t]);
    for (i = 0, p = NOTES; i < n && p->tick < t1; ++i, ++p)
        if (p->pitch >= lo && p->pitch <= hi && p->tick + p->dur > t0) {
            memcpy(vis + vis_n, p, 8);
            if (++vis_n == VIS_MAX)
                break;
        }
    MAPBANK(b);
}

void __fastcall__ mdl_clear(unsigned char t)
{
    tk_lock[t] = 1;
    set_cnt(t, 0);
    eng_reseek(t);
    tk_lock[t] = 0;
}

void __fastcall__ mdl_cut(unsigned char t, unsigned int len)
{
    unsigned char b = BANK;
    unsigned int n = cnt(t), i;
    struct note *p;
    tk_lock[t] = 1;
    MAPBANK(tk_bank[t]);
    for (i = 0, p = NOTES; i < n && p->tick < len; ++i, ++p)
        if (p->tick + p->dur > len)
            p->dur = len - p->tick;
    MAPBANK(b);
    set_cnt(t, i);
    eng_reseek(t);
    tk_lock[t] = 0;
}

unsigned char __fastcall__ mdl_sel_del(unsigned char t)
{
    unsigned char b = BANK, k = 0;
    unsigned int n = cnt(t), i, j;
    struct note *p, *q;
    tk_lock[t] = 1;
    MAPBANK(tk_bank[t]);
    for (i = j = 0, p = q = NOTES; i < n; ++i, ++p)
        if (p->flags & NF_SEL)
            ++k;
        else {
            if (q != p)
                memcpy(q, p, 8);
            ++q;
            ++j;
        }
    MAPBANK(b);
    set_cnt(t, j);
    eng_reseek(t);
    tk_lock[t] = 0;
    return k;
}

void __fastcall__ mdl_sel_none(unsigned char t)
{
    unsigned char b = BANK;
    unsigned int n = cnt(t), i;
    struct note *p;
    MAPBANK(tk_bank[t]);
    for (i = 0, p = NOTES; i < n; ++i, ++p)
        p->flags &= ~NF_SEL;
    MAPBANK(b);
}

/* the selected notes moved by dt ticks and dp semitones (each kept in the
   loop and in 0-127, or nothing moves): taken out, changed, put back in
   order */
unsigned char __fastcall__ mdl_sel_move(unsigned char t, int dt, signed char dp)
{
    unsigned char b = BANK;
    unsigned int n = cnt(t), i, k = 0;
    struct note *p;
    long tk;
    int pt;
    MAPBANK(tk_bank[t]);
    ++co_rev;
    for (i = 0, p = NOTES; i < n; ++i, ++p)
        if (p->flags & NF_SEL) {
            tk = (long)p->tick + dt;
            pt = (int)p->pitch + dp;
            if (tk < 0 || tk >= e_len || pt < 0 || pt > 127 || k == VIS_MAX) {
                MAPBANK(b);
                return 0;
            }
            memcpy(vis + k, p, 8);
            vis[k].tick = (unsigned int)tk;
            vis[k].pitch = (unsigned char)pt;
            if (vis[k].tick + vis[k].dur > e_len)
                vis[k].dur = e_len - vis[k].tick;
            ++k;
        }
    MAPBANK(b);
    mdl_sel_del(t);
    for (i = 0; i < k; ++i) {
        memcpy(&nb, vis + i, 8);
        mdl_insert(t);
    }
    vis_n = 0;
    return 1;
}

/* n notes (1-32) from index i to fbuf, or from fbuf to index i (loading:
   the count set after, by mdl_loaded) */
void __fastcall__ mdl_out(unsigned char t, unsigned int i, unsigned char n)
{
    unsigned char b = BANK;
    MAPBANK(tk_bank[t]);
    memcpy(fbuf, NOTES + i, n * 8);
    MAPBANK(b);
}

void __fastcall__ mdl_in(unsigned char t, unsigned int i, unsigned char n)
{
    unsigned char b = BANK;
    tk_lock[t] = 1;
    MAPBANK(tk_bank[t]);
    memcpy(NOTES + i, fbuf, n * 8);
    MAPBANK(b);
}

/* track t's n notes loaded: 1 if they are in order and inside len (the
   count set), else 0 (cleared) */
unsigned char __fastcall__ mdl_loaded(unsigned char t, unsigned int n, unsigned int len)
{
    unsigned char b = BANK, ok = 1;
    unsigned int i;
    struct note *p;
    MAPBANK(tk_bank[t]);
    for (i = 0, p = NOTES; i < n; ++i, ++p) {
        p->flags &= ~(NF_SEL | NF_REC);     /* (V251) */
        if (p->tick >= len || !p->dur || p->pitch > 127 || p->vel > 127 ||     /* (V254: the velocity's table) */
            (i && (p[-1].tick > p->tick || (p[-1].tick == p->tick && p[-1].pitch > p->pitch)))) {
            ok = 0;
            break;
        }
        if (p->tick + p->dur > len || p->tick + p->dur < p->tick)
            p->dur = len - p->tick;
    }
    MAPBANK(b);
    set_cnt(t, ok ? n : 0);
    eng_reseek(t);
    tk_lock[t] = 0;
    return ok;
}

