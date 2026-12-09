/*
 * undo.c -- Veranda Composer's undo and redo (overlay 4, with tracks.c:
 * co.h; DECISIONS V238). Each step keeps one track as it was before an
 * edit: its notes, its track settings (volume, pan, mute, solo, Tone), the
 * kit's rows and the regions' table, in a RAM bank of its own:
 *
 *   $A000  the header: the track, the step's name, the notes' count, the
 *          track's settings, the kit's rows
 *   $A100  the regions' table (reg.c's, 1,024 bytes)
 *   $A500  the notes (864 at most: a track with more is not kept)
 *
 * An edit (a press and its release in a view, a key, a menu command, a
 * take) begins with undo_push (the state kept) and ends with undo_end: if
 * nothing changed (the notes' and regions' change counter, the settings,
 * the rows) the step is dropped, else it is named. Undo swaps the track's
 * state with the step's (through a spare bank: the swapped-out state is
 * the redo), redo swaps it back. The banks are taken at the first edit:
 * up to 9 (8 steps and the spare); the samples' pool takes them back when
 * it needs them, and Alt+Tab before the program is put aside (undo_free:
 * the switcher's room for a program this size is about nothing at 512 KB,
 * TASK_ROOM 0, so the steps cannot stay through it).
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"

#pragma code-name ("OVERLAY4")
#pragma rodata-name ("OVL4RO")
#pragma data-name ("OVL4DATA")
#pragma bss-name ("OVL4BSS")

#define UMAX    9               /* banks: UMAX - 1 steps and the spare */
#define NMAX    864
struct uhdr {
    unsigned char t, name;
    unsigned int n;
    struct track k;
    struct drow d[NDROW];
};
static struct uhdr h;
static unsigned char ub[UMAX], nub, base, done, redo, pend, rev0, pt, pname;
static unsigned char nm[UMAX];
static struct track ptrk;
static struct drow pdr[NDROW];

static const char *const names[] = { "", "Edit notes", "Add notes", "Delete notes", "Region edit", "Volume", "Pan",
    "Mute", "Solo", "Tone", "Drum rows", "Take", "Move notes", "Velocity", "Paste", "Cut", "Nudge" };

static unsigned char slot(unsigned char i) { return ub[(base + i) % (nub - 1)]; }

static void labels(void)
{
    if (nub < 2)
        done = redo = 0;
    strcpy(u_lab, "Undo ");
    if (done)
        strcat(u_lab, names[nm[(base + done - 1) % (nub - 1)]]);
    strcat(u_lab, "\tCtrl Z");
    strcpy(r_lab, "Redo ");
    if (redo)
        strcat(r_lab, names[nm[(base + done) % (nub - 1)]]);
    strcat(r_lab, "\tCtrl Y");
}

/* track t's state into bank b */
static void save(unsigned char t, unsigned char b)
{
    h.t = t;
    h.n = mdl_count(t);
    memcpy(&h.k, trk + t, sizeof h.k);
    memcpy(h.d, drows, sizeof h.d);
    BankCopy(&h, (void *)0xA000, sizeof h, trk_bank, b);
    far_bank = reg_bank;
    far_call(reg_tab);
    BankCopy((void *)cr_w, (void *)0xA100, t_w2, reg_bank, b);
    if (h.n)
        BankCopy((void *)0xA000, (void *)0xA500, h.n * 8, tk_bank[t], b);
}

/* bank b's state back */
static void load(unsigned char b)
{
    unsigned char t;
    unsigned int n;
    BankCopy((void *)0xA000, &h, sizeof h, b, trk_bank);
    t = h.t;
    n = mdl_count(t);
    tk_lock[t] = 1;
    if (h.n)
        BankCopy((void *)0xA500, (void *)0xA000, h.n * 8, b, tk_bank[t]);
    tk_nl[t] = (unsigned char)h.n;
    tk_nh[t] = (unsigned char)(h.n >> 8);
    mdl_total = mdl_total - n + h.n;
    eng_reseek(t);
    tk_lock[t] = 0;
    far_bank = reg_bank;
    far_call(reg_tab);
    BankCopy((void *)0xA100, (void *)cr_w, t_w2, b, reg_bank);
    memcpy(trk + t, &h.k, sizeof h.k);
    memcpy(drows, h.d, sizeof h.d);
    patch_make(t);
    trk_apply(t);
    solo_apply();
    drows_apply();
    ++co_rev;
    dirty = 1;
}

/* (u_trk: the track an edit may change) its state kept */
void undo_push(void)
{
    unsigned char b, t = u_trk;
    if (pend)
        undo_end();
    if (t >= NT || mdl_count(t) > NMAX)
        return;
    if (!nub) {                         /* (the banks: at the first edit) */
        nub = banks_take(ub, UMAX);     /* (V661: a free bank left, for Notes' copy) */
        if (nub < 2) {
            while (nub)
                BankFree(ub[--nub]);
            return;
        }
#ifdef CO_TEST
        t_saynum("CO UNDO LEVELS ", nub - 1);
#endif
    }
    if (done == nub - 1) {              /* (full: the oldest goes) */
        base = (base + 1) % (nub - 1);
        --done;
    }
    save(t, slot(done));
    pt = t;
    rev0 = co_rev;
    memcpy(&ptrk, trk + t, sizeof ptrk);
    memcpy(pdr, drows, sizeof pdr);
    pend = 1;
}

/* the edit's end: kept as a step if it changed anything */
void undo_end(void)
{
    unsigned char n = u_name;
    struct track *k = trk + pt;
    u_name = 0;
    if (!pend)
        return;
    pend = 0;
    if (!n) {
        if (co_rev != rev0)
            n = view == V_TRACKS ? 4 : h.n < mdl_count(pt) ? 2 : h.n > mdl_count(pt) ? 3 : 1;
        else if (k->vol != ptrk.vol)
            n = 5;
        else if (k->pan != ptrk.pan)
            n = 6;
        else if (k->mute != ptrk.mute)
            n = 7;
        else if (k->solo != ptrk.solo)
            n = 8;
        else if (memcmp(k, &ptrk, sizeof ptrk))
            n = 9;
        else if (memcmp(drows, pdr, sizeof pdr))
            n = 10;
        else
            return;                     /* (nothing changed: the step dropped) */
    }
    nm[(base + done) % (nub - 1)] = n;
    ++done;
    redo = 0;
    labels();
}

static void swap(unsigned char i)
{
    unsigned char k = (base + i) % (nub - 1), b = ub[k], t;
    BankCopy((void *)0xA000, &h, 1, b, trk_bank);
    t = h.t;
    save(t, ub[nub - 1]);               /* (now into the spare) */
    load(b);
    ub[k] = ub[nub - 1];                /* (the spare is the step now: its other side) */
    ub[nub - 1] = b;
}

void undo_do(void)
{
    undo_end();
    if (!done) {
        co_status("Nothing to undo");
        return;
    }
    --done;
    ++redo;
    swap(done);
    co_status("Undone");
    labels();
#ifdef CO_TEST
    t_saynum("CO UNDO DONE ", done);
#endif
}

void undo_redo(void)
{
    undo_end();
    if (!redo) {
        co_status("Nothing to redo");
        return;
    }
    swap(done);
    ++done;
    --redo;
    co_status("Done again");
    labels();
}

/* (a song opened or new) the steps forgotten */
void undo_reset(void)
{
    pend = done = redo = base = 0;
    labels();
}

/* (the samples' pool) every bank given back: no steps */
void undo_free(void)
{
    undo_reset();
    while (nub)
        BankFree(ub[--nub]);
}
